#import <Cocoa/Cocoa.h>
#include <SDL_syswm.h>
#include <SDL_hints.h>
#include <future>
#include "installation.h"
#include "appcontext.h"
#include "utils/configfile.h"

using namespace opensynd;

int opensynd::systemLanguage() {
    @autoreleasepool {
        NSString *locale = NSLocale.preferredLanguages.firstObject ?: @"en";
        return languageForLocale(locale.UTF8String);
    }
}

// The green button normally zooms a resizable SDL window, leaving the
// title bar in place. Use the same desktop fullscreen as the game keys.
@interface GameWindowButtons : NSObject
+ (void)toggleGameScreen:(NSButton *)sender;
@end

void syncMacGameWindow(SDL_Window *window) {
    // AppKit manages presentation and the green button in native Spaces.
    if (SDL_GetHintBoolean(SDL_HINT_VIDEO_MAC_FULLSCREEN_SPACES, SDL_TRUE)) return;
    SDL_SysWMinfo info{};
    SDL_VERSION(&info.version);
    if (!SDL_GetWindowWMInfo(window, &info)) return;
    NSWindow *native = info.info.cocoa.window;
    const bool full = SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN;
    if (!full) {
        NSButton *zoom = [native standardWindowButton:NSWindowZoomButton];
        zoom.tag = SDL_GetWindowID(window);
        zoom.target = GameWindowButtons.class;
        zoom.action = @selector(toggleGameScreen:);
    }
    // SDL's auto-hide still reveals the menu bar during top-edge scrolling.
    const NSApplicationPresentationOptions options = full && !native.miniaturized
        ? NSApplicationPresentationHideDock | NSApplicationPresentationHideMenuBar
        : NSApplicationPresentationDefault;
    if (NSApp.presentationOptions != options) NSApp.presentationOptions = options;
}

@implementation GameWindowButtons
+ (void)toggleGameScreen:(NSButton *)sender {
    SDL_Window *window = SDL_GetWindowFromID((Uint32)sender.tag);
    if (!window) return;
    SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
    syncMacGameWindow(window);
}
@end

static NSColor *color(unsigned rgb) {
    return [NSColor colorWithSRGBRed:((rgb >> 16) & 255) / 255.0
                              green:((rgb >> 8) & 255) / 255.0
                               blue:(rgb & 255) / 255.0 alpha:1];
}

static NSString *text(const std::string &value) {
    return [NSString stringWithUTF8String:value.c_str()] ?: @"";
}

// Native controls retain keyboard navigation and VoiceOver button semantics.
@interface LaunchButton : NSButton
@property unsigned accent;
@property(copy) NSString *detail;
@end

@implementation LaunchButton
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)becomeFirstResponder { self.needsDisplay = YES; return [super becomeFirstResponder]; }
- (BOOL)resignFirstResponder { self.needsDisplay = YES; return [super resignFirstResponder]; }
- (void)keyDown:(NSEvent *)event {
    if (event.keyCode == 36 || event.keyCode == 76) [self performClick:nil];
    else [super keyDown:event];
}
- (void)drawRect:(NSRect)dirty {
    BOOL card = self.detail.length != 0;
    BOOL focus = self.window.firstResponder == self;
    NSBezierPath *shape = [NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds, 1, 1)
                                                        xRadius:10 yRadius:10];
    [color(self.highlighted ? 0x30467b : card ? 0x141e38 : self.accent) setFill];
    [shape fill];
    [color(focus ? 0xc0ff49 : card ? 0x33486a : self.accent) setStroke];
    shape.lineWidth = focus ? 2 : 1;
    [shape stroke];
    NSDictionary *style = @{NSFontAttributeName:[NSFont systemFontOfSize:card ? 19 : 14
                                                                   weight:NSFontWeightSemibold],
                            NSForegroundColorAttributeName:NSColor.whiteColor};
    NSSize size = [self.title sizeWithAttributes:style];
    [self.title drawAtPoint:NSMakePoint(card ? 19 : (self.bounds.size.width-size.width)/2,
                                      card ? 44 : (self.bounds.size.height-size.height)/2)
             withAttributes:style];
    if (card) {
        [color(self.accent) setFill];
        NSRectFill(NSMakeRect(20, 22, 34, 4));
        [self.detail drawAtPoint:NSMakePoint(20, 80)
                  withAttributes:@{NSFontAttributeName:[NSFont systemFontOfSize:13],
                                   NSForegroundColorAttributeName:color(0xbac9e8)}];
    }
}
@end

