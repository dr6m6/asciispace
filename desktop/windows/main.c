#ifndef UNICODE
#define UNICODE
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0a00
#endif
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <string.h>
#include <wchar.h>
#include "host.h"

static const wchar_t host_class[] = L"asciispace.controller";
static const wchar_t layer_class[] = L"asciispace.wallpaper";
static const wchar_t prefs_key[] = L"Software\\dr6m6\\asciispace";
static const wchar_t run_key[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static HINSTANCE instance;
static NOTIFYICONDATAW tray;
static UINT taskbar_created;
static int in_menu, tray_ready, testing, active;
static HANDLE clock_timer;
static LONG tick_pending;
static DWORD interval;
enum { TRAY_EVENT = WM_APP + 1, SHOW_STUDIO, FRAME, OPEN_STUDIO = 1000, TOGGLE, LOGIN, CHECK_UPDATES, QUIT };

WallSettings host_preferences(void) {
    WallSettings settings = wall_defaults();
    if (testing) return settings;
    const struct { const wchar_t *name; int *field; } fields[] = {
        {L"Scene", &settings.shape}, {L"Coat", &settings.coat},
        {L"Scale", &settings.scale}, {L"Speed", &settings.speed},
        {L"Tracks", &settings.tracks}, {L"Interact", &settings.interact}
    };
    for (size_t i = 0; i < ARRAYSIZE(fields); ++i) {
        DWORD size = sizeof(int), value;
        if (RegGetValueW(HKEY_CURRENT_USER, prefs_key, fields[i].name,
                         RRF_RT_REG_DWORD, NULL, &value, &size) == ERROR_SUCCESS)
            *fields[i].field = (int)value;
    }
    wall_validate(&settings);
    return settings;
}

int host_at_login(void) { return 0; } // The Qt entry point handles --background.

// The Run value is a quoted command line, limited to 260 characters.
static int login_setting(int set, int migrate) {
    if (testing) return set > 0 ? -1 : 0;
    const wchar_t suffix[] = L" --background";
    wchar_t cmd[MAX_PATH], current[MAX_PATH];
    DWORD n = GetModuleFileNameW(NULL, cmd + 1, MAX_PATH - 2);
    if (!n || n >= MAX_PATH - 2) return -1;
    cmd[0] = cmd[n + 1] = L'"';
    cmd[n + 2] = 0;
    DWORD size = sizeof current;
    LSTATUS result = RegGetValueW(HKEY_CURRENT_USER, run_key, L"asciispace", RRF_RT_REG_SZ,
                                  NULL, current, &size);
    int legacy = result == ERROR_SUCCESS && !lstrcmpiW(current, cmd);
    int fits = n + 2 + ARRAYSIZE(suffix) <= ARRAYSIZE(cmd);
    if (fits) memcpy(cmd + n + 2, suffix, sizeof suffix);
    int enabled = legacy || (fits && result == ERROR_SUCCESS && !lstrcmpiW(current, cmd));
    if (migrate && legacy && fits) set = 1;
    if (set < 0) return enabled;
    if (!set) {
        if (!enabled) return 0;
        result = RegDeleteKeyValueW(HKEY_CURRENT_USER, run_key, L"asciispace");
        return result == ERROR_SUCCESS || result == ERROR_FILE_NOT_FOUND ? 0 : -1;
    }
    if (!fits) return -1;
    result = RegSetKeyValueW(HKEY_CURRENT_USER, run_key, L"asciispace", REG_SZ,
                             cmd, (n + 2) * sizeof(wchar_t) + sizeof suffix);
    return result == ERROR_SUCCESS ? 1 : -1;
}

int host_autostart(int set) { return login_setting(set, 0); }

typedef struct {
    HWND parent, icons, worker;
} Desktop;
static Desktop desktop;

static DWORD process_id(HWND window) {
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    return pid;
}

// Explorer's layout is undocumented. On 24H2+ our layered child must sit
// between DefView and WorkerW in Progman. Older shells give the background
// its own top-level WorkerW. Never move or hide Explorer's own windows.
// https://github.com/lively-community/lively/issues/2074
static Desktop locate(HWND progman, const wchar_t *icon_class, const wchar_t *worker_class) {
    DWORD pid = process_id(progman);
    HWND icons = FindWindowExW(progman, NULL, icon_class, NULL);
    HWND worker = FindWindowExW(progman, NULL, worker_class, NULL);
    if (icons && worker && process_id(worker) == pid && process_id(icons) == pid)
        return (Desktop){progman, icons, worker};
    // A raised desktop can be mid-transition. Don't attach to an unrelated
    // top-level WorkerW while its child hierarchy is being built.
    if (GetWindowLongPtrW(progman, GWL_EXSTYLE) & WS_EX_NOREDIRECTIONBITMAP)
        return (Desktop){0};

    HWND host = icons ? progman : NULL;
    while (!icons && (host = FindWindowExW(NULL, host, worker_class, NULL))) {
        if (process_id(host) == pid)
            icons = FindWindowExW(host, NULL, icon_class, NULL);
    }
    if (icons) {
        while ((host = FindWindowExW(NULL, host, worker_class, NULL))) {
            if (process_id(host) == pid && IsWindowVisible(host))
                return (Desktop){host, icons, host};
        }
    }
    return (Desktop){0};
}

static Desktop find_desktop(void) {
    HWND progman = FindWindowW(L"Progman", NULL);
    if (!progman || process_id(progman) != process_id(GetShellWindow())) return (Desktop){0};
    // Even when a WorkerW already exists, ask Explorer to split the icon
    // view and wallpaper before interpreting the resulting window tree.
    DWORD_PTR ignored;
    SendMessageTimeoutW(progman, 0x052c, 0xd, 1, SMTO_ABORTIFHUNG, 150, &ignored);
    Desktop d = locate(progman, L"SHELLDLL_DefView", L"WorkerW");
    if (!d.parent) {
        SendMessageTimeoutW(progman, 0x052c, 0, 0, SMTO_ABORTIFHUNG, 150, &ignored);
        d = locate(progman, L"SHELLDLL_DefView", L"WorkerW");
    }
    return d;
}

typedef struct {
    HWND window;
    RECT screen;
    Wall *wall;
} Output;
static Output outputs[16];
static unsigned count;

static int blit(const Output *out, HDC dc) {
    int w = wall_width(out->wall), h = wall_height(out->wall);
    BITMAPINFO info = { .bmiHeader = {
        .biSize = sizeof(BITMAPINFOHEADER), .biWidth = w, .biHeight = -h,
        .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB
    }};
    RECT r = out->screen;
    return StretchDIBits(dc, 0, 0, r.right - r.left, r.bottom - r.top, 0, 0, w, h,
                         wall_pixels(out->wall), &info, DIB_RGB_COLORS, SRCCOPY) > 0;
}

static LRESULT CALLBACK layer_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    Output *out = (Output *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_NCCREATE:
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW *)lp)->lpCreateParams);
        break;
    case WM_NCDESTROY:
        if (out) out->window = NULL;
        break;
    case WM_NCHITTEST: return HTTRANSPARENT;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_ERASEBKGND: return 1;
    case WM_PRINTCLIENT: return out && blit(out, (HDC)wp);
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        if (dc && out) blit(out, dc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void detach(void) {
    while (count) {
        Output *out = &outputs[--count];
        if (out->window) DestroyWindow(out->window);
        wall_free(out->wall);
    }
    desktop = (Desktop){0};
}

static int above(HWND upper, HWND lower) {
    // Bound the walk in case Explorer changes the list underneath us.
    for (int i = 0; i < 128 && lower; ++i) {
        lower = GetWindow(lower, GW_HWNDPREV);
        if (lower == upper) return 1;
    }
    return 0;
}

static int place(HWND hwnd) {
    if (desktop.parent == desktop.worker) return 1;
    if (above(desktop.icons, hwnd) && above(hwnd, desktop.worker)) return 1;
    return SetWindowPos(hwnd, desktop.icons, 0, 0, 0, 0,
                        SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE) &&
           above(desktop.icons, hwnd) && above(hwnd, desktop.worker);
}

static BOOL CALLBACK add_screen(HMONITOR monitor, HDC dc, LPRECT screen, LPARAM state) {
    (void)monitor; (void)dc; (void)state;
    if (count == ARRAYSIZE(outputs)) return FALSE;
    int w = screen->right - screen->left, h = screen->bottom - screen->top;
    Wall *wall = wall_create(w, h);
    if (!wall) return FALSE;
    Output *out = &outputs[count++];
    *out = (Output){.screen = *screen, .wall = wall};
    if (!wall_draw(wall, studio_settings())) return FALSE;

    POINT pos = {screen->left, screen->top};
    if (!ScreenToClient(desktop.parent, &pos)) return FALSE;
    DWORD ex = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_NOPARENTNOTIFY;
    out->window = CreateWindowExW(ex, layer_class, L"", WS_CHILD, pos.x, pos.y, w, h,
                                  desktop.parent, NULL, instance, out);
    if (!out->window || !SetLayeredWindowAttributes(out->window, 0, 255, LWA_ALPHA)) return FALSE;
    if (!place(out->window)) return FALSE;
    UINT flags = SWP_NOACTIVATE | SWP_SHOWWINDOW;
    if (desktop.parent != desktop.worker) flags |= SWP_NOZORDER;
    return SetWindowPos(out->window, HWND_TOP, pos.x, pos.y, w, h, flags);
}

// Called once per second and after display changes. Explorer can recreate
// its wallpaper host without restarting the taskbar.
static int ensure_desktop(void) {
    if (count && IsWindow(desktop.parent) && IsWindow(desktop.icons) && IsWindow(desktop.worker)) {
        unsigned i;
        for (i = 0; i < count; ++i) {
            HWND hwnd = outputs[i].window;
            if (!hwnd || !IsWindow(hwnd) || !place(hwnd)) break;
        }
        if (i == count) return 1;
    }
    detach();
    desktop = find_desktop();
    if (desktop.parent && EnumDisplayMonitors(NULL, NULL, add_screen, 0) && count) return 1;
    detach();
    return 0;
}

static int held(int key) {
    return (GetAsyncKeyState(key) & 0x8000) != 0;
}

static int over_desktop(HWND target) {
    if (!target) return 0;
    if (target == desktop.icons || target == desktop.parent || target == desktop.worker ||
        IsChild(desktop.icons, target)) return 1;
    for (unsigned i = 0; i < count; ++i) if (target == outputs[i].window) return 1;
    return 0;
}

static void tick(void) {
    const WallSettings *settings = studio_settings();
    POINT pt = {0};
    int left = 0, right = 0, wind = 0;
    // Do not intercept Explorer clicks, lasso selection or context menus.
    // Sample modifiers only with the pointer on the desktop itself.
    if (!testing && !in_menu && count && wall_interactive(settings) && GetCursorPos(&pt)) {
        if (over_desktop(WindowFromPoint(pt))) {
            int shift = held(VK_SHIFT), ctrl = held(VK_CONTROL);
            if ((wall_nature(settings) || shift != ctrl) && !held(VK_MENU) && !held(VK_LBUTTON) && !held(VK_RBUTTON)) {
                wind = wall_nature(settings);
                left = !wind && shift;
                right = !wind && ctrl;
            }
        }
    }
    for (unsigned i = 0; i < count; ++i) {
        Output *out = &outputs[i];
        if (!out->window) continue;
        RECT r = out->screen;
        if ((left || right || wind) && PtInRect(&r, pt)) {
            wall_pointer(out->wall, (double)(pt.x - r.left) / (r.right - r.left),
                         (double)(pt.y - r.top) / (r.bottom - r.top), left, right);
        } else wall_leave(out->wall);
        if (wall_draw(out->wall, settings)) InvalidateRect(out->window, NULL, FALSE);
    }
}

static HMENU build_menu(int startup) {
    HMENU menu = CreatePopupMenu(), sub = NULL;
    const WallSettings *settings = studio_settings();
    AppendMenuW(menu, MF_STRING, OPEN_STUDIO, L"Open studio");
    SetMenuDefaultItem(menu, OPEN_STUDIO, FALSE);
    AppendMenuW(menu, studio_enabled() ? MF_CHECKED : 0, TOGGLE, L"Live wallpaper");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    const char *group = NULL;
    for (int i = 0; i < wall_items(); ++i) {
        WallItem item = wall_item(settings, i);
        if (item.group && (!group || strcmp(group, item.group))) {
            sub = CreatePopupMenu();
            AppendMenuA(menu, MF_POPUP, (UINT_PTR)sub, item.group);
        }
        if (!item.group && group) AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
        group = item.group;
        UINT flags = (item.enabled ? 0 : MF_GRAYED) | (item.checked ? MF_CHECKED : 0);
        AppendMenuA(group ? sub : menu, flags, i + 1, item.label);
    }
    if (wall_interactive(settings))
        AppendMenuW(menu, MF_GRAYED, 0, wall_nature(settings) ? L"Sweep sideways to stir the wind" : L"Hold Ctrl to follow or Shift to pet");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, startup < 0 ? MF_GRAYED : startup ? MF_CHECKED : 0, LOGIN, L"Start at login");
    AppendMenuW(menu, MF_STRING, CHECK_UPDATES, L"Check for updates...");
    AppendMenuW(menu, MF_STRING, QUIT, L"Quit asciispace");
    return menu;
}

