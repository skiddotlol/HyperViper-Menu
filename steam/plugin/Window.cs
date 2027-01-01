using UnityEngine;

namespace HyperViper
{
    sealed class Window
    {
        readonly Plugin plugin;
        public bool Open = true, Typing;
        Rect at = new Rect(30, 30, 620, 430);
        int tab; string room = ""; bool showCode; Vector2 scroll;
        GUIStyle back, title, text, small, button, chosen, field, codeStyle;
        static readonly Color On = new Color(0.69f, 0.27f, 1), Off = new Color(0.22f, 0.17f, 0.32f), Words = new Color(0.96f, 0.92f, 1);

        public Window(Plugin plugin) { this.plugin = plugin; }

        static Texture2D Box(Color top, Color bottom, int size = 48, float round = 14)
        {
            var t = new Texture2D(size, size, TextureFormat.RGBA32, false) { hideFlags = HideFlags.HideAndDontSave };
            for (int y = 0; y < size; y++)
                for (int x = 0; x < size; x++)
                {
                    float dx = Mathf.Max(0, Mathf.Abs(x + 0.5f - size / 2f) - size / 2f + round), dy = Mathf.Max(0, Mathf.Abs(y + 0.5f - size / 2f) - size / 2f + round);
                    var c = Color.Lerp(bottom, top, y / (size - 1f)); c.a *= Mathf.Clamp01(round - Mathf.Sqrt(dx * dx + dy * dy) + 0.5f);
                    t.SetPixel(x, y, c);
                }
            t.Apply();
            return t;
        }
        static GUIStyle Style(Texture2D box, int size, TextAnchor anchor, FontStyle font = FontStyle.Normal)
        {
            var s = new GUIStyle { fontSize = size, alignment = anchor, fontStyle = font, wordWrap = true, padding = new RectOffset(12, 12, 6, 6), border = new RectOffset(15, 15, 15, 15) };
            foreach (var state in new[] { s.normal, s.hover, s.active, s.focused }) { state.background = box; state.textColor = Words; }
            return s;
        }
        void Prepare()
        {
            if (back != null && back.normal.background != null) return;
            back = Style(Box(new Color(0.07f, 0.03f, 0.12f, 0.97f), new Color(0.30f, 0.09f, 0.50f, 0.97f), 64, 20), 14, TextAnchor.UpperLeft); back.border = new RectOffset(21, 21, 21, 21);
            title = Style(null, 24, TextAnchor.MiddleLeft, FontStyle.Bold); text = Style(null, 15, TextAnchor.MiddleLeft); small = Style(null, 12, TextAnchor.UpperLeft); small.normal.textColor = new Color(0.78f, 0.7f, 0.88f);
            button = Style(Box(Off, Off * 0.75f + Color.black * 0.25f), 15, TextAnchor.MiddleCenter); chosen = Style(Box(On, On * 0.6f + Color.black * 0.4f), 15, TextAnchor.MiddleCenter);
            field = Style(Box(new Color(0, 0, 0, 0.6f), new Color(0, 0, 0, 0.6f)), 16, TextAnchor.MiddleLeft); codeStyle = Style(Box(new Color(0, 0, 0, 0.6f), new Color(0, 0, 0, 0.6f)), 26, TextAnchor.MiddleCenter, FontStyle.Bold);
        }
        public void Draw()
        {
            if (!Open) { Typing = false; return; }
            Prepare();
            at = GUI.Window(0x4856, at, Contents, "", back);
            at.x = Mathf.Clamp(at.x, 0, Mathf.Max(0, Screen.width - at.width)); at.y = Mathf.Clamp(at.y, 0, Mathf.Max(0, Screen.height - at.height));
        }
        void Contents(int id)
        {
            GUI.Label(new Rect(16, 10, 200, 40), "HyperViper", title);
            var dot = plugin.Allowed ? "#46E56E" : "#FF4B5C";
            GUI.Label(new Rect(210, 12, 390, 36), $"<color={dot}>\u25CF</color>  {LobbyGate.Text(plugin.lobby)}", text);
            if (GUI.Button(new Rect(16, 62, 130, 38), "Bot", tab == 0 ? chosen : button)) tab = 0;
            for (int i = 0; i < plugin.tabs.Count; i++)
                if (GUI.Button(new Rect(16, 62 + 44 * (i + 1), 130, 38), plugin.tabs[i].Name, tab == i + 1 ? chosen : button)) { tab = i + 1; scroll = Vector2.zero; }
            GUI.Label(new Rect(8, 390, 150, 30), "F8 hides this", small);
            GUILayout.BeginArea(new Rect(162, 58, 444, 362));
            if (tab == 0) Bot(); else List(plugin.tabs[tab - 1]);
            GUILayout.EndArea();
            Typing = GUIUtility.keyboardControl != 0;
            GUI.DragWindow(new Rect(0, 0, at.width, 54));
        }
        void Bot()
        {
            if (GUILayout.Button(plugin.botOn.Value ? "Bot is ON" : "Bot is OFF", plugin.botOn.Value ? chosen : button, GUILayout.Height(40))) plugin.botOn.Value = !plugin.botOn.Value;
            GUILayout.Label(plugin.BotState, text);
            GUILayout.Label("Pairing code. Type it on your headset once, and don't share it:", small);
            GUILayout.BeginHorizontal();
            GUILayout.Label(showCode ? plugin.code.Value : "\u2022\u2022\u2022\u2022", codeStyle, GUILayout.Height(48));
            if (GUILayout.Button(showCode ? "Hide" : "Show", button, GUILayout.Width(74), GUILayout.Height(48))) showCode = !showCode;
            if (GUILayout.Button("New", button, GUILayout.Width(64), GUILayout.Height(48))) plugin.NewCode();
            GUILayout.EndHorizontal();
            GUILayout.Space(10);
            GUILayout.Label("Join the same private lobby as you:", small);
            GUILayout.BeginHorizontal();
            room = GUILayout.TextField(room, 12, field, GUILayout.Height(40));
            if (GUILayout.Button("Join", button, GUILayout.Width(84), GUILayout.Height(40))) { GUIUtility.keyboardControl = 0; plugin.Join(room); }
            GUILayout.EndHorizontal();
            if (plugin.Problem != "") GUILayout.Label("Something went wrong: " + plugin.Problem, small);
        }
        void List(Tab t)
        {
            scroll = GUILayout.BeginScrollView(scroll);
            foreach (var m in t.Mods)
            {
                if (GUILayout.Button(m.Name, m.On ? chosen : button, GUILayout.Height(36)) && (plugin.Allowed || m.Safe || m.On)) m.Set(!m.On);
                GUILayout.Label(m.About, small);
            }
            GUILayout.EndScrollView();
        }
    }
}
