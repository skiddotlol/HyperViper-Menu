using System;
using System.Collections.Generic;
using BepInEx;
using BepInEx.Configuration;
using GorillaLocomotion;
using GorillaNetworking;
using HarmonyLib;
using UnityEngine;
using NVec = System.Numerics.Vector3;
using NQuat = System.Numerics.Quaternion;

namespace HyperViper
{
    public sealed class GameWorld : IWorld
    {
        readonly RaycastHit[] hits = new RaycastHit[16];
        static int Layers => GTPlayer.Instance.locomotionEnabledLayers;
        public float? Floor(NVec from, float deepest) => Physics.Raycast(Plugin.U(from), Vector3.down, out var hit, deepest, Layers, QueryTriggerInteraction.Ignore) ? hit.point.y : (float?)null;
        public bool Wall(NVec from, NVec way, float distance) => Physics.SphereCastNonAlloc(Plugin.U(from), 0.12f, Plugin.U(way), hits, distance, Layers, QueryTriggerInteraction.Ignore) > 0;
    }

    [BepInPlugin("com.hyperviper.menu", "HyperViper Bot Remote", Build.Order)]
    public sealed class Plugin : BaseUnityPlugin
    {
        public static Vector3 U(NVec v) => new Vector3(v.X, v.Y, v.Z);
        public static Quaternion U(NQuat q) => new Quaternion(q.X, q.Y, q.Z, q.W);
        static NVec N(Vector3 v) => new NVec(v.x, v.y, v.z);
        static NQuat N(Quaternion q) => new NQuat(q.x, q.y, q.z, q.w);

        static Plugin plugin;
        static Monkey? shown;
        BotLink link; BotBrain bot, own;
        internal Lobby lobby = Lobby.Unknown;
        internal ConfigEntry<bool> botOn; internal ConfigEntry<string> code; ConfigEntry<KeyCode> key;
        internal List<Tab> tabs; Window window;
        string settingsFile, statusFile, told; DateTime settingsAt; double lookedAt;
        byte buttonsBefore; string problem = ""; Monkey? ghost;

        void Awake()
        {
            plugin = this; Logger.LogInfo("Build " + Build.Number);
            Application.runInBackground = true;
            botOn = Config.Bind("Bot", "Enabled", false, "Lets the headset with your pairing code control this monkey.");
            code = Config.Bind("Bot", "PairingCode", "", "Only a headset with this code is listened to. Don't share it.");
            key = Config.Bind("Menu", "Key", KeyCode.F8, "Opens and closes the window.");
            if (!Wire.IsCode(code.Value)) code.Value = Wire.NewCode();
            settingsFile = Config.ConfigFilePath; statusFile = System.IO.Path.ChangeExtension(settingsFile, ".status.txt");
            settingsAt = System.IO.File.GetLastWriteTimeUtc(settingsFile); linked = code.Value; Tell();
            var world = new GameWorld();
            bot = new BotBrain(world); own = new BotBrain(world);
            tabs = Mods.All();
            window = new Window(this);
            new Harmony("com.hyperviper.menu").Patch(AccessTools.Method(typeof(VRRig), nameof(VRRig.PostTick)), postfix: new HarmonyMethod(typeof(Plugin), nameof(AfterRig)));
        }
        string linked;
        void Share(double now)
        {
            if (now - lookedAt < 0.5) return;
            lookedAt = now;
            try
            {
                var at = System.IO.File.GetLastWriteTimeUtc(settingsFile);
                if (at != settingsAt) { settingsAt = at; Config.Reload(); }
            }
            catch (System.IO.IOException) { }
            if (!Wire.IsCode(code.Value)) code.Value = Wire.NewCode();
            if (code.Value != linked) { linked = code.Value; link?.Dispose(); link = null; }
            Tell();
        }
        void Tell()
        {
            string state = BotState;
            if (state == told) return;
            try { System.IO.File.WriteAllText(statusFile, state); told = state; } catch (System.IO.IOException) { }
        }
        void OnDestroy() { Release(); link?.Dispose(); }

        internal bool Allowed => LobbyGate.Allowed(lobby);
        internal bool Paired => link != null && link.Connected(Time.unscaledTimeAsDouble);
        internal string BotState => !botOn.Value ? "Off" : !Allowed ? "Locked in this lobby" : link != null && link.Problem != "" ? "No network" : Paired ? "Controlled: " + link.Latest.Mode : "Waiting for your headset";
        internal string Problem => problem;
        internal void NewCode() { code.Value = linked = Wire.NewCode(); link?.Dispose(); link = null; }
        internal void Join(string room) { if (!string.IsNullOrWhiteSpace(room)) PhotonNetworkController.Instance.AttemptToJoinSpecificRoom(room.Trim().ToUpperInvariant(), JoinType.Solo); }