enum Action : NSInteger { Cancel = 10, Browse, Retry, Help, Base, Revolt, Dropped, LanguageChanged };

@interface SetupPanel : NSPanel <NSWindowDelegate>
@property(copy) NSString *dropped;
@property BOOL allowDrop;
@end

@implementation SetupPanel
- (void)sendEvent:(NSEvent *)event {
    if (event.type == NSEventTypeKeyDown) {
        if (event.keyCode == 53) { [self cancelOperation:nil]; return; }
        if ([self.firstResponder isKindOfClass:LaunchButton.class] &&
            (event.keyCode == 36 || event.keyCode == 76)) {
            [(LaunchButton *)self.firstResponder performClick:nil];
            return;
        }
        for (NSView *view in self.contentView.subviews) {
            if (![view isKindOfClass:LaunchButton.class]) continue;
            if (view.tag != Base && view.tag != Revolt) continue;
            BOOL first = view.tag == Base;
            if (event.keyCode == (first ? 123 : 124)) {
                [self makeFirstResponder:view];
                return;
            }
            if ([event.charactersIgnoringModifiers isEqual:first ? @"1" : @"2"]) {
                [(LaunchButton *)view performClick:nil];
                return;
            }
        }
    }
    [super sendEvent:event];
}
- (BOOL)windowShouldClose:(NSWindow *)sender {
    [NSApp stopModalWithCode:Cancel];
    return NO;
}
- (void)cancelOperation:(id)sender { [NSApp stopModalWithCode:Cancel]; }
- (NSURL *)folder:(id<NSDraggingInfo>)info {
    NSArray *urls = [info.draggingPasteboard readObjectsForClasses:@[NSURL.class]
                        options:@{NSPasteboardURLReadingFileURLsOnlyKey:@YES}];
    NSURL *url = urls.firstObject;
    NSNumber *dir = nil;
    [url getResourceValue:&dir forKey:NSURLIsDirectoryKey error:nil];
    return urls.count == 1 && dir.boolValue ? url : nil;
}
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)info {
    return self.allowDrop && [self folder:info] ? NSDragOperationCopy : NSDragOperationNone;
}
- (BOOL)performDragOperation:(id<NSDraggingInfo>)info {
    NSURL *url = [self folder:info];
    if (!self.allowDrop || !url) return NO;
    self.dropped = url.path;
    [NSApp stopModalWithCode:Dropped];
    return YES;
}
@end

@interface GameSetup : NSObject {
    std::string ini;
    SetupPanel *panel;
    BOOL korean;
    BOOL preferRevolt;
}
@property(nonatomic) int language;
- (BOOL)choose:(BOOL)force duringGame:(BOOL)duringGame;
@end

@implementation GameSetup
- (instancetype)initWithConfig:(const std::string &)path {
    if ((self = [super init])) {
        ini = path;
        panel = [[SetupPanel alloc] initWithContentRect:NSMakeRect(0, 0, 570, 430)
            styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskFullSizeContentView
            backing:NSBackingStoreBuffered defer:NO];
        panel.title = @"OpenSynd";
        panel.titleVisibility = NSWindowTitleHidden;
        panel.titlebarAppearsTransparent = YES;
        panel.backgroundColor = color(0x090e1c);
        panel.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
        panel.releasedWhenClosed = NO;
        panel.delegate = panel;
        panel.movableByWindowBackground = YES;
        [panel registerForDraggedTypes:@[NSPasteboardTypeFileURL]];
        [panel center];
    }
    return self;
}

- (void)label:(NSString *)title frame:(NSRect)frame size:(CGFloat)size tint:(unsigned)tint {
    NSTextField *field = [NSTextField wrappingLabelWithString:title];
    field.frame = frame;
    field.font = [NSFont systemFontOfSize:size weight:size > 17 ? NSFontWeightBold : NSFontWeightRegular];
    field.textColor = color(tint);
    field.maximumNumberOfLines = 2;
    field.lineBreakMode = NSLineBreakByTruncatingTail;
    field.toolTip = title;
    [panel.contentView addSubview:field];
}

- (void)action:(NSButton *)sender { [NSApp stopModalWithCode:sender.tag]; }

- (LaunchButton *)button:(NSString *)title action:(Action)action frame:(NSRect)frame
                    tint:(unsigned)tint {
    LaunchButton *button = [[LaunchButton alloc] initWithFrame:frame];
    button.bordered = NO;
    // drawRect already draws the focus outline at the full button height.
    button.focusRingType = NSFocusRingTypeNone;
    button.title = title;
    button.accent = tint;
    button.tag = action;
    button.target = self;
    button.action = @selector(action:);
    [panel.contentView addSubview:button];
    return button;
}

