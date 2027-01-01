using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text.RegularExpressions;

namespace HyperViper.Steam
{
    public enum Kind { Menu, Bot }

    public sealed class Installer
    {
        public const string AppId = "1533390", Exe = "Gorilla Tag.exe";
        readonly byte[] bot, menu, native;
        public string Game { get; private set; }
        public Installer(byte[] bot, byte[] menu, byte[] native) { this.bot = bot; this.menu = menu; this.native = native; }

        public static bool IsGame(string folder)
        {
            try { return !string.IsNullOrEmpty(folder) && File.Exists(Path.Combine(folder, Exe)) && Directory.Exists(Path.Combine(folder, "Gorilla Tag_Data")); }
            catch (ArgumentException) { return false; }
        }
        public bool Find(IEnumerable<string> steamFolders, string chosen)
        {
            Game = IsGame(chosen) ? Path.GetFullPath(chosen) : steamFolders.SelectMany(Libraries).Select(InLibrary).FirstOrDefault(IsGame);
            return Game != null;
        }
        static IEnumerable<string> Libraries(string steam)
        {
            if (string.IsNullOrEmpty(steam)) yield break;
            yield return steam;
            string list = Path.Combine(steam, "steamapps", "libraryfolders.vdf"), text;
            try { text = File.ReadAllText(list); } catch (IOException) { yield break; } catch (UnauthorizedAccessException) { yield break; }
            foreach (Match m in Regex.Matches(text, "\"path\"\\s+\"((?:[^\"\\\\]|\\\\.)*)\"")) yield return m.Groups[1].Value.Replace("\\\\", "\\");
        }
        static string InLibrary(string library)
        {
            try
            {
                string text = File.ReadAllText(Path.Combine(library, "steamapps", "appmanifest_" + AppId + ".acf"));
                var m = Regex.Match(text, "\"installdir\"\\s+\"([^\"/\\\\:]+)\"");
                return m.Success && m.Groups[1].Value != ".." ? Path.Combine(library, "steamapps", "common", m.Groups[1].Value) : null;
            }
            catch (Exception e) when (e is IOException || e is UnauthorizedAccessException || e is ArgumentException || e is NotSupportedException) { return null; }
        }

        public bool HasBepInEx => Game != null && File.Exists(Path.Combine(Game, "BepInEx", "core", "BepInEx.dll")) && File.Exists(Path.Combine(Game, "winhttp.dll"));
        public string Target => Path.Combine(Game, "BepInEx", "plugins", "HyperViper", "HyperViper.dll");
        public string Native => Path.Combine(Game, "BepInEx", "plugins", "HyperViper", "HyperViper.native");
        public bool Installed => Game != null && (File.Exists(Target) || File.Exists(Native));
        public Kind Now => Game != null && File.Exists(Native) ? Kind.Menu : Kind.Bot;
        public bool Has(Kind kind) => Installed && Now == kind;
        public bool UpToDate => Ready(Now);
        public bool Ready(Kind kind)
        {
            try { return Has(kind) && Same(Target, kind == Kind.Menu ? menu : bot) && (kind == Kind.Bot || Same(Native, native)); }
            catch (IOException) { return false; }
        }
        static bool Same(string file, byte[] with) => File.Exists(file) && new FileInfo(file).Length == with.Length && Hash(File.ReadAllBytes(file)) == Hash(with);
        static string Hash(byte[] b) { using (var s = SHA256.Create()) return BitConverter.ToString(s.ComputeHash(b)); }

        public void Install(Kind kind)
        {
            if (!HasBepInEx) throw new InvalidOperationException("BepInEx isn't installed in the game yet.");
            Directory.CreateDirectory(Path.GetDirectoryName(Target));
            if (kind == Kind.Menu) { Put(Native, native); Put(Target, menu); }
            else { File.Delete(Native); Put(Target, bot); }
        }
        static void Put(string file, byte[] what)
        {
            if (Same(file, what)) return;
            string part = file + ".new";
            File.WriteAllBytes(part, what);
            if (File.Exists(file)) File.Replace(part, file, null); else File.Move(part, file);
        }
        public void Remove()
        {
            if (!Installed) return;
            File.Delete(Target); File.Delete(Native);
            string folder = Path.GetDirectoryName(Target);
            if (!Directory.EnumerateFileSystemEntries(folder).Any()) Directory.Delete(folder);
        }
    }
}
