using System;
using System.Reflection.Emit;
public struct V3 { public float x, y, z; }
public class Base { public virtual int Kind() { return 1; } }
public class Probe : Base
{
    public enum Sky { None, Rain }
    public static Probe Instance; public float speed = 4;
    struct Blast { public float a, b; public bool on; }
    int left = 7, right = 8; Blast? blast = new Blast { a = 1, on = true };
    public bool Blasted() { return blast.HasValue || left != 7 || right != 8; }
    public static void Make() { Instance = new Probe(); }
    public V3 Mix(V3 a, V3 b, float t) { return new V3 { x = (a.x + b.x) * t + 0.5f, y = (a.y + b.y) * t + 1, z = (a.z + b.z) * t + 1.5f }; }
    public bool Hit(out V3 at) { at = new V3 { x = 7, y = 8, z = 9 }; return true; }
    public string Name(int i) { return "int " + i; }
    public string Name(string s) { return "text " + s; }
    public override int Kind() { return 2; }
    public void Weather(Sky s) { }
    public void Throw() { throw new InvalidOperationException(); }
    public static IntPtr Address(object o)
    {
        var m = new DynamicMethod("Address", typeof(IntPtr), new[] { typeof(object) }, typeof(Probe).Module, true);
        var il = m.GetILGenerator(); il.Emit(OpCodes.Ldarg_0); il.Emit(OpCodes.Conv_I); il.Emit(OpCodes.Ret);
        return ((Func<object, IntPtr>)m.CreateDelegate(typeof(Func<object, IntPtr>)))(o);
    }
}
