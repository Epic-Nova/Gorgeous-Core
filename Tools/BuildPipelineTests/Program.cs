// dotnet run --project Tools/BuildPipelineTests -c Release [-- --benchmark]
using System.Diagnostics;
using System.Reflection;
using UnrealBuildTool;

const int Consumers = 16;
if (args is ["--evaluate", var directory, var mode])
{
    var timer = Stopwatch.StartNew();
    var target = new ReadOnlyTargetRules(directory) { bGenerateProjectFiles = mode != "build" };
    if (mode == "benchmark")
    {
        for (int i = 0; i < Consumers; ++i)
        {
            var module = new TestModule(target, $"Consumer{i}");
            Check(module.PrivateDependencyModuleNames.Contains("Provider0"), "Missing benchmark dependency");
        }
    }
    else
    {
        var module = new TestModule(target, "Consumer", mode == "frozen");
        foreach (string name in new[] { "Always", "Nested", "ZeroArg", "UEVersion", "UnknownTrue", "UnknownFalse" })
            Check(module.PublicDependencyModuleNames.Contains(name), $"Missing {name} in {mode}");
        Check(!module.PublicDependencyModuleNames.Contains("Skipped"), $"Inactive code scanned in {mode}");
        Check(module.PrivateDependencyModuleNames.Contains("Later") == (mode is "added" or "frozen"), $"Stale dependency in {mode}");
        Check(module.PrivateDependencyModuleNames.Contains("BackEdge") == (mode is "resolved" or "build"), "Stale cycle state");
        Check(module.PrivateDependencyModuleNames.Contains("Extra") == (mode == "changed"), "Stale source signature");
        Check(!module.PrivateDependencyModuleNames.Contains("Duplicate"), $"Ambiguous header in {mode}");
        Check(module.PublicAdditionalLibraries.Contains("Sample.lib"), "AdditionalLibraries ignored");
        Check(module.PublicDelayLoadDLLs.Contains("Sample.dll") &&
            module.RuntimeDependencies.Contains(Path.Combine(module.ModuleDirectory, "bin", "Sample.dll")), "Dynamic library ignored");
        Check(module.OptimizeCode != ModuleRules.CodeOptimization.InShippingBuildsOnly, "Still overriding non-shipping optimization");
        Check(module.PublicIncludePaths.Contains(Path.Combine(module.ModuleDirectory, "Public", "Visible")) &&
            !module.PublicIncludePaths.Contains(Path.Combine(module.ModuleDirectory, "Public", "Hidden")), "Wrong include paths");
        foreach (string report in new[] { "GorgeousIncludeDebug", "GorgeousMacroDebug", "GorgeousInferredDependencies" })
            Check(File.Exists(Path.Combine(module.ModuleDirectory, "Intermediate", report + ".json")) == !target.bGenerateProjectFiles,
                $"Unexpected diagnostic state for {report} in {mode}");
        _ = new TestModule(target, "Empty");
    }
    Console.WriteLine(timer.Elapsed.Ticks);
    return;
}

string root = Directory.CreateTempSubdirectory("GorgeousRules-").FullName;
try
{
    Write("Test.uproject", "{}");
    if (args is ["--benchmark"]) Benchmark();
    else Regression();
}
finally { Directory.Delete(root, true); }

static void Check(bool success, string message)
{
    if (!success) throw new InvalidOperationException(message);
}

void Write(string relative, string body = "")
{
    string path = Path.Combine(root, relative);
    Directory.CreateDirectory(Path.GetDirectoryName(path)!);
    File.WriteAllText(path, body);
}

// Restart the process for each invocation, retaining disk caches but no static state.
double Run(string mode)
{
    var start = new ProcessStartInfo(Environment.ProcessPath!) { RedirectStandardOutput = true, UseShellExecute = false };
    if (Path.GetFileNameWithoutExtension(start.FileName) == "dotnet") start.ArgumentList.Add(Assembly.GetExecutingAssembly().Location);
    if (mode == "forced") start.Environment["GORGEOUS_FORCE_DEPENDENCY_RESCAN"] = "1";
    else start.Environment.Remove("GORGEOUS_FORCE_DEPENDENCY_RESCAN");
    foreach (string arg in new[] { "--evaluate", root, mode }) start.ArgumentList.Add(arg);
    using var child = Process.Start(start)!;
    string output = child.StandardOutput.ReadToEnd();
    child.WaitForExit();
    Check(child.ExitCode == 0, $"Rules failed in {mode}. {output}");
    return TimeSpan.FromTicks(long.Parse(output.Trim().Split('\n')[^1])).TotalMilliseconds;
}

