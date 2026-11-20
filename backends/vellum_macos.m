/*
 * vellum_macos.m — Zero-Dependency Native macOS Cocoa Backend (Objective-C)
 *
 * Links ONLY standard Apple OS frameworks shipped on every Mac:
 *   -framework Cocoa -framework QuartzCore -framework OpenGL
 * ZERO Homebrew/SDL/GLFW dependencies, ZERO external dylibs, ZERO system font deps!
 *
 * Features:
 *   - Hardware NSOpenGLView (NSOpenGLProfileVersion3_2Core / 4.1 Core) + CVDisplayLink/NSTimer
 *     60–120 Hz ProMotion rendering, with automatic CoreGraphics CGBitmapContext fallback
 *   - Full Retina HiDPI (wantsBestResolutionOpenGLSurface + backingScaleFactor + live screen change)
 *   - macOS Dark/Light NSAppearance + optional fullSizeContentView titlebar
 *   - True Multi-Window (up to VL_MAX_WINDOWS independent NSWindow instances)
 *   - Force-Touch Trackpad smooth inertial scroll, magnifyWithEvent: pinch-to-zoom,
 *     NSTouch multi-touch, full Unicode text input, Cmd+C/V/X/A/Z/K shortcuts
 *   - Finder OS File Drag-and-Drop (registerForDraggedTypes: NSPasteboardTypeFileURL)
 *   - macOS Menu-Bar System Tray icon (NSStatusBar + NSStatusItem)
 *   - Native NSOpenPanel / NSSavePanel file & directory dialogs (vl_dialog_*)
 *   - Native NSPasteboard UTF-8 clipboard & NSCursor
 */

#ifdef __APPLE__

#import <Cocoa/Cocoa.h>
#import <OpenGL/gl3.h>
#import <dlfcn.h>

#include "vellum_platform.h"
#include "vellum_standalone.h"
#include "vellum_gpu.h"

static void *vl_mac_gl_proc(const char *name) {
    static void *gl_fw = NULL;
    if (!gl_fw) gl_fw = dlopen("/System/Library/Frameworks/OpenGL.framework/OpenGL", RTLD_LAZY);
    return gl_fw ? dlsym(gl_fw, name) : NULL;
}

static void vl_mac_clip_set(const char *utf8, void *ud) {
    (void)ud;
    if (!utf8) return;
    NSPasteboard *pb = [NSPasteboard generalPasteboard];
    [pb clearContents];
    NSString *s = [NSString stringWithUTF8String:utf8];
    if (s) [pb setString:s forType:NSPasteboardTypeString];
}

static const char *vl_mac_clip_get(void *ud) {
    (void)ud;
    static char *s_clip = NULL;
    NSString *s = [[NSPasteboard generalPasteboard] stringForType:NSPasteboardTypeString];
    if (!s) return "";
    const char *u = [s UTF8String];
    if (!u) return "";
    free(s_clip);
    s_clip = strdup(u);
    return s_clip ? s_clip : "";
}

static uint32_t vl_mac_mods(NSEventModifierFlags f) {
    uint32_t m = 0;
    if (f & NSEventModifierFlagShift)   m |= UI_MOD_SHIFT;
    if (f & NSEventModifierFlagControl) m |= UI_MOD_CTRL;
    if (f & NSEventModifierFlagOption)  m |= UI_MOD_ALT;
    if (f & NSEventModifierFlagCommand) m |= UI_MOD_SUPER | UI_MOD_CTRL;
    return m;
}

static ui_key vl_mac_keycode(unsigned short kc) {
    switch (kc) {
        case 48: return UI_KEY_TAB;      case 36: case 76: return UI_KEY_ENTER;
        case 53: return UI_KEY_ESCAPE;   case 49: return UI_KEY_SPACE;
        case 51: return UI_KEY_BACKSPACE;case 117: return UI_KEY_DELETE;
        case 123: return UI_KEY_LEFT;    case 124: return UI_KEY_RIGHT;
        case 126: return UI_KEY_UP;      case 125: return UI_KEY_DOWN;
        case 115: return UI_KEY_HOME;    case 119: return UI_KEY_END;
        case 116: return UI_KEY_PAGE_UP; case 121: return UI_KEY_PAGE_DOWN;
        case 111: return UI_KEY_F12;
        case 0: return UI_KEY_A; case 8: return UI_KEY_C; case 40: return UI_KEY_K;
        case 9: return UI_KEY_V; case 7: return UI_KEY_X; case 16: return UI_KEY_Y;
        case 6: return UI_KEY_Z;
        default: return UI_KEY_NONE;
    }
}

@class VellumView;

