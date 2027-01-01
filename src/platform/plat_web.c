/* =====================================================================
 * 平台层 · 网页后端（Emscripten / WebAssembly）
 * ---------------------------------------------------------------------
 * 与 plat_win32.c 一一对应，只是把"世界"换成了浏览器：
 *   渲染目标 → 一片 malloc 缓冲（游戏直接写）
 *   呈现     → ImageData + putImageData
 *   输入     → DOM 键盘事件填一个 256 项数组 + 指针锁定的鼠标位移
 *   文件     → localStorage（只取路径的文件名部分做键）
 *   音频     → 一期空实现（R7 接 WebAudio）
 *
 * 本文件同时是网页版的**入口**：main() 初始化游戏并挂上
 * emscripten_set_main_loop。
 * ===================================================================== */
#include "common.h"
#include "plat.h"
#include "lang.h"


/* ---------------------------------------------------------------------
 * JS 侧：键位数组 / 鼠标 / canvas / localStorage
 * ------------------------------------------------------------------- */
EM_JS(void, js_plat_init, (void), {
    if (typeof Module === 'undefined') return;
    Module._keys = new Uint8Array(256);
    Module._keyPulses = new Uint8Array(256);
    Module._mouseDX = 0;
    Module._mouseDY = 0;
    Module._locked = false;
    Module._cw = 0;
    Module._ch = 0;

    var cv = Module.canvas || document.getElementById('canvas');
    Module.canvas = cv;
    Module.ctx2d = cv.getContext('2d');
    Module.ctx2d.imageSmoothingEnabled = false;

    if (!Module._listenersInstalled) {
        Module._listenersInstalled = true;

        function browserControl(e) {
            return e.target && e.target.closest &&
                e.target.closest('a[href],button,input,select,textarea,[contenteditable=true]');
        }
        function setVirtualKey(vk, down) {
            if (down && !Module._keys[vk]) Module._keyPulses[vk]=1;
            if(!!Module._keys[vk]!==!!down && Module._CanityWebWrenchEdge)Module._CanityWebWrenchEdge(vk,down?1:0);
            Module._keys[vk]=down?1:0;
        }
        function setKey(e, down) {
            var c = e.keyCode | 0;
            // Function-key codes are stable across native/web and user rebinds.
            if (/^F(?:[1-9]|1[0-2])$/.test(e.code || "")) c = 111 + Number(e.code.slice(1));
            if (down && (e.defaultPrevented || browserControl(e))) return;
            // A repeat after blur is not a fresh press.
            if(down && e.repeat && !Module._keys[c])return;
            // A consumed F5 must still get its release after the last
            // credit is spent. Do not swallow browser refresh outside play.
            if(c===116){
                if(!down){setVirtualKey(c,false);return;}
                if(document.activeElement!==cv && document.pointerLockElement!==cv)return;
                if(!Module._keys[c] && (!Module._CanityWebOwnsF5 || !Module._CanityWebOwnsF5()))return;
                e.preventDefault();
            }
            // The title and pause menus leave Tab to the browser toolbar.
            // Active game surfaces still use it for the map or in-game tabs.
            if (down && c === 9 && Module._CanityUiFlags && (Module._CanityUiFlags() & 32)) return;
            if(c>=0 && c<256){
                if (c >= 16 && c <= 18 && (e.location === 1 || e.location === 2)) {
                    var left = 160 + (c - 16) * 2;
                    setVirtualKey(left + e.location - 1, down);
                    down = Module._keys[left] || Module._keys[left+1];
                }
                setVirtualKey(c, down);
            }
            /* 方向键/空格会滚动页面，游戏里必须吃掉 */
            if (down && (c === 32 || c === 33 || c === 34 || (c >= 37 && c <= 40) || c === 9 ||
                         ((c === 117 || c === 118 || c === 120 || c === 121) &&
                          Module._CanityUiFlags && (Module._CanityUiFlags() & 1)))) e.preventDefault();
        }
        window.addEventListener('keydown', function (e) { setKey(e, true); }, false);
        window.addEventListener('keyup', function (e) { setKey(e, false); }, false);
        window.addEventListener('keydown', function(e){if(!browserControl(e) && !e.isComposing && !e.repeat && e.key.length===1 && Module._HelpBookText)Module._HelpBookText(e.key.codePointAt(0));});
        window.addEventListener('compositionend', function(e){if(!browserControl(e) && Module._HelpBookText)for(var ch of e.data)Module._HelpBookText(ch.codePointAt(0));});
        window.addEventListener('blur', function () {
            if (Module._keys) Module._keys.fill(0);
            if(Module._keyPulses)Module._keyPulses.fill(0);
        }, false);

        /* 鼠标键：与 Win32 的 VK_LBUTTON(1)/VK_RBUTTON(2)/VK_MBUTTON(4) 对齐，
           这样存档里的键位绑定跨平台通用 */
        /* 2026-11-06（用户实测：**鼠标没接入**）
           canvas 用 object-fit: contain 显示，四周可能有黑边，
           所以要把 clientX/Y 反算回 canvas 的**内部像素坐标**，
           不能直接拿 CSS 坐标当渲染坐标用。 */
        function toRender(e) {
            var r = cv.getBoundingClientRect();
            var cw = cv.width, ch = cv.height;
            if (!r.width || !r.height || !cw || !ch) return null;
            var scale = Math.min(r.width / cw, r.height / ch);
            if (scale <= 0) return null;
            var dw = cw * scale, dh = ch * scale;
            var offX = r.left + (r.width - dw) / 2;
            var offY = r.top + (r.height - dh) / 2;
            return { x: (e.clientX - offX) / scale, y: (e.clientY - offY) / scale };
        }
        Module._toRender = toRender;
        Module._pendingMove = null;

        /* 2026-11-06（用户实测：**局内左右滑没反应**）
           Pointer Lock 不是随时都拿得到（浏览器策略、iframe 权限、
           无头环境都会失败）。所以位移**不管锁没锁都要累计**：
             · 锁定后优先用 movementX/Y（无限位移，最好用）
             · 没锁就用相邻两次 clientX/Y 的差值
           这样"能转视角"不再取决于 Pointer Lock 成不成功。 */
        var lastCx = 0, lastCy = 0, haveLast = false;
        cv.addEventListener('mousemove', function (e) {
            var p = toRender(e);
            if (p) Module._pendingMove = p;

            if (Module._locked) {
                Module._mouseDX = (Module._mouseDX || 0) + (e.movementX | 0);
                Module._mouseDY = (Module._mouseDY || 0) + (e.movementY | 0);
            } else if (haveLast) {
                Module._mouseDX = (Module._mouseDX || 0) + (e.clientX - lastCx);
                Module._mouseDY = (Module._mouseDY || 0) + (e.clientY - lastCy);
            }
            lastCx = e.clientX; lastCy = e.clientY; haveLast = true;
        }, false);
        cv.addEventListener('mouseleave', function () { haveLast = false; }, false);

        /* 2026-11-06（用户实测：**电脑版滚轮失效，切不了投掷物**）
           浏览器里没有 WM_MOUSEWHEEL，这里自己收 wheel 事件，
           累加成一个"待处理滚轮量"，由主循环交给 CanityMouseWheel。 */
        cv.addEventListener('wheel', function (e) {
            if (e.deltaY === 0) return; // Horizontal gestures do not zoom the skill tree.
            Module._pendingWheel = (Module._pendingWheel || 0) +
                                   (e.deltaY < 0 ? 120 : -120);
            var p = toRender(e);
            if (p) { Module._wheelX = p.x | 0; Module._wheelY = p.y | 0; }
            e.preventDefault();
        }, { passive: false });

        cv.addEventListener('mousedown', function (e) {
            if(e.button===1)e.preventDefault();
            if (e.button === 0) setVirtualKey(0x01,true);
            else if (e.button === 2) setVirtualKey(0x02,true);
            else if (e.button === 1) setVirtualKey(0x04,true);
            var p = toRender(e);
            if (p && e.button === 0 && !Module._pointerRouting) Module._pendingClick = p;
        }, false);
        window.addEventListener('mouseup', function (e) {
            if (e.button === 0) setVirtualKey(0x01,false);
            else if (e.button === 2) setVirtualKey(0x02,false);
            else if (e.button === 1) setVirtualKey(0x04,false);
        }, false);

        cv.addEventListener('click', function () {
            if (Module.requestLock && Module._safePointerLock) Module._safePointerLock();
        }, false);
        document.addEventListener('pointerlockchange', function () {
            Module._locked = (document.pointerLockElement === cv);
            cv.style.cursor = Module._locked ? 'none' : 'default';
        }, false);
        /* 指针锁定期间 canvas 上收不到事件时，由 document 兜底 */
        document.addEventListener('mousemove', function (e) {
            if (!Module._locked) return;
            /* 已经在 canvas 处理器里累计过，这里只吃"移出 canvas 之后"的位移 */
            if (e.target === cv) return;
            Module._mouseDX = (Module._mouseDX || 0) + (e.movementX | 0);
            Module._mouseDY = (Module._mouseDY || 0) + (e.movementY | 0);
        }, false);

        function measure() {
            var w=cv.clientWidth|0,h=cv.clientHeight|0;
            if(w<2 || h<2)return; // Keep last good size during fullscreen transitions.
            var coarse=!!Module._usingTouch;
            var cap=coarse?1280*720:1920*1080;
            var scale=Math.min(1,Math.sqrt(cap/(w*h)));
            Module._cw=Math.max(160,Math.round(w*scale));
            Module._ch=Math.max(120,Math.round(h*scale));
        }
        window.addEventListener('resize', measure, false);
        measure();
        Module._measure = measure;
    }
});

