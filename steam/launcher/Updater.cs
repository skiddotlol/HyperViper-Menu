using System;
using System.IO;
using System.Linq;
using System.Net;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

namespace HyperViper.Steam
{
    public sealed class Update { public Version Version; public string Build; public byte[] Launcher; }

    public sealed class Updater
    {
        const int Most = 20 << 20;
        readonly string address; readonly byte[] key; public readonly Version Mine;
        public Updater(string address, byte[] key, Version mine) { this.address = address; this.key = key; Mine = new Version(mine.Major, mine.Minor); }

        public Update Ask()
        {
            if (address == "") throw new IOException("This copy doesn't know where to look for updates.");
            var newest = Read(First(Most, 3000, Current(address), address));
            return newest.Version > Mine ? newest : null;
        }
        public Update Read(byte[] all)
        {
            int first = Line(all, 0), second = Line(all, first + 1);
            string line = Encoding.ASCII.GetString(all, 0, first), signature = Encoding.ASCII.GetString(all, first + 1, second - first - 1);
            if (!Signed(Encoding.ASCII.GetBytes(line), signature)) throw new IOException("Blocked: that isn't a real HyperViper update.");
            var m = Regex.Match(line, @"\AHyperViperSteam (\d{1,4}\.\d{1,4}) (\d{1,9}) ([0-9a-f]{64})\z");
            if (!m.Success) throw new IOException("Blocked: that update isn't for this launcher.");
            var launcher = all.Skip(second + 1).ToArray();
            using (var sha = SHA256.Create())
                if (launcher.Length != int.Parse(m.Groups[2].Value) || BitConverter.ToString(sha.ComputeHash(launcher)).Replace("-", "").ToLowerInvariant() != m.Groups[3].Value) throw new IOException("The download was damaged. Try again.");
            return new Update { Version = new Version(m.Groups[1].Value), Build = BuildIn(Encoding.GetEncoding(28591).GetString(launcher)), Launcher = launcher };
        }
        public static string BuildIn(string text) { var m = Regex.Match(text, "HyperViperBuild:([0-9a-f]{7})\n"); return m.Success ? m.Groups[1].Value : "?"; }
        static int Line(byte[] all, int from)
        {
            for (int i = from; i < Math.Min(all.Length, from + 1000); i++) if (all[i] == '\n') return i;
            throw new IOException("The update couldn't be read.");
        }
        bool Signed(byte[] line, string signature)
        {
            try
            {
                byte[] header = { 0x45, 0x43, 0x53, 0x31, 32, 0, 0, 0 };
                using (var k = CngKey.Import(header.Concat(key).ToArray(), CngKeyBlobFormat.EccPublicBlob)) using (var e = new ECDsaCng(k) { HashAlgorithm = CngAlgorithm.Sha256 })
                    return e.VerifyData(line, Plain(Convert.FromBase64String(signature)));
            }
            catch (Exception) { return false; }
        }
        static byte[] Plain(byte[] der)
        {
            var both = new byte[64]; int at = 2;
            if (der[0] != 0x30 || der[1] != der.Length - 2) throw new FormatException();
            for (int i = 0; i < 2; i++)
            {
                if (der[at] != 2) throw new FormatException();
                var n = der.Skip(at + 2).Take(der[at + 1]).SkipWhile(b => b == 0).ToArray(); at += 2 + der[at + 1];
                n.CopyTo(both, 32 * i + 32 - n.Length);
            }
            if (at != der.Length) throw new FormatException();
            return both;
        }

        static string Current(string url)
        {
            var m = Regex.Match(url, @"\A(https://raw\.githubusercontent\.com/)([^/]+/[^/]+)/([^/]+)/(.+)\z");
            if (!m.Success) return url;
            try
            {
                string list = Encoding.UTF8.GetString(Get("https://github.com/" + m.Groups[2].Value + ".git/info/refs?service=git-upload-pack", 1 << 20));
                var commit = Regex.Match(list, "[0-9a-f]{4}([0-9a-f]{40}) refs/heads/" + Regex.Escape(m.Groups[3].Value) + "\n");
                if (commit.Success) return m.Groups[1].Value + m.Groups[2].Value + "/" + commit.Groups[1].Value + "/" + m.Groups[4].Value;
            }
            catch (IOException) { }
            return url;
        }
        public static byte[] First(int most, int wait, params string[] urls)
        {
            IOException why = null;
            for (int round = 0; round < 2; round++)
            {
                if (round > 0) System.Threading.Thread.Sleep(wait);
                foreach (var url in urls)
                    try { return Get(url, most); } catch (IOException e) { why = e; }
            }
            throw why;
        }
        static byte[] Get(string url, int most)
        {
            ServicePointManager.SecurityProtocol |= (SecurityProtocolType)3072;
            try
            {
                var ask = (HttpWebRequest)WebRequest.Create(url); ask.UserAgent = "HyperViper-Launcher"; ask.Timeout = ask.ReadWriteTimeout = 15000;
                using (var answer = ask.GetResponse()) using (var from = answer.GetResponseStream()) using (var to = new MemoryStream())
                {
                    var part = new byte[65536]; int n;
                    while ((n = from.Read(part, 0, part.Length)) > 0) { to.Write(part, 0, n); if (to.Length > most) throw new IOException("That update is too big."); }
                    return to.ToArray();
                }
            }
            catch (WebException e)
            {
                bool none = (e.Response as HttpWebResponse)?.StatusCode == HttpStatusCode.NotFound;
                throw new IOException(none ? "There are no updates yet." : "Couldn't look for updates. Check your internet and try again.");
            }
        }

        public static void Replace(string file, byte[] with)
        {
            string part = file + ".new", old = file + ".old";
            File.WriteAllBytes(part, with);
            if (File.Exists(old)) File.Delete(old);
            File.Move(file, old);
            try { File.Move(part, file); } catch (Exception) { File.Move(old, file); throw; }
        }
        public static bool CleanUp(string file)
        {
            try { File.Delete(file + ".old"); return true; } catch (IOException) { return false; } catch (UnauthorizedAccessException) { return false; }
        }
    }
}
