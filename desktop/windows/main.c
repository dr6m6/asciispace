#ifndef UNICODE
#define UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0a00
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <string.h>
#include <wchar.h>
#include "wall.h"

static const wchar_t host_class[] = L"asciispace.controller";
static const wchar_t layer_class[] = L"asciispace.wallpaper";
static const wchar_t prefs_key[] = L"Software\\dr6m6\\asciispace";
static const wchar_t run_key[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static WallSettings settings;
static HINSTANCE instance;
static NOTIFYICONDATAW tray;
static UINT taskbar_created;
static int in_menu, tray_ready;
enum { TRAY_EVENT = WM_APP + 1, SHOW_MENU, LOGIN = 1000, QUIT };

static void preferences(int save) {
    const struct { const wchar_t *name; int *field; } fields[] = {
        {L"Scene", &settings.shape}, {L"Coat", &settings.coat},
        {L"Scale", &settings.scale}, {L"Speed", &settings.speed},
        {L"Tracks", &settings.tracks}, {L"Interact", &settings.interact}
    };
    for (size_t i = 0; i < ARRAYSIZE(fields); ++i) {
        DWORD size = sizeof(int), value;
        if (save)
            RegSetKeyValueW(HKEY_CURRENT_USER, prefs_key, fields[i].name,
                            REG_DWORD, fields[i].field, size);
        else if (RegGetValueW(HKEY_CURRENT_USER, prefs_key, fields[i].name,
                             RRF_RT_REG_DWORD, NULL, &value, &size) == ERROR_SUCCESS)
            *fields[i].field = (int)value;
    }
    wall_validate(&settings);
}

// The Run value is a quoted command line, limited to 260 characters.
static int login(int toggle) {
    wchar_t cmd[MAX_PATH], current[MAX_PATH];
    DWORD n = GetModuleFileNameW(NULL, cmd + 1, MAX_PATH - 2);
    if (!n || n >= MAX_PATH - 2) return -1;
    cmd[0] = cmd[n + 1] = L'"';
    cmd[n + 2] = 0;
    DWORD size = sizeof current;
    int enabled = RegGetValueW(HKEY_CURRENT_USER, run_key, L"asciispace", RRF_RT_REG_SZ,
                               NULL, current, &size) == ERROR_SUCCESS && !lstrcmpiW(current, cmd);
    if (!toggle) return enabled;
    LSTATUS result = enabled
        ? RegDeleteKeyValueW(HKEY_CURRENT_USER, run_key, L"asciispace")
        : RegSetKeyValueW(HKEY_CURRENT_USER, run_key, L"asciispace", REG_SZ, cmd,
                          (n + 3) * sizeof(wchar_t));
    return result == ERROR_SUCCESS ? !enabled : -1;
}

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
    SendMessageTimeoutW(progman, 0x052c, 0xd, 1, SMTO_ABORTIFHUNG, 500, &ignored);
    Desktop d = locate(progman, L"SHELLDLL_DefView", L"WorkerW");
    if (!d.parent) {
        SendMessageTimeoutW(progman, 0x052c, 0, 0, SMTO_ABORTIFHUNG, 500, &ignored);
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
    if (!wall_draw(wall, &settings)) return FALSE;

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
    POINT pt = {0};
    int left = 0, right = 0;
    // Do not intercept Explorer clicks, lasso selection or context menus.
    // Sample modifiers only with the pointer on the desktop itself.
    if (!in_menu && count && wall_interactive(&settings) && GetCursorPos(&pt)) {
        if (over_desktop(WindowFromPoint(pt))) {
            int shift = held(VK_SHIFT), ctrl = held(VK_CONTROL);
            if (shift != ctrl && !held(VK_MENU) && !held(VK_LBUTTON) && !held(VK_RBUTTON)) {
                left = shift;
                right = ctrl;
            }
        }
    }
    for (unsigned i = 0; i < count; ++i) {
        Output *out = &outputs[i];
        if (!out->window) continue;
        RECT r = out->screen;
        if ((left || right) && PtInRect(&r, pt)) {
            wall_pointer(out->wall, (double)(pt.x - r.left) / (r.right - r.left),
                         (double)(pt.y - r.top) / (r.bottom - r.top), left, right);
        } else wall_leave(out->wall);
        if (wall_draw(out->wall, &settings)) InvalidateRect(out->window, NULL, FALSE);
    }
}

static HMENU build_menu(int startup) {
    HMENU menu = CreatePopupMenu(), sub = NULL;
    const char *group = NULL;
    for (int i = 0; i < wall_items(); ++i) {
        WallItem item = wall_item(&settings, i);
        if (item.group && (!group || strcmp(group, item.group))) {
            sub = CreatePopupMenu();
            AppendMenuA(menu, MF_POPUP, (UINT_PTR)sub, item.group);
        }
        if (!item.group && group) AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
        group = item.group;
        UINT flags = (item.enabled ? 0 : MF_GRAYED) | (item.checked ? MF_CHECKED : 0);
        AppendMenuA(group ? sub : menu, flags, i + 1, item.label);
    }
    if (wall_interactive(&settings))
        AppendMenuW(menu, MF_GRAYED, 0, L"Hold Ctrl to follow or Shift to pet");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, startup < 0 ? MF_GRAYED : startup ? MF_CHECKED : 0, LOGIN, L"Start at login");
    AppendMenuW(menu, MF_STRING, QUIT, L"Quit asciispace");
    return menu;
}

