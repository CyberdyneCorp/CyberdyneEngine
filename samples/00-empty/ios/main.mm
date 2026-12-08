// SPDX-License-Identifier: MIT
//
// samples/00-empty on iOS — the empty project M11.e's risk spike packages from a hosted runner.
//
// The desktop sample owns its loop through run_host_loop(); here UIKit owns it, so a CADisplayLink
// drives Runtime::tick() instead and nothing else changes: the same runtime, started against the iOS
// Platform and DisplayServer, ticks a fixed number of frames, shuts down, and prints one line that
// tools/ship/package_ios.py reads back from the simulator. The line is the report; the exit is the
// proof that shutdown completed.
//
//   CY_IOS_EMPTY_READY display=ios-uikit platform=ios window=1 trace=<path>
//   CY_IOS_EMPTY_DONE frames=120 ticks=<n> trace_bytes=<n> exit=0

#import <QuartzCore/CAMetalLayer.h>
#import <UIKit/UIKit.h>

#include <cy/platform/ios_display_server.h>
#include <cy/platform/ios_platform.h>
#include <cy/runtime/runtime.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {

constexpr cy::u64 kFrames = 120;

void report_failure(const char* operation, const cy::Error& error) {
    std::fprintf(stderr, "CY_IOS_EMPTY_ERROR operation=%s code=%s message=%s\n", operation,
                 cy::error_code_name(error.code), error.message);
    std::fflush(stderr);
}

// The trace goes where the sandbox lets an application write, which is the first filesystem claim
// the port makes on a real target. An empty path means no trace rather than a failed start.
const char* trace_path(const cy::IosPlatform& platform, char* buffer, cy::usize capacity) {
    char directory[768];
    const auto written = platform.user_data_directory(directory, sizeof(directory));
    if (!written) {
        return nullptr;
    }
    std::snprintf(buffer, capacity, "%s00-empty.cytrace", directory);
    return buffer;
}

}  // namespace

// The view's layer is a CAMetalLayer because IosDisplayServer requires one. Creating the layer needs
// no Metal device, so the sample starts on a runner whose simulator has no GPU.
@interface CyberdyneEmptyView : UIView
@end

@implementation CyberdyneEmptyView
+ (Class)layerClass {
    return CAMetalLayer.class;
}
@end

@interface CyberdyneEmptyViewController : UIViewController
@end

@implementation CyberdyneEmptyViewController {
    cy::IosPlatform _platform;
    cy::IosDisplayServer _display;
    cy::Runtime _runtime;
    CADisplayLink* _displayLink;
    cy::u64 _frames;
    char _trace[1024];
}

- (void)loadView {
    self.view = [[CyberdyneEmptyView alloc] initWithFrame:UIScreen.mainScreen.bounds];
    self.view.backgroundColor = UIColor.blackColor;
}

- (BOOL)startEngine {
    const CGFloat scale = UIScreen.mainScreen.nativeScale;
    const CGSize size = self.view.bounds.size;
    const cy::Extent pixels{static_cast<cy::i32>(std::lround(size.width * scale)),
                            static_cast<cy::i32>(std::lround(size.height * scale))};
    const cy::Status shown = _display.initialise(
        (__bridge void*)self.view, (__bridge void*)self.view.layer, pixels,
        static_cast<cy::f32>(scale), static_cast<cy::f32>(UIScreen.mainScreen.maximumFramesPerSecond));
    if (!shown) {
        report_failure("display", shown.error());
        return NO;
    }

    cy::RuntimeConfig config;
    config.platform = &_platform;
    config.display = &_display;
    config.window.mode = cy::WindowMode::Fullscreen;
    config.build_identity = "cyberdyne m11e sample 00-empty ios";
    // IosPlatform refuses to install one: iOS owns native crash capture for application bundles.
    config.install_crash_handler = false;
    config.trace_path = trace_path(_platform, _trace, sizeof(_trace));
    const cy::Status started = _runtime.startup(config);
    if (!started) {
        report_failure("runtime startup", started.error());
        return NO;
    }
    std::printf("CY_IOS_EMPTY_READY display=%.*s platform=%.*s window=%llu trace=%s\n",
                static_cast<int>(_display.name().size()), _display.name().data(),
                static_cast<int>(_platform.name().size()), _platform.name().data(),
                static_cast<unsigned long long>(_runtime.main_window()),
                config.trace_path != nullptr ? config.trace_path : "none");
    std::fflush(stdout);
    return YES;
}

- (void)viewDidAppear:(BOOL)animated {
    [super viewDidAppear:animated];
    if (_displayLink != nil) {
        return;
    }
    if (![self startEngine]) {
        std::exit(1);
    }
    _displayLink = [CADisplayLink displayLinkWithTarget:self selector:@selector(tick:)];
    [_displayLink addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}

- (void)tick:(CADisplayLink*)link {
    (void)link;
    if (const cy::Status ticked = _runtime.tick(); !ticked) {
        report_failure("tick", ticked.error());
        std::exit(1);
    }
    if (++_frames < kFrames) {
        return;
    }
    [_displayLink invalidate];
    const cy::u64 ticks = _runtime.frame().total_ticks;
    _runtime.shutdown();
    _display.shutdown();
    // The trace is closed by shutdown, so its size is what a reader of the sandbox would find.
    NSDictionary* trace = [NSFileManager.defaultManager
        attributesOfItemAtPath:[NSString stringWithUTF8String:_trace]
                         error:nil];
    std::printf("CY_IOS_EMPTY_DONE frames=%llu ticks=%llu trace_bytes=%llu exit=0\n",
                static_cast<unsigned long long>(_frames), static_cast<unsigned long long>(ticks),
                trace != nil ? trace.fileSize : 0ULL);
    std::fflush(stdout);
    std::exit(0);
}
@end

@interface CyberdyneEmptySceneDelegate : UIResponder <UIWindowSceneDelegate>
@property(nonatomic, strong) UIWindow* window;
@end

@implementation CyberdyneEmptySceneDelegate
- (void)scene:(UIScene*)scene
    willConnectToSession:(UISceneSession*)session
                 options:(UISceneConnectionOptions*)connectionOptions {
    (void)session;
    (void)connectionOptions;
    self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene*)scene];
    self.window.rootViewController = [CyberdyneEmptyViewController new];
    [self.window makeKeyAndVisible];
}
@end

@interface CyberdyneEmptyAppDelegate : UIResponder <UIApplicationDelegate>
@end

@implementation CyberdyneEmptyAppDelegate
- (BOOL)application:(UIApplication*)application
    didFinishLaunchingWithOptions:(NSDictionary*)options {
    (void)application;
    (void)options;
    return YES;
}
- (UISceneConfiguration*)application:(UIApplication*)application
    configurationForConnectingSceneSession:(UISceneSession*)session
                                   options:(UISceneConnectionOptions*)connectionOptions {
    (void)application;
    (void)session;
    (void)connectionOptions;
    return [[UISceneConfiguration alloc] initWithName:@"Default Configuration"
                                          sessionRole:UIWindowSceneSessionRoleApplication];
}
@end

int main(int argc, char** argv) {
    @autoreleasepool {
        return UIApplicationMain(argc, argv, nil, NSStringFromClass(CyberdyneEmptyAppDelegate.class));
    }
}