- (void)header:(NSString *)heading {
    panel.initialFirstResponder = nil;
    panel.contentView = [[NSView alloc] initWithFrame:panel.contentView.bounds];
    panel.contentView.wantsLayer = YES;
    panel.contentView.layer.backgroundColor = panel.backgroundColor.CGColor;
    panel.defaultButtonCell = nil;
    panel.allowDrop = NO;
    NSImageView *icon = [NSImageView imageViewWithImage:NSApp.applicationIconImage];
    icon.frame = NSMakeRect(29, 314, 85, 85);
    icon.imageScaling = NSImageScaleProportionallyUpOrDown;
    [panel.contentView addSubview:icon];
    [self label:@"OpenSynd" frame:NSMakeRect(122, 352, 300, 36) size:27 tint:0xf5f8ff];
    NSString *version = [NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleLongVersionString"];
    [self label:version ?: @"" frame:NSMakeRect(124, 329, 300, 21) size:13 tint:0x98abd1];
    NSBox *divider = [NSBox new];
    divider.boxType = NSBoxSeparator;
    divider.frame = NSMakeRect(40, 302, 490, 1);
    [panel.contentView addSubview:divider];
    [self label:heading frame:NSMakeRect(39, 246, 500, 34) size:21 tint:0xf5f8ff];
}

- (void)message:(NSString *)title detail:(NSString *)detail {
    NSAlert *alert = [NSAlert new];
    alert.messageText = title;
    alert.informativeText = detail;
    [alert runModal];
}

- (NSString *)problem:(const File::Verification &)check {
    NSString *reason;
    switch (check.issue) {
        case File::DataIssue::Access:
            reason = korean ? @"읽기 권한을 확인하세요." : @"Check read permissions."; break;
        case File::DataIssue::Missing:
            reason = check.filename.empty()
                ? (korean ? @"폴더가 이동되었거나 드라이브가 연결되지 않았습니다."
                          : @"Folder moved or drive disconnected.")
                : (korean ? @"필수 파일이 없습니다." : @"Required file missing."); break;
        case File::DataIssue::Incompatible:
            reason = korean ? @"파일이 손상되었거나 버전이 맞지 않습니다."
                            : @"Damaged file or incompatible edition."; break;
        default:
            return korean ? @"Syndicate 또는 Syndicate Plus 설치 폴더를 선택하세요."
                          : @"Choose your Syndicate or Syndicate Plus installation.";
    }
    return [NSString stringWithFormat:@"%@  %@", reason, text(check.filename)];
}

- (Installation)scan:(NSString *)folder {
    // Keep disk I/O off the AppKit thread. Skip the progress panel on fast launches.
    std::string path(folder.fileSystemRepresentation);
    auto work = std::async(std::launch::async, inspectInstallation, path);
    if (work.wait_for(std::chrono::milliseconds(200)) != std::future_status::ready) {
        [self header:korean ? @"게임 데이터 확인 중…" : @"Checking game data…"];
        NSProgressIndicator *bar = [[NSProgressIndicator alloc] initWithFrame:NSMakeRect(40, 183, 490, 20)];
        bar.indeterminate = YES;
        [panel.contentView addSubview:bar];
        [bar startAnimation:nil];
        NSModalSession session = [NSApp beginModalSessionForWindow:panel];
        while (work.wait_for(std::chrono::milliseconds(16)) != std::future_status::ready)
            [NSApp runModalSession:session];
        [NSApp endModalSession:session];
        [panel orderOut:nil];
    }
    return work.get();
}

- (void)changeLanguage:(NSPopUpButton *)sender {
    self.language = (int)sender.indexOfSelectedItem;
    korean = self.language == AppContext::KOREAN;
    [NSApp stopModalWithCode:LanguageChanged];
}

- (void)addLanguagePicker {
    NSString *label = korean ? @"게임 언어" : @"Game language";
    [self label:label frame:NSMakeRect(385, 368, 145, 20) size:12 tint:0xadc0e2];
    NSPopUpButton *picker = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(382, 332, 151, 30)
                                                     pullsDown:NO];
    [picker addItemsWithTitles:@[@"English", @"Français", @"Italiano", @"Deutsch", @"한국어"]];
    [picker selectItemAtIndex:self.language];
    picker.accessibilityLabel = label;
    picker.target = self;
    picker.action = @selector(changeLanguage:);
    [panel.contentView addSubview:picker];
}

