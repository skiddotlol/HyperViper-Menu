using System;
using System.Collections.Generic;
using System.IO;
using System.Reflection;
using System.Reflection.Emit;
using System.Runtime.InteropServices;
using System.Text;
using BepInEx;
using BepInEx.Configuration;
using GorillaLocomotion;
using HarmonyLib;
using UnityEngine;

namespace HyperViper.Menu
{
    [StructLayout(LayoutKind.Sequential)]
    struct Desktop
    {
        public uint Keys; public int Flat; public float MoveX, MoveY, Turn; public Vector3 Eye, Look; public int Toggle;
        public float MouseX, MouseY; public int MouseOn, MouseDown; public float Scroll; public int Typed;
    }
    [StructLayout(LayoutKind.Sequential)]
    unsafe struct ScreenMenu { public int Open, Points, Corners; public Vector3* At; public Vector2* Uv; public Color* Color; public int* Triangles; }

    static unsafe class Native
    {
        [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr LoadLibraryW(string file);
        [DllImport("kernel32", CharSet = CharSet.Ansi, ExactSpelling = true)] static extern IntPtr GetProcAddress(IntPtr library, string name);
        const CallingConvention C = CallingConvention.Cdecl;
        [UnmanagedFunctionPointer(C)] public delegate void Log(int bad, IntPtr text);
        [UnmanagedFunctionPointer(C)] public delegate int LoadAssembly(IntPtr name);
        [UnmanagedFunctionPointer(C)] public delegate int StartCall(byte[] folder, Log log, LoadAssembly load);
        [UnmanagedFunctionPointer(C)] public delegate void InputCall(ref Desktop d);
        [UnmanagedFunctionPointer(C)] public delegate void Call();
        [UnmanagedFunctionPointer(C)] public delegate void RigCall(IntPtr rig);
        [UnmanagedFunctionPointer(C)] public delegate void LettersCall(out byte* pixels, out int width, out int height);
        [UnmanagedFunctionPointer(C)] public delegate void ScreenCall(out ScreenMenu menu);
        public static StartCall Start; public static InputCall Input; public static Call Before, After, BendBefore, BendAfter;
        public static RigCall RigBefore, RigAfter; public static LettersCall Letters; public static ScreenCall Screen;
        static Log log; static LoadAssembly load;
        public static Func<object, IntPtr> Address;

        static T Find<T>(IntPtr library, string name) where T : Delegate
        {
            var at = GetProcAddress(library, name);
            if (at == IntPtr.Zero) throw new EntryPointNotFoundException(name);
            return Marshal.GetDelegateForFunctionPointer<T>(at);
        }
        public static bool Open(string file, string folder, Action<bool, string> say)
        {
            var l = LoadLibraryW(file);
            if (l == IntPtr.Zero) throw new FileLoadException("Windows couldn't load " + Path.GetFileName(file) + " (error " + Marshal.GetLastWin32Error() + ")");
            Start = Find<StartCall>(l, "hv_start"); Input = Find<InputCall>(l, "hv_input"); Before = Find<Call>(l, "hv_before"); After = Find<Call>(l, "hv_after");
            RigBefore = Find<RigCall>(l, "hv_rig_before"); RigAfter = Find<RigCall>(l, "hv_rig_after"); BendBefore = Find<Call>(l, "hv_bend_before"); BendAfter = Find<Call>(l, "hv_bend_after");
            Letters = Find<LettersCall>(l, "hv_letters"); Screen = Find<ScreenCall>(l, "hv_screen");
            var m = new DynamicMethod("Address", typeof(IntPtr), new[] { typeof(object) }, typeof(Native).Module, true);
            var il = m.GetILGenerator(); il.Emit(OpCodes.Ldarg_0); il.Emit(OpCodes.Conv_I); il.Emit(OpCodes.Ret);
            Address = (Func<object, IntPtr>)m.CreateDelegate(typeof(Func<object, IntPtr>));
            log = (bad, text) => { try { say(bad != 0, Marshal.PtrToStringAnsi(text)); } catch (Exception) { } };
            load = name => { try { return Assembly.Load(Marshal.PtrToStringAnsi(name)) != null ? 1 : 0; } catch (Exception) { return 0; } };
            return Start(Encoding.ASCII.GetBytes(folder + "\0"), log, load) != 0;
        }
    }

    [BepInPlugin("com.hyperviper.steam", "HyperViper Steam Menu", Build.Order)]
    public sealed class Plugin : BaseUnityPlugin
    {
        const float Wide = 1200, High = 860;
        ConfigEntry<KeyCode> key; ConfigEntry<bool> keys; ConfigEntry<float> size;
        bool started, off; Vector2 at = new Vector2(0.5f, 0.5f), held; bool dragging; float mouseWas;

