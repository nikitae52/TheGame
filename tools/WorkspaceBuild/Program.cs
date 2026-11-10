// Give UE 5.8's mandatory build trace an explicit workspace destination.
// This uses the UBA trace API; installed engine files and user settings are unchanged.
using System.Reflection;
using System.Runtime.InteropServices;
using System.Runtime.Loader;

string engine = Path.GetFullPath(args[0]);
string project = Path.GetFullPath(args[1]);
string ubt = Path.Combine(engine, "Binaries", "DotNET", "UnrealBuildTool");
string nativeRuntime = Path.Combine(ubt, "runtimes", "win-x64", "native");
foreach (string name in new[] { "blake3_dotnet.dll", "e_sqlite3.dll", "oo2core.dll" })
{
    string library = Path.Combine(nativeRuntime, name);
    if (File.Exists(library)) NativeLibrary.Load(library);
}
AssemblyLoadContext.Default.Resolving += (_, name) =>
{
    string file = Path.Combine(ubt, name.Name + ".dll");
    return File.Exists(file) ? AssemblyLoadContext.Default.LoadFromAssemblyPath(file) : null;
};
string native = Path.Combine(engine, "Binaries", "Win64", "UnrealBuildAccelerator", "x64", "UbaHost.dll");
NativeLibrary.Load(native);
Assembly uba = AssemblyLoadContext.Default.LoadFromAssemblyPath(Path.Combine(ubt, "EpicGames.UBA.dll"));
Type traceType = uba.GetType("EpicGames.UBA.ITrace", throwOnError: true)!;
string saved = Path.Combine(project, "Saved", "WorkspaceBuild");
Directory.CreateDirectory(saved);
using IDisposable trace = (IDisposable)traceType.GetMethod("Create")!.Invoke(null,
    ["JRPGPrototypeBuild", Path.Combine(saved, "Trace.uba"), true, null])!;
Assembly buildTool = AssemblyLoadContext.Default.LoadFromAssemblyPath(Path.Combine(ubt, "UnrealBuildTool.dll"));
string[] buildArgs = args.Skip(2).Append("-Session=JRPGPrototypeWorkspace").ToArray();
object? result = buildTool.EntryPoint!.Invoke(null, [buildArgs]);
return result is Task<int> task ? await task : result is int code ? code : 0;