static void show_menu(HWND hwnd, POINT pt) {
    if (in_menu) return;
    in_menu = 1;
    HMENU menu = build_menu(host_autostart(-1));
    SetForegroundWindow(hwnd);
    int choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
    DestroyMenu(menu);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    in_menu = 0;
    if (choice == QUIT) studio_quit();
    else if (choice == OPEN_STUDIO) studio_open();
    else if (choice == TOGGLE) studio_toggle();
    else if (choice == CHECK_UPDATES) studio_updates();
    else if (choice == LOGIN) studio_login();
    else if (choice > 0 && choice <= wall_items()) studio_select(choice - 1);
}

// SetTimer clamps intervals to 10 ms. Use a timer queue for the frame
// clock and coalesce notifications so a busy editor never builds a backlog.
// Only the UI thread touches Qt, the renderer and the display windows.
static VOID CALLBACK frame_due(PVOID hwnd, BOOLEAN timer) {
    (void)timer;
    if (!InterlockedExchange(&tick_pending, 1) && !PostMessageW(hwnd, FRAME, 0, 0))
        InterlockedExchange(&tick_pending, 0);
}

static DWORD frame_interval(void) {
    const WallSettings *settings = studio_settings();
    if (settings->pause) return 100;
    int fps = settings->fps;
    return 1000 / (fps < 30 ? 30 : fps > 120 ? 120 : fps);
}