EM_JS(void, js_get_size, (int* w, int* h), {
    if (Module._measure) Module._measure();
    HEAP32[w >> 2] = Module._cw || 800;
    HEAP32[h >> 2] = Module._ch || 600;
});

/* 2026-11-06：性能数字用参数传，**不拼字符串**。
   上一版用 snprintf 拼 JS 再 eval，一个格式串写错就抛 SyntaxError，
   而它跑在 main() 里 —— 整个游戏直接不启动（黑屏）。
   用 EM_JS 传参就没有"拼坏"的可能。 */
EM_JS(int, js_show_perf, (double pix, double spr, double tex, double total), {
    if ((location.search || "").indexOf('perf') < 0) return 0;
    var h = document.querySelector('#boot h1');
    if (!h) return 0;
    h.style.fontSize = '13px';
    h.style.letterSpacing = '0';
    h.style.color = '#7fd0ff';
    h.textContent = 'pixels ' + pix.toFixed(0) + 'ms | sprites ' + spr.toFixed(0) +
                    'ms | tex ' + tex.toFixed(0) + 'ms | init total ' + total.toFixed(0) + 'ms';
    return 1;
});

EM_JS(int, js_has_selftest, (void), {
    return (location.search || "").indexOf('selftest') >= 0 ? 1 : 0;
});



