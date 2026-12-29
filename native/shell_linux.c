/* Linux: GTK 3 for the clipboard and menus, X11 for the global shortcut.
 *
 * On a Wayland desktop this runs through XWayland. A Wayland window that does not have the focus
 * may not watch the clipboard or own a global shortcut, and an X11 one may at least do the first.
 *
 * The tray icon is a StatusNotifierItem when an appindicator library is installed, which is what
 * GNOME's extension, KDE and most panels show. Otherwise it is the older X11 tray icon.
 */
#include "shell.h"

#include <X11/XKBlib.h>
#include <X11/keysym.h>
#include <dlfcn.h>
#include <gdk/gdkx.h>
#include <gtk/gtk.h>
#include <signal.h>
#include <glib-unix.h>

#define ICON "edit-paste"

/* The appindicator calls used here. The library is optional, so it is opened while running. */
typedef void *(*IndicatorNew)(const char *id, const char *icon, int category);
typedef void (*IndicatorSetStatus)(void *self, int status);
typedef void (*IndicatorSetMenu)(void *self, GtkMenu *menu);
typedef void (*IndicatorSetTitle)(void *self, const char *title);

static void *indicator;
static IndicatorSetMenu indicator_set_menu;
static GtkStatusIcon *status_icon;
static GtkWidget *popup;
static GtkClipboard *clipboard;
static KeyCode key_v;
static int grab_failed;

static void on_activate(GtkMenuItem *item, gpointer id) {
    (void)item;
    cc_pick(GPOINTER_TO_UINT(id));
}

static GtkWidget *build_menu(void) {
    GtkWidget *menu = gtk_menu_new();
    for (size_t i = 0; i < cc_item_count; i++) {
        const CopycanItem *it = &cc_items[i];
        GtkWidget *w;
        if (it->kind == COPYCAN_SEPARATOR) {
            w = gtk_separator_menu_item_new();
        } else {
            w = gtk_menu_item_new_with_label(it->text);
            if (it->kind == COPYCAN_ACTION)
                g_signal_connect(w, "activate", G_CALLBACK(on_activate), GUINT_TO_POINTER(it->id));
            else
                gtk_widget_set_sensitive(w, FALSE);
        }
        gtk_menu_shell_append(GTK_MENU_SHELL(menu), w);
    }
    gtk_widget_show_all(menu);
    return menu;
}

static void show_popup(guint button, guint32 time) {
    if (popup) {
        gtk_widget_destroy(popup);
        g_object_unref(popup);
    }
    popup = g_object_ref_sink(build_menu());
    gtk_menu_popup(GTK_MENU(popup), NULL, NULL, NULL, NULL, button, time);
}

static void on_status_popup(GtkStatusIcon *icon, guint button, guint time, gpointer data) {
    (void)icon;
    (void)data;
    show_popup(button, time);
}

static void on_status_activate(GtkStatusIcon *icon, gpointer data) {
    (void)icon;
    (void)data;
    show_popup(0, gtk_get_current_event_time());
}

static void on_owner_change(GtkClipboard *board, GdkEvent *event, gpointer data) {
    (void)board;
    (void)event;
    (void)data;
    cc_clipboard = 1;
}

static gboolean on_signal(gpointer data) {
    (void)data;
    cc_quit = 1;
    return G_SOURCE_CONTINUE;
}

static GdkFilterReturn on_x_event(GdkXEvent *xevent, GdkEvent *event, gpointer data) {
    (void)event;
    (void)data;
    XEvent *x = xevent;
    if (x->type != KeyPress || x->xkey.keycode != key_v) return GDK_FILTER_CONTINUE;
    if ((x->xkey.state & (ControlMask | ShiftMask | Mod1Mask | Mod4Mask)) != (ControlMask | ShiftMask))
        return GDK_FILTER_CONTINUE;
    /* The key press grabbed the keyboard for us; the menu needs to grab it itself. */
    XUngrabKeyboard(x->xkey.display, x->xkey.time);
    show_popup(0, x->xkey.time);
    return GDK_FILTER_REMOVE;
}

static int on_grab_error(Display *display, XErrorEvent *error) {
    (void)display;
    (void)error;
    grab_failed = 1;
    return 0;
}