- (NSInteger)setup:(const Installation &)game folder:(NSString *)folder duringGame:(BOOL)running {
    BOOL retry = folder.length > 0 && !game.available();
    [self header:retry ? (korean ? @"게임 데이터를 확인할 수 없습니다" : @"Game data unavailable")
                       : (korean ? @"게임 폴더를 연결하세요" : @"Connect your game folder")];
    panel.allowDrop = YES;
    if (!running) [self addLanguagePicker];
    [self label:retry ? [self problem:game.base.failed() ? game.base.check : game.revolt.check]
                      : (korean ? @"Syndicate 또는 Syndicate Plus 원작 데이터가 필요합니다."
                                : @"Original Syndicate or Syndicate Plus files are required.")
          frame:NSMakeRect(40, 203, 490, 40) size:14 tint:retry ? 0xffbb76 : 0xc5d0eb];
    if (retry) {
        [self label:[folder stringByAbbreviatingWithTildeInPath]
              frame:NSMakeRect(40, 153, 490, 42) size:14 tint:0xadc0e2];
    } else {
        NSImageView *folderIcon = [NSImageView imageViewWithImage:
            [NSImage imageWithSystemSymbolName:@"folder.badge.plus" accessibilityDescription:nil]];
        folderIcon.frame = NSMakeRect(40, 155, 30, 32);
        folderIcon.contentTintColor = color(0xbff856);
        folderIcon.imageScaling = NSImageScaleProportionallyUpOrDown;
        [panel.contentView addSubview:folderIcon];
        [self label:korean ? @"설치 폴더를 이 창에 끌어 놓거나 직접 선택하세요."
                           : @"Drop the installation folder here or choose it below."
              frame:NSMakeRect(82, 152, 450, 30) size:14 tint:0xadc0e2];
    }
    LaunchButton *browse = [self button:korean ? @"폴더 선택…" : @"Choose Folder…"
        action:Browse frame:NSMakeRect(40, 99, retry ? 315 : 490, 46) tint:0x2452d4];
    panel.initialFirstResponder = browse;
    [panel makeFirstResponder:browse];
    if (retry)
        [self button:korean ? @"다시 시도" : @"Retry" action:Retry
              frame:NSMakeRect(365, 99, 165, 46) tint:0x233356];
    [self button:korean ? @"설치 방법" : @"How to Install" action:Help
          frame:NSMakeRect(40, 30, 145, 36) tint:0x192540];
    [self button:running || game.available() ? (korean ? @"취소" : @"Cancel") : (korean ? @"종료" : @"Quit")
          action:Cancel frame:NSMakeRect(435, 30, 95, 36) tint:0x192540];
    return [NSApp runModalForWindow:panel];
}

- (NSInteger)campaign:(const Installation &)game {
    [self header:korean ? @"캠페인 선택" : @"Select a campaign"];
    [self addLanguagePicker];
    NSString *format = game.base.check.edition == "Plus SB16" &&
        game.revolt.check.edition == "American Revolt SB16" ? @"Syndicate Plus  ·  SB16" : @"Syndicate Plus";
    [self label:format frame:NSMakeRect(40, 212, 490, 28) size:14 tint:0xbff856];
    LaunchButton *base = [self button:@"Syndicate" action:Base
        frame:NSMakeRect(40, 92, 239, 116) tint:0x5285ff];
    base.detail = korean ? @"본편  ·  50개 미션" : @"Original  ·  50 missions";
    LaunchButton *expansion = [self button:@"American Revolt" action:Revolt
        frame:NSMakeRect(291, 92, 239, 116) tint:0xbff856];
    expansion.detail = korean ? @"확장팩  ·  21개 미션  ·  실험적" : @"21 missions  ·  Experimental";
    for (LaunchButton *button in @[base, expansion]) {
        button.accessibilityHelp = button.detail;
        button.toolTip = text(button == base ? game.base.check.edition : game.revolt.check.edition);
    }
    LaunchButton *focus = preferRevolt ? expansion : base;
    panel.initialFirstResponder = focus;
    [panel makeFirstResponder:focus];
    [self button:korean ? @"게임 폴더 변경…" : @"Change Folder…" action:Browse
          frame:NSMakeRect(40, 30, 165, 36) tint:0x192540];
    [self button:korean ? @"종료" : @"Quit" action:Cancel
          frame:NSMakeRect(435, 30, 95, 36) tint:0x192540];
    return [NSApp runModalForWindow:panel];
}

