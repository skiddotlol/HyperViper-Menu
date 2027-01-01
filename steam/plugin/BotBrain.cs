using System;
using System.Collections.Generic;
using System.Numerics;

namespace HyperViper
{
    public interface IWorld
    {
        float? Floor(Vector3 from, float deepest);
        bool Wall(Vector3 from, Vector3 direction, float distance);
    }

    public sealed class BotBrain
    {
        public const float Stand = 0.62f, Fastest = 6;
        readonly IWorld world;
        Vector3 at, speed; float yaw, step, dance; bool started, jumped;
        BotMode mode = BotMode.Stop;
        readonly List<Monkey> run = new List<Monkey>(); float runTime, gap;
        const float Tick = 1f / 30; const int Longest = 30 * 180;
        public bool HasRun => run.Count > 30;
        public BotBrain(IWorld world) { this.world = world; }

        public static Quaternion Yaw(float a) => Quaternion.CreateFromAxisAngle(Vector3.UnitY, a);
        public static float YawOf(Quaternion q) { var f = Vector3.Transform(Vector3.UnitZ, q); return (float)Math.Atan2(f.X, f.Z); }
        static float Near(float a) { while (a > Math.PI) a -= 2 * (float)Math.PI; while (a < -Math.PI) a += 2 * (float)Math.PI; return a; }
        static Vector3 Flat(Vector3 v) => new Vector3(v.X, 0, v.Z);
        static float Sin(float a) => (float)Math.Sin(a);

        public void Begin(Pose body) { if (started) return; started = true; at = body.At; yaw = YawOf(body.Turn); speed = Vector3.Zero; }
        public void End() { started = false; mode = BotMode.Stop; speed = Vector3.Zero; }

        public Monkey? Think(Control c, float dt)
        {
            if (c == null || !started) return null;
            dt = Math.Min(dt, 0.05f);
            if (c.Mode != mode)
            {
                if (c.Mode == BotMode.Record) { run.Clear(); gap = 0; }
                if (c.Mode == BotMode.Race) runTime = 0;
                mode = c.Mode; step = dance = 0; front = null;
            }
            var you = c.You; float look = YawOf(you.Head.Turn);
            var push = Vector3.Transform(new Vector3(c.Stick.X, 0, c.Stick.Y), Yaw(look));
            switch (mode)
            {
                case BotMode.Human: return Place(you);
                case BotMode.Ride: return Carry(you, 0.42f, dt);
                case BotMode.Drive:
                    bool jump = (c.Buttons & Control.Jump) != 0;
                    Walk(push * 4.5f, jump && !jumped, false, dt); jumped = jump;
                    return Standing(dt);
                case BotMode.Follow:
                {
                    var to = Flat(you.Body.At - at); float far = to.Length();
                    if (far > 25 || Math.Abs(you.Body.At.Y - at.Y) > 12)
                    {
                        at = you.Body.At - Vector3.Transform(Vector3.UnitZ, Yaw(look)) * 1.5f; speed = Vector3.Zero;
                    }
                    Walk(far > 1.6f ? to / far * Math.Min(Fastest, (far - 1.4f) * 3) : Vector3.Zero, false, true, dt);
                    if (far < 1.8f && far > 0.1f) TurnTo((float)Math.Atan2(to.X, to.Z), dt);
                    return Standing(dt);
                }
                case BotMode.Copy: return Beside(you, Vector3.Transform(Vector3.UnitX, Yaw(Front(you, dt))) * 1.3f);
                case BotMode.Mirror: return Reflect(you, Front(you, dt));
                case BotMode.Dance: Walk(Vector3.Zero, false, false, dt); return Dancing(dt);
                case BotMode.Record:
                    gap += dt;
                    while (gap >= Tick) { gap -= Tick; if (run.Count < Longest) run.Add(you); }
                    Walk(Vector3.Zero, false, false, dt);
                    return Standing(dt);
                case BotMode.Race:
                    if (!HasRun) { Walk(Vector3.Zero, false, false, dt); return Standing(dt); }
                    runTime = Math.Min(runTime + dt, (run.Count - 1) * Tick);
                    int i = Math.Min(run.Count - 2, (int)(runTime / Tick));
                    return Place(Between(run[i], run[i + 1], runTime / Tick - i));
                default: speed = new Vector3(0, speed.Y, 0); Settle(dt); return Standing(dt);
            }
        }