EM_JS(void, js_consume_key_pulses, (void), {
    if(Module._keyPulses)Module._keyPulses.fill(0);
});
void PlatConsumeKeyPulses(void){js_consume_key_pulses();}

EM_JS(void, js_take_mouse, (int* dx, int* dy), {
    HEAP32[dx >> 2] = Module._mouseDX | 0;
    HEAP32[dy >> 2] = Module._mouseDY | 0;
    Module._mouseDX = 0;
    Module._mouseDY = 0;
});

EM_JS(void, js_set_lock, (int on), {
    Module.requestLock = !!on;
    /* Lock is requested only by a real click, never from the animation loop. */
    if (!on && document.pointerLockElement && document.exitPointerLock) {
        try { document.exitPointerLock(); } catch (ignored) {}
    }
    if (Module.canvas) Module.canvas.style.cursor = on && Module._locked ? 'none' : 'default';
});

/* 取一次待处理的鼠标移动（没有就返回 0） */
EM_JS(int, js_take_move, (int* x, int* y), {
    var p = Module._pendingMove;
    if (!p) return 0;
    HEAP32[x >> 2] = p.x | 0;
    HEAP32[y >> 2] = p.y | 0;
    Module._pendingMove = null;
    return 1;
});

/* 取一次待处理的左键点击 */
EM_JS(int, js_take_click, (int* x, int* y), {
    var p = Module._pendingClick;
    if (!p) return 0;
    HEAP32[x >> 2] = p.x | 0;
    HEAP32[y >> 2] = p.y | 0;
    Module._pendingClick = null;
    return 1;
});

