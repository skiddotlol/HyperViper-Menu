using System;
using System.IO;
using System.Linq;
using System.Net;
using System.Net.Sockets;
using System.Numerics;
using System.Threading;
using HyperViper;

static class Tests
{
    static int failed;
    static void Check(bool ok, string what) { if (!ok) { failed++; Console.WriteLine("FAILED " + what); } }

    sealed class Map : IWorld
    {
        public float Step = 1e9f, High = 0, WallAt = 1e9f, Top = 0; public bool Empty;
        public float? Floor(Vector3 from, float deepest)
        {
            if (Empty) return null;
            float h = from.Z > WallAt ? Top : from.Z > Step ? High : 0;
            return from.Y >= h && from.Y - h <= deepest ? h : (float?)null;
        }
        public bool Wall(Vector3 from, Vector3 way, float d) => from.Z <= WallAt && from.Y < Top && way.Z > 0 && from.Z + way.Z * d > WallAt;
    }
    static Monkey You(Vector3 at, float look = 0)
    {
        var q = BotBrain.Yaw(look); Vector3 P(float x, float y, float z) => at + Vector3.Transform(new Vector3(x, y, z), q);
        return new Monkey { Body = new Pose(at, q), Head = new Pose(at, q), Left = new Pose(P(-.3f, -.4f, .3f), q), Right = new Pose(P(.35f, .2f, .4f), q), RealHands = true };
    }
    static Control Ask(BotMode m, Vector3 you, float x = 0, float y = 0, byte buttons = 0, float look = 0) => new Control { Mode = m, Stick = new Vector2(x, y), Buttons = buttons, You = You(you, look) };
    static float Flat(Vector3 v) => new Vector2(v.X, v.Z).Length();
    const float Dt = 1f / 60;

