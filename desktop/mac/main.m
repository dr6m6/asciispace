#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#import <ServiceManagement/ServiceManagement.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wall.h"

static void preferences(WallSettings *settings, BOOL save) {
    NSUserDefaults *prefs = NSUserDefaults.standardUserDefaults;
    const struct { const char *key; int *field; } fields[] = {
        {"shape", &settings->shape}, {"coat", &settings->coat},
        {"scale", &settings->scale}, {"speed", &settings->speed},
        {"tracks", &settings->tracks}, {"interact", &settings->interact}
    };
    for (size_t i = 0; i < sizeof fields / sizeof *fields; i++) {
        NSString *key = @(fields[i].key);
        if (save) [prefs setInteger:*fields[i].field forKey:key];
        else if ([prefs objectForKey:key]) *fields[i].field = (int)[prefs integerForKey:key];
    }
    if (!save) wall_validate(settings);
}

// Panels stay below Finder icons and never take clicks. Only sample a gesture
// while Option is held. Ask for the hit window's layer, never an image of it.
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

@interface App : NSObject <NSApplicationDelegate, NSMenuDelegate>
@property(nonatomic) BOOL smoke;
@end

@implementation App {
    WallSettings _settings;
    NSStatusItem *_status;
    NSArray<Wallpaper *> *_displays;
    NSTimer *_timer;
}

- (void)selectItem:(NSMenuItem *)sender {
    wall_select(&_settings, (int)sender.tag);
    preferences(&_settings, YES);
}

- (void)toggleLogin:(id)sender API_AVAILABLE(macos(13.0)) {
    SMAppService *service = SMAppService.mainAppService;
    NSError *error = nil;
    if (service.status == SMAppServiceStatusEnabled) [service unregisterAndReturnError:&error];
    else if (service.status != SMAppServiceStatusRequiresApproval) [service registerAndReturnError:&error];
    if (error) [[NSAlert alertWithError:error] runModal];
    else if (service.status == SMAppServiceStatusRequiresApproval) [SMAppService openSystemSettingsLoginItems];
}