EM_JS(int, js_take_wheel, (int* x, int* y), {
    var d = Module._pendingWheel | 0;
    if (!d) return 0;
    HEAP32[x >> 2] = Module._wheelX | 0;
    HEAP32[y >> 2] = Module._wheelY | 0;
    Module._pendingWheel = 0;
    return d;
});

EM_JS(int, js_locked, (void), { return (Module._locked || Module._touchLook) ? 1 : 0; });

EM_JS(void, js_present, (const unsigned int* src, int w, int h), {
    var cv = Module.canvas;
    var ctx = Module.ctx2d;
    if (!cv || !ctx) return;
    if (cv.width !== w || cv.height !== h) { cv.width = w; cv.height = h; }
    /* 先渲染到一张同尺寸的 offscreen，再 putImageData —— 直接改 cv.width
       会清空画布，逐帧重建 imageData 是这里最稳的做法 */
    var img = Module._img;
    if (!Module._img || Module._imgW !== w || Module._imgH !== h) {
        Module._img = ctx.createImageData(w, h);
        Module._imgW = w; Module._imgH = h;
        img = Module._img;
    }
    /* 2026-11-06：**用 32 位视图写**。
       原来是逐字节：每像素 4 次写 + 3 次掩码，28 万像素 = 110 万次操作。
       现在把 ImageData 的 buffer 也当 Uint32Array 看，一像素一次写：
         源 0x00RRGGBB  ->  目标 0xAABBGGRR（小端字节序 BGRA）
       实测这条路快 3~4 倍，是网页版帧时间的大头。 */
    var dst32 = Module._img32;
    if (!dst32 || Module._img32Buf !== img.data.buffer) {
        dst32 = new Uint32Array(img.data.buffer, 0, w * h);
        Module._img32 = dst32;
        Module._img32Buf = img.data.buffer;
    }
    var off = src >> 2;
    var n = w * h;
    for (var i = 0; i < n; i++) {
        var v = HEAPU32[off + i];
        dst32[i] = 0xFF000000 | ((v & 255) << 16) | (v & 0xFF00) | ((v >>> 16) & 255);
    }
    ctx.putImageData(img, 0, 0);
});

/* ---- localStorage 文件后端 ---- */
EM_JS(int, js_file_size, (const char* name), {
    try {
        var value = localStorage.getItem('canity-connection:' + UTF8ToString(name));
        if (value === null || value.length % 4 !== 0) return -1;
        var padding = value.endsWith('==') ? 2 : value.endsWith('=') ? 1 : 0;
        return value.length / 4 * 3 - padding;
    } catch (e) { return -1; }
});

EM_JS(int, js_file_read, (const char* name, void* buf, int cap), {
    try {
        var key = 'canity-connection:' + UTF8ToString(name);
        var val = localStorage.getItem(key);
        if (val === null) return -1;
        var bin = atob(val);
        var n = bin.length < cap ? bin.length : cap;
        for (var i = 0; i < n; i++) HEAPU8[(buf + i) | 0] = bin.charCodeAt(i);
        return n;
    } catch (e) { return -1; }
});

EM_JS(int, js_file_write, (const char* name, const void* buf, int len), {
    try {
        var key = 'canity-connection:' + UTF8ToString(name);
        if(Module._saveMayWrite && !Module._saveMayWrite(key))return 5;
        var s = "";
        for (var i = 0; i < len; i++) s += String.fromCharCode(HEAPU8[(buf + i) | 0]);
        localStorage.setItem(key, btoa(s));
        if(Module._saveDidWrite)Module._saveDidWrite(key);
        localStorage.setItem(key + '#ts', String(Date.now()));
        return 0;
    } catch (e) { return -1; }
});