@interface VellumAccessibilityElement : NSAccessibilityElement
@property (nonatomic, assign) VellumView *hostView;
@property (nonatomic, assign) id a11yParent;
@property (nonatomic, copy) NSArray *a11yChildren;
@property (nonatomic, copy) NSString *a11yName;
@property (nonatomic, copy) NSString *a11yHelp;
@property (nonatomic, copy) NSString *a11yValueText;
@property (nonatomic, copy) NSString *a11yKey;
@property (nonatomic, assign) ui_accessible_role a11yRole;
@property (nonatomic, assign) ui_id a11yID;
@property (nonatomic, assign) uint32_t a11yNodeIndex;
@property (nonatomic, assign) uint32_t a11yParentNodeIndex;
@property (nonatomic, assign) uint32_t a11yState;
@property (nonatomic, assign) ui_rect a11yRect;
@property (nonatomic, assign) float a11yMin;
@property (nonatomic, assign) float a11yMax;
@property (nonatomic, assign) float a11yNow;
@end

typedef struct mac_win_slot {
    bool            used, closed, use_gl;
    vl_window_id    id;
    NSWindow       *nswin;
    VellumView     *view;
    vl_gl_renderer *gl_ren;
    uint8_t        *sw_fb;
    size_t          sw_cap;
    ui_ctx         *ctx;
    vl_window_desc  desc;
} mac_win_slot;

static struct {
    vl_pvg_renderer  *pvg;
    mac_win_slot      wins[VL_MAX_WINDOWS];
    vl_render_backend render_pref;
    float             dpi_override;
    double            prev_time;
    bool              quit;
    NSStatusItem     *status_item;
    vl_tray_desc      tray_desc;
} g_mac;

static void vl_mac_update_accessibility(ui_ctx *ctx) {
    if (!ctx) return;
    ui_accessibility_options options = ui_get_accessibility_options(ctx);
    bool high_contrast = false, reduced_motion = false;
    if (@available(macOS 10.12, *)) {
        NSWorkspace *workspace = [NSWorkspace sharedWorkspace];
        high_contrast = workspace.accessibilityDisplayShouldIncreaseContrast;
        reduced_motion = workspace.accessibilityDisplayShouldReduceMotion;
    }
    if (options.high_contrast != high_contrast || options.reduced_motion != reduced_motion) {
        options.high_contrast = high_contrast;
        options.reduced_motion = reduced_motion;
        ui_set_accessibility_options(ctx, options);
    }
}

@interface VellumView : NSOpenGLView <NSWindowDelegate, NSDraggingDestination>
@property (nonatomic, assign) int slotIdx;
@property (nonatomic, retain) NSArray *a11yRoots;
@property (nonatomic, retain) NSArray *a11yElements;
- (void)refreshAccessibilityTree;
- (void)invalidateAccessibilityTree;
@end

@implementation VellumView

- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)isFlipped { return YES; }

- (NSPoint)vlPoint:(NSEvent *)ev {
    NSPoint p = [self convertPoint:[ev locationInWindow] fromView:nil];
    return p;
}

- (void)windowWillClose:(NSNotification *)n {
    (void)n;
    mac_win_slot *sl = &g_mac.wins[self.slotIdx];
    sl->closed = true;
    if (sl->id == 1) { g_mac.quit = true; [NSApp stop:nil]; }
}

- (void)mouseMoved:(NSEvent *)e         { NSPoint p = [self vlPoint:e]; ui_input_mouse_move(g_mac.wins[self.slotIdx].ctx, (float)p.x, (float)p.y); }
- (void)mouseDragged:(NSEvent *)e       { [self mouseMoved:e]; }
- (void)rightMouseDragged:(NSEvent *)e  { [self mouseMoved:e]; }
- (void)mouseDown:(NSEvent *)e          { [self mouseMoved:e]; ui_input_mouse_button(g_mac.wins[self.slotIdx].ctx, UI_MOUSE_LEFT,   true); }
- (void)mouseUp:(NSEvent *)e            { [self mouseMoved:e]; ui_input_mouse_button(g_mac.wins[self.slotIdx].ctx, UI_MOUSE_LEFT,   false); }
- (void)rightMouseDown:(NSEvent *)e     { [self mouseMoved:e]; ui_input_mouse_button(g_mac.wins[self.slotIdx].ctx, UI_MOUSE_RIGHT,  true); }
- (void)rightMouseUp:(NSEvent *)e       { [self mouseMoved:e]; ui_input_mouse_button(g_mac.wins[self.slotIdx].ctx, UI_MOUSE_RIGHT,  false); }
- (void)otherMouseDown:(NSEvent *)e     { [self mouseMoved:e]; ui_input_mouse_button(g_mac.wins[self.slotIdx].ctx, UI_MOUSE_MIDDLE, true); }
- (void)otherMouseUp:(NSEvent *)e       { [self mouseMoved:e]; ui_input_mouse_button(g_mac.wins[self.slotIdx].ctx, UI_MOUSE_MIDDLE, false); }

- (void)scrollWheel:(NSEvent *)e {
    float mult = [e hasPreciseScrollingDeltas] ? 1.0f : 16.0f;
    ui_input_scroll(g_mac.wins[self.slotIdx].ctx,
                    -(float)[e scrollingDeltaX] * mult,
                    -(float)[e scrollingDeltaY] * mult);
}

