/* The part of CopyCan that is not Blood: what shell.blood asks of the desktop.
 *
 * One file per system implements it. These files hold no decisions of their own: which texts
 * to keep, what the menu says and what a click does are all settled in Blood.
 *
 * Every function is called from the main thread.
 */
#ifndef COPYCAN_SHELL_H
#define COPYCAN_SHELL_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define COPYCAN_READY 0
#define COPYCAN_NO_SHORTCUT 1
#define COPYCAN_FAILED (-1)

#define COPYCAN_EV_QUIT 0u
#define COPYCAN_EV_CLIPBOARD 1u
#define COPYCAN_EV_PICKED 2u

#define COPYCAN_LABEL 0u
#define COPYCAN_ACTION 1u
#define COPYCAN_SEPARATOR 2u

int32_t copycan_start(void);
void copycan_stop(void);

/* A menu is sent as begin, any number of adds, then commit. */
void copycan_menu_begin(void);
void copycan_menu_add(uint32_t kind, uint32_t id, const uint8_t *text, size_t len);
void copycan_menu_commit(void);

/* Blocks until something happens. Sets `*id` for COPYCAN_EV_PICKED. */
uint32_t copycan_wait(uint32_t *id);

/* Holds the clipboard's text for copycan_clip_copy and returns its size in bytes, or -1 when
 * the clipboard has no text. */
int64_t copycan_clip_fetch(void);
size_t copycan_clip_copy(uint8_t *out, size_t cap);
int32_t copycan_clip_set(const uint8_t *text, size_t len);

/* What the three systems share: the menu as data, the fetched text, and waiting events. */

typedef struct {
    uint32_t kind;
    uint32_t id;
    char *text; /* UTF-8, NUL-terminated */
} CopycanItem;

static CopycanItem *cc_items;
static size_t cc_item_count, cc_item_cap;
static char *cc_text;
static size_t cc_text_len;
static int cc_quit, cc_clipboard, cc_picked;
static uint32_t cc_picked_id;

static char *cc_dup(const void *text, size_t len) {
    char *s = malloc(len + 1);
    if (!s) abort();
    if (len) memcpy(s, text, len);
    s[len] = 0;
    return s;
}

static void cc_pick(uint32_t id) {
    cc_picked = 1;
    cc_picked_id = id;
}

/* Takes one waiting event. A pick goes first: it was made from the menu as it was. */
static int cc_take_event(uint32_t *kind, uint32_t *id) {
    if (cc_quit) {
        *kind = COPYCAN_EV_QUIT;
        return 1;
    }
    if (cc_picked) {
        cc_picked = 0;
        *id = cc_picked_id;
        *kind = COPYCAN_EV_PICKED;
        return 1;
    }
    if (cc_clipboard) {
        cc_clipboard = 0;
        *kind = COPYCAN_EV_CLIPBOARD;
        return 1;
    }
    return 0;
}

static void cc_items_clear(void) {
    for (size_t i = 0; i < cc_item_count; i++) free(cc_items[i].text);
    cc_item_count = 0;
}

void copycan_menu_begin(void) { cc_items_clear(); }

void copycan_menu_add(uint32_t kind, uint32_t id, const uint8_t *text, size_t len) {
    if (cc_item_count == cc_item_cap) {
        size_t cap = cc_item_cap ? cc_item_cap * 2 : 64;
        CopycanItem *grown = realloc(cc_items, cap * sizeof *grown);
        if (!grown) abort();
        cc_items = grown;
        cc_item_cap = cap;
    }
    cc_items[cc_item_count++] = (CopycanItem){kind, id, cc_dup(text, len)};
}

static void cc_text_clear(void) {
    free(cc_text);
    cc_text = NULL;
    cc_text_len = 0;
}

size_t copycan_clip_copy(uint8_t *out, size_t cap) {
    size_t n = cc_text_len;
    if (n > cap) return 0;
    if (n) memcpy(out, cc_text, n);
    cc_text_clear();
    return n;
}

#endif
