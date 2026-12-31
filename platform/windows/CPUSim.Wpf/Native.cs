using System.Runtime.InteropServices;

namespace CPUSim;

[StructLayout(LayoutKind.Sequential)]
internal struct NativeGate { public int X, Y, Type, Value; }
[StructLayout(LayoutKind.Sequential)]
internal struct NativeWire { public int From, To, Input; }

internal static class Native
{
    private const string Dll = "cpusim_native.dll";

    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] internal static extern IntPtr cpusim_create();
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] internal static extern void cpusim_destroy(IntPtr p);
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Ansi)] internal static extern int cpusim_load(IntPtr p, string path);
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Ansi)] internal static extern int cpusim_save(IntPtr p, string path);
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] internal static extern int cpusim_step(IntPtr p);
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] internal static extern int cpusim_reset(IntPtr p);
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] internal static extern ulong cpusim_ticks(IntPtr p);
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] internal static extern int cpusim_capture(IntPtr p);
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] internal static extern int cpusim_gate_count(IntPtr p);
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] internal static extern int cpusim_wire_count(IntPtr p);
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] internal static extern int cpusim_gate(IntPtr p, int i, out int x, out int y, out int type, out int value);
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] internal static extern int cpusim_wire(IntPtr p, int i, out int from, out int to, out int input);
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] internal static extern int cpusim_snapshot_copy(IntPtr p, [Out] NativeGate[] gates, int gateCapacity, [Out] NativeWire[] wires, int wireCapacity, out int gateCount, out int wireCount, out ulong ticks);
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)] internal static extern int cpusim_memory(IntPtr p, out uint current, out uint peak, out uint limit);
}