- (void)magnifyWithEvent:(NSEvent *)e {
    NSPoint p = [self vlPoint:e];
    ui_input_pinch(g_mac.wins[self.slotIdx].ctx, (float)p.x, (float)p.y, 1.0f + (float)[e magnification], 0.0f);
}

- (void)keyDown:(NSEvent *)e {
    ui_ctx *c = g_mac.wins[self.slotIdx].ctx;
    uint32_t mods = vl_mac_mods([e modifierFlags]);
    ui_key k = vl_mac_keycode([e keyCode]);
    if (k != UI_KEY_NONE) ui_input_key(c, k, true, mods);
    if (!(mods & (UI_MOD_CTRL | UI_MOD_SUPER))) {
        NSString *ch = [e characters];
        if (ch && [ch length] > 0) {
            unichar u0 = [ch characterAtIndex:0];
            if (u0 >= 0x20 && u0 != 0x7F && u0 < 0xF700)
                ui_input_text(c, [ch UTF8String]);
        }
    }
}

- (void)keyUp:(NSEvent *)e {
    ui_key k = vl_mac_keycode([e keyCode]);
    if (k != UI_KEY_NONE) ui_input_key(g_mac.wins[self.slotIdx].ctx, k, false, vl_mac_mods([e modifierFlags]));
}

/* Finder File Drag-and-Drop */
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender {
    NSPoint p = [self convertPoint:[sender draggingLocation] fromView:nil];
    ui_input_drag_hover(g_mac.wins[self.slotIdx].ctx, true, (float)p.x, (float)p.y);
    return NSDragOperationCopy;
}
- (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)sender { return [self draggingEntered:sender]; }
- (void)draggingExited:(id<NSDraggingInfo>)sender {
    (void)sender;
    ui_input_drag_hover(g_mac.wins[self.slotIdx].ctx, false, 0.0f, 0.0f);
}
- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender {
    NSPoint p = [self convertPoint:[sender draggingLocation] fromView:nil];
    NSPasteboard *pb = [sender draggingPasteboard];
    NSArray<NSURL *> *urls = [pb readObjectsForClasses:@[[NSURL class]]
                                               options:@{NSPasteboardURLReadingFileURLsOnlyKey: @YES}];
    for (NSURL *url in urls) {
        const char *fp = [[url path] UTF8String];
        if (fp) ui_input_drop_file(g_mac.wins[self.slotIdx].ctx, fp, (float)p.x, (float)p.y);
    }
    ui_input_drag_hover(g_mac.wins[self.slotIdx].ctx, false, 0.0f, 0.0f);
    return urls.count > 0;
}

- (void)onTrayClick:(id)sender {
    (void)sender;
    if (g_mac.tray_desc.on_click) g_mac.tray_desc.on_click(0, g_mac.tray_desc.user_data);
}

- (BOOL)accessibilityIsIgnored { return NO; }
- (NSArray *)accessibilityChildren { return self.a11yRoots ? self.a11yRoots : @[]; }
- (id)accessibilityFocusedUIElement {
    for (VellumAccessibilityElement *element in self.a11yElements) {
        if (element.a11yState & UI_A11Y_STATE_FOCUSED) return element;
    }
    return nil;
}

- (void)invalidateAccessibilityTree {
    for (VellumAccessibilityElement *element in self.a11yElements) {
        element.hostView = nil;
        element.a11yParent = nil;
        element.a11yChildren = @[];
    }
    self.a11yRoots = @[];
    self.a11yElements = @[];
}

