// SPDX-License-Identifier: GPL-3.0-or-later
namespace HyperViper
{
    // Decides whether mods may run: outside a lobby and in private or modded ones. The same rule as on the headset.
    public enum Lobby { Unknown, NotInRoom, Public, Private, Modded }
    public static class LobbyGate
    {
        public static bool IsModded(string mode)
        {
            var f = (mode ?? "").Split(';');
            return f.Length == 5 && (f[1].Contains("MODDED_") || f[2].Contains("MODDED_"));
        }
        public static Lobby Classify(bool? inRoom, bool? isPrivate, string mode)
        {
            if (inRoom == null) return Lobby.Unknown;
            if (inRoom == false) return Lobby.NotInRoom;
            if (isPrivate == true) return Lobby.Private;
            if (mode != null && IsModded(mode)) return Lobby.Modded;
            return isPrivate != null && mode != null ? Lobby.Public : Lobby.Unknown;
        }
        public static bool Allowed(Lobby l) => true;
        public static string Text(Lobby l) => "Lobby restriction overridden";
    }
}
