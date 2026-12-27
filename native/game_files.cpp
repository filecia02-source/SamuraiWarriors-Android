// The game on the phone: its folder on the shared storage or in the app's own, the extracted files or a disc image.
// The xbe must be the one this executable was recompiled from; another release's would run its own data under this code.
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <cwctype>
#include <fstream>
#include <string>

#include "app/app.h"
#include "core/log.h"
#include "host.h"
#include "image_symbols.h"
#include "kernel/crypto.h"
#include "kernel/disc.h"

extern const char kImageSha1[];  // the xbe recompiled into this executable, written by CMake

namespace app {

extern std::filesystem::path g_game_dir;  // native/main.cpp: what host::GameDir reports

namespace {

namespace fs = std::filesystem;

std::string ReadSavedGameDir() {
    std::ifstream f(ExeDir() / "game_dir.txt");
    if (!f) return {};
    std::string line;
    std::getline(f, line);
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ')) line.pop_back();
    return line;
}

// where a player's copy is looked for: the user-picked folder first (saved in game_dir.txt), then standard folders
// at the top of the phone's storage and of each SD card, the app's own files folder, and the internal one
std::vector<fs::path> Candidates() {
    std::vector<fs::path> out;
    std::string saved = ReadSavedGameDir();
    if (!saved.empty()) out.push_back(fs::path(saved));
    out.push_back("/storage/emulated/0/SamuraiWarriors");
    out.push_back("/storage/emulated/0/Samurai Warriors");
    out.push_back("/storage/emulated/0/Android/data/com.filecia.samuraiwarriors/files/assets");
    out.push_back("/sdcard/SamuraiWarriors");
    out.push_back("/sdcard/Samurai Warriors");
    std::error_code ec;
    for (auto& e : fs::directory_iterator("/storage", ec))
        if (e.is_directory(ec) && e.path().filename() != "emulated" && e.path().filename() != "self") {
            out.push_back(e.path() / "SamuraiWarriors");
            out.push_back(e.path() / "Samurai Warriors");
        }
    out.push_back(ExeDir() / "assets");
    return out;
}

bool ReadHostFile(const fs::path& path, std::vector<uint8_t>& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), {});
    return true;
}

std::vector<fs::path> ListIsos(const fs::path& dir) {
    std::vector<fs::path> isos;
    std::error_code ec;
    for (auto& e : fs::directory_iterator(dir, ec)) {
        std::wstring ext = e.path().extension().wstring();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](wchar_t c) { return wchar_t(std::towlower(c)); });
        if (ext == L".iso" && e.is_regular_file(ec)) isos.push_back(e.path());
    }
    std::sort(isos.begin(), isos.end());
    return isos;
}

bool TryFindGame(GameFiles& game, fs::path& other_name) {
    std::vector<fs::path> dirs = Candidates();
    // Keep priority order (saved folder first) while removing duplicates
    std::vector<fs::path> unique_dirs;
    for (const auto& d : dirs) {
        if (std::find(unique_dirs.begin(), unique_dirs.end(), d) == unique_dirs.end()) unique_dirs.push_back(d);
    }

    other_name.clear();
    auto consider = [&](const fs::path& dir, const fs::path& name, std::vector<uint8_t> xbe,
                        std::unique_ptr<kernel::Disc> disc) {
        std::string sha = Sha1(xbe);
        bool match = sha == kImageSha1;
        LOGR("Game: %s in %s, sha1 %s%s", IMAGE_XBE, name.string().c_str(), sha.c_str(), match ? "" : ", another release");
        if (match) {
            game = {dir, std::move(xbe)};
            kernel::MountDisc(std::move(disc));
            return true;
        }
        if (other_name.empty()) other_name = name;
        return false;
    };

    for (const fs::path& dir : unique_dirs) {
        std::error_code ec;
        if (!fs::is_directory(dir, ec)) continue;
        std::vector<uint8_t> xbe;
        if (ReadHostFile(dir / IMAGE_XBE, xbe) && consider(dir, dir / IMAGE_XBE, std::move(xbe), nullptr)) {
            g_game_dir = dir;
            return true;
        }
    }
    for (const fs::path& dir : unique_dirs) {
        std::error_code ec;
        if (!fs::is_directory(dir, ec)) continue;
        for (const fs::path& iso : ListIsos(dir)) {
            auto disc = std::make_unique<kernel::Disc>();
            std::string error;
            std::vector<uint8_t> xbe;
            if (!disc->Open(iso, error)) {
                LOGW("game: %s: %s", iso.string().c_str(), error.c_str());
                continue;
            }
            if (!disc->Load(IMAGE_XBE, xbe)) {
                LOGW("game: %s has no %s", iso.string().c_str(), IMAGE_XBE);
                continue;
            }
            if (consider(dir, iso, std::move(xbe), std::move(disc))) {
                g_game_dir = dir;
                return true;
            }
        }
    }
    return false;
}

}  // namespace

std::string Sha1(const std::vector<uint8_t>& data) {
    alignas(8) uint8_t ctx[128];
    uint8_t digest[20];
    crypto::ShaInit(ctx);
    crypto::ShaUpdate(ctx, data.data(), data.size());
    crypto::ShaFinal(ctx, digest);
    std::string hex;
    for (uint8_t b : digest) {
        hex += "0123456789abcdef"[b >> 4];
        hex += "0123456789abcdef"[b & 15];
    }
    return hex;
}

bool FindGame(GameFiles& game) {
    fs::path warned_other;
    for (;;) {
        fs::path other_name;
        if (TryFindGame(game, other_name)) return true;
        if (!other_name.empty() && other_name != warned_other) {
            warned_other = other_name;
            ShowError(L"The game in " + std::wstring(other_name.wstring()) +
                      L" is a different release than this build was made from.");
        }
        // Wait cleanly while SWActivity lets the user grant storage access, pick a folder, or auto-extract a .zip.
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) return false;
        }
        SDL_Delay(250);
    }
}

}  // namespace app