    static void Sane(Monkey m, string mode)
    {
        foreach (var p in new[] { m.Body, m.Head, m.Left, m.Right })
            Check(!float.IsNaN(p.At.Length()) && Math.Abs(p.Turn.Length() - 1) < 0.01f, mode + ": a broken pose");
        Check((m.Left.At - m.Body.At).Length() < 1.25f && (m.Right.At - m.Body.At).Length() < 1.25f, mode + ": arms too long");
    }
    static void Moves()
    {
        var far = new Vector3(5, .62f, 5); var map = new Map(); BotBrain b; Monkey m = default;
        BotBrain New() { var n = new BotBrain(map); n.Begin(new Pose(new Vector3(0, .62f, 0), Quaternion.Identity)); return n; }
        Check(new BotBrain(map).Think(Ask(BotMode.Drive, far), Dt) == null, "it moves before it knows where it is");
        Check(New().Think(null, Dt) == null, "it moves without a headset");

        b = New();
        for (int i = 0; i < 120; i++) m = b.Think(Ask(BotMode.Drive, far, 0, 1), Dt).Value;
        Check(m.Body.At.Z > 7 && m.Body.At.Z < 9.5f && Math.Abs(m.Body.At.X) < .01f && Math.Abs(m.Body.At.Y - .62f) < .05f, "drive forward: " + m.Body.At);
        b = New();
        for (int i = 0; i < 120; i++) m = b.Think(Ask(BotMode.Drive, far, 0, 1, 0, (float)Math.PI / 2), Dt).Value;
        Check(m.Body.At.X > 7 && Math.Abs(BotBrain.YawOf(m.Body.Turn) - Math.PI / 2) < .05, "drive goes where you look");

        Vector3 old = default; float slid = 0; int held = 0; bool raised = false;
        for (int i = 0; i < 240; i++)
        {
            m = b.Think(Ask(BotMode.Drive, far, 0, 1), Dt).Value; Sane(m, "drive");
            if (i > 100 && m.Left.At.Y < .045f && old.Y < .045f) { slid = Math.Max(slid, Flat(m.Left.At - old)); held++; }
            raised |= m.Left.At.Y > .1f; old = m.Left.At;
        }
        Console.WriteLine($"a hand on the ground slides {slid * 1000:0.0} mm in a frame, {held} of 139 frames down");
        Check(slid < .02f && held > 50 && raised, "hands slide over the ground");

        b = New(); float top = 0; int landed = 0;
        for (int i = 0; i < 180; i++) { m = b.Think(Ask(BotMode.Drive, far, 0, 0, Control.Jump), Dt).Value; top = Math.Max(top, m.Body.At.Y); if (i > 100 && Math.Abs(m.Body.At.Y - .62f) < .03f) landed++; }
        Check(top > 1.4f && top < 2.2f && landed == 79, $"one jump for one press: {top} {landed}");

        map.WallAt = 3; map.Top = 2; b = New();
        for (int i = 0; i < 300; i++) m = b.Think(Ask(BotMode.Drive, far, 0, 1), Dt).Value;
        Check(m.Body.At.Z < 3, "it drives through a wall");
        b = New();
        for (int i = 0; i < 600; i++) { m = b.Think(Ask(BotMode.Follow, new Vector3(0, 2.62f, 8)), Dt).Value; Sane(m, "follow"); }
        Check(m.Body.At.Z > 5.5f && Math.Abs(m.Body.At.Y - 2.62f) < .05f, "follow climbs over: " + m.Body.At);
        map.WallAt = 1e9f; b = New();
        for (int i = 0; i < 300; i++) m = b.Think(Ask(BotMode.Follow, far), Dt).Value;
        Check(Math.Abs(Flat(m.Body.At - far) - 1.5f) < .2f, "follow keeps its distance");
        for (int i = 0; i < 60; i++) m = b.Think(Ask(BotMode.Follow, far + new Vector3(100, 0, 0)), Dt).Value;
        Check(Flat(m.Body.At - far - new Vector3(100, 0, 0)) < 2, "follow is left behind");
        map.Empty = true; b = New();
        for (int i = 0; i < 300; i++) m = b.Think(Ask(BotMode.Drive, far), Dt).Value;
        Check(m.Body.At.Y > .4f, "it falls out of the map"); map.Empty = false;

        b = New(); var under = You(new Vector3(3, .9f, 4)); under.Body.Turn = Quaternion.CreateFromAxisAngle(Vector3.UnitZ, (float)Math.PI);
        for (int i = 0; i < 60; i++) { under.Body.At.X += .05f; m = b.Think(new Control { Mode = BotMode.Human, You = under }, Dt).Value; }
        Check(m.Body.At == under.Body.At && m.Body.Turn == under.Body.Turn && m.Head.Turn == under.Head.Turn && m.Left.At == under.Left.At && m.Right.Turn == under.Right.Turn && m.RealHands, "human changes the pose");
        for (int i = 0; i < 120; i++) m = b.Think(Ask(BotMode.Stop, far), Dt).Value;
        Check(Vector3.Transform(Vector3.UnitY, m.Body.Turn).Y > .99f && Math.Abs(m.Body.At.Y - .62f) < .05f, "it stays upside down");
        b = New(); bool left = false, right = false; var you = Vector3.Zero;
        for (int i = 0; i < 240; i++)
        {
            you = new Vector3(0, 1.04f, i * Dt * 3); m = b.Think(Ask(BotMode.Ride, you, 0, 1), Dt).Value; Sane(m, "ride");
            Check(Flat(m.Body.At - you) < .001f && Math.Abs(you.Y - m.Body.At.Y - .42f) < .03f, "it isn't under you");
            left |= m.Left.At.Y > .12f; right |= m.Right.At.Y > .12f;
        }
        Check(left && right, "it doesn't walk when you ride");

        var from = You(new Vector3(1, 1, 1), .7f); b = New();
        m = b.Think(new Control { Mode = BotMode.Copy, You = from }, Dt).Value;
        Check(((m.Left.At - m.Body.At) - (from.Left.At - from.Body.At)).Length() < 1e-4f && Math.Abs((m.Body.At - from.Body.At).Length() - 1.3f) < 1e-3f && m.RealHands, "copy");
        m = b.Think(new Control { Mode = BotMode.Mirror, You = from }, Dt).Value; Sane(m, "mirror");
        var n = Vector3.Transform(Vector3.UnitZ, from.Body.Turn);
        Check((m.Body.At - from.Body.At - 2 * n).Length() < 1e-3f && Vector3.Dot(Vector3.Transform(Vector3.UnitZ, m.Body.Turn), n) < -.999f, "mirror faces you");
        Check(Math.Abs(m.Left.At.Y - from.Right.At.Y) < 1e-4f && Math.Abs(m.Right.At.Y - from.Left.At.Y) < 1e-4f, "mirror swaps hands");

        foreach (var mode in new[] { BotMode.Copy, BotMode.Mirror })
        {
            b = New(); var bent = You(new Vector3(1, 1, 1)); m = b.Think(new Control { Mode = mode, You = bent }, Dt).Value; var spot = m.Body.At;
            bent.Body.Turn = Quaternion.CreateFromYawPitchRoll(.6f, .4f, .2f);
            for (int i = 0; i < 60; i++) m = b.Think(new Control { Mode = mode, You = bent }, Dt).Value;
            Check((m.Body.At - spot).Length() < 1e-3f, mode + " swings around you: " + (m.Body.At - spot).Length()); Sane(m, "bent " + mode);
            var up = Vector3.Transform(Vector3.UnitY, bent.Body.Turn); if (mode == BotMode.Mirror) up.Z = -up.Z;
            Check((Vector3.Transform(Vector3.UnitY, m.Body.Turn) - up).Length() < 1e-3f, mode + " doesn't bend");
            bent.Body.Turn = BotBrain.Yaw(1.6f); for (int i = 0; i < 120; i++) m = b.Think(new Control { Mode = mode, You = bent }, Dt).Value;
            Check((m.Body.At - spot).Length() > 1, mode + " doesn't come along when you turn around");
        }

        b = New(); float jumpy = 0; Monkey last = default;
        for (int i = 0; i < 60 * 17; i++) { m = b.Think(Ask(BotMode.Dance, far), Dt).Value; Sane(m, "dance"); if (i > 1) jumpy = Math.Max(jumpy, (m.Left.At - last.Left.At).Length()); last = m; }
        Check(jumpy < .1f, "dance jerks: " + jumpy);

        b = New(); Check(!b.HasRun, "a run from nothing");
        for (int i = 0; i < 180; i++) b.Think(Ask(BotMode.Record, new Vector3(i * Dt * 2, 1, 0)), Dt);
        Check(b.HasRun, "no run recorded");
        for (int i = 0; i < 90; i++) m = b.Think(Ask(BotMode.Race, far), Dt).Value;
        Check(Math.Abs(m.Body.At.X - 3) < .15f, "race: " + m.Body.At.X);
        for (int i = 0; i < 600; i++) m = b.Think(Ask(BotMode.Race, far), Dt).Value;
        Check(Math.Abs(m.Body.At.X - 5.96f) < .15f, "race end: " + m.Body.At.X);
        for (int i = 0; i < 60; i++) m = b.Think(Ask(BotMode.Stop, far), Dt).Value;
        var still = m.Body.At; for (int i = 0; i < 60; i++) m = b.Think(Ask(BotMode.Stop, far, 1, 1, Control.Jump), Dt).Value;
        Check((m.Body.At - still).Length() < .01f, "stop moves");
    }