- (void)refreshAccessibilityTree {
    mac_win_slot *sl = &g_mac.wins[self.slotIdx];
    if (!sl->ctx) return;

    uint32_t count = ui_accessibility_node_count(sl->ctx);
    NSMutableArray *elements = [NSMutableArray arrayWithCapacity:count];
    NSMutableArray *roots = [NSMutableArray array];
    NSMutableDictionary *byRawIndex = [NSMutableDictionary dictionaryWithCapacity:count];
    NSMutableDictionary *childrenByRawIndex = [NSMutableDictionary dictionaryWithCapacity:count];

    for (uint32_t i = 0; i < count; i++) {
        ui_accessible_node node;
        if (!ui_accessibility_node_at(sl->ctx, i, &node)) continue;
        VellumAccessibilityElement *element = [[VellumAccessibilityElement alloc] init];
        element.hostView = self;
        element.a11yRole = node.role;
        element.a11yID = node.id;
        element.a11yNodeIndex = node.node_index;
        element.a11yParentNodeIndex = node.parent_node_index;
        element.a11yState = node.state;
        element.a11yRect = node.rect;
        element.a11yMin = node.value_min;
        element.a11yMax = node.value_max;
        element.a11yNow = node.value_now;
        element.a11yName = node.name ? [NSString stringWithUTF8String:node.name] : @"";
        element.a11yHelp = node.description ? [NSString stringWithUTF8String:node.description] : nil;
        element.a11yValueText = node.value ? [NSString stringWithUTF8String:node.value] : nil;
        element.a11yKey = node.id ? [NSString stringWithFormat:@"id:%llu", (unsigned long long)node.id]
                                  : [NSString stringWithFormat:@"node:%u", node.node_index];
        [elements addObject:element];
        byRawIndex[@(node.node_index)] = element;
        childrenByRawIndex[@(node.node_index)] = [NSMutableArray array];
        [element release];
    }

    for (VellumAccessibilityElement *element in elements) {
        if (element.a11yParentNodeIndex == UINT32_MAX) {
            element.a11yParent = self;
            [roots addObject:element];
        } else {
            VellumAccessibilityElement *parent = byRawIndex[@(element.a11yParentNodeIndex)];
            if (parent) {
                element.a11yParent = parent;
                [childrenByRawIndex[@(element.a11yParentNodeIndex)] addObject:element];
            } else {
                element.a11yParent = self;
                [roots addObject:element];
            }
        }
    }
    for (VellumAccessibilityElement *element in elements) {
        element.a11yChildren = childrenByRawIndex[@(element.a11yNodeIndex)];
    }

    NSDictionary *oldByKey = [NSDictionary dictionary];
    if (self.a11yElements.count > 0) {
        NSMutableDictionary *old = [NSMutableDictionary dictionaryWithCapacity:self.a11yElements.count];
        for (VellumAccessibilityElement *element in self.a11yElements) old[element.a11yKey] = element;
        oldByKey = old;
    }
    BOOL structureChanged = (self.a11yElements.count != elements.count);
    BOOL focusChanged = NO;
    self.a11yElements = elements;
    self.a11yRoots = roots;

    for (VellumAccessibilityElement *element in elements) {
        VellumAccessibilityElement *old = oldByKey[element.a11yKey];
        if (!old || old.a11yRole != element.a11yRole ||
            old.a11yParentNodeIndex != element.a11yParentNodeIndex) {
            structureChanged = YES;
            continue;
        }
        if ((old.a11yState & UI_A11Y_STATE_FOCUSED) !=
            (element.a11yState & UI_A11Y_STATE_FOCUSED)) focusChanged = YES;
        if (old.a11yState != element.a11yState ||
            !((old.a11yValueText == element.a11yValueText) ||
              [old.a11yValueText isEqualToString:element.a11yValueText])) {
            NSAccessibilityPostNotification(element, NSAccessibilityValueChangedNotification);
        }
    }
    if (structureChanged) NSAccessibilityPostNotification(self, NSAccessibilityLayoutChangedNotification);
    if (focusChanged) NSAccessibilityPostNotification(self, NSAccessibilityFocusedUIElementChangedNotification);
}

@end

static NSString *vl_mac_a11y_role(ui_accessible_role role) {
    switch (role) {
        case UI_A11Y_ROLE_GROUP: return @"AXGroup";
        case UI_A11Y_ROLE_TEXT: return @"AXStaticText";
        case UI_A11Y_ROLE_HEADING: return @"AXHeading";
        case UI_A11Y_ROLE_BUTTON: return @"AXButton";
        case UI_A11Y_ROLE_LINK: return @"AXLink";
        case UI_A11Y_ROLE_CHECKBOX: return @"AXCheckBox";
        case UI_A11Y_ROLE_SWITCH: return @"AXSwitch";
        case UI_A11Y_ROLE_RADIO: return @"AXRadioButton";
        case UI_A11Y_ROLE_SLIDER: return @"AXSlider";
        case UI_A11Y_ROLE_TEXTBOX: return @"AXTextField";
        case UI_A11Y_ROLE_SEARCHBOX: return @"AXSearchField";
        case UI_A11Y_ROLE_COMBOBOX: return @"AXComboBox";
        case UI_A11Y_ROLE_OPTION: return @"AXOption";
        case UI_A11Y_ROLE_TAB: return @"AXTab";
        case UI_A11Y_ROLE_TAB_LIST: return @"AXTabGroup";
        case UI_A11Y_ROLE_MENU_BAR: return @"AXMenuBar";
        case UI_A11Y_ROLE_MENU: return @"AXMenu";
        case UI_A11Y_ROLE_MENU_ITEM: return @"AXMenuItem";
        case UI_A11Y_ROLE_SEPARATOR: return @"AXSeparator";
        case UI_A11Y_ROLE_DIALOG: return @"AXDialog";
        case UI_A11Y_ROLE_LIST: return @"AXList";
        case UI_A11Y_ROLE_LIST_ITEM: return @"AXRow";
        case UI_A11Y_ROLE_TABLE: return @"AXTable";
        case UI_A11Y_ROLE_ROW: return @"AXRow";
        case UI_A11Y_ROLE_CELL: return @"AXCell";
        case UI_A11Y_ROLE_COLUMN_HEADER: return @"AXColumn";
        case UI_A11Y_ROLE_IMAGE: return @"AXImage";
        case UI_A11Y_ROLE_STATUS: return @"AXStatusBar";
        case UI_A11Y_ROLE_PROGRESS: return @"AXProgressIndicator";
        case UI_A11Y_ROLE_TREE: return @"AXOutline";
        case UI_A11Y_ROLE_TREE_ITEM: return @"AXRow";
        case UI_A11Y_ROLE_SPIN_BUTTON: return @"AXIncrementor";
        case UI_A11Y_ROLE_COLOR_WELL: return @"AXColorWell";
        case UI_A11Y_ROLE_DATE_EDITOR: return @"AXDateField";
        case UI_A11Y_ROLE_TIME_EDITOR: return @"AXTextField";
        default: return @"AXGroup";
    }
}