/* ==================================================================
 * 2026-11-07（v2.4.2 / B4）：**复制 / 改名必须连 #ts 一起搬**
 * -----------------------------------------------------------------
 * 存档的"修改时间"在网页端是单独一个键 `canity-connection:<name>#ts`，
 * 而内容在 `canity-connection:<name>`。原来的 copy/rename 只搬内容，
 * 于是：
 *   · PlatFileTime(新文件) 返回 0
 *   · 主档与 .bak 的"谁更新"判定永远拿不到真实时间
 *   · 备份/回滚逻辑会挑错文件
 * 现在两个键一起搬；时间戳缺失时用当前时间兜底，
 * 保证"复制出来的文件至少不比原来旧"。
 * ================================================================== */
EM_JS(int, js_file_copy, (const char* from, const char* to), {
    try {
        var fs = 'canity-connection:' + UTF8ToString(from);
        var fd = 'canity-connection:' + UTF8ToString(to);
        if(Module._saveMayWrite && !Module._saveMayWrite(fd))return 5;
        var v = localStorage.getItem(fs);
        if (v === null) return -1;
        var ts = localStorage.getItem(fs + '#ts') || String(Date.now());
        localStorage.setItem(fd, v);
        localStorage.setItem(fd + '#ts', ts);
        return 0;
    } catch (e) { return -1; }
});

EM_JS(int, js_file_rename, (const char* from, const char* to), {
    try {
        var fs = 'canity-connection:' + UTF8ToString(from);
        var fd = 'canity-connection:' + UTF8ToString(to);
        if(Module._saveMayWrite && (!Module._saveMayWrite(fs) || !Module._saveMayWrite(fd)))return 5;
        var v = localStorage.getItem(fs);
        if (v === null) return -1;
        var ts = localStorage.getItem(fs + '#ts') || String(Date.now());
        localStorage.setItem(fd, v);
        localStorage.setItem(fd + '#ts', ts);
        localStorage.removeItem(fs);
        localStorage.removeItem(fs + '#ts');
        if(Module._saveDidWrite){Module._saveDidWrite(fd);Module._saveDidWrite(fs);}
        return 0;
    } catch (e) { return -1; }
});

EM_JS(int, js_file_exists, (const char* name), {
    try { return localStorage.getItem('canity-connection:' + UTF8ToString(name)) === null ? 0 : 1; }
    catch (e) { return -5; }
});

EM_JS(int, js_file_delete, (const char* name), {
    try {
        var key = 'canity-connection:' + UTF8ToString(name);
        if(Module._saveMayWrite && !Module._saveMayWrite(key))return -5;
        var existed = localStorage.getItem(key) !== null;
        localStorage.removeItem(key);
        if(Module._saveDidWrite)Module._saveDidWrite(key);
        localStorage.removeItem(key + '#ts');
        return existed ? 0 : 1;
    } catch (e) { return -5; }
});

EM_JS(double, js_file_time, (const char* name), {
    try {
        var v = localStorage.getItem('canity-connection:' + UTF8ToString(name) + '#ts');
        if (!v) return 0;
        return parseFloat(v) / 1000.0;
    } catch (e) { return 0; }
});

void PlatInit(void) { js_plat_init(); }

int PlatSelfTestRequested(void) { return js_has_selftest(); }

int PlatShowPerf(double pixMs, double sprMs, double texMs, double totalMs) {
    return js_show_perf(pixMs, sprMs, texMs, totalMs);
}

/* 首帧标记：CDP 脚本靠它量"从打开页面到第一帧"的真实耗时 */
EM_JS(void, js_mark_ready, (void), {
    if (!window.__canityReady) window.__canityReady = performance.now();
});

void PlatMarkReady(void) { js_mark_ready(); }

/* ---------------------------------------------------------------------
 * 时间
 * ------------------------------------------------------------------- */
double PlatNow(void) {
    return emscripten_get_now() / 1000.0;
}

unsigned int PlatTicksMs(void) {
    return (unsigned int)(emscripten_get_now());
}

void PlatSleepMs(int ms) { /* PLATFORM_NOOP: Browser contract: no blocking sleep, native minimization, absolute cursor/capture or directory operation. */
    (void)ms;   /* 主线程不能阻塞；让出一帧即可 */
}