static void show_menu(HWND hwnd, POINT pt) {
    if (in_menu) return;
    in_menu = 1;
    HMENU menu = build_menu(login(0));
    SetForegroundWindow(hwnd);
    int choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
    DestroyMenu(menu);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    if (choice == QUIT) PostMessageW(hwnd, WM_CLOSE, 0, 0);
    else if (choice == LOGIN && login(1) < 0)
        MessageBoxW(hwnd, L"Could not change the login setting.", L"asciispace", MB_ICONERROR);
    else if (choice > 0 && choice <= wall_items()) {
        wall_select(&settings, choice - 1);
        preferences(1);
    }
    in_menu = 0;
}

static LRESULT CALLBACK control_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == taskbar_created && taskbar_created) {
        tray_ready = 0;
        detach();
        return 0;
    }
    switch (msg) {
    case WM_DISPLAYCHANGE:
        detach();
        return 0;
    case WM_TIMER:
        if (wp == 1) tick();
        else {
            if (!tray_ready) {
                tray_ready = Shell_NotifyIconW(NIM_ADD, &tray) || Shell_NotifyIconW(NIM_MODIFY, &tray);
                if (tray_ready) Shell_NotifyIconW(NIM_SETVERSION, &tray);
            }
            static int failures;
            if (tray_ready && ensure_desktop()) failures = 0;
            else if (++failures == 5) {
                KillTimer(hwnd, 2);
                int action = MessageBoxW(hwnd,
                    L"Could not find the Windows desktop or notification area. Check that Explorer is running.",
                    L"asciispace", MB_RETRYCANCEL | MB_ICONWARNING | MB_SETFOREGROUND);
                if (action == IDRETRY) {
                    failures = 0;
                    SetTimer(hwnd, 2, 1000, NULL);
                } else PostMessageW(hwnd, WM_CLOSE, 0, 0);
            }
        }
        return 0;
    case TRAY_EVENT:
        if (LOWORD(lp) == WM_CONTEXTMENU || LOWORD(lp) == NIN_SELECT || LOWORD(lp) == NIN_KEYSELECT) {
            POINT pt = {GET_X_LPARAM(wp), GET_Y_LPARAM(wp)};
            if (pt.x == -1 && pt.y == -1) GetCursorPos(&pt);
            show_menu(hwnd, pt);
        }
        return 0;
    case SHOW_MENU: {
        POINT pt;
        if (GetCursorPos(&pt)) show_menu(hwnd, pt);
        return 0;
    }
    case WM_DESTROY:
        KillTimer(hwnd, 1);
        KillTimer(hwnd, 2);
        detach();
        if (tray_ready) Shell_NotifyIconW(NIM_DELETE, &tray);
        PostQuitMessage(0);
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

// Discover both arrangements using private window classes. Keep the legacy
// top-level worker offscreen. Never send test messages to the real shell.
static int smoke(HWND host) {
    RECT r = {0, 0, 640, 360};
    const wchar_t *name = L"asciispace.test.worker";
    WNDCLASSW wc = {.lpfnWndProc = DefWindowProcW, .hInstance = instance, .lpszClassName = name};
    if (!RegisterClassW(&wc)) return 1;
    HWND icons = CreateWindowW(L"STATIC", NULL, WS_CHILD, 0, 0, 640, 360, host, NULL, instance, NULL);
    HWND list = CreateWindowW(L"STATIC", NULL, WS_CHILD, 0, 0, 640, 360, icons, NULL, instance, NULL);
    HMENU menu = build_menu(0);
    int ok = icons && list && menu && GetMenuItemCount(menu) > 2;
    DestroyMenu(menu);
    HDC dc = CreateCompatibleDC(NULL);
    HBITMAP image = CreateBitmap(640, 360, 1, 32, NULL);
    HGDIOBJ old = image && dc ? SelectObject(dc, image) : NULL;
    ok = ok && old;
    for (int raised = 0; ok && raised < 2; ++raised) {
        HWND worker = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, name, NULL,
            raised ? WS_CHILD : WS_POPUP, 0, 0, 640, 360, raised ? host : NULL, NULL, instance, NULL);
        ok = worker && SetWindowPos(worker, HWND_BOTTOM, raised ? 0 : -32000, 0, 640, 360,
                                    SWP_NOACTIVATE | SWP_SHOWWINDOW);
        desktop = locate(host, L"STATIC", name);
        ok = ok && desktop.parent == (raised ? host : worker) &&
             desktop.icons == icons && desktop.worker == worker &&
             over_desktop(list) && !over_desktop(GetDesktopWindow()) &&
             add_screen(NULL, NULL, &r, 0);
        HWND child = outputs[0].window;
        if (ok) ok = GetParent(child) == desktop.parent &&
            (!raised || GetWindow(child, GW_HWNDPREV) == icons) &&
            SendMessageW(child, WM_PRINTCLIENT, (WPARAM)dc, PRF_CLIENT) &&
            matches_frame(dc, outputs[0].wall);
        detach();
        if (worker) DestroyWindow(worker);
    }
    if (old) SelectObject(dc, old);
    if (image) DeleteObject(image);
    if (dc) DeleteDC(dc);
    return ok ? 0 : 1;
}