        void Awake()
        {
            Logger.LogInfo("Build " + Build.Number);
            key = Config.Bind("Menu", "OpenKey", KeyCode.Q, "Opens and closes the menu on the screen. F8 always does too, also while you type in it.");
            keys = Config.Bind("Menu", "Keyboard", true, "Lets the keyboard and mouse press the controllers' buttons when you play without a headset.");
            size = Config.Bind("Menu", "Size", 0.75f, "How much of the screen's height the menu takes, from 0.4 to 1.");
        }

        void Update()
        {
            if (off) return;
            try
            {
                if (!started) { if (GTPlayer.Instance == null || VRRig.LocalRig == null) return; Begin(); if (off) return; }
                var d = Read(); Native.Input(ref d);
            }
            catch (Exception e) { off = true; Logger.LogError(e); }
        }
        void Begin()
        {
            started = true;
            string here = Path.GetDirectoryName(Info.Location), folder = Paths.ConfigPath;
            if (string.Equals(Path.GetFullPath("."), Path.GetFullPath(Paths.GameRootPath), StringComparison.OrdinalIgnoreCase)) folder = "BepInEx/config";
            off = !Native.Open(Path.Combine(here, "HyperViper.native"), folder, (bad, text) => { if (bad) Logger.LogWarning(text); else Logger.LogInfo(text); });
            if (off) return;
            var h = new Harmony("com.hyperviper.steam");
            HarmonyMethod Mine(string name) => new HarmonyMethod(typeof(Plugin), name);
            h.Patch(AccessTools.Method(typeof(VRRig), nameof(VRRig.PostTick)), Mine(nameof(RigBefore)), Mine(nameof(RigAfter)));
            h.Patch(AccessTools.Method(typeof(GorillaIKMgr), "LateUpdate"), Mine(nameof(BendBefore)), finalizer: Mine(nameof(BendAfter)));
            h.Patch(AccessTools.Method(typeof(GTPlayer), "LateUpdate"), Mine(nameof(MoveBefore)), Mine(nameof(MoveAfter)));
        }
        static void MoveBefore() => Native.Before();
        static void MoveAfter() => Native.After();
        static void RigBefore(VRRig __instance) => Native.RigBefore(Native.Address(__instance));
        static void RigAfter(VRRig __instance) => Native.RigAfter(Native.Address(__instance));
        static void BendBefore() => Native.BendBefore();
        static void BendAfter() => Native.BendAfter();

        Rect Place()
        {
            float h = Screen.height * Mathf.Clamp(size.Value, 0.4f, 1), w = h * Wide / High;
            if (w > Screen.width) { w = Screen.width; h = w * High / Wide; }
            return new Rect(at.x * (Screen.width - w), at.y * (Screen.height - h), w, h);
        }
        static readonly KeyCode[] letters = LettersAndNumbers();
        static KeyCode[] LettersAndNumbers()
        {
            var all = new List<KeyCode>();
            for (var k = KeyCode.A; k <= KeyCode.Z; k++) all.Add(k);
            for (var k = KeyCode.Alpha0; k <= KeyCode.Alpha9; k++) all.Add(k);
            return all.ToArray();
        }
        static int Typed(IInputSystem k)
        {
            if (k.GetKeyDown(KeyCode.Backspace)) return '\b';
            if (k.GetKeyDown(KeyCode.Return) || k.GetKeyDown(KeyCode.KeypadEnter)) return '\n';
            if (k.GetKeyDown(KeyCode.Space)) return ' ';
            foreach (var l in letters) if (k.GetKeyDown(l)) return l >= KeyCode.A ? 'A' + (l - KeyCode.A) : '0' + (l - KeyCode.Alpha0);
            return 0;
        }
        static Camera Eye()
        {
            var third = GorillaTagger.Instance != null && GorillaTagger.Instance.thirdPersonCamera != null ? GorillaTagger.Instance.thirdPersonCamera.GetComponentInChildren<Camera>() : null;
            return third != null && third.isActiveAndEnabled ? third : Camera.main;
        }
        Desktop Read()
        {
            var k = UnityInput.Current; var d = new Desktop();
            bool front = Application.isFocused;
            if (front && k.GetKeyDown(KeyCode.F8)) d.Toggle = 2; else if (front && k.GetKeyDown(key.Value)) d.Toggle = 1;
            var mouse = k.mousePosition; var place = Place(); var point = new Vector2(mouse.x, Screen.height - mouse.y);
            if (!open || !k.GetMouseButton(1)) dragging = false;
            else if (k.GetMouseButtonDown(1) && place.Contains(point)) { dragging = true; held = point - place.position; }
            if (dragging)
            {
                var to = point - held; float w = Screen.width - place.width, h = Screen.height - place.height;
                at = new Vector2(w > 1 ? Mathf.Clamp01(to.x / w) : 0.5f, h > 1 ? Mathf.Clamp01(to.y / h) : 0.5f); place = Place();
            }
            if (open && front && (dragging || place.Contains(point)))
            {
                d.MouseOn = 1; d.MouseX = (point.x - place.x) * Wide / place.width; d.MouseY = (point.y - place.y) * High / place.height;
                d.MouseDown = !dragging && k.GetMouseButton(0) ? 1 : 0; d.Scroll = Mathf.Clamp(k.mouseScrollDelta.y * 4, -8, 8);
            }
            if (front && open) d.Typed = Typed(k);
            float turned = mouse.x - mouseWas; mouseWas = mouse.x;
            if (UnityEngine.XR.XRSettings.isDeviceActive || !keys.Value) return d;

            d.Flat = 1;
            if (!front) return d;
            void Hold(KeyCode key, uint bit) { if (k.GetKey(key)) d.Keys |= bit; }
            Hold(KeyCode.G, 1); Hold(KeyCode.T, 4); Hold(KeyCode.E, 8); Hold(KeyCode.R, 16); Hold(KeyCode.F, 32); Hold(KeyCode.Space, 128); Hold(KeyCode.LeftControl, 256); Hold(KeyCode.LeftShift, 512);
            if (k.GetMouseButton(1)) d.Keys |= 2;
            if (k.GetMouseButton(0)) d.Keys |= 64;
            int Way(KeyCode more, KeyCode less) => (k.GetKey(more) ? 1 : 0) - (k.GetKey(less) ? 1 : 0);
            d.MoveX = Way(KeyCode.D, KeyCode.A); d.MoveY = Way(KeyCode.W, KeyCode.S);
            d.Turn = Way(KeyCode.RightArrow, KeyCode.LeftArrow) * 120 * Time.deltaTime;
            if (k.GetMouseButton(2) && !k.GetMouseButtonDown(2)) d.Turn += turned * 0.25f;
            var eye = Eye();
            if (eye != null) { var ray = eye.ScreenPointToRay(mouse); d.Eye = ray.origin; d.Look = ray.direction; }
            return d;
        }

