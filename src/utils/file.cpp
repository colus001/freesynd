/************************************************************************
 *                                                                      *
 *  FreeSynd - a remake of the classic Bullfrog game "Syndicate".       *
 *                                                                      *
 *   Copyright (C) 2005  Stuart Binge  <skbinge@gmail.com>              *
 *   Copyright (C) 2005  Joost Peters  <joostp@users.sourceforge.net>   *
 *   Copyright (C) 2006  Trent Waddington <qg@biodome.org>              *
 *   Copyright (C) 2010  Benoit Blancard <benblan@users.sourceforge.net>*
 *   Copyright (C) 2011  Joey Parrish  <joey.parrish@gmail.com>         *
 *                                                                      *
 *    This program is free software;  you can redistribute it and / or  *
 *  modify it  under the  terms of the  GNU General  Public License as  *
 *  published by the Free Software Foundation; either version 2 of the  *
 *  License, or (at your option) any later version.                     *
 *                                                                      *
 *    This program is  distributed in the hope that it will be useful,  *
 *  but WITHOUT  ANY WARRANTY;  without even  the implied  warranty of  *
 *  MERCHANTABILITY  or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU  *
 *  General Public License for more details.                            *
 *                                                                      *
 *    You can view the GNU  General Public License, online, at the GNU  *
 *  project's  web  site;  see <http://www.gnu.org/licenses/gpl.html>.  *
 *  The full text of the license is also included in the file COPYING.  *
 *                                                                      *
 ************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <ctype.h>
#include <iostream>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cerrno>

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#endif

#include "file.h"
#include "ccrc32.h"
#include "dernc.h"
#include "log.h"
#include "portablefile.h"

std::string File::dataPath_ = "./data/";
std::string File::ourDataPath_ = "./data/";
std::string File::homePath_ = "./";
bool File::revolt_ = false;

/*!
 * The methods returns a string composed of the root path and given file name.
 * No control is made on the result format or file existence.
 * \param filename The relative path to one of the original data files.
 * \param uppercase If true, the resulting string will uppercased.
 */
static std::string dataName(const std::string& filename, bool uppercase, bool expansion) {
    std::string second_part = filename;

    std::string::iterator it;
    for (it = second_part.begin(); it != second_part.end(); it++) {
        *it = tolower(static_cast<unsigned char>(*it));
    }
    if (expansion) {
        if (second_part == "hspr-0.tab" || second_part == "hspr-0.dat" ||
            second_part == "mspr-0.tab" || second_part == "mspr-0.dat")
            second_part.insert(6, "-d");
        if (second_part == "sound-0.tab" || second_part == "sound-0.dat")
            second_part[6] = 'd';
    }
    if (uppercase) {
        for (char &c : second_part) c = toupper(static_cast<unsigned char>(c));
    }

    return second_part;
}

std::string File::originalDataFullPath(const std::string& filename, bool uppercase) {
    return dataPath_ + dataName(filename, uppercase, revolt_);
}

/*!
 * The methods returns a string composed of the root path and given file name.
 * No control is made on the result format or file existence.
 * \param filename The relative path to one of our data files.
 */
std::string File::dataFullPath(const std::string& filename) {
    return ourDataPath_ + filename;
}

void File::getFullPathForSaveSlot(int slot, std::string &path) {
    path.erase();

    path.append(homePath_);
    char c = path[path.size() - 1];
    if (c != '\\' && c != '/')
        path.append("/");
    path.append(revolt_ ? "save-revolt/" : "save/");
    if (slot >= 10) path.append("opensynd/");

    std::ostringstream out;
    if (slot < 10) {
        out << "0";
    }
    out << slot << ".fsg";

    path.append(out.str());
}

/*!
 * \return NULL if file cannot be read.
 */
uint8 *File::loadOriginalFileToMem(const std::string& filename, int &filesize) {
    // try lowercase, then uppercase.
    FILE *fp = fopen(originalDataFullPath(filename, false).c_str(), "rb");
    if (!fp) fp = fopen(originalDataFullPath(filename, true).c_str(), "rb");

    if (fp) {
        fseek(fp, 0, SEEK_END);
        filesize = ftell(fp);
        uint8 *mem = new uint8[filesize + 1];
        mem[filesize] = '\0';
        fseek(fp, 0, SEEK_SET);
        size_t  n = fread(mem, 1, filesize, fp);
        if (n == 0) {
            FSERR(Log::k_FLG_IO, "File", "loadFileToMem", ("WARN: File '%s' (using path: '%s') is empty\n",
               filename.c_str(), dataPath_.c_str()));
         }
        fclose(fp);
        return mem;
    }

    // If we're here, there's a problem
    FSERR(Log::k_FLG_IO, "File", "loadFileToMem", ("ERROR: Couldn't open file '%s' (using path: '%s')\n",
       filename.c_str(), dataPath_.c_str()));

    filesize = 0;
    return NULL;
}