static int test_ticks;
static LRESULT CALLBACK control_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == taskbar_created && taskbar_created) {
        tray_ready = 0;
        detach();
        return 0;
    }
    switch (msg) {
    case WM_DISPLAYCHANGE:
        if (!testing) detach();
        return 0;
    case FRAME:
        if (active) {
            tick();
            if (testing) ++test_ticks;
            DWORD ms = frame_interval();
            if (ms != interval && ChangeTimerQueueTimer(NULL, clock_timer, ms, ms)) interval = ms;
        }
        InterlockedExchange(&tick_pending, 0);
        return 0;
    case WM_TIMER:
        if (wp == 1 && !testing) {
            if (!tray_ready) {
                tray_ready = Shell_NotifyIconW(NIM_ADD, &tray) || Shell_NotifyIconW(NIM_MODIFY, &tray);
                if (tray_ready) Shell_NotifyIconW(NIM_SETVERSION, &tray);
            }
            // Keep the editor usable during Explorer restarts. A fresh
            // launch of the executable can reopen it even without a tray.
            static int failures;
            if ((!active || ensure_desktop()) && tray_ready) failures = 0;
            else if (++failures == 5)
                studio_error("Windows desktop or notification area unavailable. Retrying in the background.");
        }
        return 0;
    case TRAY_EVENT:
        if (LOWORD(lp) == WM_CONTEXTMENU || LOWORD(lp) == NIN_SELECT || LOWORD(lp) == NIN_KEYSELECT) {
            POINT pt = {GET_X_LPARAM(wp), GET_Y_LPARAM(wp)};
            if (pt.x == -1 && pt.y == -1) GetCursorPos(&pt);
            show_menu(hwnd, pt);
        }
        return 0;
    case SHOW_STUDIO:
        studio_open();
        return 0;
    case WM_CLOSE:
        studio_quit();
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static int matches_frame(HDC dc, Wall *wall) {
    const uint32_t *frame = wall_pixels(wall);
    int w = wall_width(wall), h = wall_height(wall);
    for (int i = 0; i < w * h; ++i) {
        uint32_t p = frame[i];
        if (i && p == frame[0]) continue;
        if (GetPixel(dc, i % w, i / w) != RGB(p >> 16, p >> 8, p)) return 0;
        if (i) return 1; // Matched both the background and an animal pixel.
    }
    return 0;
}

// Use private window classes for both shell layouts in --smoke. Keep
// the legacy worker offscreen. Never send test messages to Explorer.
static const wchar_t test_class[] = L"asciispace.test.worker";
static HWND test_icons, test_list, test_worker;

static int attach_test(int raised) {
    HWND host = tray.hWnd;
    RECT r = {0, 0, 640, 360};
    test_worker = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, test_class, NULL,
        raised ? WS_CHILD : WS_POPUP, 0, 0, 640, 360, raised ? host : NULL, NULL, instance, NULL);
    if (!test_worker || !SetWindowPos(test_worker, HWND_BOTTOM, raised ? 0 : -32000, 0, 640, 360,
                                      SWP_NOACTIVATE | SWP_SHOWWINDOW)) return 0;
    desktop = locate(host, L"STATIC", test_class);
    test_ticks = 0;
    return desktop.parent == (raised ? host : test_worker) &&
           desktop.icons == test_icons && desktop.worker == test_worker &&
           over_desktop(test_list) && !over_desktop(GetDesktopWindow()) &&
           add_screen(NULL, NULL, &r, 0);
}