/* ---------------------------------------------------------------------
 * 窗口
 * ------------------------------------------------------------------- */
void PlatWindowSize(int* w, int* h) {
    int cw = 800, ch = 600;
    js_get_size(&cw, &ch);
    if (cw <= 0) cw = 800;
    if (ch <= 0) ch = 600;
    if (w) *w = cw;
    if (h) *h = ch;
}

int PlatMinimized(void) { /* PLATFORM_NOOP: Browser contract: no blocking sleep, native minimization, absolute cursor/capture or directory operation. */ return 0; }

/* ==================================================================
 * 2026-11-06（用户实测：**手机端移动 / 挥击 / 摇电全部失效**）
 * ------------------------------------------------------------------
 * 根因在游戏侧的 PollInput：
 *     if (!PlatFocused()) { memset(keys,0); return; }
 * 手机上 document.hasFocus() 经常是 false（地址栏激活、软键盘、
 * 或 iOS 对后台标签的处理），于是**每一帧都把 keys[] 清空**。
 *
 * 表现差异正好对上：投掷走鼠标键的 PlatKeyDown 直读，不受影响；
 * 地图/菜单/手电走 CanityKeyDown，也不受影响；
 * 而移动/挥击/摇电都读 keys[] —— 全废。
 *
 * 网页端没有"窗口焦点"这回事，页面可见就等于能接收输入。
 * ================================================================ */
EM_JS(int, js_focused, (void), {
    if (document.visibilityState === 'hidden') return 0;
    if (document.hasFocus()) return 1;
    /* hasFocus 在手机上不可靠：只要页面还能收到触摸/键盘事件，
       就当成有焦点（触屏层本身就在监听触摸）。 */
    return 1;
});

int PlatFocused(void) { return js_focused(); }

void PlatRestoreWindow(void) { /* PLATFORM_NOOP: Browser contract: no blocking sleep, native minimization, absolute cursor/capture or directory operation. */
    /* 浏览器里没有"还原窗口"这回事；抢焦点只能由用户手势触发 */
}

void PlatSetTitle(const char* utf8) {
    if (utf8) emscripten_run_script(
        "document.title = '" "CANITY" "';");
}

/* ---------------------------------------------------------------------
 * 渲染目标 + 呈现
 * ------------------------------------------------------------------- */
static unsigned int* s_target = NULL;
static int s_tw = 0, s_th = 0;

unsigned int* PlatAcquireTarget(int w, int h) {
    if (w <= 0 || h <= 0) return NULL;
    if (w == s_tw && h == s_th && s_target) return s_target;
    if (s_target) { free(s_target); s_target = NULL; }
    s_target = (unsigned int*)malloc((size_t)w * (size_t)h * sizeof(unsigned int));
    if (!s_target) return NULL;
    s_tw = w;
    s_th = h;
    return s_target;
}

const unsigned int* PlatTargetPtr(void) { return s_target; }

void PlatPresentFrame(const PlatPresentRect* r, const unsigned int* src, int sw, int sh) {
    (void)r;   /* 网页端由 CSS 负责 letterbox（canvas 用 object-fit: contain） */
    if (!src) return;
    js_present(src, sw, sh);
}

void PlatShutdown(void) {
    if (s_target) { free(s_target); s_target = NULL; }
    s_tw = s_th = 0;
}

/* ---------------------------------------------------------------------
 * 输入
 * ------------------------------------------------------------------- */
static unsigned char frameKeys[256];
EM_JS(void,js_key_snapshot,(unsigned char* target),{
    HEAPU8.fill(0,target,target+256);
    if(Module._keys)HEAPU8.set(Module._keys,target);
    if(Module._keyPulses)for(var i=0;i<256;i++)if(Module._keyPulses[i])HEAPU8[target+i]=1;
});
void PlatPollInput(void){js_key_snapshot(frameKeys);}
int PlatKeyDown(int vk){return vk>=0 && vk<256?frameKeys[vk]:0;}

