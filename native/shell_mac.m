/* macOS: AppKit for the menu bar and the pasteboard, Carbon for the global shortcut. */
#include "shell.h"

#import <Carbon/Carbon.h>
#import <Cocoa/Cocoa.h>

/* macOS does not announce pasteboard changes, so it has to be asked. */
static const NSTimeInterval kPollSeconds = 0.5;

@interface CopycanTarget : NSObject <NSApplicationDelegate>
- (void)picked:(NSMenuItem *)sender;
@end

@implementation CopycanTarget
- (void)picked:(NSMenuItem *)sender {
    cc_pick((uint32_t)sender.tag);
}
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)sender {
    (void)sender;
    /* Every change is already saved, so logging out does not have to wait for the main loop. */
    return NSTerminateNow;
}
@end

static CopycanTarget *target;
static NSStatusItem *status_item;
static NSMenu *menu;
static EventHotKeyRef hotkey;
static NSInteger seen_change;
static int show_menu;

static OSStatus on_hotkey(EventHandlerCallRef next, EventRef event, void *data) {
    (void)next;
    (void)event;
    (void)data;
    show_menu = 1;
    /* Wakes copycan_wait, which opens the menu outside of this handler. */
    [NSApp postEvent:[NSEvent otherEventWithType:NSEventTypeApplicationDefined
                                        location:NSZeroPoint
                                   modifierFlags:0
                                       timestamp:0
                                    windowNumber:0
                                         context:nil
                                         subtype:0
                                           data1:0
                                           data2:0]
             atStart:YES];
    return noErr;
}

static int register_hotkey(void) {
    EventTypeSpec type = {kEventClassKeyboard, kEventHotKeyPressed};
    EventHotKeyID hotkey_id = {'COPY', 1};
    if (InstallEventHandler(GetApplicationEventTarget(), on_hotkey, 1, &type, NULL, NULL) != noErr) return 0;
    return RegisterEventHotKey(kVK_ANSI_V, cmdKey | shiftKey, hotkey_id, GetApplicationEventTarget(), 0,
                               &hotkey) == noErr;
}

int32_t copycan_start(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        if (!NSApp) return COPYCAN_FAILED;
        target = [CopycanTarget new];
        NSApp.delegate = target;
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        [NSApp finishLaunching];
        status_item = [NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
        status_item.button.title = @"📋";
        seen_change = NSPasteboard.generalPasteboard.changeCount;
        return register_hotkey() ? COPYCAN_READY : COPYCAN_NO_SHORTCUT;
    }
}

void copycan_stop(void) {
    @autoreleasepool {
        if (hotkey) UnregisterEventHotKey(hotkey);
        hotkey = NULL;
        [NSStatusBar.systemStatusBar removeStatusItem:status_item];
        status_item = nil;
    }
}

void copycan_menu_commit(void) {
    @autoreleasepool {
        menu = [NSMenu new];
        menu.autoenablesItems = NO;
        for (size_t i = 0; i < cc_item_count; i++) {
            const CopycanItem *it = &cc_items[i];
            if (it->kind == COPYCAN_SEPARATOR) {
                [menu addItem:NSMenuItem.separatorItem];
                continue;
            }
            NSMenuItem *item = [[NSMenuItem alloc] initWithTitle:@(it->text) ?: @""
                                                          action:@selector(picked:)
                                                   keyEquivalent:@""];
            item.target = target;
            item.tag = it->id;
            item.enabled = it->kind == COPYCAN_ACTION;
            [menu addItem:item];
        }
        status_item.menu = menu;
    }
}

uint32_t copycan_wait(uint32_t *id) {
    for (;;) {
        @autoreleasepool {
            uint32_t kind;
            if (cc_take_event(&kind, id)) return kind;
            NSEvent *event = [NSApp nextEventMatchingMask:NSEventMaskAny
                                                untilDate:[NSDate dateWithTimeIntervalSinceNow:kPollSeconds]
                                                   inMode:NSDefaultRunLoopMode
                                                  dequeue:YES];
            if (event) [NSApp sendEvent:event];
            if (show_menu) {
                show_menu = 0;
                [menu popUpMenuPositioningItem:nil atLocation:NSEvent.mouseLocation inView:nil];
            }
            NSInteger change = NSPasteboard.generalPasteboard.changeCount;
            if (change != seen_change) {
                seen_change = change;
                cc_clipboard = 1;
            }
        }
    }
}

int64_t copycan_clip_fetch(void) {
    @autoreleasepool {
        cc_text_clear();
        NSString *text = [NSPasteboard.generalPasteboard stringForType:NSPasteboardTypeString];
        NSData *utf8 = [text dataUsingEncoding:NSUTF8StringEncoding];
        if (!utf8) return -1;
        cc_text = cc_dup(utf8.bytes, utf8.length);
        cc_text_len = utf8.length;
        return (int64_t)cc_text_len;
    }
}

int32_t copycan_clip_set(const uint8_t *text, size_t len) {
    @autoreleasepool {
        NSString *string = [[NSString alloc] initWithBytes:text length:len encoding:NSUTF8StringEncoding];
        if (!string) return -1;
        NSPasteboard *board = NSPasteboard.generalPasteboard;
        [board clearContents];
        BOOL ok = [board setString:string forType:NSPasteboardTypeString];
        seen_change = board.changeCount;
        return ok ? 0 : -1;
    }
}
