#include "installation.h"
#include "appcontext.h"
#include "utils/configfile.h"
#include <cctype>
#include <filesystem>

namespace opensynd {
namespace fs = std::filesystem;

int languageForLocale(const std::string &locale) {
    auto code = locale.substr(0, locale.find_first_of("-_.@"));
    for (char &c : code) c = std::tolower(static_cast<unsigned char>(c));
    if (code == "fr") return AppContext::FRENCH;
    if (code == "it") return AppContext::ITALIAN;
    if (code == "de") return AppContext::GERMAN;
    if (code == "ko") return AppContext::KOREAN;
    return AppContext::ENGLISH;
}

static std::string basenameUpper(const fs::path &path) {
    std::string name = path.filename().u8string();
    for (char &c : name) c = std::toupper(static_cast<unsigned char>(c));
    return name;
}

static fs::path child(const fs::path &root, const char *name) {
    if (root.empty()) return {};
    std::error_code ec;
    if (fs::exists(root / name, ec)) return root / name;
    fs::directory_iterator it(root, ec), end;
    for (; !ec && it != end; it.increment(ec))
        if (basenameUpper(it->path()) == name) return it->path();
    return {};
}

// Accept the launcher root and paths saved by older builds.
static fs::path installationRoot(fs::path path) {
    while (!path.has_filename() && path.has_relative_path()) path = path.parent_path();
    const auto parent = path.parent_path();
    const auto name = basenameUpper(path);
    if (name == "DATA") {
        if (basenameUpper(parent) == "SYNDICAT" || basenameUpper(parent) == "DATADISK")
            path = parent.parent_path();
        else if (!child(parent, "SYNDICAT").empty() || !child(parent, "DATADISK").empty())
            path = parent;
    } else if (name == "DATADISK" || name == "SYNDICAT") {
        path = parent;
    }
    if (basenameUpper(path) == "SB16") path = path.parent_path();
    return path;
}

static void probe(Campaign &campaign, const fs::path &path, bool expansion) {
    if (path.empty() || campaign.ready()) return;
    const std::string directory = path.u8string() + "/";
    auto check = File::inspectData(directory, expansion);
    if (check.issue == File::DataIssue::None) campaign.directory = directory;
    if (!campaign.failed() || campaign.ready()) campaign.check = check;
}

Installation inspectInstallation(const std::string &folder) {
    Installation game;
    game.root = folder;
    if (folder.empty()) return game;
    std::error_code ec;
    auto selected = fs::absolute(fs::u8path(folder), ec).lexically_normal();
    if (!ec) fs::directory_iterator{selected, ec};
    if (ec) {
        game.base.check.issue = ec == std::errc::permission_denied
            ? File::DataIssue::Access : File::DataIssue::Missing;
        return game;
    }
    const auto root = installationRoot(selected);
    game.root = root.u8string();
    for (const auto &tree : {child(root, "SB16"), root}) {
        if (tree.empty()) continue;
        for (bool expansion : {false, true}) {
            auto campaign = child(tree, expansion ? "DATADISK" : "SYNDICAT");
            auto data = child(campaign, "DATA");
            probe(expansion ? game.revolt : game.base, data.empty() ? campaign : data, expansion);
        }
    }
    // The top-level DATA in Plus is the DOS launcher's artwork.
    auto data = child(root, "DATA");
    if (!data.empty() && (child(root, "DATADISK").empty() || !child(data, "GAME01.DAT").empty()))
        probe(game.base, data, false);
    if (!child(root, "HSPR-0-D.TAB").empty()) probe(game.revolt, root, true);
    else if (!child(root, "GAME01.DAT").empty() || !child(root, "MSPR-0.TAB").empty())
        probe(game.base, root, false);
    return game;
}

static bool writeSettings(const std::string &ini, const ConfigFile &conf) {
    auto dest = fs::u8path(ini);
    auto temp = dest;
    temp += ".tmp";
    std::ofstream out(temp);
    out << conf;
    out.close();
    if (!out) return false;
    fs::rename(temp, dest);
    return true;
}

LanguageResult selectLauncherLanguage(const std::string &ini, int choice) {
    const auto previous = g_Ctx.currLanguage();
    if (choice < 0 || choice >= AppContext::LANGUAGE_COUNT ||
        !g_Ctx.setLanguage(static_cast<AppContext::FS_Lang>(choice)))
        return LanguageResult::LoadFailed;
    // The language picker commits independently of the folder and campaign.
    try {
        ConfigFile conf(ini);
        if (conf.read("language", -1) == choice) return LanguageResult::Applied;
        conf.add("language", choice);
        if (writeSettings(ini, conf)) return LanguageResult::Applied;
    } catch (...) {
        // Keep the displayed language consistent with the last successful save.
    }
    g_Ctx.setLanguage(previous);
    return LanguageResult::SaveFailed;
}

bool saveInstallation(const std::string &ini, const Installation &game, bool revolt, int language) {
    const auto &campaign = revolt ? game.revolt : game.base;
    if (!campaign.ready()) return false;
    try {
        ConfigFile conf(ini);
        const std::string choice = revolt ? "revolt" : "base";
        if (conf.read("game_root", std::string()) == game.root &&
            conf.read("data_dir", std::string()) == campaign.directory &&
            conf.read("last_campaign", std::string()) == choice &&
            (language < 0 || conf.read("language", -1) == language) &&
            !conf.read("test_data", true)) return true;
        if (language >= 0) conf.add("language", language);
        conf.add("game_root", game.root);
        conf.add("data_dir", campaign.directory);
        conf.add("last_campaign", choice);
        conf.add("test_data", false);
        return writeSettings(ini, conf);
    } catch (...) {
        return false;
    }
}

}
