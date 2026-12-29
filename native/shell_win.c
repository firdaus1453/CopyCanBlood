/* Windows: a hidden window that listens to the clipboard, the tray icon and the shortcut. */
#include "shell.h"

#include <windows.h>
#include <shellapi.h>

#define WM_TRAY (WM_APP + 1)
#define TRAY_ID 1u
#define HOTKEY_ID 1
#define ICON_RESOURCE 1

static HWND window;
static HICON icon;
static UINT taskbar_created;
static int menu_open;

static wchar_t *to_wide(const char *text, size_t len, size_t *out_len) {
    int n = 0;
    if (len > INT_MAX) return NULL;
    if (len) {
        n = MultiByteToWideChar(CP_UTF8, 0, text, (int)len, NULL, 0);
        if (n <= 0) return NULL;
    }
    wchar_t *wide = malloc(((size_t)n + 1) * sizeof *wide);
    if (!wide) return NULL;
    if (n) MultiByteToWideChar(CP_UTF8, 0, text, (int)len, wide, n);
    wide[n] = 0;
    if (out_len) *out_len = (size_t)n;
    return wide;
}

/* A menu shows "&&" as "&", and "&x" as an underlined x. */
static wchar_t *menu_label(const char *text) {
    size_t len = strlen(text), n = 0;
    char *escaped = malloc(len * 2 + 1);
    if (!escaped) return NULL;
    for (size_t i = 0; i < len; i++) {
        if (text[i] == '&') escaped[n++] = '&';
        escaped[n++] = text[i];
    }
    wchar_t *wide = to_wide(escaped, n, NULL);
    free(escaped);
    return wide;
}

static void show_menu(void) {
    if (menu_open) return;
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    for (size_t i = 0; i < cc_item_count; i++) {
        const CopycanItem *it = &cc_items[i];
        if (it->kind == COPYCAN_SEPARATOR) {
            AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
            continue;
        }
        wchar_t *label = menu_label(it->text);
        if (!label) continue;
        UINT flags = MF_STRING | (it->kind == COPYCAN_ACTION ? 0u : MF_GRAYED);
        AppendMenuW(menu, flags, it->id, label);
        free(label);
    }
    POINT at;
    GetCursorPos(&at);
    /* Without the focus, the menu would not close when the user clicks elsewhere. */
    HWND before = GetForegroundWindow();
    SetForegroundWindow(window);
    menu_open = 1;
    int id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, at.x, at.y, 0, window, NULL);
    menu_open = 0;
    PostMessageW(window, WM_NULL, 0, 0);
    DestroyMenu(menu);
    /* Back to the window the user was in, so that Ctrl+V goes there. */
    if (before && before != window && GetForegroundWindow() == window) SetForegroundWindow(before);
    if (id > 0) cc_pick((uint32_t)id);
}

static BOOL add_tray_icon(void) {
    NOTIFYICONDATAW data = {0};
    data.cbSize = sizeof data;
    data.hWnd = window;
    data.uID = TRAY_ID;
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    data.uCallbackMessage = WM_TRAY;
    data.hIcon = icon;
    lstrcpynW(data.szTip, L"CopyCan", ARRAYSIZE(data.szTip));
    return Shell_NotifyIconW(NIM_ADD, &data);
}

static LRESULT CALLBACK on_message(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (msg == taskbar_created && taskbar_created) {
        add_tray_icon(); /* Explorer restarted and forgot it. */
        return 0;
    }
    switch (msg) {
    case WM_CLIPBOARDUPDATE:
        cc_clipboard = 1;
        return 0;
    case WM_HOTKEY:
        show_menu();
        return 0;
    case WM_TRAY:
        if (lparam == WM_LBUTTONUP || lparam == WM_RBUTTONUP) show_menu();
        return 0;
    case WM_ENDSESSION:
        if (wparam) cc_quit = 1;
        return 0;
    case WM_CLOSE:
        cc_quit = 1;
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    }
}

