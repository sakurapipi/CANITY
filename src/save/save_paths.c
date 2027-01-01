#include "common.h"
#include "save.h"
#include "plat.h"

/* ------------------------------------------------------------------ */
/* 存档路径                                                            */
/* ------------------------------------------------------------------ */
/* 之前 SAVE_FILE 是**相对路径**，靠进程的 CWD 决定落点；
   而且只要那个目录对进程只读，fopen 就静默失败 —— 表现是
   "玩了一整局，重开什么都没了"，而且没有任何提示。

   现在给四个候选，写：第一个能写的；读：第一个存在的。
     ① exe 同目录        —— 便携版习惯，玩家能自己看到 / 备份
     ② %APPDATA%\Canity  —— 漫游配置，正常安装该用这个
     ③ %LOCALAPPDATA%\Canity
     ④ %TEMP%
   实测这台机器上 ①② 都被拦（ACCESS_DENIED），所以列表要往多处退。 */
/* SAVE_CAND_COUNT is shared through save.h. */

int SaveUsesPreviewProfile(void) {
#ifdef CANITY_WEB
    return 0;
#else
    const char *preview = getenv("CANITY_PLAN20_PROFILE");
    const char *dir = getenv("CANITY_DATA_DIR");
    const char *automatic = getenv("CANITY_DATA_DIR_AUTO");
    return preview && !strcmp(preview,"1") && dir && *dir &&
           (!automatic || !*automatic || *automatic=='0');
#endif
}

const char* SavePathForSlot(int i, int slot, char* buf, size_t n) {
    buf[0] = 0;
    char filename[32];
    snprintf(filename, sizeof filename, SaveUsesPreviewProfile() ?
             "canity-p20-%d.sav" : "canity%d.sav", slot);
    const char* isolated = getenv("CANITY_DATA_DIR");
    if (isolated && isolated[0]) {
        /* 用户指定的目录只作为**首选**，不再独占整张候选表。
           原来环境变量一旦设置，六个候选全变成同一个路径：目录只读或
           被沙箱拦住时，一次都写不进去，而 exe 目录/用户目录明明可写。
           现在保留用户目录的优先级，失败后仍按标准位置逐个兜底。
           但只有 main.c 自动设定的默认目录（CANITY_DATA_DIR_AUTO=1）
           才允许兜底；外部显式指定目录时它仍是权威，不能悄悄写到别处。 */
        const char* autoDir = getenv("CANITY_DATA_DIR_AUTO");
        if (!autoDir || !autoDir[0] || autoDir[0] == '0') {
            snprintf(buf, n, "%s\\%s", isolated, filename);
            return buf;
        }
        if (i == 0) {
            snprintf(buf, n, "%s\\%s", isolated, filename);
            return buf;
        }
        i -= 1;
    }
    if (i > 6) i = 6;   /* 兼容多出来的候选槽 */
    if (i == 0) {
        /* 2026-11-06（R3）：目录名由平台层给（网页端为空 = 用相对名） */
        PlatExeDir(buf, (int)n);
        strncat(buf, filename, n - strlen(buf) - 1);
        return buf;
    }
    const char* base = NULL;
    const char* sub = NULL;
    if (i == 1)      { base = getenv("APPDATA");      sub = "Canity"; }
    else if (i == 2) { base = getenv("LOCALAPPDATA"); sub = "Canity"; }
    else if (i == 3) { base = getenv("TEMP");         sub = NULL;     }
    /* v3.0：**再补两条** —— 实测从某些启动方式下前四个候选全部返回
       ERROR_ACCESS_DENIED(5)，存档一次都没写成功（g_saveState=2）。
       Documents 和 TEMP 子目录是权限最稳的两个位置。 */
    else if (i == 4) { base = getenv("USERPROFILE");  sub = "Documents\\Canity"; }
    else if (i == 5) { base = getenv("TEMP");         sub = "Canity"; }
    /* RC4 起单 EXE 的默认落点（main.c 也会把它写进 CANITY_DATA_DIR）。
       这里显式保留一份，便于没有嵌入音乐资源、或环境变量被外部清掉的构建。 */
    else             { base = getenv("LOCALAPPDATA"); sub = "Canity\\saves"; }
    if (!base || !*base) base = getenv("TEMP");
    if (!base || !*base) {
        size_t need = strlen(filename) + 1;
        if (n >= need) memcpy(buf, filename, need);
        else if (n) buf[0] = 0;
        return buf;
    }
    if (sub) {
        char dir[MAX_PATH];
        snprintf(dir, sizeof(dir), "%s\\%s", base, sub);
        /* v3.0：sub 里可能带反斜杠（Documents\Canity），逐级建 */
#ifndef CANITY_WEB
        PlatMakeDir(dir);              /* 网页端是空操作 */
#else
        (void)dir;
#endif
        {
            char* slash = strchr(sub, '\\');
            if (slash) {
                char lvl1[MAX_PATH];
                snprintf(lvl1, sizeof(lvl1), "%s\\%.*s", base, (int)(slash - sub), sub);
                PlatMakeDir(lvl1);
            }
        }
        char suffix[sizeof filename + 1]; snprintf(suffix,sizeof(suffix),"\\%s",filename);
        if(strlen(dir)+strlen(suffix)<n) { strcpy(buf,dir); strcat(buf,suffix); }
    } else {
        snprintf(buf, n, "%s\\%s", base, filename);
    }
    return buf;
}