int WINAPI wWinMain(HINSTANCE app, HINSTANCE previous, PWSTR args, int show) {
    (void)previous; (void)show;
    instance = app;
    settings = wall_defaults();
    int test = !wcscmp(args, L"--smoke");
    if (!test) {
        HWND other = FindWindowW(host_class, NULL);
        if (other) { PostMessageW(other, SHOW_MENU, 0, 0); return 0; }
        preferences(0);
    }
    WNDCLASSW layer = {.lpfnWndProc = layer_proc, .hInstance = app, .lpszClassName = layer_class};
    WNDCLASSW control = {.lpfnWndProc = control_proc, .hInstance = app, .lpszClassName = host_class};
    if (!RegisterClassW(&layer) || !RegisterClassW(&control)) return 1;
    HWND hwnd = CreateWindowExW(WS_EX_TOOLWINDOW, host_class, L"asciispace", WS_POPUP,
                                0, 0, 640, 360, NULL, NULL, app, NULL);
    if (!hwnd) return 1;
    if (test) {
        int result = smoke(hwnd);
        DestroyWindow(hwnd);
        return result;
    }
    taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    tray = (NOTIFYICONDATAW){
        .cbSize = sizeof tray, .hWnd = hwnd, .uID = 1,
        .uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP,
        .uCallbackMessage = TRAY_EVENT, .uVersion = NOTIFYICON_VERSION_4,
        .hIcon = LoadIconW(app, MAKEINTRESOURCEW(1)), .szTip = L"asciispace"
    };
    if (!SetTimer(hwnd, 1, 33, NULL) || !SetTimer(hwnd, 2, 1000, NULL)) return 1;
    SendMessageW(hwnd, WM_TIMER, 2, 0);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}