FILE *File::openOriginalFile(const std::string& filename) {
    // try lowercase, then uppercase.
    FILE *fp = fopen(originalDataFullPath(filename, false).c_str(), "r");
    if (!fp) fp = fopen(originalDataFullPath(filename, true).c_str(), "r");
    return fp;
}

void File::setDataPath(const std::string& path) {
    dataPath_ = path;
    // Plus has a separate launcher DATA directory. Prefer the base campaign.
    for (const char *sub : {"", "SYNDICAT/DATA/", "syndicat/data/", "DATA/", "data/"}) {
        const std::string candidate = path + sub;
        if (std::ifstream(candidate + "GAME01.DAT") || std::ifstream(candidate + "game01.dat")) {
            dataPath_ = candidate;
            break;
        }
    }
    revolt_ = std::ifstream(dataPath_ + "HSPR-0-D.TAB").good() ||
              std::ifstream(dataPath_ + "hspr-0-d.tab").good();
    LOG(Log::k_FLG_IO, "File", "setDataPath", ("set data path to %s", dataPath_.c_str()));
}

bool File::verifyOriginalData() {
    const auto result = inspectData(dataPath_, revolt_);
    if (result.issue != DataIssue::None) {
        fprintf(stderr, "Could not verify game data: %s\n", result.filename.c_str());
        return false;
    }
    printf("Verified 382 files: %s\n", result.edition.c_str());
    return true;
}

File::Verification File::inspectData(const std::string& directory, bool expansion) {
    const Verification invalidManifest{DataIssue::Manifest, "ref/original_data.crc", ""};
    std::ifstream manifest(dataFullPath("ref/original_data.crc"));
    if (!manifest) return invalidManifest;
    CCRC32 crc;
    crc.Initialize();
    const char *editions[] = {"Syndicate", "Plus", "Plus SB16", "American Revolt", "American Revolt SB16"};
    unsigned candidates = expansion ? 0x18 : 0x07;
    unsigned count = 0;
    std::string line;
    while (std::getline(manifest, line)) {
        std::istringstream row(line);
        std::string name;
        if (!(row >> name) || name[0] == '#' || name[0] == ';') continue;
        unsigned expected[5];
        if (!(row >> std::hex >> expected[0])) return invalidManifest;
        for (int i = 1; i < 5; ++i) {
            expected[i] = expected[i-1];
            row >> std::ws;
            if (row.eof()) {
                std::fill(expected + i, expected + 5, expected[i-1]);
                break;
            }
            if (row.peek() == '-') row.get();
            else if (!(row >> expected[i])) return invalidManifest;
        }

        const auto filename = dataName(name, false, expansion);
        std::ifstream input(directory + filename, std::ios::binary);
        if (!input && errno == ENOENT)
            input.open(directory + dataName(name, true, expansion), std::ios::binary);
        if (!input)
            return {errno == ENOENT ? DataIssue::Missing : DataIssue::Access, filename, ""};
        unsigned actual = 0xffffffffu;
        unsigned char buffer[32768];
        do {
            input.read(reinterpret_cast<char*>(buffer), sizeof buffer);
            crc.PartialCRC(&actual, buffer, input.gcount());
        } while (input);
        if (input.bad()) return {DataIssue::Access, filename, ""};
        actual ^= 0xffffffffu;
        // Require a consistent edition across the entire installation.
        for (int i = 0; i < 5; ++i) {
            if (actual != expected[i]) candidates &= ~(1u << i);
        }
        if (!candidates) return {DataIssue::Incompatible, filename, ""};
        ++count;
    }
    if (manifest.bad() || count != 382) return invalidManifest;
    for (int i = 0; i < 5; ++i)
        if (candidates & (1u << i)) return {DataIssue::None, "", editions[i]};
    return invalidManifest;
}

void File::setOurDataPath(const std::string& path) {
    ourDataPath_ = path;
    LOG(Log::k_FLG_IO, "File", "setOurDataPath", ("set our data path to %s", path.c_str()));
}

void File::setHomePath(const std::string& path) {
    homePath_ = path;
    LOG(Log::k_FLG_IO, "File", "setHomePath", ("set home path to %s", path.c_str()));
}