/* Diagnostics never change save state. Prefer the user's explicit data
   directory, then the executable directory, then writable user locations. */
char g_saveLogPath[MAX_PATH + 32] = "";

#ifndef CANITY_WEB
static FILE* SaveDiagOpen(const char* base, const char* child, size_t messageBytes) {
    char dir[MAX_PATH + 32], path[MAX_PATH + 32];
    if (!base || !base[0]) return NULL;
    int n = snprintf(dir, sizeof(dir), "%s%s%s", base,
        child && child[0] ? "/" : "", child ? child : "");
    if (n < 0 || (size_t)n >= sizeof(dir)) return NULL;
    if (child && child[0]) PlatMakeDir(dir);
    size_t length = strlen(dir);
    int separator = length && dir[length - 1] != '/' && dir[length - 1] != '\\';
    n = snprintf(path, sizeof(path), "%s%scanity_plan20_save.log", dir, separator ? "/" : "");
    if (n < 0 || (size_t)n >= sizeof(path)) return NULL;
    FILE* file = fopen(path, "a+b");
    if (!file) return NULL;
    if (fseek(file, 0, SEEK_END)) { fclose(file); return NULL; }
    long bytes = ftell(file);
    if (bytes < 0) { fclose(file); return NULL; }
    if ((size_t)bytes + messageBytes + sizeof(path) + 96 > 256u * 1024u) {
        fclose(file);
        file = fopen(path, "wb");
        if (!file) return NULL;
        bytes = 0;
    }
    if (!bytes) fprintf(file, "CANITY save diagnostics; path=%s\n", path);
    snprintf(g_saveLogPath, sizeof(g_saveLogPath), "%s", path);
    return file;
}
#endif

void SaveDiag(const char* fmt, ...) {
    if (!fmt) return;
    char line[600];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
#ifdef CANITY_WEB
    snprintf(g_saveLogPath, sizeof(g_saveLogPath), "%s", "browser console");
    PlatLog(line);
#else
    char exe[MAX_PATH];
    PlatExeDir(exe, sizeof(exe));
    const char* bases[] = { getenv("CANITY_DATA_DIR"), exe,
        getenv("LOCALAPPDATA"), getenv("APPDATA"), getenv("TEMP") };
    const char* children[] = { "", "", "CanityPlan20", "CanityPlan20", "CanityPlan20" };
    g_saveLogPath[0] = 0;
    for (size_t i = 0; i < sizeof(bases) / sizeof(bases[0]); i++) {
        FILE* file = SaveDiagOpen(bases[i], children[i], strlen(line));
        if (!file) continue;
        int ok = fprintf(file, "%ld %s\n", (long)time(NULL), line) >= 0;
        if (fclose(file)) ok = 0;
        if (ok) return;
        g_saveLogPath[0] = 0;
    }
#endif
}