        bool open; Mesh mesh; Material material; Texture2D picture;
        readonly List<Vector3> points = new List<Vector3>(); readonly List<Vector2> uv = new List<Vector2>(); readonly List<Color> colors = new List<Color>(); readonly List<int> corners = new List<int>();
        void OnGUI()
        {
            if (!started || off || Event.current.type != EventType.Repaint) return;
            try { Draw(); } catch (Exception e) { off = true; Logger.LogError(e); }
        }
        unsafe void Draw()
        {
            Native.Screen(out var m); open = m.Open != 0;
            if (!open || m.Corners == 0) return;
            if (material == null) Prepare();
            points.Clear(); uv.Clear(); colors.Clear(); corners.Clear();
            for (int i = 0; i < m.Points; i++) { points.Add(m.At[i]); uv.Add(m.Uv[i]); colors.Add(m.Color[i]); }
            for (int i = 0; i < m.Corners; i++) corners.Add(m.Triangles[i]);
            mesh.Clear(); mesh.SetVertices(points); mesh.SetUVs(0, uv); mesh.SetColors(colors); mesh.SetTriangles(corners, 0);
            var r = Place();
            GL.PushMatrix();
            GL.LoadPixelMatrix(0, Screen.width, 0, Screen.height);
            bool was = GL.sRGBWrite; GL.sRGBWrite = false;
            material.SetPass(0);
            Graphics.DrawMeshNow(mesh, Matrix4x4.TRS(new Vector3(r.center.x, Screen.height - r.center.y, 0), Quaternion.identity, new Vector3(r.width, r.width, 1)));
            GL.sRGBWrite = was;
            GL.PopMatrix();
        }
        unsafe void Prepare()
        {
            Native.Letters(out var pixels, out int w, out int h);
            picture = new Texture2D(w, h, TextureFormat.RGBA32, false, true) { hideFlags = HideFlags.HideAndDontSave, wrapMode = TextureWrapMode.Clamp };
            picture.LoadRawTextureData((IntPtr)pixels, w * h * 4); picture.Apply();
            var shader = Shader.Find("Sprites/Default") ?? Shader.Find("UI/Default");
            if (shader == null) throw new InvalidOperationException("nothing to draw the menu with");
            material = new Material(shader) { hideFlags = HideFlags.HideAndDontSave, mainTexture = picture };
            mesh = new Mesh { hideFlags = HideFlags.HideAndDontSave, indexFormat = UnityEngine.Rendering.IndexFormat.UInt32 };
            mesh.MarkDynamic();
        }
    }
}