        Monkey Place(Monkey m) { at = m.Body.At; yaw = YawOf(m.Body.Turn); speed = Vector3.Zero; return m; }
        static Pose Between(Pose a, Pose b, float t) => new Pose(Vector3.Lerp(a.At, b.At, t), Quaternion.Slerp(a.Turn, b.Turn, t));
        static Monkey Between(Monkey a, Monkey b, float t) => new Monkey { Body = Between(a.Body, b.Body, t), Head = Between(a.Head, b.Head, t), Left = Between(a.Left, b.Left, t), Right = Between(a.Right, b.Right, t), RealHands = true };
        float? front; bool turning;
        float Front(Monkey you, float dt)
        {
            float to = YawOf(you.Body.Turn), off = Near(to - (front ?? to));
            if (!front.HasValue) { front = to; turning = false; }
            if (Math.Abs(off) > 0.9f) turning = true;
            if (turning) { front = Near(front.Value + off * Math.Min(1, 6 * dt)); turning = Math.Abs(off) > 0.03f; }
            return front.Value;
        }
        Monkey Beside(Monkey m, Vector3 by)
        {
            m.Body.At += by; m.Head.At += by; m.Left.At += by; m.Right.At += by; return Place(m);
        }
        Monkey Reflect(Monkey you, float way)
        {
            var n = Vector3.Transform(Vector3.UnitZ, Yaw(way)); var on = you.Body.At + n;
            Pose Flip(Pose p)
            {
                var f = Vector3.Reflect(Vector3.Transform(Vector3.UnitZ, p.Turn), n); var u = Vector3.Reflect(Vector3.Transform(Vector3.UnitY, p.Turn), n);
                return new Pose(p.At - 2 * Vector3.Dot(p.At - on, n) * n, Facing(f, u));
            }
            return Place(new Monkey { Body = Flip(you.Body), Head = Flip(you.Head), Left = Flip(you.Right), Right = Flip(you.Left), RealHands = true });
        }
        public static Quaternion Facing(Vector3 forward, Vector3 up)
        {
            var z = Vector3.Normalize(forward); var x = Vector3.Normalize(Vector3.Cross(up, z)); var y = Vector3.Cross(z, x);
            return Quaternion.Normalize(Quaternion.CreateFromRotationMatrix(new Matrix4x4(x.X, x.Y, x.Z, 0, y.X, y.Y, y.Z, 0, z.X, z.Y, z.Z, 0, 0, 0, 0, 1)));
        }

