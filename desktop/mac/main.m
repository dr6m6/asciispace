#import <Cocoa/Cocoa.h>
#import <CoreServices/CoreServices.h>
#import <QuartzCore/QuartzCore.h>
#import <ServiceManagement/ServiceManagement.h>
#include <stdio.h>
#include <stdlib.h>
#include "host.h"

WallSettings host_preferences(void) {
    WallSettings previous = wall_defaults();
    NSUserDefaults *prefs = NSUserDefaults.standardUserDefaults;
    const struct { const char *key; int *field; } fields[] = {
        {"shape", &previous.shape}, {"coat", &previous.coat},
        {"scale", &previous.scale}, {"speed", &previous.speed},
        {"tracks", &previous.tracks}, {"interact", &previous.interact}
    };
    for (size_t i = 0; i < sizeof fields / sizeof *fields; i++) {
        NSString *key = @(fields[i].key);
        if ([prefs objectForKey:key]) *fields[i].field = (int)[prefs integerForKey:key];
    }
    wall_validate(&previous);
    return previous;
}

// Panels stay below Finder icons and never take clicks. Ask for the hit
// window's layer, never an image of it.
static BOOL desktopAt(NSPoint location) {
    NSInteger number = [NSWindow windowNumberAtPoint:location belowWindowWithWindowNumber:0];
    if (number <= 0) return YES;
    NSArray *info = CFBridgingRelease(CGWindowListCopyWindowInfo(
        kCGWindowListOptionIncludingWindow, (CGWindowID)number));
    NSNumber *level = [info.firstObject objectForKey:(__bridge NSString *)kCGWindowLayer];
    return level && level.integerValue <= CGWindowLevelForKey(kCGDesktopIconWindowLevelKey);
}

@interface Wallpaper : NSPanel
@property(nonatomic, readonly) Wall *wall;
@property(nonatomic, readonly) NSUInteger frames;
- (instancetype)initForScreen:(NSScreen *)screen settings:(const WallSettings *)settings;
- (void)render:(const WallSettings *)settings;
@end

@implementation Wallpaper
- (instancetype)initForScreen:(NSScreen *)screen settings:(const WallSettings *)settings {
    self = [super initWithContentRect:screen.frame
                           styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
                             backing:NSBackingStoreBuffered defer:NO];
    if (!self) return nil;
    NSRect pixels = [screen convertRectToBacking:screen.frame];
    _wall = wall_create((int)NSWidth(pixels), (int)NSHeight(pixels));
    if (!_wall) return nil;

    self.releasedWhenClosed = NO;
    self.hidesOnDeactivate = NO;
    self.hasShadow = NO;
    self.ignoresMouseEvents = YES;
    self.level = CGWindowLevelForKey(kCGDesktopIconWindowLevelKey) - 1;
    self.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces |
        NSWindowCollectionBehaviorStationary | NSWindowCollectionBehaviorIgnoresCycle;
    [self setFrame:screen.frame display:NO];
    // Explicit layer hosting keeps the previous frame visible across redraws.
    NSView *view = [[NSView alloc] initWithFrame:self.contentView.bounds];
    view.layer = [CALayer layer];
    view.layer.frame = view.bounds;
    view.wantsLayer = YES;
    self.contentView = view;
    [self render:settings];
    if (!_frames) return nil;
    [self orderFrontRegardless];
    return self;
}

- (void)dealloc {
    if (_wall) wall_free(_wall);
}

- (void)render:(const WallSettings *)settings {
    if (!wall_draw(_wall, settings)) return;
    size_t width = wall_width(_wall), height = wall_height(_wall);
    // Core Animation can retain the image past the next in-place render.
    NSData *image = [NSData dataWithBytes:wall_pixels(_wall) length:width * height * 4];
    CGDataProviderRef data = CGDataProviderCreateWithCFData((__bridge CFDataRef)image);
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGImageRef frame = CGImageCreate(width, height, 8, 32, width * 4, space,
        kCGBitmapByteOrder32Little | (CGBitmapInfo)kCGImageAlphaNoneSkipFirst, data, NULL, false,
        kCGRenderingIntentDefault);
    CGColorSpaceRelease(space);
    CGDataProviderRelease(data);
    if (!frame) return;
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    self.contentView.layer.contents = (__bridge id)frame;
    [CATransaction commit];
    CGImageRelease(frame);
    _frames++;
}
@end

@interface ASHost : NSObject <NSMenuDelegate>
@property(nonatomic) BOOL smoke;
- (BOOL)start;
- (void)finish;
- (BOOL)wallpaper:(BOOL)enabled;
- (BOOL)check;
@end