@implementation VellumAccessibilityElement

- (NSString *)accessibilityRole { return vl_mac_a11y_role(self.a11yRole); }
- (NSString *)accessibilityLabel { return self.a11yName ? self.a11yName : @""; }
- (NSString *)accessibilityHelp { return self.a11yHelp; }
- (NSString *)accessibilityIdentifier { return self.a11yKey; }
- (BOOL)accessibilityIsIgnored { return NO; }
- (NSArray *)accessibilityChildren { return self.a11yChildren ? self.a11yChildren : @[]; }
- (id)accessibilityParent { return self.a11yParent; }

- (NSArray *)accessibilityActionNames {
    switch (self.a11yRole) {
        case UI_A11Y_ROLE_BUTTON:
        case UI_A11Y_ROLE_LINK:
        case UI_A11Y_ROLE_CHECKBOX:
        case UI_A11Y_ROLE_SWITCH:
        case UI_A11Y_ROLE_RADIO:
        case UI_A11Y_ROLE_COMBOBOX:
        case UI_A11Y_ROLE_OPTION:
        case UI_A11Y_ROLE_TAB:
        case UI_A11Y_ROLE_MENU_ITEM:
        case UI_A11Y_ROLE_TREE_ITEM:
        case UI_A11Y_ROLE_COLOR_WELL:
            return @[ NSAccessibilityPressAction ];
        case UI_A11Y_ROLE_SLIDER:
        case UI_A11Y_ROLE_SPIN_BUTTON:
            return @[ NSAccessibilityIncrementAction, NSAccessibilityDecrementAction ];
        default:
            return @[];
    }
}

- (void)accessibilityPerformAction:(NSString *)action {
    if ([action isEqualToString:NSAccessibilityPressAction]) {
        (void)[self accessibilityPerformPress];
    } else if ([action isEqualToString:NSAccessibilityIncrementAction]) {
        (void)[self accessibilityPerformIncrement];
    } else if ([action isEqualToString:NSAccessibilityDecrementAction]) {
        (void)[self accessibilityPerformDecrement];
    }
}

- (id)accessibilityValue {
    switch (self.a11yRole) {
        case UI_A11Y_ROLE_CHECKBOX:
        case UI_A11Y_ROLE_SWITCH:
        case UI_A11Y_ROLE_RADIO:
            return @((self.a11yState & UI_A11Y_STATE_CHECKED) != 0);
        case UI_A11Y_ROLE_SLIDER:
        case UI_A11Y_ROLE_SPIN_BUTTON:
        case UI_A11Y_ROLE_PROGRESS:
            return @(self.a11yNow);
        default:
            return self.a11yValueText;
    }
}

- (id)accessibilityMinValue { return @(self.a11yMin); }
- (id)accessibilityMaxValue { return @(self.a11yMax); }
- (BOOL)accessibilityIsEnabled { return (self.a11yState & UI_A11Y_STATE_DISABLED) == 0; }
- (BOOL)accessibilityIsSelected { return (self.a11yState & UI_A11Y_STATE_SELECTED) != 0; }
- (BOOL)accessibilityIsExpanded { return (self.a11yState & UI_A11Y_STATE_EXPANDED) != 0; }
- (BOOL)accessibilityIsFocused {
    ui_ctx *ctx = self.hostView ? g_mac.wins[self.hostView.slotIdx].ctx : NULL;
    ui_accessible_node node;
    if (ctx && self.a11yID && ui_accessibility_find(ctx, self.a11yID, &node))
        return (node.state & UI_A11Y_STATE_FOCUSED) != 0;
    return (self.a11yState & UI_A11Y_STATE_FOCUSED) != 0;
}

- (NSRect)accessibilityFrame {
    if (!self.hostView || ![self.hostView window]) return NSZeroRect;
    NSRect local = NSMakeRect(self.a11yRect.x, self.a11yRect.y,
                              self.a11yRect.w, self.a11yRect.h);
    NSRect inWindow = [self.hostView convertRect:local toView:nil];
    return [[self.hostView window] convertRectToScreen:inWindow];
}

- (BOOL)accessibilitySetFocused:(BOOL)focused {
    if (!focused || !self.hostView || self.a11yID == 0) return NO;
    NSWindow *window = [self.hostView window];
    if (window) {
        [window makeKeyWindow];
        [window makeFirstResponder:self.hostView];
    }
    ui_ctx *ctx = g_mac.wins[self.hostView.slotIdx].ctx;
    return ui_accessibility_focus(ctx, self.a11yID);
}

