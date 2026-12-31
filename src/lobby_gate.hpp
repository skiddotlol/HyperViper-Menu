// SPDX-License-Identifier: GPL-3.0-or-later
// Decides whether mods may run.
#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <vector>

enum class Lobby { Unknown, NotInRoom, Public, Private, Modded };

struct LobbyInfo {
    std::optional<bool> inRoom;
    std::optional<bool> isPrivate;
    std::optional<std::string> gameMode;
};

inline bool isModdedGameMode(std::string_view s) {
    std::vector<std::string_view> fields;
    for (size_t start = 0;;) {
        size_t end = s.find(';', start);
        fields.push_back(s.substr(start, end == s.npos ? s.npos : end - start));
        if (end == s.npos) break;
        start = end + 1;
    }
    if (fields.size() != 5) return false;
    auto modded = [](std::string_view f) { return f.find("MODDED_") != f.npos; };
    return modded(fields[1]) || modded(fields[2]);
}

inline Lobby classifyLobby(LobbyInfo const& i) {
    if (!i.inRoom) return Lobby::Unknown;
    if (!*i.inRoom) return Lobby::NotInRoom;
    if (i.isPrivate && *i.isPrivate) return Lobby::Private;
    if (i.gameMode && isModdedGameMode(*i.gameMode)) return Lobby::Modded;
    return i.isPrivate && i.gameMode ? Lobby::Public : Lobby::Unknown;
}

// Where the mods that tag other players can work at all. Overridden below when HV_FORCE_ALLOW_ALL_LOBBIES is on.
#ifdef HV_FORCE_ALLOW_ALL_LOBBIES
inline bool canAgree(LobbyInfo const&) { return true; }
#else
inline bool canAgree(LobbyInfo const& i) { auto l = classifyLobby(i); return l == Lobby::Private || l == Lobby::Modded; }
#endif
// In this one they work on everyone, because people only get in by typing its code. It has to be private. In any
// other, only on players who agreed (consent.hpp).
inline constexpr std::string_view kClubCode = "HYPERVIPER";
inline bool isClubLobby(LobbyInfo const& i, std::string_view code) {
    if (!i.inRoom.value_or(false) || !i.isPrivate.value_or(false) || code.size() != kClubCode.size()) return false;
    for (size_t n = 0; n < code.size(); n++)
        if ((code[n] >= 'a' && code[n] <= 'z' ? char(code[n] - 32) : code[n]) != kClubCode[n]) return false;
    return true;
}

// Transparent opt-in for development builds. It is not enabled by default.
#ifdef HV_FORCE_ALLOW_ALL_LOBBIES
inline bool modsAllowed(Lobby) { return true; }
#else
inline bool modsAllowed(Lobby l) { return l == Lobby::NotInRoom || l == Lobby::Private || l == Lobby::Modded; }
#endif

inline char const* lobbyText(Lobby l) {
#ifdef HV_FORCE_ALLOW_ALL_LOBBIES
    return "Lobby restriction overridden";
#else
    switch (l) {
        case Lobby::NotInRoom: return "Not in a lobby";
        case Lobby::Public:    return "LOCKED: public lobby";
        case Lobby::Private:   return "Private lobby";
        case Lobby::Modded:    return "Modded lobby";
        case Lobby::Unknown:   break;
    }
    return "LOCKED: can't check lobby";
#endif
}
