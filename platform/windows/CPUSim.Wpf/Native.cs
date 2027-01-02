using System.IO;
using System.Runtime.InteropServices;
namespace CPUSim;
[StructLayout(LayoutKind.Sequential)] internal struct NativeGate{public int X,Y,Type,Value;}
[StructLayout(LayoutKind.Sequential)] internal struct NativeWire{public int From,To,Input;}
internal static class Native{
 private const string Dll="cpusim_native.dll",Resource="CPUSim.cpusim_native.dll";
 static Native(){NativeLibrary.SetDllImportResolver(typeof(Native).Assembly,(name,assembly,searchPath)=>{
  if(!string.Equals(name,Dll,StringComparison.OrdinalIgnoreCase))return IntPtr.Zero;
  using Stream stream=assembly.GetManifestResourceStream(Resource)??throw new DllNotFoundException("Bundled native bridge is missing from this executable.");
  string dir=Path.Combine(Path.GetTempPath(),"CPUSim","native");Directory.CreateDirectory(dir);string path=Path.Combine(dir,Dll);
  if(!File.Exists(path)||new FileInfo(path).Length!=stream.Length){string tmp=path+"."+Guid.NewGuid().ToString("N")+".tmp";using(var output=new FileStream(tmp,FileMode.CreateNew,FileAccess.Write,FileShare.None))stream.CopyTo(output);try{File.Move(tmp,path,true);}finally{if(File.Exists(tmp))File.Delete(tmp);}}
  return NativeLibrary.Load(path);
 });}
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl)]internal static extern IntPtr cpusim_create();
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl)]internal static extern void cpusim_destroy(IntPtr p);
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl,CharSet=CharSet.Ansi)]internal static extern int cpusim_load(IntPtr p,string path);
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl,CharSet=CharSet.Ansi)]internal static extern int cpusim_save(IntPtr p,string path);
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl)]internal static extern int cpusim_step(IntPtr p);
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl)]internal static extern int cpusim_reset(IntPtr p);
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl)]internal static extern ulong cpusim_ticks(IntPtr p);
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl)]internal static extern int cpusim_capture(IntPtr p);
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl)]internal static extern int cpusim_gate_count(IntPtr p);
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl)]internal static extern int cpusim_wire_count(IntPtr p);
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl)]internal static extern int cpusim_gate(IntPtr p,int i,out int x,out int y,out int type,out int value);
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl)]internal static extern int cpusim_wire(IntPtr p,int i,out int from,out int to,out int input);
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl)]internal static extern int cpusim_snapshot_copy(IntPtr p,[Out]NativeGate[] gates,int gateCapacity,[Out]NativeWire[] wires,int wireCapacity,out int gateCount,out int wireCount,out ulong ticks);
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl)]internal static extern int cpusim_memory(IntPtr p,out uint current,out uint peak,out uint limit);
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl,CharSet=CharSet.Ansi)]internal static extern int cpusim_add_gate(IntPtr p,int type,int x,int y,string name);
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl,CharSet=CharSet.Ansi)]internal static extern int cpusim_create_chip(IntPtr p,[In]int[] ids,int count,int x,int y,string name);
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl)]internal static extern int cpusim_connect(IntPtr p,int from,int to,int input);
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl)]internal static extern int cpusim_gate_instance(IntPtr p,int gate);
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl,CharSet=CharSet.Ansi)]internal static extern int cpusim_duplicate_chip(IntPtr p,int gate,int x,int y,string name);
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl)]internal static extern IntPtr cpusim_chip_editor_create(IntPtr parent,int gate);
 [DllImport(Dll,CallingConvention=CallingConvention.Cdecl)]internal static extern int cpusim_chip_editor_commit(IntPtr editor);
}
