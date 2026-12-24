/* rbwincheck: list top-level windows as Win32 sees them, to diagnose a "jammed" rekordbox.
 *
 * Under winex11, a WS_VISIBLE window whose rect does not intersect the virtual screen is
 * never mapped in X (get_desired_wm_state() -> WithdrawnState). If that window is a modal
 * dialog (e.g. Preferences), the main window is disabled and ignores input, yet nothing
 * is shown. This lists every top-level window with visible/enabled/modal state and flags
 * visible windows that are off the virtual screen.
 *
 *   rbwincheck.exe [--fix] [--all] [outfile]
 *     --fix  move visible off-screen windows of rekordbox processes onto the main
 *            window's monitor (or the primary monitor), centred
 *     --all  list windows of every process, not just rekordbox*.exe
 *     outfile  write output there instead of stdout (proton doesn't pass stdout through)
 *
 * Build: x86_64-w64-mingw32-gcc -O2 -o rbwincheck.exe rbwincheck.c -luser32
 * Run:   rekordbox --run Z:/path/to/rbwincheck.exe Z:/tmp/out.txt   (works while rekordbox runs)
 */
#define _WIN32_WINNT 0x0A00  /* SetProcessDpiAwarenessContext */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static FILE *out;
static RECT vscreen;
static BOOL fix, all;
static HWND mainwnd;
static int offscreen_visible, fixed;

static BOOL rect_mapped(const RECT *r)
{
    /* same test as winex11 is_window_rect_mapped() */
    return r->left < vscreen.right && r->top < vscreen.bottom &&
           max(r->right, r->left + 1) > vscreen.left && max(r->bottom, r->top + 1) > vscreen.top;
}

static void exe_of(HWND hwnd, char *buf, DWORD len)
{
    DWORD pid = 0;
    HANDLE p;
    buf[0] = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if ((p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)))
    {
        char path[MAX_PATH];
        DWORD n = sizeof(path);
        if (QueryFullProcessImageNameA(p, 0, path, &n))
        {
            char *s = strrchr(path, '\\');
            lstrcpynA(buf, s ? s + 1 : path, len);
        }
        CloseHandle(p);
    }
    if (!buf[0]) snprintf(buf, len, "pid%lu", pid);
}

static BOOL is_rekordbox(const char *exe) { return !_strnicmp(exe, "rekordbox", 9); }

static BOOL CALLBACK find_main(HWND hwnd, LPARAM lp)
{
    char exe[MAX_PATH], title[256];
    exe_of(hwnd, exe, sizeof(exe));
    GetWindowTextA(hwnd, title, sizeof(title));
    if (!_stricmp(exe, "rekordbox.exe") && !strcmp(title, "rekordbox") && IsWindowVisible(hwnd))
    {
        mainwnd = hwnd;
        return FALSE;
    }
    return TRUE;
}