/* Ctrl+Shift+V, whatever Caps Lock and Num Lock say. */
static int grab_shortcut(void) {
    static const unsigned locks[] = {0, LockMask, Mod2Mask, LockMask | Mod2Mask};
    Display *display = gdk_x11_get_default_xdisplay();
    GdkWindow *root = gdk_get_default_root_window();
    key_v = XKeysymToKeycode(display, XK_v);
    if (!key_v) return 0;
    XSync(display, False);
    grab_failed = 0;
    XErrorHandler old = XSetErrorHandler(on_grab_error);
    for (size_t i = 0; i < G_N_ELEMENTS(locks); i++)
        XGrabKey(display, key_v, ControlMask | ShiftMask | locks[i], GDK_WINDOW_XID(root), False,
                 GrabModeAsync, GrabModeAsync);
    XSync(display, False);
    XSetErrorHandler(old);
    gdk_window_add_filter(root, on_x_event, NULL);
    return !grab_failed;
}

static int start_indicator(void) {
    static const char *names[] = {"libayatana-appindicator3.so.1", "libappindicator3.so.1"};
    void *lib = NULL;
    for (size_t i = 0; !lib && i < G_N_ELEMENTS(names); i++) lib = dlopen(names[i], RTLD_NOW);
    if (!lib) return 0;
    IndicatorNew create;
    IndicatorSetStatus set_status;
    IndicatorSetTitle set_title;
    *(void **)&create = dlsym(lib, "app_indicator_new");
    *(void **)&set_status = dlsym(lib, "app_indicator_set_status");
    *(void **)&set_title = dlsym(lib, "app_indicator_set_title");
    *(void **)&indicator_set_menu = dlsym(lib, "app_indicator_set_menu");
    if (!create || !set_status || !indicator_set_menu) return 0;
    indicator = create("copycan", ICON, 0 /* application status */);
    if (!indicator) return 0;
    set_status(indicator, 1 /* active */);
    if (set_title) set_title(indicator, "CopyCan");
    return 1;
}

int32_t copycan_start(void) {
    gdk_set_allowed_backends("x11");
    if (!gtk_init_check(NULL, NULL)) return COPYCAN_FAILED;
    clipboard = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
    g_signal_connect(clipboard, "owner-change", G_CALLBACK(on_owner_change), NULL);
    g_unix_signal_add(SIGTERM, on_signal, NULL);
    g_unix_signal_add(SIGINT, on_signal, NULL);
    g_unix_signal_add(SIGHUP, on_signal, NULL);
    if (!start_indicator()) {
        status_icon = gtk_status_icon_new_from_icon_name(ICON);
        gtk_status_icon_set_tooltip_text(status_icon, "CopyCan");
        g_signal_connect(status_icon, "popup-menu", G_CALLBACK(on_status_popup), NULL);
        g_signal_connect(status_icon, "activate", G_CALLBACK(on_status_activate), NULL);
    }
    return grab_shortcut() ? COPYCAN_READY : COPYCAN_NO_SHORTCUT;
}

void copycan_stop(void) {
    /* An X11 clipboard empties when its owner exits, unless a clipboard manager takes it. */
    gtk_clipboard_store(clipboard);
    if (status_icon) g_object_unref(status_icon);
    status_icon = NULL;
    if (indicator) g_object_unref(indicator);
    indicator = NULL;
}

void copycan_menu_commit(void) {
    /* The pop-up menu is built when it opens. The indicator's is shown by the panel, so it has
     * to be there before. */
    if (indicator) indicator_set_menu(indicator, GTK_MENU(build_menu()));
}

uint32_t copycan_wait(uint32_t *id) {
    uint32_t kind;
    while (!cc_take_event(&kind, id)) g_main_context_iteration(NULL, TRUE);
    return kind;
}

int64_t copycan_clip_fetch(void) {
    cc_text_clear();
    gchar *text = gtk_clipboard_wait_for_text(clipboard);
    if (!text) return -1;
    cc_text_len = strlen(text);
    cc_text = cc_dup(text, cc_text_len);
    g_free(text);
    return (int64_t)cc_text_len;
}

int32_t copycan_clip_set(const uint8_t *text, size_t len) {
    if (len > G_MAXINT) return -1;
    gtk_clipboard_set_text(clipboard, (const char *)text, (gint)len);
    gtk_clipboard_set_can_store(clipboard, NULL, 0);
    return 0;
}