void Regression()
{
    foreach (string name in new[] { "Always", "Nested", "ZeroArg", "UEVersion", "UnknownTrue", "UnknownFalse", "Skipped", "BackEdge", "Extra" })
    {
        Write($"Source/{name}/{name}.Build.cs");
        Write($"Source/{name}/Public/{name}.h");
    }
    Write("Source/Consumer/Consumer.Build.cs");
    Write("Source/Consumer/Public/Visible/Example.h");
    Write("Source/Consumer/Public/Hidden/.noexpose");
    Write("Source/Empty/Empty.Build.cs");
    Write("Source/Empty/Private/Empty.cpp");
    Write("Source/Consumer/Public/Consumer.h", """
        # include "Always.h"
        // #include "Skipped.h"
        /*
        #include "Skipped.h"
        */
        #define GE(a,b) ((a)>=(b))
        #define CHECK(v) \
            GE(ENGINE_MINOR_VERSION, v)
        #if CHECK(8)
        #include "Nested.h"
        #else
        #include "Skipped.h"
        #endif
        #define YES() 1
        #if YES()
        #include "ZeroArg.h"
        #endif
        #undef YES
        #ifdef YES
        #include "Skipped.h"
        #endif
        #if UE_VERSION_AT_LEAST(5,8,0)
        #include "UEVersion.h"
        #endif
        #if EXTERNAL_GUARD(1)
        #include "UnknownTrue.h"
        #else
        #include "UnknownFalse.h"
        #endif
        #if 0 && EXTERNAL_GUARD(1)
        #include "Skipped.h"
        #endif
        #define LOOP(x) LOOP(x)
        #if LOOP(1)
        #endif
        """);
    Write("Source/BackEdge/Intermediate/GorgeousDepsCache.json",
        """{"PublicDependencies":["Consumer"],"PrivateDependencies":[]}""");
    const string source = "#include \"Later.h\"\n#include \"BackEdge.h\"\n";
    Write("Source/Consumer/Private/Impl.cpp", source);
    Run("cold");
    string[] caches = ["Consumer", "Empty"];
    string Cache(string name) => Path.Combine(root, "Source", name, "Intermediate", "GorgeousDepsCache.json");
    var marker = DateTime.UnixEpoch.AddYears(50);
    string headerCache = Path.Combine(root, "Intermediate", "GorgeousHeaderMapCache.json");
    File.SetLastWriteTimeUtc(headerCache, marker);
    foreach (string name in caches) File.SetLastWriteTimeUtc(Cache(name), marker);
    Run("warm");
    Check(File.GetLastWriteTimeUtc(headerCache) == marker, "Rewrote unchanged header cache");
    foreach (string name in caches) Check(File.GetLastWriteTimeUtc(Cache(name)) == marker, $"Rewrote unchanged {name} cache");

    // A changed consumer should read the persisted map without rebuilding it.
    Write("Source/Consumer/Private/Impl.cpp", source + "#include \"Extra.h\"");
    Run("changed");
    Check(File.GetLastWriteTimeUtc(headerCache) == marker, "Reindexed unchanged headers");
    Write("Source/Consumer/Private/Impl.cpp", source);
    Run("forced");
    Check(File.GetLastWriteTimeUtc(headerCache) != marker, "Ignored forced rescan");
    File.WriteAllText(headerCache, "{");
    File.WriteAllText(Cache("Consumer"), "{}");
    Run("corrupt");

    // Change only external modules. The consumer's includes never change.
    const string header = "Source/Later/Public/Detail/Later.h";
    Write("Source/Later/Later.Build.cs");
    Write(header);
    Run("added");
    Write("Source/Duplicate/Duplicate.Build.cs");
    Write("Source/Duplicate/Public/Later.h");
    Run("frozen");
    Run("collision");
    File.Delete(Path.Combine(root, "Source/Duplicate/Public/Later.h"));
    Run("added");
    File.Delete(Path.Combine(root, header));
    Run("deleted");
    File.Delete(Cache("BackEdge"));
    Run("resolved");
    Run("build");
    Console.WriteLine("Build pipeline regression checks passed.");
}

void Benchmark()
{
    // Time only rule evaluation. Exclude fixture setup, process launch, and cleanup.
    const int Providers = 320, Headers = 50, Sources = 32;
    for (int i = 0; i < Providers; ++i)
    {
        string path = $"Engine/Source/Runtime/Provider{i}";
        Write($"{path}/Provider{i}.Build.cs");
        for (int j = 0; j < Headers; ++j) Write($"{path}/Public/Sub{j % 5}/Header{i}_{j}.h");
    }
    string code = string.Concat(Enumerable.Repeat("int Value = 0; // ordinary code\n", 150));
    for (int i = 0; i < Consumers; ++i)
    {
        Write($"Source/Consumer{i}/Consumer{i}.Build.cs");
        for (int j = 0; j < Sources; ++j)
            Write($"Source/Consumer{i}/Private/Sub{j % 8}/Use{j}.cpp",
                $"#include \"Header0_0.h\"\n#if ENGINE_MINOR_VERSION >= 7\n#include \"Header{(i * Sources + j) % Providers}_{j}.h\"\n#endif\n" + code);
    }
    var cold = new List<double>();
    var warm = new List<double>();
    for (int i = 0; i < 3; ++i)
    {
        cold.Add(Run("benchmark"));
        warm.Add(Run("benchmark"));
        foreach (string path in Directory.GetDirectories(Path.Combine(root, "Source")))
            Directory.Delete(Path.Combine(path, "Intermediate"), true);
        Directory.Delete(Path.Combine(root, "Intermediate"), true);
    }
    Console.WriteLine($"{Providers} providers, {Providers * Headers} headers, {Consumers} consumers, {Consumers * Sources} sources");
    Console.WriteLine($"Median of 3 synthetic rules runs in ms: cold {cold.Order().ElementAt(1):F1}, warm {warm.Order().ElementAt(1):F1}");
}

sealed class TestModule : GorgeousModuleRules
{
    public TestModule(ReadOnlyTargetRules target, string name, bool frozen = false) : base(target)
    {
        Name = name;
        ApplyGorgeousBuildSettings(new GorgeousBuildSettings
        {
            bDisableInferredDependencies = frozen,
            AdditionalLibraries = ["Sample.lib"],
            AdditionalDynamicLibraries = ["bin/Sample.dll"]
        });
        if (name == "Consumer") WriteDefinitionDebugReport();
    }
}
