using System;
using System.IO;
using System.Linq;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Threading;
using HyperViper.Steam;

static class UpdaterTests
{
    public static void Run(Action<bool, string> check, string folder)
    {
        byte[] F(string n) => File.ReadAllBytes(Path.Combine(folder, n));
        byte[] key = F("key"), good = F("good"); var mine = new Version(1, 9, 0, 0); var u = new Updater("", key, mine);
        void Refused(byte[] b, string why, string what)
        {
            try { u.Read(b); check(false, what + " is accepted"); } catch (IOException e) { check(e.Message.Contains(why), what + ": " + e.Message); }
        }
        var got = u.Read(good); check(got.Version == new Version(1, 10) && got.Launcher.SequenceEqual(F("launcher")) && got.Build == "12ab34c", "a real update"); check(u.Read(F("many1")).Build == "?", "a build number from nowhere");
        for (int i = 0; i < 60; i++) check(u.Read(F("many" + i)).Version.Minor == i, "signature " + i);
        Refused(F("stranger"), "Blocked", "another key"); Refused(F("menu"), "Blocked", "the headset's update"); Refused(F("words"), "Blocked", "a signed line of another kind");
        Refused(good.Take(good.Length - 1).ToArray(), "damaged", "half a download"); Refused(new byte[0], "couldn't be read", "nothing"); Refused(Encoding.ASCII.GetBytes("<html>\n\nno"), "Blocked", "a web page");
        for (int i = 0; i < good.Length; i += 5) { var bad = (byte[])good.Clone(); bad[i] ^= 1; try { u.Read(bad); check(false, "a changed update is accepted at " + i); } catch (IOException) { } }

        var site = new TcpListener(IPAddress.Loopback, 0); site.Start(); string url = "http://127.0.0.1:" + ((IPEndPoint)site.LocalEndpoint).Port + "/x"; byte[] page = good; string state = "200 OK";
        var worker = new Thread(() =>
        {
            try
            {
                while (true)
                    using (var c = site.AcceptTcpClient()) using (var s = c.GetStream())
                    {
                        var b = new byte[4096]; s.Read(b, 0, b.Length); var head = Encoding.ASCII.GetBytes("HTTP/1.1 " + state + "\r\nContent-Length: " + page.Length + "\r\nConnection: close\r\n\r\n");
                        s.Write(head, 0, head.Length); s.Write(page, 0, page.Length);
                    }
            }
            catch (Exception) { }
        }) { IsBackground = true };
        worker.Start();
        string Problem(string a) { try { new Updater(a, key, mine).Ask(); return "none"; } catch (IOException e) { return e.Message; } }
        check(new Updater(url, key, mine).Ask().Version == new Version(1, 10), "1.10 isn't newer than 1.9");
        check(new Updater(url, key, new Version(1, 10, 0, 0)).Ask() == null && new Updater(url, key, new Version(2, 0, 0, 0)).Ask() == null, "it goes back to an older version");
        check(Updater.First(1 << 20, 50, "http://127.0.0.1:1/x", url).Length == good.Length, "the second address, when the first doesn't work");
        state = "404 Not Found"; check(Problem(url).Contains("no updates yet"), "nothing published: " + Problem(url));
        site.Stop(); check(Problem(url).Contains("internet"), "no internet: " + Problem(url)); check(Problem("").Contains("where to look"), "no address");

        string me = Path.Combine(folder, "me.exe"); File.WriteAllText(me, "one");
        Updater.Replace(me, new byte[] { 2 }); check(File.ReadAllBytes(me).Length == 1 && File.ReadAllText(me + ".old") == "one" && !File.Exists(me + ".new"), "replace");
        Updater.Replace(me, new byte[] { 3, 3 }); check(File.ReadAllBytes(me).Length == 2, "replace again");
        check(Updater.CleanUp(me) && !File.Exists(me + ".old") && Updater.CleanUp(me), "clean up");
    }
}
