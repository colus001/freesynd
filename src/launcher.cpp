#include "installation.h"
#include "utils/configfile.h"
#include <SDL.h>
#include <cstdio>
#include <filesystem>
#ifdef _WIN32
#include <windows.h>
#include <shobjidl.h>
#endif

namespace opensynd {

int systemLanguage() {
#if SDL_VERSION_ATLEAST(2, 0, 14)
    SDL_Locale *locales = SDL_GetPreferredLocales();
    const int language = languageForLocale(locales && locales[0].language ? locales[0].language : "");
    SDL_free(locales);
    return language;
#elif defined(_WIN32)
    wchar_t locale[LOCALE_NAME_MAX_LENGTH] = {};
    GetUserDefaultLocaleName(locale, LOCALE_NAME_MAX_LENGTH);
    return languageForLocale(std::string(locale, locale + wcslen(locale)));
#else
    for (const char *key : {"LC_ALL", "LC_MESSAGES", "LANG"})
        if (const char *value = SDL_getenv(key); value && *value) return languageForLocale(value);
    return languageForLocale("");
#endif
}

static bool chooseLanguage(int &language) {
    SDL_MessageBoxButtonData choices[] = {
        {0, 0, "English"}, {0, 1, "Français"}, {0, 2, "Italiano"},
        {0, 3, "Deutsch"}, {0, 4, "한국어"}, {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, -1, "Cancel"}
    };
    choices[language].flags = SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT;
    const SDL_MessageBoxData dialog = {SDL_MESSAGEBOX_INFORMATION, nullptr,
        "OpenSynd", "Game language", 6, choices, nullptr};
    int choice = -1;
    if (SDL_ShowMessageBox(&dialog, &choice) != 0) return false;
    if (choice >= 0) language = choice;
    return true;
}

static std::string chooseFolder() {
#ifdef _WIN32
    HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IFileOpenDialog *dialog = nullptr;
    std::string folder;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_PPV_ARGS(&dialog)))) {
        dialog->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
        dialog->SetTitle(L"OpenSynd — Syndicate / Syndicate Plus");
        IShellItem *item = nullptr;
        if (SUCCEEDED(dialog->Show(nullptr)) && SUCCEEDED(dialog->GetResult(&item))) {
            PWSTR path = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
                folder = std::filesystem::path(path).u8string();
                CoTaskMemFree(path);
            }
            item->Release();
        }
        dialog->Release();
    }
    if (SUCCEEDED(init)) CoUninitialize();
    return folder;
#else
    FILE *pipe = popen("zenity --file-selection --directory --title='OpenSynd — Syndicate / Syndicate Plus'", "r");
    if (!pipe) return {};
    char path[4096];
    std::string folder = fgets(path, sizeof path, pipe) ? path : "";
    int status = pclose(pipe);
    if (status == 127 * 256)
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "OpenSynd",
            "Install zenity or specify data_dir in ~/.freesynd/freesynd.ini.", nullptr);
    if (status != 0) return {};
    if (!folder.empty() && folder.back() == '\n') folder.pop_back();
    return folder;
#endif
}

bool startLauncher(const std::string &ini, int &language) {
    SDL_SetMainReady();
    ConfigFile conf(ini);
    std::string folder = conf.read("game_root", conf.read("data_dir", std::string()));
    if (folder.empty()) {
        if (FILE *probe = File::openOriginalFile("game01.dat")) {
            fclose(probe);
            folder = File::originalDataFullPath("", false);
        }
    }
    const bool prefer = conf.read("last_campaign", std::string(File::isRevolt() ? "revolt" : "base")) == "revolt";
    bool setup = !conf.keyExists("language");
    for (;;) {
        if (folder.empty()) {
            setup = true;
            folder = chooseFolder();
        }
        if (folder.empty()) return false;
        auto game = inspectInstallation(folder);
        bool revolt = game.selectRevolt(prefer);
        if (game.available() && (game.both() || setup)) {
            SDL_MessageBoxButtonData buttons[5];
            int count = 0;
            if (game.base.ready()) buttons[count++] = {Uint32(!revolt ? SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT : 0), 1, "Syndicate"};
            if (game.revolt.ready()) buttons[count++] = {Uint32(revolt ? SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT : 0), 2, "American Revolt"};
            buttons[count++] = {0, 4, "Language…"};
            buttons[count++] = {0, 3, "Change folder"};
            buttons[count++] = {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Quit"};
            const char *names[] = {"English", "Français", "Italiano", "Deutsch", "한국어"};
            int choice = 0;
            do {
                std::string message = game.both() ? "Syndicate Plus — Select a campaign\n" : "";
                message += std::string("Game language: ") + names[language];
                const SDL_MessageBoxData dialog = {SDL_MESSAGEBOX_INFORMATION, nullptr,
                    "OpenSynd", message.c_str(), count, buttons, nullptr};
                if (SDL_ShowMessageBox(&dialog, &choice) != 0 || choice <= 0) return false;
                if (choice == 4 && !chooseLanguage(language)) return false;
            } while (choice == 4);
            if (choice == 3) { folder.clear(); continue; }
            revolt = choice == 2;
        }
        if (!game.available()) {
            auto &issue = game.base.failed() ? game.base.check : game.revolt.check;
            std::string message = "Cannot verify game data. Select the original DATA folder or the Syndicate Plus installation.\n";
            message += issue.filename;
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "OpenSynd", message.c_str(), nullptr);
            if (issue.issue == File::DataIssue::Manifest) return false;
            folder.clear();
            continue;
        }
        if (!saveInstallation(ini, game, revolt, language)) {
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "OpenSynd",
                                     "Cannot save settings. Check folder permissions.", nullptr);
            return false;
        }
        File::setDataPath(revolt ? game.revolt.directory : game.base.directory);
        return true;
    }
}
}
