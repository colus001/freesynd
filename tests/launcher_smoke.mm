#import <Cocoa/Cocoa.h>
#include "app.h"
#include "installation.h"
#include "utils/configfile.h"

// Use a timer inside the modal loop, so no Accessibility permission or
// operating-system synthetic keyboard/mouse events are needed.
int launcherSmoke(const char *ini, const char *operation) {
    @autoreleasepool {
        ConfigFile conf(ini);
        File::setOurDataPath(conf.read<std::string>("freesynd_data_dir") + "/");
        std::string action(operation);
        if (action == "scan") {
            auto game = opensynd::inspectInstallation(conf.read<std::string>("data_dir"));
            for (const auto *c : {&game.base, &game.revolt})
                std::cout << (c->ready() ? c->check.edition : "Unavailable:" + c->check.filename)
                          << std::endl;
            return 0;
        }
        __block bool clicked = false;
        NSString *title = action == "revolt" ? @"American Revolt" : @"Syndicate";
        BOOL cancel = action == "cancel" || action == "retry";
        NSTimer *timer = [NSTimer timerWithTimeInterval:0.15 repeats:YES block:^(NSTimer *timer) {
            NSWindow *window = NSApp.modalWindow;
            if (!window || clicked) return;
            for (NSView *view in window.contentView.subviews) {
                if (![view isKindOfClass:NSButton.class]) continue;
                NSButton *button = (NSButton *)view;
                assert(button.focusRingType == NSFocusRingTypeNone);
                if (cancel ? button.tag != 10 : ![button.title isEqual:title]) continue;
                if (cancel)
                    assert(([window.contentView viewWithTag:12] != nil) == (action == "retry"));
                if (getenv("OPENSYND_PREVIEW")) {
                    NSView *content = window.contentView;
                    NSBitmapImageRep *rep = [content bitmapImageRepForCachingDisplayInRect:content.bounds];
                    [content cacheDisplayInRect:content.bounds toBitmapImageRep:rep];
                    [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
                        writeToFile:[NSString stringWithUTF8String:getenv("OPENSYND_PREVIEW")] atomically:YES];
                }
                clicked = true;
                [button performClick:nil];
                return;
            }
        }];
        [NSRunLoop.currentRunLoop addTimer:timer forMode:NSModalPanelRunLoopMode];
        App app(true);
        bool initialized = app.initialize(ini, true);
        [timer invalidate];
        assert(initialized == !cancel);
        assert(clicked == (action != "direct"));
        if (initialized) {
            assert(File::isRevolt() == (action == "revolt"));
            NSMenu *menu = NSApp.mainMenu.itemArray.firstObject.submenu;
            bool found = false;
            for (NSMenuItem *item in menu.itemArray)
                if (item.action == @selector(changeFolder:)) found = true;
            assert(found);
        }
        app.destroy();
        return 0;
    }
}
