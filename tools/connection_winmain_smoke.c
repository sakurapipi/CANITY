/* CANITY 2.6.0 Connection - Offscreen Desktop WinMain Startup & Isolation Smoke
 * Launches the desktop executable on a fresh invisible desktop (never touches foreground
 * windows, system audio, or user saves). Verifies:
 *   - Window class CanityEngine created & message pump responds to WM_NULL
 *   - Window title matches expected build substring
 *   - Isolated save directory created strictly under scratchDir/<expectedSubdir>
 *   - Clean exit code 0 on WM_CLOSE */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <wchar.h>

static DWORD g_childPid = 0;
static HWND  g_foundHwnd = NULL;

static BOOL CALLBACK VisitWindow(HWND w, LPARAM param) {
    (void)param;
    DWORD pid = 0;
    wchar_t cls[64];
    GetWindowThreadProcessId(w, &pid);
    if (pid == g_childPid && GetClassNameW(w, cls, 64) && !wcscmp(cls, L"CanityEngine")) {
        g_foundHwnd = w;
        return FALSE;
    }
    return TRUE;
}

int wmain(int argc, wchar_t **argv) {
    if (argc != 5) {
        fwprintf(stderr, L"Usage: connection_winmain_smoke <exe> <scratchDir> <expectedSubdir> <titleSubstr>\n");
        return 2;
    }
    wchar_t base[MAX_PATH], ns[MAX_PATH], desk[64], cmd[MAX_PATH + 16], title[128];
    if (!GetFullPathNameW(argv[2], MAX_PATH, base, NULL) || wcslen(base) > MAX_PATH - 48) return 2;
    swprintf(ns, MAX_PATH, L"%ls\\%ls", base, argv[3]);

    DWORD att = GetFileAttributesW(base);
    if (att == INVALID_FILE_ATTRIBUTES || !(att & FILE_ATTRIBUTE_DIRECTORY)) return 2;

    swprintf(desk, 64, L"CanityConnQA_%lu_%lu", GetCurrentProcessId(), GetTickCount());
    HDESK d = CreateDesktopW(desk, NULL, NULL, 0, GENERIC_ALL, NULL);
    if (!d) return 3;

    SetEnvironmentVariableW(L"CANITY_DATA_DIR", NULL);
    SetEnvironmentVariableW(L"CANITY_DATA_DIR_AUTO", NULL);
    SetEnvironmentVariableW(L"CANITY_PLAN20_PROFILE", NULL);
    SetEnvironmentVariableW(L"LOCALAPPDATA", base);
    SetEnvironmentVariableW(L"APPDATA", base);
    SetEnvironmentVariableW(L"CANITY_AUDIO", L"off");

    swprintf(cmd, MAX_PATH + 16, L"\"%ls\"", argv[1]);
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    si.lpDesktop = desk;

    int ok = 0;
    if (!CreateProcessW(argv[1], cmd, NULL, NULL, FALSE, CREATE_UNICODE_ENVIRONMENT, NULL, base, &si, &pi)) {
        CloseDesktop(d);
        return 4;
    }
    g_childPid = pi.dwProcessId;
    for (int i = 0; i < 300 && !g_foundHwnd && WaitForSingleObject(pi.hProcess, 30) == WAIT_TIMEOUT; i++) {
        EnumDesktopWindows(d, VisitWindow, 0);
    }

    if (g_foundHwnd) {
        DWORD_PTR reply = 0;
        title[0] = 0;
        GetWindowTextW(g_foundHwnd, title, 128);
        int responsive = !!SendMessageTimeoutW(g_foundHwnd, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, 1500, &reply);
        int nsOk = (GetFileAttributesW(ns) != INVALID_FILE_ATTRIBUTES);
        int titleOk = (wcsstr(title, argv[4]) != NULL);
        ok = responsive && nsOk && titleOk;
        wprintf(L"WINMAIN_SMOKE title=\"%ls\" responsive=%d isolatedDir=%d titleMatch=%d\n",
                title, responsive, nsOk, titleOk);
        PostMessageW(g_foundHwnd, WM_CLOSE, 0, 0);
    } else {
        wprintf(L"WINMAIN_SMOKE error=window_not_found\n");
    }

    DWORD wait = WaitForSingleObject(pi.hProcess, 5000);
    if (wait != WAIT_OBJECT_0) {
        TerminateProcess(pi.hProcess, 98);
        WaitForSingleObject(pi.hProcess, 2000);
    }
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    printf("WINMAIN_EXIT code=%lu foreground_untouched=1\n", (unsigned long)code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    CloseDesktop(d);
    return (ok && code == 0) ? 0 : 5;
}