        void Update()
        {
            try { Tick(); problem = ""; }
            catch (Exception e)
            {
                shown = null;
                if (problem != e.Message) { problem = e.Message; Logger.LogError(e); }
            }
        }
        void Tick()
        {
            if (UnityInput.Current.GetKeyDown(key.Value)) window.Open = !window.Open;
            Share(Time.unscaledTimeAsDouble);
            var player = GTPlayer.Instance; var rig = VRRig.LocalRig;
            if (player == null || rig == null || NetworkSystem.Instance == null) { shown = null; return; }
            lobby = ReadLobby();
            if (!Allowed) Release();

            double now = Time.unscaledTimeAsDouble;
            if (botOn.Value && link == null) link = new BotLink(code.Value);
            if (!botOn.Value && link != null) { link.Dispose(); link = null; bot.End(); }
            link?.Update(now, (byte)(!Allowed ? 2 : lobby == Lobby.NotInRoom ? 3 : 1), NetworkSystem.Instance.LocalPlayer?.ActorNumber ?? -1, lobby == Lobby.NotInRoom ? "" : NetworkSystem.Instance.RoomName);
            Control control = Paired ? link.Latest : null;
            byte pressed = control?.Buttons ?? 0;
            if (control != null && (pressed & ~buttonsBefore & Control.Come) != 0 && control.Room != "" && control.Room != NetworkSystem.Instance.RoomName) Join(control.Room);
            buttonsBefore = pressed;

            Monkey? next = null;
            if (Allowed)
            {
                foreach (var t in tabs) foreach (var m in t.Mods) if (m.On) m.Tick?.Invoke();
                if (control != null) { ghost = null; own.End(); bot.Begin(Now(rig)); next = bot.Think(control, Time.deltaTime); }
                else
                {
                    bot.End();
                    next = OwnMod(rig);
                }
            }
            shown = next;
            if (next.HasValue && !ghost.HasValue) Carry(player, U(next.Value.Body.At));
        }
        Monkey? OwnMod(VRRig rig)
        {
            bool walk = Mods.Walk.On, dances = Mods.Dance.On;
            if (Mods.Ghost.On) { ghost = ghost ?? Read(rig); return ghost; }
            ghost = null;
            if (!walk && !dances) { own.End(); return null; }
            own.Begin(Now(rig));
            var body = Read(rig); body.Head.Turn = N(Camera.main.transform.rotation);
            var k = UnityInput.Current; float x = 0, y = 0;
            if (walk && !window.Typing)
            {
                x = (k.GetKey(KeyCode.D) ? 1 : 0) - (k.GetKey(KeyCode.A) ? 1 : 0); y = (k.GetKey(KeyCode.W) ? 1 : 0) - (k.GetKey(KeyCode.S) ? 1 : 0);
                Mods.MouseTurn();
            }
            var stick = new System.Numerics.Vector2(x, y);
            if (stick.Length() > 1) stick /= stick.Length();
            return own.Think(new Control { Mode = dances && stick.Length() == 0 ? BotMode.Dance : BotMode.Drive, Stick = stick, You = body,
                                           Buttons = walk && !window.Typing && k.GetKey(KeyCode.Space) ? Control.Jump : (byte)0 }, Time.deltaTime);
        }
        static Pose Now(VRRig rig) => new Pose(N(rig.transform.position), N(rig.transform.rotation));
        static Pose Of(Transform t) => new Pose(N(t.position), N(t.rotation));
        static Quaternion Twist(VRMap m) => Quaternion.Euler(m.trackingRotationOffset);
        static Monkey Read(VRRig rig)
        {
            var head = Of(rig.head.rigTarget); head.Turn = N(rig.head.rigTarget.rotation * Quaternion.Inverse(Twist(rig.head)));
            return new Monkey { Body = Now(rig), Head = head, Left = Of(rig.leftHand.rigTarget), Right = Of(rig.rightHand.rigTarget), RealHands = true };
        }
        static void Carry(GTPlayer player, Vector3 to)
        {
            var body = GorillaTagger.Instance.rigidbody;
            var by = to - player.headCollider.transform.position;
            body.linearVelocity = Vector3.zero;
            if (by.magnitude > 3) player.TeleportTo(player.transform.position + by, player.transform.rotation);
            else body.transform.position += by;
        }
        static Lobby ReadLobby()
        {
            try
            {
                var net = NetworkSystem.Instance;
                return !net.InRoom ? Lobby.NotInRoom : LobbyGate.Classify(true, net.SessionIsPrivate, net.GameModeString);
            }
            catch (Exception) { return Lobby.Unknown; }
        }
        internal void Release()
        {
            shown = null; ghost = null; bot?.End(); own?.End();
            if (tabs != null) foreach (var t in tabs) foreach (var m in t.Mods) if (m.On && !m.Safe) m.Set(false);
        }
        static void AfterRig(VRRig __instance)
        {
            if (__instance != VRRig.LocalRig || !plugin.Allowed) return;
            if (Mods.Speed.On) { GTPlayer.Instance.maxJumpSpeed = Mathf.Max(GTPlayer.Instance.maxJumpSpeed, 9); GTPlayer.Instance.jumpMultiplier = Mathf.Max(GTPlayer.Instance.jumpMultiplier, 1.35f); }
            if (shown == null) return;
            var m = shown.Value;
            __instance.transform.SetPositionAndRotation(U(m.Body.At), U(m.Body.Turn));
            __instance.head.rigTarget.rotation = U(m.Head.Turn) * Twist(__instance.head);
            Put(__instance.leftHand, m.Left, m.RealHands); Put(__instance.rightHand, m.Right, m.RealHands);
        }
        static void Put(VRMap hand, Pose p, bool real) => hand.rigTarget.SetPositionAndRotation(U(p.At), real ? U(p.Turn) : U(p.Turn) * Twist(hand));
        void OnGUI() { try { window.Draw(); } catch (Exception e) when (!(e is ExitGUIException)) { if (problem != e.Message) { problem = e.Message; Logger.LogError(e); } } }
    }
}
