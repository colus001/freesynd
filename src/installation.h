#pragma once

#include "utils/file.h"

namespace opensynd {

struct Campaign {
    std::string directory;
    File::Verification check{File::DataIssue::None, "", ""};
    bool ready() const { return !directory.empty(); }
    bool failed() const { return check.issue != File::DataIssue::None; }
};

struct Installation {
    std::string root;
    Campaign base, revolt;
    bool available() const { return base.ready() || revolt.ready(); }
    bool both() const { return base.ready() && revolt.ready(); }
    bool selectRevolt(bool preferRevolt) const {
        return revolt.ready() && (!base.ready() || preferRevolt);
    }
};

Installation inspectInstallation(const std::string &folder);
int languageForLocale(const std::string &locale);
int systemLanguage();
enum class LanguageResult { Applied, LoadFailed, SaveFailed };
LanguageResult selectLauncherLanguage(const std::string &ini, int choice);
bool saveInstallation(const std::string &ini, const Installation &game, bool revolt, int language);
bool startLauncher(const std::string &ini, int &language);
void installGameMenu();

}