static void clear_outputs(void) {
    detach();
    if (test_worker) DestroyWindow(test_worker);
    test_worker = NULL;
}

int host_check(void) {
    if (!testing || !active || !studio_enabled() || !test_ticks || count != 1) return 0;
    HMENU menu = build_menu(0);
    int ok = menu && GetMenuDefaultItem(menu, FALSE, 0) == OPEN_STUDIO &&
             GetMenuState(menu, TOGGLE, MF_BYCOMMAND) == MF_CHECKED;
    DestroyMenu(menu);
    HDC dc = CreateCompatibleDC(NULL);
    HBITMAP image = CreateBitmap(640, 360, 1, 32, NULL);
    HGDIOBJ old = image && dc ? SelectObject(dc, image) : NULL;
    ok = ok && old;
    for (int raised = 1; ok && raised >= 0; --raised) {
        if (!raised) {
            clear_outputs();
            if (!attach_test(0)) { ok = 0; break; }
        }
        HWND child = outputs[0].window;
        ok = GetParent(child) == desktop.parent &&
             (!raised || GetWindow(child, GW_HWNDPREV) == test_icons) &&
             SendMessageW(child, WM_PRINTCLIENT, (WPARAM)dc, PRF_CLIENT) &&
             matches_frame(dc, outputs[0].wall);
    }
    if (old) SelectObject(dc, old);
    if (image) DeleteObject(image);
    if (dc) DeleteDC(dc);
    return ok;
}

