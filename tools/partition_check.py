#!/usr/bin/env python3
"""分区规划检查 —— 防止系统头重新散回各个 .c

规则来自 include/common.h 顶部：

    common.h   系统头 / 全部常量 / 跨模块共享的类型 / 纯数学工具
    约定：除本文件外，任何 .c / .h 都不再直接包含系统头。

用法：
    python -X utf8 tools/partition_check.py            # 只检查，违规返回 1
    python -X utf8 tools/partition_check.py --fix-hint # 附带修复建议

2026-11-03 清过一次：25 个文件删掉 40 行系统头，
lang.c / shop.c / steam_ach.c 各补一行 common.h。
"""

import io
import os
import re
import sys

from c_source import mask_comments, mask_directives, mask_non_code

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

SYS = {
    'windows.h', 'mmsystem.h', 'math.h', 'stdio.h', 'stdlib.h',
    'string.h', 'time.h', 'stdint.h', 'stddef.h', 'stdint.h',
    'stdarg.h', 'limits.h', 'float.h', 'assert.h', 'ctype.h',
    # 2026-11-08（架构审计 P1-1）：这 4 个以前不在表里 → 违规被漏判。
    # 实测 steam_zone.c 自己 include 了 <stdbool.h>，检查器却报 OK。
    'stdbool.h', 'errno.h', 'wchar.h', 'locale.h',
}

# 允许直接碰系统头的位置：**只有 common.h 一个**（2026-11-06 恢复严格）。
#
# 网页版移植时曾经给 src/platform/ 和 include/compat/ 开过例外，
# 那是错的：一旦允许第二个文件包含系统头，"唯一入口"就名存实亡。
# 正确做法是把平台差异**收进 common.h**：
#   #ifdef CANITY_WEB  -> emscripten.h + Win32 类型/键码垫片
#   #else              -> windows.h + mmsystem.h
# 平台层后端因此只 include "common.h"，一个系统头都不再自己拿。
ALLOW = {'common.h'}
ALLOW_DIRS = ()


def iter_files():
    for sub in ('src', 'include'):
        d = os.path.join(ROOT, sub)
        if not os.path.isdir(d):
            continue
        for root, _dirs, files in os.walk(d):
            for f in sorted(files):
                if f.endswith('.c') or f.endswith('.h'):
                    yield os.path.join(root, f)
                elif f.endswith('.inc'):
                    yield os.path.join(root, f)


# ==================================================================
# 存档分区规则（2026-11-05）
# ------------------------------------------------------------------
# src/save/ 是存档分区，src/steam/ 是平台分区。分工：
#   存档分区  →  生产 / 消费存档字节（含 SteamCloudHead 信封）
#   Steam 专区 →  只负责搬运 + 冲突判定
#
# 规则 S1（已有，全局生效）：任何 .c/.h 出现系统头 → FAIL
#   src/save/* 自然也被这条覆盖（只允许 include "common.h"）。
#
# 规则 S2（新增）：**除存档后端外，谁都不许自己碰存档文件**。
#   否则会绕开 tmp + fsync + 原子改名 和 .bak 链 ——
#   steam_zone.c 原来就是这么绕的（缺陷 ④）。
SAVE_OWNER = os.path.join('src', 'save', 'save_backend.c')

SAVE_FILE_PAT = re.compile(
    r'fopen\s*\([^)]*\.sav|CreateFileA\s*\([^)]*\.sav', re.IGNORECASE)


def check_save_partition(bad):
    for p in iter_files():
        rel = os.path.relpath(p, ROOT)
        if os.path.normpath(rel) == os.path.normpath(SAVE_OWNER):
            continue
        try:
            txt = io.open(p, encoding='utf-8', errors='replace').read()
        except OSError:
            continue
        for i, ln in enumerate(txt.split('\n')):
            if ln.lstrip().startswith('*') or ln.lstrip().startswith('/*'):
                continue
            if SAVE_FILE_PAT.search(ln):
                bad.append((rel, i + 1, 'sav-file'))
    return bad