- (BOOL)choose:(BOOL)force duringGame:(BOOL)running {
    try {
        return [self selectInstallation:force duringGame:running];
    } catch (...) {
        [self message:korean ? @"게임 설정을 읽을 수 없습니다." : @"Cannot read game settings." detail:text(ini)];
        return NO;
    }
}

- (BOOL)selectInstallation:(BOOL)force duringGame:(BOOL)running {
    korean = self.language == AppContext::KOREAN;
    ConfigFile conf(ini);
    std::string previous = conf.read("data_dir", std::string());
    NSString *folder = text(conf.read("game_root", previous));
    preferRevolt = conf.read("last_campaign", std::string(File::isRevolt() ? "revolt" : "base")) == "revolt";
    for (auto resource : {"ref/original_data.crc", "ref/weapons.dat", "ref/research.dat",
                          "cursors/cursors.png", "lang/english.lng", "lang/korean.lng", "lang/hangul.bin"})
        if (!std::ifstream(File::dataFullPath(resource))) {
            [self damaged];
            return NO;
        }
    Installation game;
    if (!force && folder.length) game = [self scan:folder];
    if (force) folder = nil;
    for (;;) {
        if (game.base.check.issue == File::DataIssue::Manifest ||
            game.revolt.check.issue == File::DataIssue::Manifest) {
            [self damaged];
            return NO;
        }
        NSInteger action;
        if (!game.available()) {
            action = [self setup:game folder:folder duringGame:running];
        } else if (game.both() && !running) {
            action = [self campaign:game];
        } else {
            if (game.base.failed() || game.revolt.failed()) {
                NSAlert *warning = [NSAlert new];
                warning.messageText = game.base.failed() ? @"Syndicate" : @"American Revolt";
                warning.informativeText = [self problem:game.base.failed() ? game.base.check : game.revolt.check];
                [warning addButtonWithTitle:game.base.ready() ? @"Syndicate" : @"American Revolt"];
                [warning addButtonWithTitle:korean ? @"폴더 변경…" : @"Change Folder…"];
                [warning addButtonWithTitle:korean ? @"취소" : @"Cancel"];
                NSInteger answer = [warning runModal];
                if (answer == NSAlertThirdButtonReturn) return NO;
                action = answer == NSAlertSecondButtonReturn ? Browse : (game.base.ready() ? Base : Revolt);
            } else action = game.selectRevolt(preferRevolt) ? Revolt : Base;
        }
        if (action == LanguageChanged) continue;
        if (action == Help) {
            [self message:korean ? @"게임 데이터 설치" : @"Installing game data"
                   detail:korean ? @"보유한 게임을 먼저 설치하거나 압축을 푸세요. 본편은 DATA 폴더, Plus는 SYNDICAT과 DATADISK가 있는 상위 폴더를 선택하세요. 세이브 파일은 별도로 보관됩니다."
                                 : @"Install or extract your game first. Choose DATA for Syndicate, or the folder containing SYNDICAT and DATADISK for Plus. Your saves are stored separately."];
            continue;
        }
        if (action == Browse) {
            NSOpenPanel *chooser = [NSOpenPanel openPanel];
            chooser.canChooseFiles = NO;
            chooser.canChooseDirectories = YES;
            chooser.allowsMultipleSelection = NO;
            chooser.prompt = korean ? @"폴더 선택" : @"Select Folder";
            if ([chooser runModal] != NSModalResponseOK) continue;
            folder = chooser.URL.path;
        } else if (action == Dropped) folder = panel.dropped;
        else if (action == Base || action == Revolt) {
            const bool expansion = action == Revolt;
            const std::string &path = expansion ? game.revolt.directory : game.base.directory;
            if (![NSFileManager.defaultManager isReadableFileAtPath:text(path)]) {
                game = [self scan:folder];
                continue;
            }
            if (!saveInstallation(ini, game, expansion, running ? -1 : self.language)) {
                [self message:korean ? @"설정을 저장할 수 없습니다" : @"Could not save settings" detail:text(ini)];
                return NO;
            }
            if (!running) File::setDataPath(path);
            return YES;
        } else if (action != Retry) return NO;
        game = [self scan:folder];
    }
}