- (void)menuNeedsUpdate:(NSMenu *)menu {
    [menu removeAllItems];
    menu.autoenablesItems = NO;
    NSMutableDictionary<NSString *, NSMenu *> *groups = [NSMutableDictionary dictionary];
    for (int i = 0; i < wall_items(); i++) {
        WallItem option = wall_item(&_settings, i);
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
    if (wall_interactive(&_settings)) {
        [menu addItem:NSMenuItem.separatorItem];
        [menu addItemWithTitle:@"Hold ⌥ to guide" action:NULL keyEquivalent:@""].enabled = NO;
        [menu addItemWithTitle:@"Hold ⇧⌥ and stroke to pet" action:NULL keyEquivalent:@""].enabled = NO;
    }
    [menu addItem:NSMenuItem.separatorItem];
    if (@available(macOS 13.0, *)) {
        NSMenuItem *item = [menu addItemWithTitle:@"Start at login" action:@selector(toggleLogin:) keyEquivalent:@""];
        item.target = self;
        SMAppServiceStatus status = SMAppService.mainAppService.status;
        if (status == SMAppServiceStatusEnabled) item.state = NSControlStateValueOn;
        if (status == SMAppServiceStatusRequiresApproval) item.title = @"Allow login in System Settings…";
    }
    [menu addItemWithTitle:@"Quit asciispace" action:@selector(terminate:) keyEquivalent:@"q"].target = NSApp;
}

- (void)tick:(NSTimer *)timer {
    NSPoint location = NSZeroPoint;
    BOOL guide = NO, pet = NO;
    if (!_smoke && wall_interactive(&_settings)) {
        NSEventModifierFlags keys = NSEvent.modifierFlags;
        if ((keys & NSEventModifierFlagOption) && !(keys & (NSEventModifierFlagControl | NSEventModifierFlagCommand))
            && !NSEvent.pressedMouseButtons) {
            location = NSEvent.mouseLocation;
            if (desktopAt(location)) {
                pet = (keys & NSEventModifierFlagShift) != 0;
                guide = !pet;
            }
        }
    }
    for (Wallpaper *display in _displays) {
        NSRect rect = display.frame;
        if ((guide || pet) && NSPointInRect(location, rect)) {
            wall_pointer(display.wall, (location.x - NSMinX(rect)) / NSWidth(rect),
                         (NSMaxY(rect) - location.y) / NSHeight(rect), pet, guide);
        } else wall_leave(display.wall);
        @autoreleasepool { [display render:&_settings]; }
    }
}

- (void)rebuildDisplays {
    NSMutableArray *next = [NSMutableArray array];
    for (NSScreen *screen in NSScreen.screens) {
        Wallpaper *panel = [[Wallpaper alloc] initForScreen:screen settings:&_settings];
        if (panel) [next addObject:panel];
        else NSLog(@"Could not create wallpaper for %@", screen.localizedName);
    }
    for (Wallpaper *display in _displays) [display close];
    _displays = next;
}

- (void)applicationDidChangeScreenParameters:(NSNotification *)note {
    if (_status) [self rebuildDisplays];
}

- (void)screensSleeping:(NSNotification *)note {
    _timer.fireDate = NSDate.distantFuture;
    for (Wallpaper *display in _displays) wall_leave(display.wall);
}

- (void)screensAwake:(NSNotification *)note {
    _timer.fireDate = NSDate.date;
}

- (void)applicationDidFinishLaunching:(NSNotification *)note {
    _settings = wall_defaults();
    if (!_smoke) preferences(&_settings, NO);
    _status = [NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
    _status.button.image = [NSImage imageWithSystemSymbolName:@"sparkles" accessibilityDescription:@"asciispace"];
    _status.button.toolTip = @"asciispace";
    _status.menu = [[NSMenu alloc] initWithTitle:@"asciispace"];
    _status.menu.delegate = self;
    [self menuNeedsUpdate:_status.menu];
    [self rebuildDisplays];

    NSNotificationCenter *events = NSWorkspace.sharedWorkspace.notificationCenter;
    [events addObserver:self selector:@selector(screensSleeping:) name:NSWorkspaceScreensDidSleepNotification object:nil];
    [events addObserver:self selector:@selector(screensAwake:) name:NSWorkspaceScreensDidWakeNotification object:nil];
    _timer = [NSTimer timerWithTimeInterval:1.0/30 target:self selector:@selector(tick:) userInfo:nil repeats:YES];
    [NSRunLoop.mainRunLoop addTimer:_timer forMode:NSRunLoopCommonModes];
    if (_smoke) {
        // Cover one test point with an ordinary window. A gesture over it
        // must never reach the pet, even though the wallpaper is visible.
        NSRect screen = NSScreen.mainScreen.frame;
        NSPoint middle = NSMakePoint(NSMidX(screen), NSMidY(screen));
        NSPanel *cover = [[NSPanel alloc] initWithContentRect:NSMakeRect(middle.x-24, middle.y-24, 48, 48)
            styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
        cover.releasedWhenClosed = NO;
        cover.hidesOnDeactivate = NO;
        [cover orderFrontRegardless];
        [NSTimer scheduledTimerWithTimeInterval:1 repeats:NO block:^(NSTimer *timer) {
            (void)timer;
            BOOL ok = self->_displays.count && self->_displays.count == NSScreen.screens.count &&
                      self->_status.menu.numberOfItems > 1 && cover.visible && !desktopAt(middle);
            int exposed = 0;
            for (Wallpaper *panel in self->_displays) {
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
            [cover close];
            // A local build may have a full-screen editor in front of it.
            printf("macOS desktop hit test: %d exposed points\n", exposed);
            if (getenv("GITHUB_ACTIONS") && !exposed) ok = NO;
            if (!ok) {
                fprintf(stderr, "macOS display or menu smoke check failed\n");
                exit(1);
            }
            puts("ok: macOS menu, wallpaper panels and animation");
            [NSApp terminate:nil];
        }];
    }
}

- (void)applicationWillTerminate:(NSNotification *)note {
    [_timer invalidate];
    for (Wallpaper *display in _displays) [display close];
    [NSStatusBar.systemStatusBar removeStatusItem:_status];
}
@end

int main(int argc, char **argv) {
    @autoreleasepool {
        NSApplication *app = NSApplication.sharedApplication;
        [app setActivationPolicy:NSApplicationActivationPolicyAccessory];
        __attribute__((objc_precise_lifetime)) App *delegate = [App new];
        delegate.smoke = argc == 2 && !strcmp(argv[1], "--smoke");
        app.delegate = delegate;
        [app run];
    }
    return 0;
}