int32_t copycan_start(void) {
    HINSTANCE instance = GetModuleHandleW(NULL);
    WNDCLASSW cls = {0};
    cls.lpfnWndProc = on_message;
    cls.hInstance = instance;
    cls.lpszClassName = L"CopyCanShell";
    if (!RegisterClassW(&cls)) return COPYCAN_FAILED;
    /* A hidden top-level window, not a message-only one: only those hear TaskbarCreated. */
    window = CreateWindowExW(WS_EX_TOOLWINDOW, cls.lpszClassName, L"CopyCan", WS_POPUP, 0, 0, 0, 0,
                             NULL, NULL, instance, NULL);
    if (!window) return COPYCAN_FAILED;
    taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    icon = LoadImageW(instance, MAKEINTRESOURCEW(ICON_RESOURCE), IMAGE_ICON,
                      GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    if (!icon) icon = LoadIconW(NULL, IDI_APPLICATION);
    if (!AddClipboardFormatListener(window)) return COPYCAN_FAILED;
    /* At sign-in the taskbar may not be there yet. TaskbarCreated adds the icon later. */
    add_tray_icon();
    if (!RegisterHotKey(window, HOTKEY_ID, MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, 'V'))
        return COPYCAN_NO_SHORTCUT;
    return COPYCAN_READY;
}

void copycan_stop(void) {
    NOTIFYICONDATAW data = {0};
    data.cbSize = sizeof data;
    data.hWnd = window;
    data.uID = TRAY_ID;
    Shell_NotifyIconW(NIM_DELETE, &data);
    RemoveClipboardFormatListener(window);
    UnregisterHotKey(window, HOTKEY_ID);
    DestroyWindow(window);
    window = NULL;
}

void copycan_menu_commit(void) {} /* The menu is built when it opens. */

uint32_t copycan_wait(uint32_t *id) {
    uint32_t kind;
    MSG msg;
    while (!cc_take_event(&kind, id)) {
        if (GetMessageW(&msg, NULL, 0, 0) <= 0) return COPYCAN_EV_QUIT;
        DispatchMessageW(&msg);
    }
    return kind;
}

/* Another program may hold the clipboard for a moment. */
static int open_clipboard(void) {
    for (int i = 0; i < 20; i++) {
        if (OpenClipboard(window)) return 1;
        Sleep(10);
    }
    return 0;
}

int64_t copycan_clip_fetch(void) {
    cc_text_clear();
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT) || !open_clipboard()) return -1;
    int64_t result = -1;
    HANDLE data = GetClipboardData(CF_UNICODETEXT);
    const wchar_t *wide = data ? GlobalLock(data) : NULL;
    if (wide) {
        size_t max = GlobalSize(data) / sizeof *wide, len = 0;
        while (len < max && wide[len]) len++;
        int n = len && len <= INT_MAX ? WideCharToMultiByte(CP_UTF8, 0, wide, (int)len, NULL, 0, NULL, NULL) : 0;
        if (n > 0 && (cc_text = malloc((size_t)n))) {
            WideCharToMultiByte(CP_UTF8, 0, wide, (int)len, cc_text, n, NULL, NULL);
            cc_text_len = (size_t)n;
            result = n;
        }
        GlobalUnlock(data);
    }
    CloseClipboard();
    return result;
}

int32_t copycan_clip_set(const uint8_t *text, size_t len) {
    size_t n;
    wchar_t *wide = to_wide((const char *)text, len, &n);
    if (!wide) return -1;
    int32_t result = -1;
    HGLOBAL data = GlobalAlloc(GMEM_MOVEABLE, (n + 1) * sizeof *wide);
    if (data) {
        void *to = GlobalLock(data);
        if (to) {
            memcpy(to, wide, (n + 1) * sizeof *wide);
            GlobalUnlock(data);
            if (open_clipboard()) {
                EmptyClipboard();
                if (SetClipboardData(CF_UNICODETEXT, data)) result = 0;
                CloseClipboard();
            }
        }
        if (result != 0) GlobalFree(data); /* On success the clipboard owns it. */
    }
    free(wide);
    return result;
}