- (void)damaged {
    [self message:korean ? @"앱 데이터가 손상되었습니다" : @"App resources unavailable"
           detail:korean ? @"OpenSynd를 다시 설치하거나 freesynd_data_dir 설정을 확인하세요."
                         : @"Reinstall OpenSynd or check the freesynd_data_dir setting."];
}

- (void)changeFolder:(id)sender {
    BOOL saved = [self choose:YES duringGame:YES];
    [panel orderOut:nil];
    if (saved) [self message:korean ? @"게임 폴더가 변경되었습니다." : @"Game folder updated."
                       detail:korean ? @"다음 실행부터 적용됩니다." : @"The change takes effect on next launch."];
}

- (void)verify:(id)sender {
    Installation game;
    try {
        ConfigFile conf(ini);
        game = [self scan:text(conf.read("game_root", conf.read("data_dir", std::string())))];
    } catch (...) {
        [self message:korean ? @"게임 설정을 읽을 수 없습니다." : @"Cannot read game settings." detail:text(ini)];
        return;
    }
    NSMutableArray *lines = [NSMutableArray array];
    for (const auto *campaign : {&game.base, &game.revolt}) {
        if (campaign->check.issue == File::DataIssue::Manifest) { [self damaged]; return; }
        if (campaign->ready())
            [lines addObject:[NSString stringWithFormat:@"✓ %@", text(campaign->check.edition)]];
        else if (campaign->failed())
            [lines addObject:[NSString stringWithFormat:@"%@: %@", campaign == &game.base ? @"Syndicate" :
                              @"American Revolt", [self problem:campaign->check]]];
    }
    [self message:korean ? @"게임 데이터 검사" : @"Game data check"
           detail:lines.count ? [lines componentsJoinedByString:@"\n"] : [self problem:game.base.check]];
}

- (void)openSaves:(id)sender {
    std::string file;
    File::getFullPathForSaveSlot(0, file);
    NSString *folder = text(file).stringByDeletingLastPathComponent;
    [NSFileManager.defaultManager createDirectoryAtPath:folder withIntermediateDirectories:YES
                                            attributes:nil error:nil];
    [NSWorkspace.sharedWorkspace openURL:[NSURL fileURLWithPath:folder]];
}

- (void)installMenu {
    NSMenu *menu = NSApp.mainMenu.itemArray.firstObject.submenu;
    // SDL does not create its default menu if Cocoa was initialized first.
    if (!menu) {
        NSMenu *bar = [[NSMenu alloc] initWithTitle:@"OpenSynd"];
        menu = [[NSMenu alloc] initWithTitle:@"OpenSynd"];
        [bar addItemWithTitle:@"OpenSynd" action:nil keyEquivalent:@""].submenu = menu;
        [menu addItemWithTitle:korean ? @"OpenSynd에 관하여" : @"About OpenSynd"
                        action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
        [menu addItem:NSMenuItem.separatorItem];
        [menu addItemWithTitle:korean ? @"OpenSynd 가리기" : @"Hide OpenSynd"
                        action:@selector(hide:) keyEquivalent:@"h"];
        [menu addItemWithTitle:korean ? @"OpenSynd 종료" : @"Quit OpenSynd"
                        action:@selector(terminate:) keyEquivalent:@"q"];
        NSApp.mainMenu = bar;
    }
    NSInteger index = MIN(1, menu.numberOfItems);
    [menu insertItem:NSMenuItem.separatorItem atIndex:index++];
    NSArray *names = korean ? @[@"게임 데이터 폴더 변경…", @"게임 데이터 다시 검사…", @"저장 게임 폴더 열기"]
                            : @[@"Change Game Folder…", @"Verify Game Data…", @"Open Save Folder"];
    SEL actions[] = {@selector(changeFolder:), @selector(verify:), @selector(openSaves:)};
    for (int i = 0; i < 3; ++i)
        [menu insertItemWithTitle:names[i] action:actions[i] keyEquivalent:@"" atIndex:index++].target = self;
}

- (void)hide { [panel orderOut:nil]; }
@end

static GameSetup *launcher;

bool opensynd::startLauncher(const std::string &ini, int &language) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        [NSApp activateIgnoringOtherApps:YES];
        launcher = [[GameSetup alloc] initWithConfig:ini];
        launcher.language = language;
        BOOL force = (NSEvent.modifierFlags & NSEventModifierFlagOption) != 0;
        BOOL success = [launcher choose:force duringGame:NO];
        if (success) language = launcher.language;
        [launcher hide];
        return success;
    }
}

void opensynd::installGameMenu() {
    @autoreleasepool { [launcher installMenu]; }
}
