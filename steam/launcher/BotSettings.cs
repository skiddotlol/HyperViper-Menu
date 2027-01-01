using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;

namespace HyperViper.Steam
{
    public sealed class BotSettings
    {
        const string Letters = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
        readonly string file, status;
        public bool On { get; private set; }
        public string Code { get; private set; } = "";
        public string Doing { get; private set; } = "";
        public BotSettings(string game)
        {
            string folder = Path.Combine(game, "BepInEx", "config");
            file = Path.Combine(folder, "com.hyperviper.menu.cfg"); status = Path.Combine(folder, "com.hyperviper.menu.status.txt");
        }
        static string[] Lines(string f) { try { return File.ReadAllLines(f); } catch (IOException) { return new string[0]; } catch (UnauthorizedAccessException) { return new string[0]; } }
        static bool Is(string line, string name) => line.Split('=')[0].Trim() == name && line.Contains("=");
        public static bool IsCode(string c) => c != null && c.Length == 4 && c.All(l => Letters.IndexOf(l) >= 0);

        public void Read()
        {
            string on = "", code = "", section = "";
            foreach (string line in Lines(file))
            {
                if (line.StartsWith("[")) section = line.Trim();
                if (section != "[Bot]" || line.StartsWith("#")) continue;
                if (Is(line, "Enabled")) on = line.Split('=')[1].Trim();
                if (Is(line, "PairingCode")) code = line.Split('=')[1].Trim();
            }
            On = on.Equals("true", StringComparison.OrdinalIgnoreCase); Code = IsCode(code) ? code : "";
            string said = Lines(status).FirstOrDefault() ?? ""; Doing = said.Length > 60 ? said.Substring(0, 60) : said;
        }
        public void Switch(bool on) { Read(); Write(on, Code == "" ? NewCode() : Code); }
        public void ChangeCode() { Read(); Write(On, NewCode()); }
        static string NewCode()
        {
            var b = new byte[4]; using (var r = RandomNumberGenerator.Create()) r.GetBytes(b);
            return new string(b.Select(x => Letters[x % Letters.Length]).ToArray());
        }
        void Write(bool on, string code)
        {
            var lines = Lines(file).ToList();
            if (File.Exists(file) && lines.Count == 0 && new FileInfo(file).Length > 0) throw new IOException("The settings are busy. Try again.");
            int at = lines.FindIndex(l => l.Trim() == "[Bot]");
            if (at < 0) { if (lines.Count > 0) lines.Add(""); at = lines.Count; lines.Add("[Bot]"); }
            Put(lines, at, "PairingCode", code); Put(lines, at, "Enabled", on ? "true" : "false");
            Directory.CreateDirectory(Path.GetDirectoryName(file));
            File.WriteAllLines(file + ".new", lines);
            if (File.Exists(file)) File.Replace(file + ".new", file, null); else File.Move(file + ".new", file);
            Read();
        }
        static void Put(List<string> lines, int section, string name, string value)
        {
            for (int i = section + 1; i < lines.Count && !lines[i].StartsWith("["); i++)
                if (!lines[i].StartsWith("#") && Is(lines[i], name)) { lines[i] = name + " = " + value; return; }
            lines.Insert(section + 1, name + " = " + value);
        }
    }
}
