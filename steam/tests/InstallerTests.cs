using System;
using System.IO;
using HyperViper.Steam;

static class InstallerTests
{
    public static void Run(Action<bool, string> check)
    {
        string root = Path.Combine(Path.GetTempPath(), "hv-test-" + Guid.NewGuid().ToString("N"));
        string steam = Path.Combine(root, "Steam"), library = Path.Combine(root, "My Games"), game = Path.Combine(library, "steamapps", "common", "Gorilla Tag");
        try
        {
            Directory.CreateDirectory(Path.Combine(steam, "steamapps")); Directory.CreateDirectory(Path.Combine(game, "Gorilla Tag_Data"));
            byte[] native = { 7, 7 }, menu = { 5 };
            var i = new Installer(new byte[] { 1, 2, 3 }, menu, native);
            check(!i.Find(new[] { steam, null, Path.Combine(root, "nothing") }, null) && !i.Installed && !i.HasBepInEx, "finds a game that isn't there");
            File.WriteAllText(Path.Combine(steam, "steamapps", "libraryfolders.vdf"), "\"libraryfolders\"\n{\n \"0\"\n {\n  \"path\"\t\t\"" + steam.Replace("\\", "\\\\") + "\"\n }\n \"1\"\n {\n  \"path\"\t\t\"" + library.Replace("\\", "\\\\") + "\"\n }\n}");
            string manifest = Path.Combine(library, "steamapps", "appmanifest_1533390.acf");
            File.WriteAllText(manifest, "\"AppState\"\n{\n \"installdir\"\t\t\"..\\\\..\"\n}"); File.WriteAllText(Path.Combine(game, Installer.Exe), "");
            check(!i.Find(new[] { steam }, null), "follows a strange folder name");
            File.WriteAllText(manifest, "\"AppState\"\n{\n \"installdir\"\t\t\"Gorilla Tag\"\n}");
            check(i.Find(new[] { steam }, "C:\\nope|<>") && i.Game == game, "doesn't find the game in a second library");
            check(new Installer(new byte[1], menu, native).Find(new string[0], game), "doesn't take a chosen folder");
            bool refused = false; try { i.Install(Kind.Menu); } catch (InvalidOperationException) { refused = true; }
            check(refused && !Directory.Exists(Path.Combine(game, "BepInEx")), "installs without BepInEx");
            Directory.CreateDirectory(Path.Combine(game, "BepInEx", "core")); File.WriteAllText(Path.Combine(game, "BepInEx", "core", "BepInEx.dll"), ""); File.WriteAllText(Path.Combine(game, "winhttp.dll"), "");
            string other = Path.Combine(game, "BepInEx", "plugins", "Other.dll"); Directory.CreateDirectory(Path.GetDirectoryName(other)); File.WriteAllText(other, "other");
            i.Install(Kind.Bot); check(i.Installed && i.UpToDate && i.Now == Kind.Bot && !i.Ready(Kind.Menu) && File.ReadAllBytes(i.Target).Length == 3, "install");
            var newer = new Installer(new byte[] { 9 }, menu, native); newer.Find(new[] { steam }, null);
            check(newer.Installed && !newer.UpToDate, "an old one looks new"); newer.Install(newer.Now); newer.Install(newer.Now);
            check(newer.UpToDate && Directory.GetFiles(Path.GetDirectoryName(i.Target)).Length == 1, "update leaves files behind");
            string folder = Path.GetDirectoryName(i.Target);
            newer.Install(Kind.Menu);
            check(newer.Now == Kind.Menu && newer.UpToDate && newer.Ready(Kind.Menu) && !newer.Ready(Kind.Bot) && Directory.GetFiles(folder).Length == 2 && File.ReadAllBytes(newer.Target)[0] == 5 && File.ReadAllBytes(newer.Native).Length == 2, "switching to the menu");
            var third = new Installer(new byte[] { 9 }, menu, new byte[] { 8, 8 }); third.Find(new[] { steam }, null);
            check(third.Installed && third.Now == Kind.Menu && !third.UpToDate, "an old menu looks new"); third.Install(third.Now); check(third.UpToDate && File.ReadAllBytes(third.Native)[0] == 8, "updating the menu");
            File.Delete(third.Target); check(third.Installed && !third.UpToDate, "half a menu looks right"); third.Install(Kind.Menu); check(third.UpToDate, "repairing it");
            newer.Install(Kind.Bot); check(newer.Now == Kind.Bot && newer.UpToDate && Directory.GetFiles(folder).Length == 1, "switching back to the bot");
            newer.Install(Kind.Menu);
            var bot = new BotSettings(game); bot.Read();
            check(!bot.On && bot.Code == "" && bot.Doing == "", "a bot before there are settings");
            bot.Switch(true); string first = bot.Code;
            check(bot.On && BotSettings.IsCode(first) && HyperViper.Wire.IsCode(first), "switching the bot on");
            string settings = Path.Combine(game, "BepInEx", "config", "com.hyperviper.menu.cfg");
            File.WriteAllText(settings, "## Settings file\r\n\r\n[Bot]\r\n\r\n# Default value: false\r\nEnabled = true\r\n\r\n# PairingCode = AAAA\r\nPairingCode = AB23\r\n\r\n[Menu]\r\n\r\nKey = F8\r\nEnabled = other\r\n");
            var again = new BotSettings(game); again.Read(); check(again.On && again.Code == "AB23", "reads the game's own file");
            again.Switch(false); string text = File.ReadAllText(settings);
            check(!again.On && again.Code == "AB23" && text.Contains("[Menu]\r\n\r\nKey = F8\r\nEnabled = other\r\n") && text.Contains("## Settings file") && text.Contains("# PairingCode = AAAA"), "changes other settings");
            again.ChangeCode(); check(!again.On && again.Code != "AB23" && BotSettings.IsCode(again.Code), "new code");
            File.WriteAllText(Path.Combine(game, "BepInEx", "config", "com.hyperviper.menu.status.txt"), "Controlled: Drive"); again.Read(); check(again.Doing == "Controlled: Drive", "status");
            newer.Remove(); newer.Remove();
            check(!newer.Installed && !Directory.Exists(Path.GetDirectoryName(i.Target)) && File.ReadAllText(other) == "other", "remove touches something else");
        }
        finally { if (Directory.Exists(root)) Directory.Delete(root, true); }
    }
}
