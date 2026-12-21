#import <Foundation/Foundation.h>
#include <sys/stat.h>
#include "installation.h"
#include "utils/configfile.h"

namespace opensynd {

static NSString *child(NSString *root, NSString *name) {
    NSFileManager *fm = NSFileManager.defaultManager;
    NSString *path = [root stringByAppendingPathComponent:name];
    if ([fm fileExistsAtPath:path]) return path;
    for (NSString *entry in [fm contentsOfDirectoryAtPath:root error:nil])
        if ([entry caseInsensitiveCompare:name] == NSOrderedSame)
            return [root stringByAppendingPathComponent:entry];
    return nil;
}

// Accept the edition root, the launcher DATA directory, or a previously
// persisted campaign directory. Only walk up through known layout names.
static NSString *installationRoot(NSString *path) {
    NSString *parent = path.stringByDeletingLastPathComponent;
    NSString *name = path.lastPathComponent.uppercaseString;
    if ([name isEqual:@"DATA"]) {
        if ([parent.lastPathComponent.uppercaseString isEqual:@"SYNDICAT"] ||
            [parent.lastPathComponent.uppercaseString isEqual:@"DATADISK"])
            path = parent.stringByDeletingLastPathComponent;
        else if (child(parent, @"SYNDICAT") || child(parent, @"DATADISK"))
            path = parent;
    } else if ([name isEqual:@"DATADISK"] || [name isEqual:@"SYNDICAT"]) {
        path = parent;
    }
    if ([path.lastPathComponent.uppercaseString isEqual:@"SB16"])
        path = path.stringByDeletingLastPathComponent;
    return path;
}

static void probe(Campaign &campaign, NSString *path, bool expansion) {
    if (!path || campaign.ready()) return;
    std::string directory = path.fileSystemRepresentation;
    directory += "/";
    auto check = File::inspectData(directory, expansion);
    if (check.issue == File::DataIssue::None) campaign.directory = directory;
    if (!campaign.failed() || campaign.ready()) campaign.check = check;
}

Installation inspectInstallation(const std::string &folder) {
    @autoreleasepool {
        Installation game;
        game.root = folder;
        NSString *selected = [NSString stringWithUTF8String:folder.c_str()];
        if (!selected.length) return game;
        selected = selected.stringByStandardizingPath;
        NSFileManager *fm = NSFileManager.defaultManager;
        struct stat info;
        int status = stat(selected.fileSystemRepresentation, &info);
        if (status != 0 || !S_ISDIR(info.st_mode)) {
            game.base.check.issue = status != 0 && (errno == EACCES || errno == EPERM)
                ? File::DataIssue::Access : File::DataIssue::Missing;
            return game;
        }
        if (![fm isReadableFileAtPath:selected]) {
            game.base.check.issue = File::DataIssue::Access;
            return game;
        }
        NSString *root = installationRoot(selected);
        game.root = root.fileSystemRepresentation;
        // The top-level DATA in Plus is the DOS launcher's artwork.
        for (NSString *tree in @[child(root, @"SB16") ?: @"", root]) {
            if (!tree.length) continue;
            NSString *syndicat = child(tree, @"SYNDICAT");
            if (syndicat) probe(game.base, child(syndicat, @"DATA") ?: syndicat, false);
            NSString *disk = child(tree, @"DATADISK");
            if (disk) probe(game.revolt, child(disk, @"DATA") ?: disk, true);
        }
        if (!game.base.ready()) {
            NSString *data = child(root, @"DATA");
            if (data && (!child(root, @"DATADISK") || child(data, @"GAME01.DAT")))
                probe(game.base, data, false);
        }
        if (child(root, @"GAME01.DAT") || child(root, @"MSPR-0.TAB") ||
            child(root, @"HSPR-0-D.TAB")) {
            if (child(root, @"HSPR-0-D.TAB")) probe(game.revolt, root, true);
            else probe(game.base, root, false);
        }
        return game;
    }
}

bool saveInstallation(const std::string &ini, const Installation &game, bool revolt) {
    const auto &campaign = revolt ? game.revolt : game.base;
    if (!campaign.ready()) return false;
    try {
        ConfigFile conf(ini);
        const std::string choice = revolt ? "revolt" : "base";
        if (conf.read("game_root", std::string()) == game.root &&
            conf.read("data_dir", std::string()) == campaign.directory &&
            conf.read("last_campaign", std::string()) == choice &&
            !conf.read("test_data", true)) return true;
        conf.add("game_root", game.root);
        conf.add("data_dir", campaign.directory);
        conf.add("last_campaign", choice);
        conf.add("test_data", false);
        std::ostringstream out;
        out << conf;
        const std::string contents = out.str();
        NSData *data = [NSData dataWithBytes:contents.data() length:contents.size()];
        return [data writeToFile:[NSString stringWithUTF8String:ini.c_str()] atomically:YES];
    } catch (...) {
        return false;
    }
}

}