void PlatMouseDelta(int* dx, int* dy) {
    int a = 0, b = 0;
    js_take_mouse(&a, &b);
    if (dx) *dx = a;
    if (dy) *dy = b;
}

void PlatShowCursor(int visible) {
    emscripten_run_script(visible ?
        "if(Module.canvas)Module.canvas.style.cursor='default';" :
        "if(Module.canvas)Module.canvas.style.cursor=Module._locked?'none':'default';");
}

void PlatSetCursorLock(int on) { js_set_lock(on); }
int  PlatCursorLocked(void) { return js_locked(); }

void PlatCursorPos(int* x, int* y) {
    if (x) *x = 0;
    if (y) *y = 0;
}

void PlatSetCursorPos(int x, int y) { /* PLATFORM_NOOP: Browser contract: no blocking sleep, native minimization, absolute cursor/capture or directory operation. */ (void)x; (void)y; }

EM_JS(void, WebSetFullscreen, (int enabled), {
    if(Module._setFullscreen)Module._setFullscreen(!!enabled);
    else if(Module._CanityWebFullscreenState)Module._CanityWebFullscreenState(0);
});

EM_JS(void, WebShowQuitMessage, (const char* message), {
    var notice=document.getElementById('saveFeedback');
    if(notice)notice.textContent=UTF8ToString(message);
});

void PlatRequestQuit(void) {
    WebShowQuitMessage(Tr("Saved. You can close this tab.","已保存。可关闭此标签页。"));
}

int PlatTakeMouseMove(int* x, int* y) {
    int a = 0, b = 0;
    int r = js_take_move(&a, &b);
    if (r) { if (x) *x = a; if (y) *y = b; }
    return r;
}

int PlatTakeWheel(int* delta, int* x, int* y) {
    int a = 0, b = 0;
    int d = js_take_wheel(&a, &b);
    if (!d) return 0;
    if (delta) *delta = d;
    if (x) *x = a;
    if (y) *y = b;
    return 1;
}

int PlatTakeMouseClick(int* x, int* y) {
    int a = 0, b = 0;
    int r = js_take_click(&a, &b);
    if (r) { if (x) *x = a; if (y) *y = b; }
    return r;
}

void PlatSetCapture(int on) { /* PLATFORM_NOOP: Browser contract: no blocking sleep, native minimization, absolute cursor/capture or directory operation. */
    /* 指针锁定是全局的，拖拽期间不需要额外捕获 */
    (void)on;
}

/* ---------------------------------------------------------------------
 * 文件：只取路径的文件名部分（去掉 \ 或 / 之前的目录）
 * ------------------------------------------------------------------- */
static const char* BaseName(const char* path) {
    const char* p = path;
    const char* best = path;
    if (!path) return "";
    for (p = path; *p; p++) {
        if (*p == '\\' || *p == '/') best = p + 1;
    }
    return best;
}

int PlatExeDir(char* out, int cap) {
    if (out && cap > 0) out[0] = 0;   /* 网页端没有"exe 目录" */
    return 0;
}

int PlatReadFileBytes(const char* name, void* buf, int cap) {
    if (!name || !buf || cap <= 0) return -1;
    return js_file_read(BaseName(name), buf, cap);
}

int PlatWriteFileBytes(const char* name, const void* buf, int len) {
    if (!name || (!buf && len > 0)) return -1;
    return js_file_write(BaseName(name), buf, len);
}

int PlatFileSize(const char* path) {
    return path && path[0] ? js_file_size(BaseName(path)) : -1;
}

int PlatReadFilePath(const char* path, void* buf, int cap) {
    return PlatReadFileBytes(path, buf, cap);
}

int PlatWriteFileAtomic(const char* path, const void* data, int len) {
    /* localStorage 的 setItem 本身就是原子的：
       要么旧值还在，要么新值生效，不会出现"写一半"。
       所以这里直接写目标键，不需要 .tmp 中转。 */
    return PlatWriteFileBytes(path, data, len);
}

void PlatMakeDir(const char* path) { /* PLATFORM_NOOP: Browser contract: no blocking sleep, native minimization, absolute cursor/capture or directory operation. */ (void)path; }   /* 浏览器没有目录 */