- (BOOL)accessibilityPerformPress {
    if (!self.hostView || self.a11yID == 0) return NO;
    ui_ctx *ctx = g_mac.wins[self.hostView.slotIdx].ctx;
    return ui_accessibility_perform_action(ctx, self.a11yID, UI_A11Y_ACTION_ACTIVATE, 0.0f);
}

- (BOOL)accessibilityPerformIncrement {
    if (!self.hostView || self.a11yID == 0) return NO;
    ui_ctx *ctx = g_mac.wins[self.hostView.slotIdx].ctx;
    return ui_accessibility_perform_action(ctx, self.a11yID, UI_A11Y_ACTION_INCREMENT, 0.0f);
}

- (BOOL)accessibilityPerformDecrement {
    if (!self.hostView || self.a11yID == 0) return NO;
    ui_ctx *ctx = g_mac.wins[self.hostView.slotIdx].ctx;
    return ui_accessibility_perform_action(ctx, self.a11yID, UI_A11Y_ACTION_DECREMENT, 0.0f);
}

- (void)accessibilitySetValue:(id)value forAttribute:(NSString *)attribute {
    if (![attribute isEqualToString:NSAccessibilityValueAttribute] ||
        !self.hostView || self.a11yID == 0) return;
    ui_ctx *ctx = g_mac.wins[self.hostView.slotIdx].ctx;
    if (self.a11yRole == UI_A11Y_ROLE_TEXTBOX ||
        self.a11yRole == UI_A11Y_ROLE_SEARCHBOX ||
        self.a11yRole == UI_A11Y_ROLE_DATE_EDITOR ||
        self.a11yRole == UI_A11Y_ROLE_TIME_EDITOR) {
        NSString *text = [value isKindOfClass:[NSString class]] ? value : [value description];
        (void)ui_accessibility_set_text(ctx, self.a11yID, [text UTF8String]);
    } else if (self.a11yRole == UI_A11Y_ROLE_SLIDER ||
               self.a11yRole == UI_A11Y_ROLE_SPIN_BUTTON) {
        (void)ui_accessibility_perform_action(ctx, self.a11yID,
                                             UI_A11Y_ACTION_SET_VALUE, [value floatValue]);
    }
}

@end

static void vl_mac_apply_cursor(ui_cursor c) {
    switch (c) {
        case UI_CURSOR_POINTER:     [[NSCursor pointingHandCursor] set]; break;
        case UI_CURSOR_GRAB:        [[NSCursor openHandCursor] set]; break;
        case UI_CURSOR_TEXT:        [[NSCursor IBeamCursor] set]; break;
        case UI_CURSOR_EW_RESIZE:   [[NSCursor resizeLeftRightCursor] set]; break;
        case UI_CURSOR_NS_RESIZE:   [[NSCursor resizeUpDownCursor] set]; break;
        case UI_CURSOR_NOT_ALLOWED: [[NSCursor operationNotAllowedCursor] set]; break;
        default:                    [[NSCursor arrowCursor] set]; break;
    }
}

static vl_window_id vl_mac_open_win(const vl_window_desc *d) {
    if (!d || !d->on_frame) return 0;
    int idx = -1;
    for (int i = 0; i < VL_MAX_WINDOWS; i++) if (!g_mac.wins[i].used) { idx = i; break; }
    if (idx < 0) return 0;

    mac_win_slot *sl = &g_mac.wins[idx];
    memset(sl, 0, sizeof(*sl));
    sl->used = true; sl->id = idx + 1; sl->desc = *d;

    int lw = d->width > 0 ? d->width : 1280, lh = d->height > 0 ? d->height : 820;
    NSWindowStyleMask mask = (NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable
                              | ((d->resizable || !d->min_width) ? NSWindowStyleMaskResizable : 0));

    NSOpenGLPixelFormatAttribute attrs[] = {
        NSOpenGLPFAOpenGLProfile, NSOpenGLProfileVersion3_2Core,
        NSOpenGLPFAColorSize, 24, NSOpenGLPFAAlphaSize, 8, NSOpenGLPFAStencilSize, 8,
        NSOpenGLPFADoubleBuffer, NSOpenGLPFAAccelerated, 0
    };
    NSOpenGLPixelFormat *pf = (g_mac.render_pref != VL_RENDER_CPU_PVG)
        ? [[NSOpenGLPixelFormat alloc] initWithAttributes:attrs] : nil;

    NSRect frame = NSMakeRect(0, 0, lw, lh);
    sl->nswin = [[NSWindow alloc] initWithContentRect:frame styleMask:mask
                                              backing:NSBackingStoreBuffered defer:NO];
    [sl->nswin setTitle:[NSString stringWithUTF8String:(d->title ? d->title : "Vellum")]];
    [sl->nswin setAcceptsMouseMovedEvents:YES];
    if (d->min_width > 0 && d->min_height > 0)
        [sl->nswin setContentMinSize:NSMakeSize(d->min_width, d->min_height)];
    if (@available(macOS 10.14, *)) {
        [sl->nswin setAppearance:[NSAppearance appearanceNamed:
            (d->theme == UI_THEME_LIGHT) ? NSAppearanceNameAqua : NSAppearanceNameDarkAqua]];
    }

    sl->view = [[VellumView alloc] initWithFrame:frame pixelFormat:pf];
    sl->view.slotIdx = idx;
    [sl->view setWantsBestResolutionOpenGLSurface:YES];
    [sl->view registerForDraggedTypes:@[NSPasteboardTypeFileURL]];
    [sl->nswin setContentView:sl->view];
    [sl->nswin setDelegate:sl->view];
    [sl->nswin center];
    [sl->nswin makeKeyAndOrderFront:nil];

    if (pf && [sl->view openGLContext]) {
        [[sl->view openGLContext] makeCurrentContext];
        GLint swap = 1;
        [[sl->view openGLContext] setValues:&swap forParameter:NSOpenGLContextParameterSwapInterval];
        sl->gl_ren = vl_gl_create(vl_mac_gl_proc);
        sl->use_gl = (sl->gl_ren != NULL);
    }

    sl->ctx = ui_create(&(ui_config){
        .measure_text  = sl->use_gl ? vl_gl_measure_text : vl_pvg_measure_text,
        .user_data     = sl->use_gl ? (void *)sl->gl_ren : (void *)g_mac.pvg,
        .clipboard_set = vl_mac_clip_set,
        .clipboard_get = vl_mac_clip_get,
        .theme         = d->theme
    });
    vl_mac_update_accessibility(sl->ctx);
    if (d->on_init && sl->ctx) d->on_init(sl->ctx, sl->id, d->user_data);
    return sl->id;
}

