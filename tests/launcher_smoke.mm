#import <Cocoa/Cocoa.h>
#include "app.h"
#include "installation.h"
#include "utils/configfile.h"
#include <SDL_syswm.h>
#include "smoke_check.h"

void syncMacGameWindow(SDL_Window *window);
void checkMacFullscreen(SDL_Window *window) {
    SDL_SysWMinfo info{};
    SDL_VERSION(&info.version);
    assert(SDL_GetWindowWMInfo(window, &info));
    NSWindow *native = info.info.cocoa.window;
    if (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) {
        const bool expectedSpace = SDL_GetHintBoolean(SDL_HINT_VIDEO_MAC_FULLSCREEN_SPACES, SDL_TRUE);
        assert(bool(native.styleMask & NSWindowStyleMaskFullScreen) == expectedSpace);
        assert(SDL_SetWindowFullscreen(window, 0) == 0);
        syncMacGameWindow(window);
    }
    assert(native.styleMask & NSWindowStyleMaskTitled);
    bool spaces = SDL_GetHintBoolean(SDL_HINT_VIDEO_MAC_FULLSCREEN_SPACES, SDL_TRUE);
    if (spaces) {
        const int result = SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
        if (result != 0) std::fprintf(stderr, "Native fullscreen: %s\n", SDL_GetError());
        assert(result == 0);
        assert(native.styleMask & NSWindowStyleMaskFullScreen);
    } else {
        NSButton *zoom = [native standardWindowButton:NSWindowZoomButton];
        [zoom performClick:nil];
        assert(NSApp.presentationOptions & NSApplicationPresentationHideMenuBar);
        assert(NSApp.presentationOptions & NSApplicationPresentationHideDock);
        assert(!(native.styleMask & (NSWindowStyleMaskTitled | NSWindowStyleMaskFullScreen)));
    }
    assert(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN);
    assert(SDL_GetWindowMouseRect(window) == nullptr);
    assert(SDL_SetWindowFullscreen(window, 0) == 0);
    syncMacGameWindow(window);
    assert(!(native.styleMask & NSWindowStyleMaskFullScreen));
    if (!spaces) assert(NSApp.presentationOptions == NSApplicationPresentationDefault);
    assert(native.styleMask & NSWindowStyleMaskTitled);
}

// Use a timer inside the modal loop, so no Accessibility permission or
// operating-system synthetic keyboard/mouse events are needed.
int launcherSmoke(const char *ini, const char *operation) {
    @autoreleasepool {
        ConfigFile conf(ini);
        assert(opensynd::languageForLocale("KO_kr.UTF-8") == AppContext::KOREAN);
        assert(opensynd::languageForLocale("fr-CA") == AppContext::FRENCH);
        assert(opensynd::languageForLocale("it") == AppContext::ITALIAN);
        assert(opensynd::languageForLocale("de_AT") == AppContext::GERMAN);
        assert(opensynd::languageForLocale("ja-JP") == AppContext::ENGLISH);
        const int initial = conf.read("language", opensynd::systemLanguage());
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
        __block int current = initial;
        __block int switches = 0;
        NSString *title = action == "revolt" ? @"American Revolt" : @"Syndicate";
        BOOL cancel = action == "cancel" || action == "retry" || action == "language-quit";
        NSTimer *timer = [NSTimer timerWithTimeInterval:0.15 repeats:YES block:^(NSTimer *timer) {
            NSWindow *window = NSApp.modalWindow;
            if (!window || clicked) return;
            NSPopUpButton *picker = nil;
            for (NSView *view in window.contentView.subviews)
                if ([view isKindOfClass:NSPopUpButton.class]) picker = (NSPopUpButton *)view;
            if (!picker) return; // The optional progress panel has no language control.
            assert(picker.numberOfItems == 5);
            assert(picker.indexOfSelectedItem == current);
            NSArray *labels = @[@"Game language", @"Langue du jeu", @"Lingua del gioco", @"Spielsprache", @"게임 언어"];
            NSArray *quit = @[@"Quit", @"Quitter", @"Esci", @"Beenden", @"종료"];
            assert([picker.accessibilityLabel isEqual:labels[current]]);
            NSButton *exitButton = (NSButton *)[window.contentView viewWithTag:10];
            assert([exitButton.title isEqual:quit[current]]);
            if (action == "language-quit" && switches == 0) {
                ++switches;
                current = AppContext::GERMAN;
                [picker selectItemAtIndex:current];
                [picker sendAction:picker.action to:picker.target];
                assert(ConfigFile(ini).read("language", -1) == current);
                return;
            }
            if ((action == "language" || action == "retry") && switches < 4) {
                current = ++switches % 4;
                [picker selectItemAtIndex:current];
                [picker sendAction:picker.action to:picker.target];
                assert(ConfigFile(ini).read("language", -1) == current);
                return;
            }
            if (action == "dos" || action == "damaged") {
                NSButton *base = (NSButton *)[window.contentView viewWithTag:14];
                NSButton *expansion = (NSButton *)[window.contentView viewWithTag:15];
                assert(base.enabled && window.firstResponder == base);
                assert(expansion && !expansion.enabled && !expansion.acceptsFirstResponder);
                if (action == "dos") assert([expansion.toolTip containsString:@"Syndicate Plus"]);
                else assert([expansion.toolTip.lowercaseString containsString:@"col01.dat"]);
                [window sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
                    modifierFlags:0 timestamp:0 windowNumber:window.windowNumber context:nil
                    characters:@"2" charactersIgnoringModifiers:@"2" isARepeat:NO keyCode:19]];
                assert(window.firstResponder == base);
            }
            for (NSView *view in window.contentView.subviews) {
                if (view == picker || ![view isKindOfClass:NSButton.class]) continue;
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
        assert(clicked);
        if (initialized) {
            assert(g_Ctx.currLanguage() == current);
            assert(ConfigFile(ini).read("language", -1) == g_Ctx.currLanguage());
            assert(File::isRevolt() == (action == "revolt"));
            NSMenu *menu = NSApp.mainMenu.itemArray.firstObject.submenu;
            bool found = false;
            for (NSMenuItem *item in menu.itemArray)
                if (item.action == @selector(changeFolder:)) {
                    assert([item.title isEqual:[NSString stringWithUTF8String:g_Ctx.getMessage("LAUNCH_CHANGE_GAME").c_str()]]);
                    found = true;
                }
            assert(found);
        }
        app.destroy();
        return 0;
    }
}