        void TurnTo(float to, float dt) { yaw = Near(yaw + Near(to - yaw) * Math.Min(1, 8 * dt)); }
        void Settle(float dt) => Walk(Vector3.Zero, false, false, dt);
        void Walk(Vector3 want, bool jump, bool climbs, float dt)
        {
            var side = Flat(speed); side += (want - side) * Math.Min(1, 8 * dt);
            float up = speed.Y - 9.81f * dt; bool blocked = false;
            if (side.Length() > 0.05f)
            {
                blocked = world.Wall(at - Vector3.UnitY * 0.15f, Vector3.Normalize(side), 0.3f + side.Length() * dt);
                if (blocked && climbs) up = 2.5f;
                if (blocked) side = Vector3.Zero;
                else if (want.Length() > 0.3f) TurnTo((float)Math.Atan2(side.X, side.Z), dt);
            }
            var next = at + side * dt + Vector3.UnitY * up * dt;
            float? floor = world.Floor(at + Vector3.UnitY * 0.1f, 60);
            bool standing = floor.HasValue && next.Y <= floor.Value + Stand + 0.02f && !(up > 0 && blocked);
            if (standing && speed.Y <= 0.1f)
            {
                float rise = floor.Value + Stand - next.Y;
                next.Y += rise * Math.Min(1, 15 * dt); up = 0;
                if (jump) { up = 5; next.Y = Math.Max(next.Y, floor.Value + Stand) + 0.03f; }
            }
            else if (!floor.HasValue) { up = 0; next.Y = at.Y; }
            at = next; speed = new Vector3(side.X, up, side.Z);
        }
        Monkey Standing(float dt)
        {
            var body = new Pose(at, Yaw(yaw));
            return Steps(body, Flat(speed), 0.24f, 0.10f, dt);
        }
        Vector3 before; bool carried;
        Monkey Carry(Monkey you, float under, float dt)
        {
            var to = you.Body.At - Vector3.UnitY * under;
            var moved = carried && dt > 0 && (to - before).Length() < 3 ? (to - before) / dt : Vector3.Zero;
            before = to; carried = true;
            speed += (Flat(moved) - Flat(speed)) * Math.Min(1, 12 * dt); speed.Y = 0;
            at = to; yaw = Near(yaw + Near(YawOf(you.Body.Turn) - yaw) * Math.Min(1, 10 * dt));
            return Steps(new Pose(at, Yaw(yaw)), Flat(speed), 0.17f, 0, dt);
        }
        Monkey Steps(Pose body, Vector3 v, float apart, float ahead, float dt)
        {
            float fast = v.Length(), round = 0.75f - 0.3f * Math.Min(1, fast / Fastest);
            round = Math.Min(round, 1.4f / Math.Max(fast, 0.01f));
            float stride = fast * round / 2, lift = 0.16f * Math.Min(1, fast / 1.5f);
            step = (step + dt / round) % 1;
            if (fast < 0.15f) stride = lift = 0;
            var way = fast > 0.01f ? v / fast : Vector3.Zero;
            Pose Hand(int side)
            {
                float p = (step + (side > 0 ? 0.5f : 0)) % 1, along, up = 0;
                if (p < 0.5f) along = 0.5f - p * 2;
                else { float s = (p - 0.5f) * 2; along = s * s * (3 - 2 * s) - 0.5f; up = lift * Sin(s * (float)Math.PI); }
                var hip = body.At + Vector3.Transform(new Vector3(side * apart, 0, ahead), body.Turn);
                var foot = hip + way * (along * stride);
                float? floor = world.Floor(foot, 1.4f);
                foot.Y = Math.Max(floor.HasValue ? floor.Value + 0.04f : -1e9f, body.At.Y - Stand - 0.12f) + up;
                return new Pose(foot, body.Turn);
            }
            var bob = Vector3.UnitY * (lift * 0.12f * Sin(step * 4 * (float)Math.PI));
            return new Monkey { Body = new Pose(body.At + bob, body.Turn), Head = new Pose(body.At + bob, body.Turn), Left = Hand(-1), Right = Hand(1) };
        }

        Monkey Dancing(float dt)
        {
            dance += dt;
            float beat = dance * 2 * (float)Math.PI, part = dance % 16;
            var m = Standing(0); float sway = 0.25f * Sin(beat);
            var body = new Pose(at + Vector3.UnitY * (0.06f * Math.Abs(Sin(beat))), Yaw(yaw + (part >= 12 ? beat / 2 : sway)));
            Pose Arm(int side, Vector3 to) { to.X *= side; return new Pose(body.At + Vector3.Transform(to, body.Turn), body.Turn); }
            m.Body = body; m.Head = new Pose(body.At, body.Turn * Quaternion.CreateFromAxisAngle(Vector3.UnitZ, 0.25f * Sin(beat)));
            if (part < 4)
            { m.Left = Arm(-1, new Vector3(0.35f + 0.12f * Sin(beat), 0.35f, 0.15f)); m.Right = Arm(1, new Vector3(0.35f - 0.12f * Sin(beat), 0.35f, 0.15f)); }
            else if (part < 8)
            { m.Left = Arm(-1, new Vector3(0.3f, 0.1f + 0.3f * Sin(beat), 0.3f)); m.Right = Arm(1, new Vector3(0.3f, 0.1f - 0.3f * Sin(beat), 0.3f)); }
            else if (part < 12)
            { float c = 0.16f * (float)Math.Cos(beat * 2), s = 0.16f * Sin(beat * 2); m.Left = Arm(-1, new Vector3(0.12f, -0.1f + s, 0.35f + c)); m.Right = Arm(1, new Vector3(0.12f, -0.1f - s, 0.35f - c)); }
            else
            { m.Left = Arm(-1, new Vector3(0.6f, 0, 0)); m.Right = Arm(1, new Vector3(0.6f, 0, 0)); }
            Vector3 Toward(Vector3 from, Vector3 to) { var by = to - from; float most = 4 * dt; return dance <= dt || by.Length() <= most ? to : from + by / by.Length() * most; }
            danceLeft = Toward(danceLeft, m.Left.At - at); danceRight = Toward(danceRight, m.Right.At - at);
            m.Left.At = at + danceLeft; m.Right.At = at + danceRight;
            return m;
        }
        Vector3 danceLeft, danceRight;
    }
}