static uint8 *decodeOriginalFile(const std::string &filename, uint8 *data, int &filesize) {
    if (data && filesize >= 4) {
        if (READ_BE_UINT32(data) == RNC_SIGNATURE) {    //File is RNC compressed
            filesize = rnc::unpackedLength(data);
            assert(filesize > 0);
            uint8 *buffer = new uint8[filesize + 1];
            buffer[filesize] = '\0';
            int result = rnc::unpack(data, buffer);
            delete[] data;

            if (result < 0) {
                FSERR(Log::k_FLG_IO, "File", "loadFile", ("Error loading file: %s!", rnc::errorString(result)));
                filesize = 0;
                delete[] buffer;
                return NULL;
            }

            if (result != filesize) {
                FSERR(Log::k_FLG_IO, "File", "loadFile", ("Uncompressed size mismatch for file %s!\n", filename.c_str()));
                filesize = 0;
                delete[] buffer;
                return NULL;
            }

            return buffer;
        }
    }
    return data;
}

uint8 *File::loadOriginalFile(const std::string& filename, int &filesize) {
    uint8 *data = loadOriginalFileToMem(filename, filesize);
    return decodeOriginalFile(filename, data, filesize);
}

uint8 *File::loadBaseSpriteFile(const std::string &filename, int &filesize) {
    // Both Plus trees keep SYNDICAT and DATADISK side by side. Validate
    // optional common assets before passing them to the sprite decoder.
    std::ifstream manifest(dataFullPath("ref/original_data.crc"));
    std::string line;
    while (std::getline(manifest, line)) {
        std::istringstream row(line);
        std::string name;
        unsigned expected;
        if (!(row >> name >> std::hex >> expected) || name != filename) continue;
        uint8 *data = loadOriginalFileToMem("../../syndicat/data/" + name, filesize);
        if (!data) return nullptr;
        CCRC32 crc;
        crc.Initialize();
        if (crc.FullCRC(data, filesize) == expected)
            return decodeOriginalFile(name, data, filesize);
        delete[] data;
        break;
    }
    filesize = 0;
    return nullptr;
}

void File::processSaveFile(const std::string& filename, std::vector<std::string> &files) {
    size_t extPos = filename.find_last_of('.');
    if (extPos == std::string::npos) return;

    std::string name = filename.substr(0, extPos);
    std::string ext = filename.substr(extPos);
    if (ext.compare(".fsg") != 0) return;

    std::istringstream iss( name );
    int index;
    if ((iss >> index) && index >= 0 && index < 10 && size_t(index) < files.size()) {
        PortableFile infile;
        std::string full_filename;
        getFullPathForSaveSlot(index, full_filename);
        infile.open_to_read(full_filename.c_str());

        if (infile) {
            // FIXME: detect original game saves
            // Read version first
            unsigned char vMaj = infile.read8();
            unsigned char vMin = infile.read8();
            FormatVersion v(vMaj, vMin);
            // Read slot name
            if (v == 0x0100) {
                files[index] = infile.read_string(25, true);
            } else {
                files[index] = infile.read_string(31, true);
            }
        }
    }
}

/*!
 * Returns the list of names to display in load/save menu.
 * \param files
 */
void File::getGameSavedNames(std::vector<std::string> &files) {
    std::string savePath(homePath_);
    char c = savePath[savePath.size() - 1];
    if (c != '\\' && c != '/')
        savePath.append("/");
    savePath.append(revolt_ ? "save-revolt" : "save");

#ifdef _WIN32
    SECURITY_ATTRIBUTES sa;
    WIN32_FIND_DATA File;
    HANDLE hSearch;

    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = NULL;
    sa.bInheritHandle = TRUE;

    if (CreateDirectory(savePath.c_str(), &sa) == ERROR_PATH_NOT_FOUND) {
        FSERR(Log::k_FLG_IO, "File", "getGameSavedNames", ("Cannot create save directory in %s", homePath_.c_str()))
        return;
    }

    savePath.append("/*.fsg");
    hSearch = FindFirstFile(savePath.c_str(), &File);
    if (hSearch != INVALID_HANDLE_VALUE) {
        do {
            processSaveFile(File.cFileName, files);
        } while (FindNextFile(hSearch, &File));
    }
#else
    DIR * rep = opendir(savePath.c_str());
    struct dirent * ent;

    if (rep == NULL) {
        if (mkdir(savePath.c_str(), 0777) == -1) {  // Create the directory
            FSERR(Log::k_FLG_IO, "File", "getGameSavedNames", ("Cannot create save directory in %s", homePath_.c_str()))
            return;
         }
        rep = opendir(savePath.c_str());
    }

    while ((ent = readdir(rep)) != NULL) {
        processSaveFile(ent->d_name, files);
    }

    closedir(rep);
#endif
}
