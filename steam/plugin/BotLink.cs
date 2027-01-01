using System;
using System.Collections.Generic;
using System.IO;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Numerics;
using System.Security.Cryptography;
using System.Text;

namespace HyperViper
{
    public enum BotMode : byte { Stop, Human, Drive, Follow, Copy, Mirror, Ride, Dance, Record, Race }

    public struct Pose
    {
        public Vector3 At; public Quaternion Turn;
        public Pose(Vector3 at, Quaternion turn) { At = at; Turn = turn; }
    }
    public struct Monkey { public Pose Body, Head, Left, Right; public bool RealHands; }

    public class Control
    {
        public const byte Jump = 1, Come = 2;
        public BotMode Mode; public byte Buttons; public Vector2 Stick; public Monkey You; public string Room = "";
    }

    public static class Wire
    {
        public const int Port = 47811;
        public const byte Find = 1, Control = 2, Status = 3;
        const int Head = 17, Proof = 16;
        const string Letters = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
        static readonly byte[] Magic = Encoding.ASCII.GetBytes("HVB2");

        public static string NewCode()
        {
            var bytes = Random(4); var code = new char[4];
            for (int i = 0; i < 4; i++) code[i] = Letters[bytes[i] % Letters.Length];
            return new string(code);
        }
        public static bool IsCode(string code)
        {
            if (code == null || code.Length != 4) return false;
            foreach (char c in code) if (Letters.IndexOf(c) < 0) return false;
            return true;
        }
        public static byte[] Random(int n) { var b = new byte[n]; using (var r = RandomNumberGenerator.Create()) r.GetBytes(b); return b; }
        public static byte[] Key(string code)
        {
            var k = Encoding.ASCII.GetBytes("HyperViper Bot " + code);
            using (var sha = SHA256.Create()) for (int i = 0; i < 20000; i++) k = sha.ComputeHash(k);
            return k;
        }
        static byte[] Prove(byte[] key, byte[] data, int length)
        {
            using (var h = new HMACSHA256(key)) { var full = h.ComputeHash(data, 0, length); Array.Resize(ref full, Proof); return full; }
        }
        public static byte[] Pack(byte[] key, byte type, byte[] session, uint number, byte[] content)
        {
            var m = new byte[Head + content.Length + Proof];
            Magic.CopyTo(m, 0); m[4] = type; session.CopyTo(m, 5); BitConverter.GetBytes(number).CopyTo(m, 13); content.CopyTo(m, Head);
            Prove(key, m, Head + content.Length).CopyTo(m, Head + content.Length);
            return m;
        }
        public static bool Unpack(byte[] key, byte[] m, out byte type, out byte[] session, out uint number, out byte[] content)
        {
            type = 0; session = null; number = 0; content = null;
            if (m == null || m.Length < Head + Proof || m.Length > 400) return false;
            for (int i = 0; i < 4; i++) if (m[i] != Magic[i]) return false;
            int end = m.Length - Proof, wrong = 0;
            var proof = Prove(key, m, end);
            for (int i = 0; i < Proof; i++) wrong |= proof[i] ^ m[end + i];
            if (wrong != 0) return false;
            type = m[4]; session = Part(m, 5, 8); number = BitConverter.ToUInt32(m, 13); content = Part(m, Head, end - Head);
            return true;
        }
        static byte[] Part(byte[] m, int at, int n) { var p = new byte[n]; Array.Copy(m, at, p, 0, n); return p; }
        public static bool Same(byte[] a, byte[] b)
        {
            if (a == null || b == null || a.Length != b.Length) return false;
            for (int i = 0; i < a.Length; i++) if (a[i] != b[i]) return false;
            return true;
        }

        public static byte[] Report(byte state, int player, uint echo, string room)
        {
            var s = new MemoryStream(); var w = new BinaryWriter(s);
            w.Write(state); w.Write(player); w.Write(echo); w.Write(Encoding.ASCII.GetBytes(room == null || room.Length > 30 ? "" : room));
            return s.ToArray();
        }
        public static byte[] Write(Control c)
        {
            var s = new MemoryStream(); var w = new BinaryWriter(s);
            w.Write((byte)c.Mode); w.Write(c.Buttons); w.Write(c.Stick.X); w.Write(c.Stick.Y);
            foreach (var p in new[] { c.You.Body, c.You.Head, c.You.Left, c.You.Right })
            {
                w.Write(p.At.X); w.Write(p.At.Y); w.Write(p.At.Z);
                w.Write(p.Turn.X); w.Write(p.Turn.Y); w.Write(p.Turn.Z); w.Write(p.Turn.W);
            }
            var room = Encoding.ASCII.GetBytes(c.Room ?? "");
            w.Write((byte)room.Length); w.Write(room);
            return s.ToArray();
        }
        public static Control ReadControl(byte[] d)
        {
            if (d == null || d.Length < 123 || d[0] > (byte)BotMode.Race || d.Length != 123 + d[122] || d[122] > 12) return null;
            var f = new float[30];
            for (int i = 0; i < 30; i++)
            {
                f[i] = BitConverter.ToSingle(d, 2 + i * 4);
                if (float.IsNaN(f[i]) || Math.Abs(f[i]) > 20000) return null;
            }
            var pose = new Pose[4];
            for (int i = 0; i < 4; i++)
            {
                int k = 2 + i * 7; var q = new Quaternion(f[k + 3], f[k + 4], f[k + 5], f[k + 6]);
                if (Math.Abs(q.LengthSquared() - 1) > 0.1f) return null;
                pose[i] = new Pose(new Vector3(f[k], f[k + 1], f[k + 2]), Quaternion.Normalize(q));
            }
            for (int i = 1; i < 4; i++) if ((pose[i].At - pose[0].At).Length() > 8) return null;
            var stick = new Vector2(f[0], f[1]);
            if (stick.Length() > 1) stick = Vector2.Normalize(stick);
            string room = "";
            for (int i = 0; i < d[122]; i++)
            {
                char c = (char)d[123 + i];
                if (!(c >= 'A' && c <= 'Z') && !(c >= '0' && c <= '9')) return null;
                room += c;
            }
            return new Control { Mode = (BotMode)d[0], Buttons = d[1], Stick = stick, Room = room,
                                 You = new Monkey { Body = pose[0], Head = pose[1], Left = pose[2], Right = pose[3], RealHands = true } };
        }
    }

