using System;
using System.Collections.Generic;
using GorillaLocomotion;
using UnityEngine;

namespace HyperViper
{
    public sealed class Mod
    {
        public string Name, About; public Action Tick, Start, End; public bool Safe;
        public bool On { get; private set; }
        public void Set(bool on) { if (on == On) return; On = on; if (on) Start?.Invoke(); else End?.Invoke(); }
    }
    public sealed class Tab { public string Name; public List<Mod> Mods = new List<Mod>(); }

    public static class Mods
    {
        public static readonly Mod
            Walk = new Mod { Name = "Keyboard Walk", About = "Walk without a headset: W A S D, Space to jump, hold the right mouse button to turn." },
            Dance = new Mod { Name = "Dance", About = "Your monkey dances when you stand still." },
            Speed = new Mod { Name = "Speed Boost", About = "You run and jump faster." },
            Ghost = new Mod { Name = "Ghost Monkey", About = "Your monkey stays behind while you move on." };
        static Rigidbody Body => GorillaTagger.Instance.rigidbody;
        static Mod Pull(string name, string about, float up) => new Mod { Name = name, About = about, Tick = () => Body.linearVelocity += Vector3.up * (up * Time.deltaTime) };
        static int frames, sync, blur; static float mouse;
        public static void MouseTurn()
        {
            var k = BepInEx.UnityInput.Current; float x = k.mousePosition.x;
            if (k.GetMouseButton(1) && !k.GetMouseButtonDown(1)) GTPlayer.Instance.Turn((x - mouse) * 0.25f);
            mouse = x;
        }

        public static List<Tab> All()
        {
            var move = new Tab { Name = "Movement", Mods = {
                Walk,
                new Mod { Name = "Keyboard Fly", About = "Fly with W A S D, Space and Ctrl. Shift is faster.", Tick = Fly },
                Speed,
                Pull("Low Gravity", "You fall slowly.", 6.66f), Pull("Zero Gravity", "You float.", 9.81f), Pull("High Gravity", "You fall quickly.", -7.77f) } };
            var monkey = new Tab { Name = "Monkey", Mods = { Dance, Ghost } };
            var game = new Tab { Name = "Performance", Mods = {
                Limit("30 FPS", 30), Limit("60 FPS", 60),
                new Mod { Name = "Low Graphics", Safe = true, About = "Blurry textures, so a second game runs lighter.",
                    Start = () => { blur = QualitySettings.globalTextureMipmapLimit; QualitySettings.globalTextureMipmapLimit = 3; }, End = () => QualitySettings.globalTextureMipmapLimit = blur },
                new Mod { Name = "Mute Game", Safe = true, About = "Turns this game's sound off, so you don't hear everything twice.",
                    Start = () => AudioListener.volume = 0, End = () => AudioListener.volume = 1 } } };
            return new List<Tab> { move, monkey, game };
        }
        static readonly List<Mod> limits = new List<Mod>();
        static Mod Limit(string name, int fps)
        {
            Mod m = null;
            m = new Mod { Name = name, Safe = true, About = "Runs lighter. Good while this is the bot.",
                Start = () => { foreach (var o in limits) if (o != m) o.Set(false); frames = Application.targetFrameRate; sync = QualitySettings.vSyncCount; QualitySettings.vSyncCount = 0; Application.targetFrameRate = fps; },
                End = () => { Application.targetFrameRate = frames; QualitySettings.vSyncCount = sync; } };
            limits.Add(m);
            return m;
        }
        static void Fly()
        {
            var k = BepInEx.UnityInput.Current; var eye = Camera.main.transform;
            Vector3 way = eye.forward * ((k.GetKey(KeyCode.W) ? 1 : 0) - (k.GetKey(KeyCode.S) ? 1 : 0)) + eye.right * ((k.GetKey(KeyCode.D) ? 1 : 0) - (k.GetKey(KeyCode.A) ? 1 : 0))
                        + Vector3.up * ((k.GetKey(KeyCode.Space) ? 1 : 0) - (k.GetKey(KeyCode.LeftControl) ? 1 : 0));
            MouseTurn();
            Body.linearVelocity = Vector3.ClampMagnitude(way, 1) * (k.GetKey(KeyCode.LeftShift) ? 14 : 7);
        }
    }
}