int host_wallpaper(int enabled) {
    if (!tray.hWnd) return 0;
    if (!!enabled == active) return 1;
    if (!enabled) {
        active = 0;
        DeleteTimerQueueTimer(NULL, clock_timer, INVALID_HANDLE_VALUE);
        clock_timer = NULL;
        clear_outputs();
        return 1;
    }
    interval = frame_interval();
    // At login Explorer may not have created its windows yet. Keep the
    // requested state active so WM_TIMER retries until the desktop appears.
    if (!testing) ensure_desktop();
    if ((testing && !attach_test(1)) ||
        !CreateTimerQueueTimer(&clock_timer, NULL, frame_due, tray.hWnd, interval, interval,
                               WT_EXECUTEINTIMERTHREAD)) {
        clear_outputs();
        return 0;
    }
    active = 1;
    return 1;
}

void host_finish(void) {
    if (!tray.hWnd) return;
    KillTimer(tray.hWnd, 1);
    host_wallpaper(0);
    if (tray_ready) Shell_NotifyIconW(NIM_DELETE, &tray);
    tray_ready = 0;
    DestroyWindow(tray.hWnd);
    tray.hWnd = NULL;
}

int host_start(int smoke) {
    testing = smoke;
    instance = GetModuleHandleW(NULL);
    if (!testing) {
        HWND other = FindWindowW(host_class, NULL);
        if (other) {
            AllowSetForegroundWindow(process_id(other));
            PostMessageW(other, SHOW_STUDIO, 0, 0);
            return 0;
        }
    }
    WNDCLASSW layer = {.lpfnWndProc = layer_proc, .hInstance = instance, .lpszClassName = layer_class};
    WNDCLASSW control = {.lpfnWndProc = control_proc, .hInstance = instance,
                         .lpszClassName = testing ? L"asciispace.test.host" : host_class};
    if (!RegisterClassW(&layer) || !RegisterClassW(&control)) return -1;
    HWND hwnd = CreateWindowExW(WS_EX_TOOLWINDOW, control.lpszClassName, L"asciispace", WS_POPUP,
                                0, 0, 640, 360, NULL, NULL, instance, NULL);
    if (!hwnd) return -1;
    tray = (NOTIFYICONDATAW){
        .cbSize = sizeof tray, .hWnd = hwnd, .uID = 1,
        .uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP,
        .uCallbackMessage = TRAY_EVENT, .uVersion = NOTIFYICON_VERSION_4,
        .hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1)), .szTip = L"asciispace"
    };
    if (testing) {
        WNDCLASSW wc = {.lpfnWndProc = DefWindowProcW, .hInstance = instance, .lpszClassName = test_class};
        test_icons = CreateWindowW(L"STATIC", NULL, WS_CHILD, 0, 0, 640, 360, hwnd, NULL, instance, NULL);
        if (test_icons)
            test_list = CreateWindowW(L"STATIC", NULL, WS_CHILD, 0, 0, 640, 360, test_icons, NULL, instance, NULL);
        if (test_list && RegisterClassW(&wc)) return 1;
    } else {
        taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
        if (SetTimer(hwnd, 1, 1000, NULL)) {
            // Only update a previously enabled entry for this exact executable.
            login_setting(-1, 1);
            SendMessageW(hwnd, WM_TIMER, 1, 0);
            return 1;
        }
    }
    host_finish();
    return -1;
}