    public sealed class BotLink : IDisposable
    {
        public const double Lost = 1.0, Forget = 10.0;
        readonly byte[] key, session = Wire.Random(8);
        readonly int port;
        Socket socket; IPEndPoint headset;
        uint sent, last; double heard = -100, asked = -100, told = -100;
        readonly byte[] buffer = new byte[2048];
        public Control Latest { get; private set; }
        public int Refused { get; private set; }
        public string Problem { get; private set; } = "";

        public BotLink(string code, int port = Wire.Port) { key = Wire.Key(code); this.port = port; Open(); }
        void Open()
        {
            try { socket = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp) { Blocking = false, EnableBroadcast = true }; socket.Bind(new IPEndPoint(IPAddress.Any, 0)); Problem = ""; }
            catch (SocketException e) { socket = null; Problem = e.Message; }
        }
        public bool Connected(double now) => Latest != null && now - heard < Lost;

        public void Update(double now, byte state, int player = -1, string room = "")
        {
            if (socket == null) { if (now - asked > 5) { asked = now; Open(); } return; }
            for (int i = 0; i < 64; i++)
            {
                EndPoint from = new IPEndPoint(IPAddress.Any, 0); int n;
                try { if (socket.Available == 0) break; n = socket.ReceiveFrom(buffer, ref from); }
                catch (SocketException) { continue; }
                var m = new byte[n]; Array.Copy(buffer, m, n);
                Take(m, (IPEndPoint)from, now);
            }
            if (headset != null && now - heard > Forget) { headset = null; Latest = null; }
            if (headset == null || !Connected(now)) { if (now - asked >= 1) { asked = now; Ask(); } }
            if (headset != null && now - told >= 0.2) { told = now; Send(Wire.Status, Wire.Report(state, player, last, room), headset); }
        }
        void Take(byte[] m, IPEndPoint from, double now)
        {
            bool ok = Wire.Unpack(key, m, out byte type, out byte[] s, out uint number, out byte[] content)
                      && type == Wire.Control && Wire.Same(s, session) && number > last;
            var c = ok ? Wire.ReadControl(content) : null;
            if (c == null) { Refused++; return; }
            last = number; heard = now; headset = from; Latest = c;
        }
        void Send(byte type, byte[] content, IPEndPoint to)
        {
            try { socket.SendTo(Wire.Pack(key, type, session, ++sent, content), to); } catch (SocketException) { }
        }
        void Ask()
        {
            foreach (var a in Everyone()) Send(Wire.Find, new byte[0], new IPEndPoint(a, port));
        }
        static IEnumerable<IPAddress> Everyone()
        {
            var all = new List<IPAddress> { IPAddress.Loopback };
            try
            {
                foreach (var n in NetworkInterface.GetAllNetworkInterfaces())
                {
                    if (n.OperationalStatus != OperationalStatus.Up || n.NetworkInterfaceType == NetworkInterfaceType.Loopback) continue;
                    foreach (var u in n.GetIPProperties().UnicastAddresses)
                    {
                        if (u.Address.AddressFamily != AddressFamily.InterNetwork) continue;
                        byte[] ip = u.Address.GetAddressBytes(), mask = u.IPv4Mask.GetAddressBytes();
                        bool home = ip[0] == 10 || ip[0] == 192 && ip[1] == 168 || ip[0] == 172 && ip[1] >= 16 && ip[1] < 32;
                        if (!home || mask[0] == 0) continue;
                        for (int i = 0; i < 4; i++) ip[i] |= (byte)~mask[i];
                        all.Add(new IPAddress(ip));
                    }
                }
            }
            catch (Exception) { }
            if (all.Count == 1) all.Add(IPAddress.Broadcast);
            return all;
        }
        public void Dispose() { socket?.Close(); socket = null; }
    }
}