    static byte[] Get(Socket s, byte[] key, byte want, out byte[] session, out EndPoint from)
    {
        var b = new byte[2048]; session = null; from = new IPEndPoint(IPAddress.Any, 0);
        for (int i = 0; i < 20; i++)
        {
            if (!s.Poll(100000, SelectMode.SelectRead)) return null;
            int n = s.ReceiveFrom(b, ref from); var m = b.Take(n).ToArray();
            if (Wire.Unpack(key, m, out byte type, out session, out _, out byte[] c) && type == want) return c;
        }
        return null;
    }
    static void Pairing()
    {
        for (int i = 0; i < 200; i++) Check(Wire.IsCode(Wire.NewCode()), "code");
        Check(!Wire.IsCode("abc") && !Wire.IsCode(null) && !Wire.IsCode("ABC0") && !Wire.IsCode("ABCD2345"), "bad codes");
        string code = "AB23"; byte[] key = Wire.Key(code), wrong = Wire.Key("AB24");
        const int port = 47899;
        using (var headset = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp))
        using (var link = new BotLink(code, port))
        {
            headset.Bind(new IPEndPoint(IPAddress.Loopback, port));
            double now = 100; link.Update(now, 1);
            Check(Get(headset, wrong, Wire.Find, out _, out _) == null, "a headset with another code sees it");
            now += 1; link.Update(now, 1);
            Check(Get(headset, key, Wire.Find, out byte[] session, out EndPoint bot) != null, "it doesn't ask for its headset");
            void Send(byte[] m) { headset.SendTo(m, bot); Thread.Sleep(15); now += .02; link.Update(now, 1); }
            var c = Ask(BotMode.Drive, new Vector3(1, 2, 3), .5f, -.25f, Control.Jump); c.Room = "MYROOM7"; var body = Wire.Write(c);

            Send(Wire.Pack(wrong, Wire.Control, session, 1, body)); Check(!link.Connected(now), "it listens to a wrong code");
            Send(Wire.Pack(key, Wire.Control, Wire.Random(8), 1, body)); Check(!link.Connected(now), "it listens to an old session");
            var good = Wire.Pack(key, Wire.Control, session, 5, body);
            for (int i = 0; i < good.Length; i += 7) { var bad = (byte[])good.Clone(); bad[i] ^= 1; Send(bad); }
            Check(!link.Connected(now), "it listens to a changed message");
            Send(good); var got = link.Latest;
            Check(link.Connected(now) && got.Mode == BotMode.Drive && got.Stick == new Vector2(.5f, -.25f) && got.Buttons == Control.Jump && got.Room == "MYROOM7" && (got.You.Right.At - c.You.Right.At).Length() < 1e-5f, "control doesn't arrive");
            while (Get(headset, key, Wire.Status, out _, out _) != null) { }
            now += .3; link.Update(now, 2, 7, "ROOM1"); var status = Get(headset, key, Wire.Status, out _, out _);
            Check(status != null && status.Length == 14 && status[0] == 2 && BitConverter.ToInt32(status, 1) == 7 && BitConverter.ToUInt32(status, 5) == 5 && System.Text.Encoding.ASCII.GetString(status, 9, 5) == "ROOM1", "no status");
            int before = link.Refused; Send(good); Check(link.Refused == before + 1, "it takes the same message twice");
            now += .9; link.Update(now, 1); Check(!link.Connected(now), "it goes on after losing the headset");
            Send(Wire.Pack(key, Wire.Control, session, 6, body)); Check(link.Connected(now), "it doesn't come back");
            now += 11; link.Update(now, 1); Check(link.Latest == null, "it remembers a lost headset");

            void Bad(Action<byte[]> change, string what) { var d = (byte[])body.Clone(); change(d); Check(Wire.ReadControl(d) == null, what); }
            Bad(d => d[0] = 10, "mode"); Bad(d => BitConverter.GetBytes(float.NaN).CopyTo(d, 2), "nan"); Bad(d => BitConverter.GetBytes(1e30f).CopyTo(d, 10), "far");
            Bad(d => d[122] = 200, "room length"); Bad(d => d[123] = (byte)'<', "room letters"); Bad(d => BitConverter.GetBytes(50f).CopyTo(d, 66), "arm length"); Bad(d => BitConverter.GetBytes(9f).CopyTo(d, 22), "turn");
            var random = new Random(1);
            for (int i = 0; i < 20000; i++) { var d = new byte[random.Next(0, 300)]; random.NextBytes(d); Wire.ReadControl(d); Wire.Unpack(key, d, out _, out _, out _, out _); }
        }
    }
    static void Lock()
    {
        bool Runs(bool? room, bool? hidden, string mode) => LobbyGate.Allowed(LobbyGate.Classify(room, hidden, mode));
        Check(Runs(false, null, null) && Runs(true, true, "forest;DEFAULT;Infection;;") && Runs(true, false, "forest;MODDED_DEFAULT;Casual;;") && Runs(true, false, "forest;DEFAULT;MODDED_Casual;;"), "locked where it should run");
        Check(!Runs(null, null, null) && !Runs(true, null, null) && !Runs(true, false, null) && !Runs(true, false, "forest;DEFAULT;Casual;;") && !Runs(true, null, "forest;DEFAULT;Casual;;") && !Runs(true, false, "MODDED_x;DEFAULT;Casual;;") && !Runs(true, false, "MODDED_"), "runs in a public or unknown lobby");
    }
    static void WithTheMenu(string exe)
    {
        const int port = 47898;
        System.Diagnostics.Process Start(string code) => System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo(exe, code + " " + port + " 2.5") { UseShellExecute = false });
        using (var link = new BotLink("WX67", port))
        {
            var clock = System.Diagnostics.Stopwatch.StartNew(); int count = 0, times = 0; double first = 0;
            foreach (string code in new[] { "WX68", "WX67", "WX67" })
                using (var p = Start(code))
                {
                    count = 0; double begin = clock.Elapsed.TotalSeconds; first = 0; Control c = null;
                    while (!p.HasExited)
                    {
                        double now = clock.Elapsed.TotalSeconds; link.Update(now, 1, 12, "MYROOM7");
                        if (link.Connected(now)) { count++; if (first == 0) first = now - begin; c = link.Latest; }
                        Thread.Sleep(14);
                    }
                    bool right = code == "WX67";
                    Check(p.ExitCode == (right ? 0 : 1) && (count > 20) == right, "the menu and the DLL: " + code + " " + p.ExitCode + " " + count);
                    if (!right) continue;
                    times++; Console.WriteLine($"the menu and the DLL linked after {first:0.0} s");
                    Check(c != null && c.Mode == BotMode.Drive && c.Buttons == 3 && c.Stick == new Vector2(.5f, -.25f) && c.Room == "MYROOM7" && (c.You.Right.At - new Vector3(1.5f, 2, 3.25f)).Length() < 1e-5f
                          && Math.Abs(BotBrain.YawOf(c.You.Body.Turn) - .5f) < 1e-4f && Math.Abs(BotBrain.YawOf(c.You.Head.Turn) - 1) < 1e-4f && Math.Abs(c.You.Right.Turn.Z) > .99f, "something else arrives");
                    double until = clock.Elapsed.TotalSeconds + 1.2; while (clock.Elapsed.TotalSeconds < until) { link.Update(clock.Elapsed.TotalSeconds, 1); Thread.Sleep(14); }
                    Check(!link.Connected(clock.Elapsed.TotalSeconds), "it goes on without the headset");
                }
        }
    }
    static int Main(string[] args)
    {
        if (args.Length > 1) WithTheMenu(args[1]); else Console.WriteLine("no C++ compiler, so the menu's own code wasn't tried");
        Lock(); Moves(); Pairing(); InstallerTests.Run(Check); UpdaterTests.Run(Check, args[0]);
        Console.WriteLine(failed == 0 ? "all passed" : failed + " failed");
        return failed;
    }
}