static ASHost *host;
static BOOL launchAtLogin;

@implementation ASHost {
    NSStatusItem *_status;
    NSArray<Wallpaper *> *_displays;
    NSPanel *_cover;
    NSTimer *_timer;
    NSInteger _refresh, _rate;
    BOOL _sleeping;
}

// Qt owns the application delegate. Capture the launch event while AppKit
// dispatches it, before the studio starts in the first Qt event loop turn.
+ (void)load {
    @autoreleasepool {
        [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(launched:)
            name:NSApplicationDidFinishLaunchingNotification object:nil];
    }
}

+ (void)launched:(NSNotification *)note {
    NSAppleEventDescriptor *event = NSAppleEventManager.sharedAppleEventManager.currentAppleEvent;
    launchAtLogin = event.eventID == kAEOpenApplication &&
        [event paramDescriptorForKeyword:keyAEPropData].enumCodeValue == keyAELaunchedAsLogInItem;
    [NSNotificationCenter.defaultCenter removeObserver:self name:note.name object:nil];
}

- (void)open:(id)sender {
    if (@available(macOS 14.0, *)) [NSApp activate];
    else [NSApp activateIgnoringOtherApps:YES];
    studio_open();
}

- (void)reopen:(NSAppleEventDescriptor *)event reply:(NSAppleEventDescriptor *)reply {
    [self open:nil];
}

- (void)updates:(id)sender {
    if (@available(macOS 14.0, *)) [NSApp activate];
    else [NSApp activateIgnoringOtherApps:YES];
    studio_updates();
}
- (void)toggle:(id)sender { studio_toggle(); }
- (void)selectItem:(NSMenuItem *)sender { studio_select((int)sender.tag); }
- (void)toggleLogin:(id)sender { studio_login(); }
- (void)quit:(id)sender { studio_quit(); }

- (void)menuNeedsUpdate:(NSMenu *)menu {
    const WallSettings *settings = studio_settings();
    [menu removeAllItems];
    menu.autoenablesItems = NO;
    [menu addItemWithTitle:@"Open studio" action:@selector(open:) keyEquivalent:@""].target = self;
    NSMenuItem *toggle = [menu addItemWithTitle:@"Wallpaper" action:@selector(toggle:) keyEquivalent:@""];
    toggle.target = self;
    toggle.state = studio_enabled() ? NSControlStateValueOn : NSControlStateValueOff;
    [menu addItem:NSMenuItem.separatorItem];
    NSMutableDictionary<NSString *, NSMenu *> *groups = [NSMutableDictionary dictionary];
    for (int i = 0; i < wall_items(); i++) {
        WallItem option = wall_item(settings, i);
        NSMenu *section = menu;
        if (option.group) {
            NSString *title = @(option.group);
            section = groups[title];
            if (!section) {
                section = [[NSMenu alloc] initWithTitle:title];
                section.autoenablesItems = NO;
                groups[title] = section;
                [menu addItemWithTitle:title action:NULL keyEquivalent:@""].submenu = section;
            }
        }
        NSMenuItem *item = [section addItemWithTitle:@(option.label) action:@selector(selectItem:) keyEquivalent:@""];
        item.tag = i;
        item.target = self;
        item.state = option.checked ? NSControlStateValueOn : NSControlStateValueOff;
        item.enabled = option.enabled;
    }
    if (studio_enabled() && wall_interactive(settings)) {
        [menu addItem:NSMenuItem.separatorItem];
        if (wall_nature(settings)) {
            [menu addItemWithTitle:@"Sweep sideways to stir the wind" action:NULL keyEquivalent:@""].enabled = NO;
        } else {
            [menu addItemWithTitle:@"Hold ⌥ to guide" action:NULL keyEquivalent:@""].enabled = NO;
            [menu addItemWithTitle:@"Hold ⇧⌥ and stroke to pet" action:NULL keyEquivalent:@""].enabled = NO;
        }
    }
    [menu addItem:NSMenuItem.separatorItem];
    NSMenuItem *login = [menu addItemWithTitle:@"Start at login" action:@selector(toggleLogin:) keyEquivalent:@""];
    login.target = self;
    if (!_smoke) {
        SMAppServiceStatus status = SMAppService.mainAppService.status;
        if (status == SMAppServiceStatusEnabled) login.state = NSControlStateValueOn;
        if (status == SMAppServiceStatusRequiresApproval) login.title = @"Allow login in System Settings…";
    }
    [menu addItemWithTitle:@"Check for updates…" action:@selector(updates:) keyEquivalent:@""].target = self;
    [menu addItemWithTitle:@"Quit asciispace" action:@selector(quit:) keyEquivalent:@"q"].target = self;
}