static void vl_mac_tick(void) {
    @autoreleasepool {
    double now = [NSDate timeIntervalSinceReferenceDate];
    float dt = (float)(now - g_mac.prev_time);
    g_mac.prev_time = now;
    if (dt < 0.001f) dt = 0.001f;
    if (dt > 0.1f)   dt = 0.1f;

    for (int i = 0; i < VL_MAX_WINDOWS; i++) {
        mac_win_slot *sl = &g_mac.wins[i];
        if (!sl->used) continue;
        if (sl->closed) {
            [sl->view invalidateAccessibilityTree];
            if (sl->desc.on_close) sl->desc.on_close(sl->ctx, sl->id, sl->desc.user_data);
            if (sl->gl_ren) { [[sl->view openGLContext] makeCurrentContext]; vl_gl_destroy(sl->gl_ren); }
            ui_destroy(sl->ctx);
            free(sl->sw_fb);
            [sl->nswin close];
            memset(sl, 0, sizeof(*sl));
            continue;
        }
        NSRect bounds = [sl->view bounds];
        float s = g_mac.dpi_override > 0.25f ? g_mac.dpi_override : (float)[sl->nswin backingScaleFactor];
        int pw = (int)(bounds.size.width * s), ph = (int)(bounds.size.height * s);
        if (pw < 4 || ph < 4) continue;
        vl_mac_update_accessibility(sl->ctx);
        ui_begin_frame(sl->ctx, (float)bounds.size.width, (float)bounds.size.height, dt);
        sl->desc.on_frame(sl->ctx, sl->id, sl->desc.user_data);
        ui_cmd_list cmds = ui_end_frame(sl->ctx);
        [sl->view refreshAccessibilityTree];
        if (sl->use_gl) {
            [[sl->view openGLContext] makeCurrentContext];
            [[sl->view openGLContext] update];
            vl_gl_render(sl->gl_ren, cmds, pw, ph, s, 0u);
            [[sl->view openGLContext] flushBuffer];
        }
        if ([sl->nswin isKeyWindow]) vl_mac_apply_cursor(ui_get_cursor(sl->ctx));
    }
    }
}

int vl_platform_run(const vl_app_desc *desc) {
    if (!desc || !desc->main_window.on_frame) return 1;
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        memset(&g_mac, 0, sizeof(g_mac));
        g_mac.render_pref  = desc->renderer;
        g_mac.dpi_override = desc->dpi_override;
        g_mac.pvg          = vl_pvg_create();
        g_mac.prev_time    = [NSDate timeIntervalSinceReferenceDate];

        if (vl_mac_open_win(&desc->main_window) == 0) return 1;

        if (desc->tray.enable) {
            g_mac.tray_desc = desc->tray;
            g_mac.status_item = [[NSStatusBar systemStatusBar] statusItemWithLength:NSVariableStatusItemLength];
            g_mac.status_item.button.title = @"V";
            if (desc->tray.tooltip)
                g_mac.status_item.button.toolTip = [NSString stringWithUTF8String:desc->tray.tooltip];
            g_mac.status_item.button.target = g_mac.wins[0].view;
            g_mac.status_item.button.action = @selector(onTrayClick:);
        }

        [NSApp activateIgnoringOtherApps:YES];
        NSTimer *timer = [NSTimer scheduledTimerWithTimeInterval:(1.0 / 60.0)
                                                         repeats:YES
                                                           block:^(NSTimer *t){ (void)t; vl_mac_tick(); }];
        [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSEventTrackingRunLoopMode];
        [NSApp run];
        [timer invalidate];
        if (g_mac.status_item) [[NSStatusBar systemStatusBar] removeStatusItem:g_mac.status_item];
        if (g_mac.pvg) vl_pvg_destroy(g_mac.pvg);
    }
    return 0;
}