# ==================================================================
# 规则 S3（2026-11-06）：**每个分区的公开符号只能由该分区自己定义**
# ------------------------------------------------------------------
# 这条是给网页移植补的。当时的做法是把 audio / music / gamepad / steam
# 的桩全塞进 src/platform/plat_web.c —— 平台层变成"什么都懂一点"的
# 杂物间，改一个音频接口要去动平台层。
#
# 现在：桩回到各自分区（audio_web.c / music_web.c / ...），
# 平台层只管平台。这条规则防止它再次退化。
SYMBOL_OWNERS = {
    'tutorial.h': ('src/loop_tutorial.c',),
    'calibration.h': ('src/loop_calibration.c',),
    'wrench.h': ('src/loop_wrench.c',),
    'run_rewards.h': ('src/loop_rewards.c',),
    'player_tick.h': ('src/loop_player_tick.c',),
    'interaction.h': ('src/loop_interaction.c',),
    'throwing_runtime.h': ('src/domain/throwing/shot_impact.c',),
    'decoy_runtime.h': ('src/domain/throwing/decoy_runtime.c',),
    'ui_frame_stats.h': ('src/domain/ui/ui_frame_stats.c',),
    'item_effects.h': ('src/loop_items.c',),
    'audio.h': ('src/audio.c', 'src/audio_atmosphere.c', 'src/audio_web.c'),
    'music.h': ('src/music.c', 'src/music_pcm.c', 'src/music_proc.c', 'src/music_web.c'),
    'gamepad.h': ('src/gamepad.c', 'src/gamepad_web.c'),
    'steam_zone.h': ('src/steam/steam_zone.c', 'src/steam/steam_zone_web.c'),
}


PUBLIC_DECLARATOR = re.compile(
    r'(?:^[ \t]*|(?<=[;}])[ \t]*)(?P<type>[A-Za-z_][A-Za-z_0-9 \t\r\n*]*?[ \t\r\n*])'
    r'(?P<name>[A-Za-z_]\w*)\s*\([^;{}]*\)\s*(?P<end>[;{])', re.M)


def _public_declarators(text, terminator):
    """普通 C 声明/定义；不展开宏、不区分条件编译分支。"""
    text = mask_directives(mask_non_code(text))
    for m in PUBLIC_DECLARATOR.finditer(text):
        if m['end'] == terminator and not re.search(r'\b(?:static|typedef)\b', m['type']):
            yield m['name']


def _read_source(path):
    with io.open(path, encoding='utf-8-sig', errors='replace') as stream:
        return stream.read()


def check_symbol_ownership():
    bad, declared, defined = [], {}, {}
    for header in SYMBOL_OWNERS:
        try:
            names = sorted(set(_public_declarators(_read_source(os.path.join(ROOT, 'include', header)), ';')))
        except FileNotFoundError:
            names = []
        if not names:
            bad.append((None, header, None))  # registered header absent or no readable API
        declared[header] = names
        defined.update((name, set()) for name in names)
    if not defined:
        return bad

    # One lexical pass per production file, then check all governed APIs.
    wanted = re.compile(r'\b(?:' + '|'.join(map(re.escape, sorted(defined))) + r')\b')
    for path in iter_files():
        rel = os.path.relpath(path, ROOT).replace('\\', '/')
        text = _read_source(path)
        if wanted.search(text):
            for name in _public_declarators(text, '{'):
                if name in defined:
                    defined[name].add(rel)
    for header, names in declared.items():
        for name in names:
            hits = defined[name]
            if not hits:
                bad.append((name, header, None))
            for where in sorted(hits.difference(SYMBOL_OWNERS[header])):
                bad.append((name, header, where))
    return bad