static void move_on_screen(HWND hwnd, const RECT *r)
{
    HMONITOR mon = mainwnd ? MonitorFromWindow(mainwnd, MONITOR_DEFAULTTOPRIMARY)
                           : MonitorFromPoint((POINT){0, 0}, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi = { sizeof(mi) };
    int w = r->right - r->left, h = r->bottom - r->top, x, y;
    GetMonitorInfoW(mon, &mi);
    x = mi.rcWork.left + max(0, ((mi.rcWork.right - mi.rcWork.left) - w) / 2);
    y = mi.rcWork.top + max(0, ((mi.rcWork.bottom - mi.rcWork.top) - h) / 2);
    if (SetWindowPos(hwnd, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE))
    {
        fprintf(out, "      -> moved to %d,%d\n", x, y);
        fixed++;
    }
    else fprintf(out, "      -> SetWindowPos failed: %lu\n", GetLastError());
}

static BOOL CALLBACK list_window(HWND hwnd, LPARAM lp)
{
    char exe[MAX_PATH], cls[128], title[256];
    RECT r;
    BOOL vis = IsWindowVisible(hwnd), on;
    HWND owner = GetWindow(hwnd, GW_OWNER);
    LONG style = GetWindowLongW(hwnd, GWL_STYLE), exstyle = GetWindowLongW(hwnd, GWL_EXSTYLE);

    exe_of(hwnd, exe, sizeof(exe));
    if (!all && !is_rekordbox(exe)) return TRUE;
    GetClassNameA(hwnd, cls, sizeof(cls));
    GetWindowTextA(hwnd, title, sizeof(title));
    GetWindowRect(hwnd, &r);
    on = rect_mapped(&r);
    /* hidden helper windows are noise unless --all */
    if (!vis && !all) return TRUE;

    fprintf(out, "%c %p %-18s vis=%d en=%d icon=%d %s rect=%ld,%ld %ldx%ld owner=%p style=%08lx ex=%08lx cls=%s title=\"%s\"\n",
            (vis && !on && !IsIconic(hwnd)) ? '!' : ' ', hwnd, exe, vis, IsWindowEnabled(hwnd), IsIconic(hwnd),
            on ? "on " : "OFF", r.left, r.top, r.right - r.left, r.bottom - r.top, owner, style, exstyle, cls, title);
    if (vis && !on && !IsIconic(hwnd))
    {
        offscreen_visible++;
        if (fix && is_rekordbox(exe)) move_on_screen(hwnd, &r);
    }
    return TRUE;
}

static BOOL CALLBACK list_monitor(HMONITOR m, HDC dc, LPRECT rc, LPARAM lp)
{
    MONITORINFOEXA mi = { .cbSize = sizeof(mi) };
    GetMonitorInfoA(m, (MONITORINFO *)&mi);
    fprintf(out, "monitor %p %s %ld,%ld %ldx%ld%s\n", m, mi.szDevice, mi.rcMonitor.left, mi.rcMonitor.top,
            mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
            (mi.dwFlags & MONITORINFOF_PRIMARY) ? " primary" : "");
    return TRUE;
}

int main(int argc, char **argv)
{
    const char *path = NULL;
    for (int i = 1; i < argc; i++)
    {
        if (!strcmp(argv[i], "--fix")) fix = TRUE;
        else if (!strcmp(argv[i], "--all")) all = TRUE;
        else path = argv[i];
    }
    out = path ? fopen(path, "w") : stdout;
    if (!out) return 2;

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    vscreen.left = GetSystemMetrics(SM_XVIRTUALSCREEN);
    vscreen.top = GetSystemMetrics(SM_YVIRTUALSCREEN);
    vscreen.right = vscreen.left + GetSystemMetrics(SM_CXVIRTUALSCREEN);
    vscreen.bottom = vscreen.top + GetSystemMetrics(SM_CYVIRTUALSCREEN);
    fprintf(out, "virtual screen %ld,%ld %ldx%ld\n", vscreen.left, vscreen.top,
            vscreen.right - vscreen.left, vscreen.bottom - vscreen.top);
    EnumDisplayMonitors(NULL, NULL, list_monitor, 0);

    EnumWindows(find_main, 0);
    if (mainwnd)
    {
        HWND popup = GetLastActivePopup(mainwnd);
        fprintf(out, "main %p enabled=%d last-active-popup=%p%s\n", mainwnd, IsWindowEnabled(mainwnd), popup,
                IsWindowEnabled(mainwnd) ? "" : "  <- main window disabled: a modal dialog is open");
    }
    else fprintf(out, "main rekordbox window not found\n");
    fprintf(out, "foreground %p\n", GetForegroundWindow());

    EnumWindows(list_window, 0);
    fprintf(out, "visible off-screen windows: %d%s\n", offscreen_visible,
            fix ? (fixed ? " (moved)" : "") : (offscreen_visible ? " (run with --fix to move them)" : ""));
    if (out != stdout) fclose(out);
    return offscreen_visible && !fixed ? 1 : 0;
}
