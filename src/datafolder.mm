#import <Cocoa/Cocoa.h>
#include <string>

std::string chooseDataFolder(bool korean, bool retry) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp activateIgnoringOtherApps:YES];
        NSOpenPanel *panel = [NSOpenPanel openPanel];
        panel.canChooseDirectories = YES;
        panel.canChooseFiles = NO;
        panel.allowsMultipleSelection = NO;
        panel.title = @"FreeSynd";
        panel.prompt = korean ? @"폴더 선택" : @"Select folder";
        if (korean) {
            panel.message = retry
                ? @"파일이 없거나 버전이 맞지 않습니다. 원작 DATA, Plus 설치 폴더 또는 확장팩의 DATADISK 폴더를 선택하세요."
                : @"원작 DATA 또는 Plus 설치 폴더를 선택하세요. American Revolt(실험적 지원)는 DATADISK 폴더를 선택하세요.";
        } else {
            panel.message = retry
                ? @"Files missing or incompatible. Choose DATA, the Plus installation, or DATADISK."
                : @"Choose the original DATA folder, the Plus installation or DATADISK for American Revolt (experimental).";
        }
        if ([panel runModal] == NSModalResponseOK)
            return std::string(panel.URL.fileSystemRepresentation);
        return std::string();
    }
}
