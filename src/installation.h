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
bool saveInstallation(const std::string &ini, const Installation &game, bool revolt);
bool startLauncher(const std::string &ini);
void installGameMenu();

}