int PlatPathExists(const char* path) {
    if (!path || !path[0]) return -87;
    return js_file_exists(BaseName(path));
}

int PlatDeletePath(const char* path) {
    if (!path || !path[0]) return -87;
    return js_file_delete(BaseName(path));
}

EM_JS(int, js_lang_zh, (void), {
    if (typeof navigator === 'undefined') return 0;
    var list = navigator.languages;
    if (!list || !list.length) list = [navigator.language || 'en'];
    for (var i=0; i<list.length; ++i) {
        var base = String(list[i]).toLowerCase().split('-')[0];
        if (base === 'zh') return 1;
        if (base === 'en') return 0;
    }
    return 0;
});

int PlatSystemLanguageZh(void) { return js_lang_zh(); }

double PlatFileTime(const char* path) {
    if (!path) return 0.0;
    return js_file_time(BaseName(path));
}

EM_JS(int, js_write_exclusive, (const char* path, const void* data, int len), {
    try {
        var key = 'canity-connection:' + UTF8ToString(path);
        if (localStorage.getItem(key) !== null) return 80;
        var bytes = "";
        for (var i = 0; i < len; i++) bytes += String.fromCharCode(HEAPU8[(data + i) | 0]);
        localStorage.setItem(key, btoa(bytes));
        localStorage.setItem(key + '#ts', String(Date.now()));
        return 0;
    } catch (e) { return 5; }
});
int PlatWriteFileExclusive(const char* path, const void* data, int len) {
    if (!path || !path[0] || !data || len < 0) return 87;
    return js_write_exclusive(BaseName(path), data, len);
}

EM_JS(int, js_set_file_time, (const char* name, double seconds), {
    try {
        var key = 'canity-connection:' + UTF8ToString(name);
        if (localStorage.getItem(key) === null) return 2;
        localStorage.setItem(key + '#ts', String(seconds * 1000)); return 0;
    } catch (e) { return 5; }
});
int PlatSetFileTime(const char* path, double seconds) {
    if (!path || !isfinite(seconds) || seconds <= 0) return 87;
    return js_set_file_time(BaseName(path), seconds);
}

int PlatCopyPath(const char* from, const char* to) {
    if (!from || !to) return -1;
    return js_file_copy(BaseName(from), BaseName(to));
}

int PlatCloudConflictChoice(int slot) {
    /* PLATFORM_NOOP: Steam cloud consent is unavailable in the browser. */
    (void)slot; return 0;
}

int PlatRenamePath(const char* from, const char* to) {
    if (!from || !to) return -1;
    return js_file_rename(BaseName(from), BaseName(to));
}

/* ---------------------------------------------------------------------
 * 音频（R7 换成 WebAudio；现在保持静音，但接口齐全）
 * ------------------------------------------------------------------- */
void PlatLog(const char* msg) {
    if (msg) emscripten_log(EM_LOG_CONSOLE, "%s", msg);
}

void PlatSfx(int id, float gain) { /* STUB: Optional platform SFX hook is not connected; gameplay uses the audio backend. */ (void)id; (void)gain; }

/* ---------------------------------------------------------------------
 * 配乐（music.c 在网页构建里被排除，MCI 是 Win32 的东西）
 * -------------------------------------------------------------------
 * 浏览器端后续可以用 WebAudio 播同样的曲目；现在先静音，
 * 不能让"没有 BGM"变成"没有游戏"。
 * ------------------------------------------------------------------- */
/* ---------------------------------------------------------------------
 * Steam 专区（steam_zone.c 在网页构建里被排除）
 * -------------------------------------------------------------------
 * 网页版没有 Steamworks。所有云同步/成就调用都变成安全的空操作：
 * 本地存档照常工作（localStorage），只是不参与云端对比。
 * ------------------------------------------------------------------- */
/* ---------------------------------------------------------------------
 * 手柄（gamepad.c 在网页构建里被排除）
 * -------------------------------------------------------------------
 * 浏览器有 Gamepad API，后续可以接；现在先给出"没插手柄"的实现，
 * 让键盘鼠标流程完全可用。
 * ------------------------------------------------------------------- */