- (void)updateTimer {
    // The renderer skips unneeded frames. Keep gesture sampling responsive
    // even if the user requests a low animation rate.
    NSInteger rate = 0;
    if (!_sleeping && _displays.count) {
        const WallSettings *settings = studio_settings();
        rate = MAX(wall_interactive(settings) ? 30 : 5, MIN(settings->fps, _refresh));
        if (settings->pause) rate = 5;
    }
    if (rate == _rate) return;
    [_timer invalidate];
    _timer = nil;
    _rate = rate;
    if (!rate) return;
    _timer = [NSTimer timerWithTimeInterval:1.0/rate target:self selector:@selector(tick:) userInfo:nil repeats:YES];
    [NSRunLoop.mainRunLoop addTimer:_timer forMode:NSRunLoopCommonModes];
}

- (void)tick:(NSTimer *)timer {
    [self updateTimer];
    const WallSettings *settings = studio_settings();
    NSPoint location = NSZeroPoint;
    BOOL guide = NO, pet = NO, wind = NO;
    if (!_smoke && wall_interactive(settings)) {
        NSEventModifierFlags keys = NSEvent.modifierFlags;
        if ((wall_nature(settings) || (keys & NSEventModifierFlagOption)) && !(keys & (NSEventModifierFlagControl | NSEventModifierFlagCommand))
            && !NSEvent.pressedMouseButtons) {
            location = NSEvent.mouseLocation;
            if (desktopAt(location)) {
                wind = wall_nature(settings);
                pet = !wind && (keys & NSEventModifierFlagShift) != 0;
                guide = !wind && !pet;
            }
        }
    }
    for (Wallpaper *display in _displays) {
        NSRect rect = display.frame;
        if ((guide || pet || wind) && NSPointInRect(location, rect)) {
            wall_pointer(display.wall, (location.x - NSMinX(rect)) / NSWidth(rect),
                         (NSMaxY(rect) - location.y) / NSHeight(rect), pet, guide);
        } else wall_leave(display.wall);
        @autoreleasepool { [display render:settings]; }
    }
}

- (BOOL)rebuildDisplays {
    NSMutableArray *next = [NSMutableArray array];
    NSInteger refresh = 0;
    for (NSScreen *screen in NSScreen.screens) {
        Wallpaper *panel = [[Wallpaper alloc] initForScreen:screen settings:studio_settings()];
        if (!panel) {
            for (Wallpaper *display in next) [display close];
            return NO;
        }
        [next addObject:panel];
        refresh = MAX(refresh, screen.maximumFramesPerSecond);
    }
    for (Wallpaper *display in _displays) [display close];
    _displays = next;
    _refresh = refresh > 0 ? MIN(120, refresh) : 60;
    [self updateTimer];
    return YES;
}

- (BOOL)wallpaper:(BOOL)enabled {
    if (!enabled) {
        [_cover close];
        _cover = nil;
        for (Wallpaper *display in _displays) [display close];
        _displays = nil;
        [self updateTimer];
        return YES;
    }
    if (_displays) return YES;
    if (![self rebuildDisplays]) return NO;
    if (_smoke) {
        // Leave an ordinary window over one desktop point during the test.
        NSRect screen = NSScreen.mainScreen.frame;
        NSRect bounds = NSMakeRect(NSMidX(screen)-24, NSMidY(screen)-24, 48, 48);
        _cover = [[NSPanel alloc] initWithContentRect:bounds styleMask:NSWindowStyleMaskBorderless
                                            backing:NSBackingStoreBuffered defer:NO];
        _cover.releasedWhenClosed = NO;
        _cover.hidesOnDeactivate = NO;
        [_cover orderFrontRegardless];
    }
    return YES;
}

- (void)screensChanged:(NSNotification *)note {
    if (_displays && ![self rebuildDisplays]) studio_error("Could not update the wallpaper for these displays.");
}

- (void)screensSleeping:(NSNotification *)note {
    _sleeping = YES;
    [self updateTimer];
    for (Wallpaper *display in _displays) wall_leave(display.wall);
}

- (void)screensAwake:(NSNotification *)note {
    _sleeping = NO;
    [self updateTimer];
}