def check_content_hub_isolation(bad):
    """S4：内容中枢只允许 include common.h / content_db.h。"""
    for rel in ('src/domain/content/content_db.c', 'src/content_db.c'):
        path = os.path.join(ROOT, rel)
        if not os.path.isfile(path):
            continue
        src = io.open(path, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', src, re.M):
            inc = m.group(1).strip()
            if inc in ('common.h', 'content_db.h'):
                continue
            line = src[:m.start()].count('\n') + 1
            bad.append((rel, line, '#include "%s"' % inc))
    return bad


def check_game_h_is_private(bad):
    """S5：game.h 只允许 game.c 与测试引用（其余文件请用 *_api.h）。"""
    directive = re.compile(r'^[ \t]*#[ \t]*include[ \t]*(?:"([^"\n]+)"|<([^>\n]+)>)', re.M)
    for path in iter_files():  # production .c, .h and .inc, but not tests/
        rel = os.path.relpath(path, ROOT).replace('\\', '/')
        if rel == 'src/game.c':
            continue
        with io.open(path, encoding='utf-8-sig', errors='replace') as stream:
            source = stream.read()
        # C splices lines before stripping comments. Keep original line numbers
        # for the diagnostic, without treating a commented directive as a read.
        logical = source.replace('\\\n', '')
        if 'game.h' not in logical.lower():
            continue
        physical_lines = None
        if source != logical:
            physical_lines = [1] + [n + 1 for n, line in enumerate(source.split('\n'), 1)
                                    if not line.endswith('\\')]
        for match in directive.finditer(mask_comments(logical)):
            header = (match[1] or match[2]).replace('\\', '/').rsplit('/', 1)[-1]
            if header.casefold() == 'game.h':
                n = logical.count('\n', 0, match.start())
                bad.append((rel, physical_lines[n] if physical_lines else n + 1,
                            '#include "game.h"（请改用 *_api.h）'))
    return bad


def main():
    bad = []
    for p in iter_files():
        name = os.path.basename(p)
        rel = os.path.relpath(p, ROOT)
        if rel.replace('\\','/') == 'include/common.h':
            continue
        # 平台层文件豁免（见 ALLOW_DIRS 的说明）
        if any(os.path.normpath(rel).startswith(os.path.normpath(d) + os.sep) for d in ALLOW_DIRS):
            continue
        try:
            txt = io.open(p, encoding='utf-8', errors='replace').read()
        except OSError:
            continue
        for i, ln in enumerate(txt.split('\n')):
            m = re.search(r'#\s*include\s*<([^>]+)>', ln)
            if m and m.group(1).strip() in SYS:
                bad.append((rel, i + 1, m.group(1).strip()))

    # 规则 S2：存档文件只许存档后端碰
    save_bad = check_save_partition([])

    # 规则 S3：分区符号归属
    owner_bad = check_symbol_ownership()

    # 规则 S4：内容中枢不许反向依赖系统
    hub_bad = check_content_hub_isolation([])

    # 规则 S5：game.h 私有化
    priv_bad = check_game_h_is_private([])

    if not bad and not save_bad and not owner_bad and not hub_bad and not priv_bad:
        print('partition: OK  (S1 系统头 / S2 存档 / S3 符号归属 / S4 中枢隔离 / S5 game.h 私有)')
        return 0

    if bad:
        print('partition: FAIL  —— 有 %d 处系统头散在外面' % len(bad))
        for rel, line, hdr in bad:
            print('  %-32s %4d  <%s>' % (rel, line, hdr))
        if '--fix-hint' in sys.argv:
            print()
            print('修法：')
            print('  ① 文件已经包含 common.h → 直接删掉这行系统头')
            print('  ② 没包含 common.h      → 换成 #include "common.h"')

    if owner_bad:
        print('partition: FAIL  —— 有 %d 处接口归属问题' % len(owner_bad))
        for fn, header, where in owner_bad:
            if fn is None:
                print('  include/%s 不存在或没有可识别的公开函数声明' % header)
            elif where is None:
                print('  %-28s 声明于 %-14s 但没有可识别的公开定义' % (fn, header))
            else:
                print('  %-28s 属于 %-14s 却在 %s 里定义' % (fn, header, where))
        print()
        print('为什么不行：分区一旦互相代写，改一个接口要动好几处，')
        print('而且平台层会慢慢变成"什么都懂一点"的杂物间。')
        print('修法：把这个函数挪回它自己的分区文件（例如 audio_web.c）。')

    if save_bad:
        print('save partition: FAIL  —— 有 %d 处绕开存档后端直接读写 .sav' % len(save_bad))
        for rel, line, _ in save_bad:
            print('  %-32s %4d  fopen/CreateFileA(... *.sav)' % (rel, line))
        print()
        print('为什么不行：绕开 src/save/save_backend.c 会丢掉')
        print('  · tmp + FlushFileBuffers + MoveFileEx 的原子写（写一半掉电 = 半截档）')
        print('  · .bak 备份链')
        print('  · 信封（SteamCloudHead）封头 —— 云存档就认不出来')
        print('修法：改调 SaveBackendWrite / SaveBackendRead / SaveBackendUpload。')
    if hub_bad:
        print('partition: FAIL  —— 有 %d 处内容中枢反向依赖了系统' % len(hub_bad))
        for rel, line, what in hub_bad:
            print('  %-40s %4d  %s' % (rel, line, what))
        print()
        print('为什么不行：中枢一旦认识系统，就变成上帝对象 ——')
        print('所有系统都认识它、它也认识所有系统，耦合又回到原样。')
        print('修法：中枢只允许 include common.h / content_db.h。')
    if priv_bad:
        print('partition: FAIL  —— 有 %d 处绕开 *_api.h 直接拿 game.h' % len(priv_bad))
        for rel, ln, what in priv_bad:
            print('  %-38s %4d  %s' % (rel, ln, what))
        print()
        print('为什么不行：game.h 是 game.c 的私有头。别的文件一旦引用它，')
        print('就又能看到那 160 个全局，前面拆出来的边界立刻失效。')
    return 1


if __name__ == '__main__':
    sys.exit(main())