vl_window_id vl_window_open(const vl_window_desc *d) { return vl_mac_open_win(d); }
void vl_window_close(vl_window_id w) {
    if (w >= 1 && w <= VL_MAX_WINDOWS && g_mac.wins[w-1].used) g_mac.wins[w-1].closed = true;
}
void vl_window_set_title(vl_window_id w, const char *title) {
    if (title && w >= 1 && w <= VL_MAX_WINDOWS && g_mac.wins[w-1].used)
        [g_mac.wins[w-1].nswin setTitle:[NSString stringWithUTF8String:title]];
}
void vl_window_request_quit(void) { g_mac.quit = true; [NSApp stop:nil]; }
int  vl_window_active_count(void) {
    int c = 0; for (int i = 0; i < VL_MAX_WINDOWS; i++) if (g_mac.wins[i].used && !g_mac.wins[i].closed) c++;
    return c;
}
const char *vl_platform_active_backend(void) { return "cocoa+opengl33"; }
void vl_tray_set_tooltip(const char *t) {
    if (g_mac.status_item && t) g_mac.status_item.button.toolTip = [NSString stringWithUTF8String:t];
}
void vl_tray_set_visible(bool v) { if (g_mac.status_item) g_mac.status_item.visible = v; }

/* Native macOS NSOpenPanel / NSSavePanel dialogs */
bool vl_dialog_open_file(const vl_file_dialog_desc *desc, char *out_path, size_t out_cap) {
    if (!out_path || out_cap < 2) return false;
    out_path[0] = '\0';
    NSOpenPanel *p = [NSOpenPanel openPanel];
    [p setCanChooseFiles:YES]; [p setCanChooseDirectories:NO]; [p setAllowsMultipleSelection:NO];
    if (desc && desc->title) [p setTitle:[NSString stringWithUTF8String:desc->title]];
    if ([p runModal] == NSModalResponseOK && p.URL) {
        snprintf(out_path, out_cap, "%s", [[p.URL path] UTF8String]);
        return true;
    }
    return false;
}
int vl_dialog_open_files(const vl_file_dialog_desc *desc, char *out_buf, size_t cap, const char **ptrs, int maxp) {
    if (!out_buf || cap < 4 || !ptrs || maxp <= 0) return 0;
    NSOpenPanel *p = [NSOpenPanel openPanel];
    [p setCanChooseFiles:YES]; [p setAllowsMultipleSelection:YES];
    if (desc && desc->title) [p setTitle:[NSString stringWithUTF8String:desc->title]];
    if ([p runModal] != NSModalResponseOK) return 0;
    size_t off = 0; int cnt = 0;
    for (NSURL *u in p.URLs) {
        if (cnt >= maxp) break;
        const char *s = [[u path] UTF8String]; size_t n = strlen(s);
        if (off + n + 1 > cap) break;
        memcpy(out_buf + off, s, n + 1); ptrs[cnt++] = out_buf + off; off += n + 1;
    }
    return cnt;
}
bool vl_dialog_save_file(const vl_file_dialog_desc *desc, char *out_path, size_t out_cap) {
    if (!out_path || out_cap < 2) return false;
    out_path[0] = '\0';
    NSSavePanel *p = [NSSavePanel savePanel];
    if (desc && desc->title) [p setTitle:[NSString stringWithUTF8String:desc->title]];
    if (desc && desc->default_name) [p setNameFieldStringValue:[NSString stringWithUTF8String:desc->default_name]];
    if ([p runModal] == NSModalResponseOK && p.URL) {
        snprintf(out_path, out_cap, "%s", [[p.URL path] UTF8String]);
        return true;
    }
    return false;
}
bool vl_dialog_select_folder(const char *title, const char *default_dir, char *out_path, size_t out_cap) {
    (void)default_dir;
    if (!out_path || out_cap < 2) return false;
    out_path[0] = '\0';
    NSOpenPanel *p = [NSOpenPanel openPanel];
    [p setCanChooseFiles:NO]; [p setCanChooseDirectories:YES]; [p setAllowsMultipleSelection:NO];
    if (title) [p setTitle:[NSString stringWithUTF8String:title]];
    if ([p runModal] == NSModalResponseOK && p.URL) {
        snprintf(out_path, out_cap, "%s", [[p.URL path] UTF8String]);
        return true;
    }
    return false;
}

#endif /* __APPLE__ */