- (BOOL)start {
    _status = [NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
    if (!_status.button) return NO;
    _status.button.image = [NSImage imageWithSystemSymbolName:@"sparkles" accessibilityDescription:@"asciispace"];
    _status.button.toolTip = @"asciispace";
    _status.menu = [[NSMenu alloc] initWithTitle:@"asciispace"];
    _status.menu.delegate = self;
    [self menuNeedsUpdate:_status.menu];
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(screensChanged:)
        name:NSApplicationDidChangeScreenParametersNotification object:nil];
    NSNotificationCenter *events = NSWorkspace.sharedWorkspace.notificationCenter;
    [events addObserver:self selector:@selector(screensSleeping:) name:NSWorkspaceScreensDidSleepNotification object:nil];
    [events addObserver:self selector:@selector(screensAwake:) name:NSWorkspaceScreensDidWakeNotification object:nil];
    [NSAppleEventManager.sharedAppleEventManager setEventHandler:self andSelector:@selector(reopen:reply:)
        forEventClass:kCoreEventClass andEventID:kAEReopenApplication];
    return YES;
}

- (BOOL)check {
    [self menuNeedsUpdate:_status.menu];
    NSRect rect = _cover.frame;
    BOOL ok = _displays.count && _displays.count == NSScreen.screens.count &&
        [_status.menu itemAtIndex:0].action == @selector(open:) &&
        [_status.menu itemAtIndex:1].state == NSControlStateValueOn &&
        _cover.visible && !desktopAt(NSMakePoint(NSMidX(rect), NSMidY(rect)));
    int exposed = 0;
    for (Wallpaper *panel in _displays) {
        CALayer *layer = panel.contentView.layer;
        ok &= panel.visible && panel.ignoresMouseEvents && panel.frames > 1 &&
              panel.level > CGWindowLevelForKey(kCGDesktopWindowLevelKey) &&
              panel.level < CGWindowLevelForKey(kCGDesktopIconWindowLevelKey) &&
              layer.contents && !CGRectIsEmpty(layer.bounds);
        NSRect r = panel.frame;
        for (int i = 1; i < 6; i++) for (int j = 1; j < 6; j++) {
            NSPoint p = NSMakePoint(NSMinX(r) + i*NSWidth(r)/6, NSMinY(r) + j*NSHeight(r)/6);
            exposed += desktopAt(p);
        }
    }
    printf("macOS desktop hit test: %d exposed points\n", exposed);
    if (getenv("GITHUB_ACTIONS") && !exposed) ok = NO;
    return ok;
}

- (void)finish {
    [NSNotificationCenter.defaultCenter removeObserver:self];
    [NSWorkspace.sharedWorkspace.notificationCenter removeObserver:self];
    [NSAppleEventManager.sharedAppleEventManager removeEventHandlerForEventClass:kCoreEventClass
                                                                    andEventID:kAEReopenApplication];
    [self wallpaper:NO];
    if (_status) [NSStatusBar.systemStatusBar removeStatusItem:_status];
}
@end

int host_start(int smoke) {
    if (host) return 0;
    NSRunningApplication *current = NSRunningApplication.currentApplication;
    if (!smoke && current.bundleIdentifier) {
        for (NSRunningApplication *other in
             [NSRunningApplication runningApplicationsWithBundleIdentifier:current.bundleIdentifier]) {
            if (other.processIdentifier == current.processIdentifier || other.terminated) continue;
            [other activateWithOptions:NSApplicationActivateAllWindows];
            return 0;
        }
    }
    host = [ASHost new];
    host.smoke = smoke;
    if ([host start]) return 1;
    host_finish();
    return -1;
}

int host_at_login(void) { return launchAtLogin; }
int host_wallpaper(int enabled) { return [host wallpaper:enabled != 0]; }
int host_check(void) { return host.smoke && [host check]; }

int host_autostart(int set) {
    if (host.smoke) return 0;
    SMAppService *service = SMAppService.mainAppService;
    if (set > 0 && service.status == SMAppServiceStatusNotRegistered) {
        if (![service registerAndReturnError:NULL]) return -1;
    } else if (set == 0 && (service.status == SMAppServiceStatusEnabled ||
                           service.status == SMAppServiceStatusRequiresApproval)) {
        if (![service unregisterAndReturnError:NULL]) return -1;
    }
    if (set > 0 && service.status == SMAppServiceStatusRequiresApproval)
        [SMAppService openSystemSettingsLoginItems];
    if (service.status == SMAppServiceStatusEnabled) return 1;
    return service.status == SMAppServiceStatusNotRegistered ||
        service.status == SMAppServiceStatusRequiresApproval ? 0 : -1;
}

void host_finish(void) {
    [host finish];
    host = nil;
}
