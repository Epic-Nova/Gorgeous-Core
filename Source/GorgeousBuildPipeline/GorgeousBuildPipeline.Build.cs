// Copyright (c) 2026 Simsalabim Studios (Nils Bergemann). All rights reserved.
/*==========================================================================>
|               Gorgeous Core - Core functionality provider                 |
| ------------------------------------------------------------------------- |
|         Copyright (C) 2026 Gorgeous Things by Simsalabim Studios,         |
|              administrated by Epic Nova. All rights reserved.             |
| ------------------------------------------------------------------------- |
|                    Epic Nova is an independent entity,                    |
|          that is not affiliated with Epic Games in any capacity.          |
<==========================================================================*/

using UnrealBuildTool;
using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Text.RegularExpressions;
using System.Text.Json;
using EpicGames.Core;

#nullable enable

public class GorgeousBuildPipeline : ModuleRules
{
	/// <summary>
	/// Applies target-resolved production feature flags and private plugin availability
	/// before dependency inference. Utilities and early/loading modules never receive the
	/// optional plugin-availability flags; production feature contracts remain configuration-safe.
	/// </summary>
	public static void ConfigureModuleDefinitions(ModuleRules Module, ReadOnlyTargetRules Target)
	{
		if (!Target.bGenerateProjectFiles) GorgeousBuildDiagnostics.PrepareModule(Module.ModuleDirectory, Target.Configuration);
		var definitions = GorgeousModuleDefinitions.ForModule(Module.Name, GorgeousPluginAvailability.ForTarget(Target));
		foreach (string definition in definitions.PublicDefinitions)
			if (!Module.PublicDefinitions.Contains(definition)) Module.PublicDefinitions.Add(definition);
		foreach (string definition in definitions.PrivateDefinitions)
			if (!Module.PrivateDefinitions.Contains(definition)) Module.PrivateDefinitions.Add(definition);
	}

	public GorgeousBuildPipeline(ReadOnlyTargetRules Target) : base(Target)
	{
		PrivateDependencyModuleNames.AddRange(new string[] { "Core" });
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// This module acts purely as a carrier for the Build Rules.
		// It has no code to compile.
		bUsePrecompiled = false;
	}
}

/// <summary>Keeps diagnostic reports out of Shipping/Test while retaining build-critical caches.</summary>
public static class GorgeousBuildDiagnostics
{
    public static bool IsEnabled(UnrealTargetConfiguration Configuration) =>
        Configuration != UnrealTargetConfiguration.Shipping && Configuration != UnrealTargetConfiguration.Test;

    /// <summary>Removes only known stale diagnostic reports from this module's generated directory.</summary>
    public static void PrepareModule(string ModuleDirectory, UnrealTargetConfiguration Configuration)
    {
        if (IsEnabled(Configuration) || string.IsNullOrWhiteSpace(ModuleDirectory)) return;
        string directory = Path.GetFullPath(Path.Combine(ModuleDirectory, "Intermediate"));
        foreach (string filename in new[] { "GorgeousMacroDebug.json", "GorgeousIncludeDebug.json", "GorgeousInferredDependencies.json" })
        {
            string path = Path.Combine(directory, filename);
            try { if (File.Exists(path)) File.Delete(path); }
            catch (IOException) { }
            catch (UnauthorizedAccessException) { }
        }
    }
}

/// <summary>Separates exported production contracts from private plugin availability in eligible modules.</summary>
public static class GorgeousModuleDefinitions
{
	public sealed class DefinitionSet
	{
		public IReadOnlyList<string> PublicDefinitions = Array.Empty<string>();
		public IReadOnlyList<string> PrivateDefinitions = Array.Empty<string>();
	}

	public static DefinitionSet ForModule(string ModuleName, GorgeousPluginAvailability.TargetPlugins Inventory) =>
		new DefinitionSet {
			PublicDefinitions = Inventory.ProductionDefinitions,
			PrivateDefinitions = GorgeousPluginAvailability.CanInject(ModuleName, Inventory)
				? Inventory.AvailabilityDefinitions : Array.Empty<string>()
		};

	/// <summary>
	/// Discovers actual C++/content system folders from enabled or explicitly built plugins. Inventory
	/// adapter packs retain their existing public compile contracts in every configuration.
	/// No loaded rule assembly reflection or secondary plugin-discovery path is involved.
	/// </summary>
	public static List<string> DiscoverProductionDefinitions(IEnumerable<PluginInfo> EnabledGorgeousPlugins)
	{
		var definitions = new HashSet<string>(StringComparer.Ordinal);
		void AddSystems(string DirectoryPath)
		{
			if (!Directory.Exists(DirectoryPath)) return;
			foreach (string directory in Directory.GetDirectories(DirectoryPath))
				definitions.Add("GORGEOUS_SYSTEM_INSTALLED_" + Path.GetFileName(directory).ToUpperInvariant() + "=1");
		}
		foreach (PluginInfo plugin in EnabledGorgeousPlugins)
		{
			string source = Path.Combine(plugin.Directory.FullName, "Source");
			if (Directory.Exists(source))
				foreach (string module in Directory.GetDirectories(source).Where(path => Path.GetFileName(path).EndsWith("Runtime", StringComparison.Ordinal)))
					AddSystems(Path.Combine(module, "Public", "GeneralSystems"));
			AddSystems(Path.Combine(plugin.Directory.FullName, "Content", "Systems"));
			if (!plugin.Name.Equals("GorgeousInventory", StringComparison.OrdinalIgnoreCase)) continue;
			foreach (string adapter in GorgeousRuleFiles.Enumerate(source, "*AdapterPack_*.cpp", false))
			{
				string name = Path.GetFileNameWithoutExtension(adapter).Split('_').Last().ToUpperInvariant();
				definitions.Add("GORGEOUS_ADAPTER_INSTALLED_" + name + "=1");
			}
		}
		return definitions.OrderBy(value => value, StringComparer.Ordinal).ToList();
	}
}

/// <summary>Traverses only authored rule/source trees, stopping at module boundaries by default.</summary>
internal static class GorgeousRuleFiles
{
	public static IEnumerable<string> Enumerate(string Root, string Pattern, bool StopAtMatchingDirectory = true, Action<string>? visitDirectory = null)
	{
		var ignored = new HashSet<string>(new[] { "Intermediate", "Binaries", "Saved", "Content", "Resources", "node_modules", ".git", ".diversion", ".codex", ".kilo" }, StringComparer.OrdinalIgnoreCase);
		var pending = new Stack<string>(); pending.Push(Root);
		while (pending.Count > 0)
		{
			string directory = pending.Pop();
			string[] files, children;
			try
			{
				bool exists = Directory.Exists(directory);
				files = exists ? Directory.GetFiles(directory, Pattern) : Array.Empty<string>();
				if (StopAtMatchingDirectory && files.Length > 0) children = Array.Empty<string>();
				else
				{
					visitDirectory?.Invoke(directory);
					children = exists ? Directory.GetDirectories(directory) : Array.Empty<string>();
				}
			}
			catch (Exception ex) when (visitDirectory == null && (ex is IOException || ex is UnauthorizedAccessException)) { continue; }
			foreach (string file in files) yield return file;
			if (StopAtMatchingDirectory && files.Length > 0) continue;
			foreach (string child in children)
				if (!ignored.Contains(Path.GetFileName(child)) && (File.GetAttributes(child) & FileAttributes.ReparsePoint) == 0) pending.Push(child);
		}
	}
}

/// <summary>One Unreal-discovered plugin inventory per rules target, shared by guards and availability.</summary>
public static class GorgeousPluginAvailability
{
	public sealed class TargetPlugins
	{
		public Dictionary<string, PluginInfo> Plugins = new(StringComparer.OrdinalIgnoreCase);
		public HashSet<string> Enabled = new(StringComparer.OrdinalIgnoreCase);
		public HashSet<string> EarlyModules = new(StringComparer.OrdinalIgnoreCase);
		public List<string> AvailabilityDefinitions = new();
		public List<string> ProductionDefinitions = new();
	}
	private static readonly Dictionary<string, TargetPlugins> Cache = new(StringComparer.OrdinalIgnoreCase);

	/// <summary>Availability is a compile-time contract in every configuration.</summary>
	public static bool CanInject(string ModuleName, TargetPlugins Inventory) =>
		ModuleName.StartsWith("Gorgeous", StringComparison.Ordinal) &&
		!ModuleName.StartsWith("GorgeousLoadingscreen", StringComparison.Ordinal) &&
		!Inventory.EarlyModules.Contains(ModuleName) &&
		(ModuleName.EndsWith("Runtime", StringComparison.Ordinal) || ModuleName.EndsWith("Editor", StringComparison.Ordinal));

	public static string? DefinitionFor(string Name, string DescriptorPath)
	{
		string suffix = Name.StartsWith("Gorgeous-", StringComparison.OrdinalIgnoreCase) ? Name.Substring(9) :
			Name.StartsWith("Gorgeous", StringComparison.OrdinalIgnoreCase) ? Name.Substring(8) : "";
		if (suffix.Length > 0) return "GORGEOUS_WITH_" + Regex.Replace(suffix.ToUpperInvariant(), "[^A-Z0-9_]", "_") + "=1";
		if (JsonObject.TryRead(new FileReference(DescriptorPath), out var descriptor) &&
			descriptor.TryGetBoolField("bIsGorgeousImplementation", out bool implementation) && implementation)
			return "GORGEOUS_FOREIGN_IMPLEMENTATION_" + Regex.Replace(Name.ToUpperInvariant(), "[^A-Z0-9_]", "_") + "=1";
		return null;
	}

	public static TargetPlugins ForTarget(ReadOnlyTargetRules Target)
	{
		string engineRoot = Path.GetFullPath(Target.RelativeEnginePath);
		// This target policy was added after UE 5.4; reflection keeps the rules source compatible.
		bool allowEngineDefaults = Target.GetType().GetProperty("bAllowEnginePluginsEnabledByDefault")?.GetValue(Target) as bool? ?? true;
		string key = string.Join("|", engineRoot, Target.ProjectFile?.FullName ?? "", Target.Name, Target.Platform,
			Target.Configuration, Target.Type, allowEngineDefaults, Target.bCompileAgainstEngine, Target.bCompileWithPluginSupport, Target.bIncludePluginsForTargetPlatforms,
			string.Join(",", Target.EnablePlugins.OrderBy(n => n)), string.Join(",", Target.DisablePlugins.OrderBy(n => n)), string.Join(",", Target.OptionalPlugins.OrderBy(n => n)),
			string.Join(",", Target.BuildPlugins.OrderBy(n => n)));
		lock (Cache)
		{
			if (Cache.TryGetValue(key, out var cached)) return cached;
			ProjectDescriptor? project = Target.ProjectFile == null ? null : ProjectDescriptor.FromFile(Target.ProjectFile);
			var additional = new List<DirectoryReference>();
			if (Target.ProjectFile != null && JsonObject.TryRead(Target.ProjectFile, out var json) && json.TryGetStringArrayField("AdditionalPluginDirectories", out var directories))
				additional.AddRange(directories.Select(path => new DirectoryReference(Path.GetFullPath(Path.Combine(Target.ProjectFile.Directory.FullName, path)))));
			var result = new TargetPlugins();
			// UBT stops discovery at a plugin descriptor instead of traversing plugin Source,
			// Binaries, Intermediate, Saved, repositories or bundled third-party dependency trees.
			result.Plugins = Plugins.ToFilteredDictionary(Plugins.ReadAvailablePlugins(new DirectoryReference(engineRoot), Target.ProjectFile?.Directory, additional))
				.ToDictionary(pair => pair.Key, pair => pair.Value.ChoiceVersion ?? pair.Value.KnownVersions.Last(), StringComparer.OrdinalIgnoreCase);
			result.Enabled = ResolveEnabledPlugins(result.Plugins, project, Target.Platform, Target.Configuration, Target.Type,
				allowEngineDefaults, Target.EnablePlugins, Target.DisablePlugins, Target.OptionalPlugins,
				Target.bCompileAgainstEngine || Target.bCompileWithPluginSupport, Target.bIncludePluginsForTargetPlatforms);
			// A BuildPlugins-only plugin is compiled without becoming enabled. Its own
			// production contracts must compile, but it receives no availability flag.
			var gorgeousPlugins = result.Plugins.Values.Where(plugin => result.Enabled.Contains(plugin.Name) || Target.BuildPlugins.Contains(plugin.Name, StringComparer.OrdinalIgnoreCase))
				.Select(plugin => new { Plugin = plugin, Definition = DefinitionFor(plugin.Name, plugin.File.FullName) })
				.Where(item => item.Definition != null).ToList();
			foreach (var item in gorgeousPlugins)
				foreach (var module in item.Plugin.Descriptor.Modules ?? new List<ModuleDescriptor>())
					if (module.LoadingPhase is ModuleLoadingPhase.EarliestPossible or ModuleLoadingPhase.PostConfigInit
						or ModuleLoadingPhase.PostSplashScreen or ModuleLoadingPhase.PreEarlyLoadingScreen or ModuleLoadingPhase.PreLoadingScreen)
						result.EarlyModules.Add(module.Name);
			result.AvailabilityDefinitions = gorgeousPlugins.Where(item => result.Enabled.Contains(item.Plugin.Name)).Select(item => item.Definition!).ToList();
			result.ProductionDefinitions = GorgeousModuleDefinitions.DiscoverProductionDefinitions(gorgeousPlugins.Select(item => item.Plugin));
			Cache.Add(key, result);
			return result;
		}
	}
	/// <summary>Matches UBT's target > project > default precedence, followed by dependency closure.</summary>
	public static HashSet<string> ResolveEnabledPlugins(Dictionary<string, PluginInfo> PluginsByName, ProjectDescriptor? Project,
		UnrealTargetPlatform Platform, UnrealTargetConfiguration Configuration, TargetType Type, bool AllowEngineDefaults,
		IEnumerable<string> Enable, IEnumerable<string> Disable, IEnumerable<string> Optional, bool CompileWithPlugins = true, bool IncludePluginsForTargetPlatforms = false)
	{
		var referenced = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
		var blocked = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
		var enabled = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
		void Apply(PluginReferenceDescriptor reference)
		{
			if (!referenced.Add(reference.Name)) return;
			if (reference.bEnabled && reference.IsEnabledForPlatform(Platform) && reference.IsEnabledForTargetConfiguration(Configuration) && reference.IsEnabledForTarget(Type) &&
				PluginsByName.TryGetValue(reference.Name, out var plugin) && (IncludePluginsForTargetPlatforms || (reference.IsSupportedTargetPlatform(Platform) && plugin.Descriptor.SupportsTargetPlatform(Platform)))) enabled.Add(reference.Name);
			else blocked.Add(reference.Name);
		}
		foreach (string name in Enable) Apply(new PluginReferenceDescriptor(name, null, true));
		foreach (string name in Disable) Apply(new PluginReferenceDescriptor(name, null, false));
		foreach (string name in Optional) Apply(new PluginReferenceDescriptor(name, null, true));
		foreach (var reference in Project?.Plugins ?? Array.Empty<PluginReferenceDescriptor>()) Apply(reference);
		if (CompileWithPlugins)
			foreach (var plugin in PluginsByName.Values)
				if (!referenced.Contains(plugin.Name) && plugin.IsEnabledByDefault(AllowEngineDefaults && !(Project?.DisableEnginePluginsByDefault ?? false)))
					Apply(new PluginReferenceDescriptor(plugin.Name, null, true));
		bool changed;
		do
		{
			changed = false;
			foreach (string name in enabled.ToArray())
				if (PluginsByName.TryGetValue(name, out var plugin))
					foreach (var reference in plugin.Descriptor.Plugins ?? new List<PluginReferenceDescriptor>())
						if (reference.bEnabled && reference.IsEnabledForPlatform(Platform) && reference.IsEnabledForTargetConfiguration(Configuration) && reference.IsEnabledForTarget(Type) &&
							!blocked.Contains(reference.Name) && PluginsByName.TryGetValue(reference.Name, out var dependency) && (IncludePluginsForTargetPlatforms || (reference.IsSupportedTargetPlatform(Platform) && dependency.Descriptor.SupportsTargetPlatform(Platform))))
							changed |= enabled.Add(reference.Name);
		} while (changed);
		return enabled;
	}

}

/// <summary>A target's bounded inferred-dependency graph; includes never trigger filesystem walks.</summary>
internal sealed class GorgeousInferredDependencyGraph
{
	private readonly Dictionary<string, string> CachePaths;
	private readonly Dictionary<string, List<string>> Edges = new(StringComparer.OrdinalIgnoreCase);
	private readonly Dictionary<string, bool> Answers = new(StringComparer.OrdinalIgnoreCase);
	private readonly object Gate = new();
	public int CacheReadCount { get; private set; }

	public GorgeousInferredDependencyGraph(Dictionary<string, string> Paths) { CachePaths = Paths; }

	// Only probe modules reachable from an actual include. A later scan publishes
	// its edges through Replace even if its cache directory is read-only.
	private List<string> DependenciesOf(string module)
	{
		if (Edges.TryGetValue(module, out var cached)) return cached;
		var dependencies = new List<string>();
		try
		{
			if (CachePaths.TryGetValue(module, out var path) && File.Exists(path))
			{
				++CacheReadCount;
				if (JsonObject.TryRead(new FileReference(path), out var cache))
				{
					if (cache.TryGetStringArrayField("PublicDependencies", out var pub)) dependencies.AddRange(pub);
					if (cache.TryGetStringArrayField("PrivateDependencies", out var priv)) dependencies.AddRange(priv);
				}
			}
		}
		catch (IOException) { }
		catch (UnauthorizedAccessException) { }
		return Edges[module] = dependencies;
	}

	public void Replace(string Module, IEnumerable<string> Dependencies)
	{
		lock (Gate)
		{
			Edges[Module] = Dependencies.Distinct(StringComparer.OrdinalIgnoreCase).ToList();
			Answers.Clear();
		}
	}

	public bool WouldCreateCycle(string Module, string Candidate)
	{
		lock (Gate)
		{
			string key = Module + "\0" + Candidate;
			if (Answers.TryGetValue(key, out bool answer)) return answer;
			var visited = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
			var pending = new Stack<string>(); pending.Push(Candidate);
			while (pending.Count > 0)
			{
				string current = pending.Pop();
				if (!visited.Add(current)) continue;
				if (current.Equals(Module, StringComparison.OrdinalIgnoreCase)) return Answers[key] = true;
				foreach (string dependency in DependenciesOf(current)) pending.Push(dependency);
			}
			return Answers[key] = false;
		}
	}
}

public enum GorgeousModuleType
{
	Game,
	Client,
	Server,
	Editor,
	Program
}

public struct GorgeousBuildSettings
{
	public GorgeousModuleType TargetModuleType;
	public string[]? ModulesToExclude;
	public string[]? IncludePathsToExclude;
	public List<string>? AdditionalLibraries;
	public List<string>? AdditionalDynamicLibraries;
	// Disables include-based dependency inference for this module when true.
	public bool bDisableInferredDependencies;
}

/// <summary>Compile checks generated from explicitly exported, fingerprinted guard assets.</summary>
public static class GorgeousGuardBuildRequirements
{
    private sealed class Guard
    {
        public JsonObject Data = null!;
        public string Container = "";
        public string Id => Data.GetStringField("SystemIdentifier");
    }

    private static string Under(string root, string relative)
    {
        string prefix = Path.GetFullPath(root).TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar) + Path.DirectorySeparatorChar;
        string full = Path.GetFullPath(Path.Combine(root, relative));
        if (!full.StartsWith(prefix, StringComparison.OrdinalIgnoreCase)) throw new InvalidOperationException("Guard manifest path leaves its plugin: " + relative);
        return full;
    }

    private static string Hash(string path)
    {
        using var sha = System.Security.Cryptography.SHA1.Create();
        using var stream = File.OpenRead(path);
        return BitConverter.ToString(sha.ComputeHash(stream)).Replace("-", "").ToLowerInvariant();
    }

    private static string Symbol(string id) => Regex.Replace(id.ToUpperInvariant(), "[^A-Z0-9_]", "_");
    private static string Message(string value) => value.Replace("\\", "/").Replace("\"", "'").Replace("\r", " ").Replace("\n", " ");

    public static void Register(ModuleRules module, ReadOnlyTargetRules target, string coreRoot)
    {
        var pluginInventory = GorgeousPluginAvailability.ForTarget(target);
        var plugins = pluginInventory.Plugins;
        var enabled = pluginInventory.Enabled;

        var guards = new List<Guard>();
        var dependencies = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        // Windows pre-build steps also run when UBT reuses a cached makefile.
        bool bValidateFoldersBeforeBuild = OperatingSystem.IsWindows() && target.ProjectFile != null;
        var guardManifests = new List<string>();
        foreach (var plugin in plugins.Values.OrderBy(p => p.Name, StringComparer.Ordinal))
        {
            if (!enabled.Contains(plugin.Name)) continue;
            string manifest = Path.Combine(plugin.Directory.FullName, "Config", "GorgeousGuardRequirements.json");
            if (!File.Exists(manifest))
            {
                if (plugin.Directory.FullName.Equals(coreRoot, StringComparison.OrdinalIgnoreCase) && Directory.Exists(Path.Combine(coreRoot, "Content", "Data", "CoreData", "ExtensionResourceGuards")))
                    throw new InvalidOperationException("Missing Gorgeous guard requirements export. Run UnrealEditor-Cmd <project> -run=GorgeousAuditFixup -ExportGuardRequirements before building; distribute Config/GorgeousGuardRequirements.json with the plugin.");
                continue;
            }
            dependencies.Add(manifest);
            guardManifests.Add(manifest);
            if (!JsonObject.TryRead(new FileReference(manifest), out var document) || document.GetIntegerField("SchemaVersion") != 1 || document.GetStringField("HashAlgorithm") != "SHA1" || !document.GetStringField("PluginName").Equals(plugin.Name, StringComparison.OrdinalIgnoreCase))
                throw new InvalidOperationException("Invalid/version-mismatched Gorgeous guard manifest: " + manifest);
            var sources = document.GetObjectArrayField("Sources");
            var recorded = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (var source in sources)
            {
                string relative = source.GetStringField("Path").Replace('\\', '/');
                string path = Under(plugin.Directory.FullName, relative);
                if (!recorded.Add(relative) || !File.Exists(path) || !Hash(path).Equals(source.GetStringField("Sha1"), StringComparison.OrdinalIgnoreCase))
                    throw new InvalidOperationException("Stale Gorgeous guard metadata: " + path + ". Save assets and rerun -run=GorgeousAuditFixup -ExportGuardRequirements -GuardPlugin=" + plugin.Name);
                dependencies.Add(path);
            }
            var onDisk = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (string folder in document.GetStringArrayField("GuardFolders"))
            {
                string path = Under(plugin.Directory.FullName, folder);
                if (!bValidateFoldersBeforeBuild) dependencies.Add(path);
                if (Directory.Exists(path)) foreach (string asset in Directory.GetFiles(path, "*.uasset", SearchOption.AllDirectories))
                    onDisk.Add(Path.GetRelativePath(plugin.Directory.FullName, asset).Replace('\\', '/'));
            }
            if (!recorded.SetEquals(onDisk)) throw new InvalidOperationException("Added/removed guard source assets require a fresh export: " + manifest);
            foreach (var data in document.GetObjectArrayField("Guards"))
            {
                if (!recorded.Contains(data.GetStringField("SourceAsset")) || string.IsNullOrWhiteSpace(data.GetStringField("SystemIdentifier")) || string.IsNullOrWhiteSpace(data.GetStringField("GuardClass")))
                    throw new InvalidOperationException("Guard manifest lacks source/class/identifier provenance: " + manifest);
                guards.Add(new Guard { Data = data, Container = plugin.Name });
            }
        }
        if (bValidateFoldersBeforeBuild)
        {
            string inventory = Path.Combine(target.ProjectFile!.Directory.FullName, "Intermediate", "GorgeousGuardRequirements",
                $"{target.Name}-{target.Platform}-{target.Configuration}.json");
            string contents = System.Text.Json.JsonSerializer.Serialize(guardManifests);
            Directory.CreateDirectory(Path.GetDirectoryName(inventory)!);
            if (!File.Exists(inventory) || File.ReadAllText(inventory) != contents)
                File.WriteAllText(inventory, contents);
            dependencies.Add(inventory);
        }
        foreach (var file in dependencies) module.ExternalDependencies.Add(file);
        bool Active(Guard guard)
        {
            if (!guard.Data.GetBoolField("IsContentPackGuard")) return true;
            string owner = guard.Data.GetStringField("OwningPluginName");
            string content = guard.Data.GetStringField("ContentSubPath");
            if (string.IsNullOrWhiteSpace(owner) || owner == "None" || string.IsNullOrWhiteSpace(content)) return true;
            return enabled.Contains(owner) && plugins.TryGetValue(owner, out var info) && Directory.Exists(Under(Path.Combine(info.Directory.FullName, "Content"), content.TrimStart('/', '\\')));
        }
        var ids = new Dictionary<string, Guard>(StringComparer.OrdinalIgnoreCase);
        var symbols = new HashSet<string>(StringComparer.Ordinal);
        foreach (var guard in guards)
            if (!ids.TryAdd(guard.Id, guard) || !symbols.Add(Symbol(guard.Id))) throw new InvalidOperationException("Duplicate/ambiguous compile guard identifier: " + guard.Id);
        var lines = new List<string> { "// Generated by Gorgeous UBT rules from fingerprinted guard data. Do not edit.", "#pragma once", "#define GORGEOUS_GUARD_REQUIREMENTS_SCHEMA_VERSION 1" };
        var runtimeTypes = new HashSet<string>(new[] { "Runtime", "RuntimeNoCommandlet", "RuntimeAndProgram", "CookedOnly", "ClientOnly", "ClientOnlyNoCommandlet", "ServerOnly" });
        foreach (var guard in guards.OrderBy(g => g.Id, StringComparer.Ordinal))
        {
            bool active = Active(guard);
            var mandatory = new List<string>(); var optional = new List<string>();
            foreach (var requirement in guard.Data.GetObjectArrayField("RequiredPlugins"))
            {
                string name = requirement.GetStringField("Name");
                if (target.Type != TargetType.Editor && plugins.TryGetValue(name, out var info) && info.Descriptor.Modules != null && info.Descriptor.Modules.Count > 0 && !info.Descriptor.Modules.Any(m => runtimeTypes.Contains(m.Type.ToString()))) continue;
                if (!enabled.Contains(name)) (requirement.GetBoolField("Optional") ? optional : mandatory).Add("plugin " + name);
            }
            foreach (var requirement in guard.Data.GetObjectArrayField("RequiredBlueprintPacks"))
            {
                string name = requirement.GetStringField("Name");
                if (!ids.TryGetValue(name, out var dependency) || !Active(dependency)) (requirement.GetBoolField("Optional") ? optional : mandatory).Add("pack " + name);
            }
            string symbol = "GORGEOUS_GUARD_" + Symbol(guard.Id);
            lines.Add($"#define {symbol}_ACTIVE {(active ? 1 : 0)}");
            lines.Add($"#define {symbol}_REQUIREMENTS_MET {(mandatory.Count == 0 ? 1 : 0)}");
            if (active && mandatory.Count > 0) lines.Add("#error \"Gorgeous guard " + Message(guard.Id) + " requires " + Message(string.Join(", ", mandatory)) + "\"");
            if (active && optional.Count > 0) lines.Add("#pragma message(\"Optional Gorgeous guard dependency unavailable: " + Message(guard.Id + ": " + string.Join(", ", optional)) + "\")");
        }
        var guardEntries = guards.OrderBy(g => g.Id, StringComparer.Ordinal)
            .Select(g => $"Visit({Symbol(g.Id)}, GORGEOUS_GUARD_{Symbol(g.Id)}_ACTIVE && GORGEOUS_GUARD_{Symbol(g.Id)}_REQUIREMENTS_MET)");
        lines.Add("#define GORGEOUS_FOR_EACH_COMPILED_GUARD(Visit) " + string.Join(" ", guardEntries));
        string header = string.Join("\n", lines) + "\n";
        // UBT owns the generated include directory. No global forced includes or public PCH flags.
        module.GenerateHeaderFuncs.Add(("GorgeousGuardRequirements", (logger, directory) =>
        {
            string path = Path.Combine(directory.FullName, "GorgeousGuardRequirements.h");
            Directory.CreateDirectory(directory.FullName);
            if (!File.Exists(path) || File.ReadAllText(path) != header) File.WriteAllText(path, header, new System.Text.UTF8Encoding(false));
        }));
    }
}

public abstract class GorgeousModuleRules : ModuleRules
{
	private static readonly string[] BasePublicDependencies = {
		"Core"
	};

	private static readonly string[] BasePrivateDependencies = {
		"CoreUObject",
		"Engine",
		"Slate",
		"SlateCore"
	};

	public GorgeousModuleRules(ReadOnlyTargetRules Target) : base(Target)
	{
	}

    private static void TryWriteAllLines(string path, IEnumerable<string> lines)
    {
        try
        {
            var dir = Path.GetDirectoryName(path);
            if (dir != null) Directory.CreateDirectory(dir);
            File.WriteAllLines(path, lines);
        }
        catch (IOException) { }
        catch (UnauthorizedAccessException) { }
    }

	protected void ApplyGorgeousBuildSettings(GorgeousBuildSettings Settings)
	{
		// Normalize settings
		Settings.ModulesToExclude ??= Array.Empty<string>();
		Settings.AdditionalLibraries ??= new List<string>();
		Settings.AdditionalDynamicLibraries ??= new List<string>();

		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.Clear();
		PrivateDependencyModuleNames.Clear();

		AddPublicDependency(BasePublicDependencies);
		AddPrivateDependency(BasePrivateDependencies);
		if (Name == "GorgeousCoreRuntime")
		{
			GorgeousGuardBuildRequirements.Register(this, Target, Path.GetFullPath(Path.Combine(ModuleDirectory, "..", "..")));
		}

		var platformAsString = Target.Platform.ToString().ToUpper();
		PublicDefinitions.Add("IS_" + platformAsString + "_PLATFORM=1");

		var moduleTypeAsString = Settings.TargetModuleType.ToString().ToUpper();
		PublicDefinitions.Add("IS_GORGEOUS_" + moduleTypeAsString + "_MODULE=1");

		ApplyAutoDependencies(Settings);
		// Resolve all conditional compile contracts before parsing module includes.
		GorgeousBuildPipeline.ConfigureModuleDefinitions(this, Target);
		ApplyInferredDependencies(Settings, frozen: !IsInferredDependencyScanEnabled(Settings));
		ApplyAutoIncludePaths(Settings);
		PublicAdditionalLibraries.AddRange(Settings.AdditionalLibraries);
		foreach (var library in Settings.AdditionalDynamicLibraries)
		{
			PublicDelayLoadDLLs.Add(Path.GetFileName(library));
			RuntimeDependencies.Add(library.Contains("$(", StringComparison.Ordinal) || Path.IsPathRooted(library)
				? library : Path.GetFullPath(Path.Combine(ModuleDirectory, library)));
		}
	}

	/// <summary>
	/// Resolves whether the include-based dependency scan is enabled for this module and target.
	/// A module can set GorgeousBuildSettings.bDisableInferredDependencies to true. A target can
	/// disable it project-wide with GlobalDefinitions.Add("GORGEOUS_ENABLE_INFERRED_DEPENDENCIES=0").
	/// </summary>
	private bool IsInferredDependencyScanEnabled(GorgeousBuildSettings Settings)
	{
		if (Settings.bDisableInferredDependencies)
		{
			return false;
		}

		return GetDefinitionValue(Target.GlobalDefinitions, "GORGEOUS_ENABLE_INFERRED_DEPENDENCIES", true);
	}

	protected void AddPublicDependency(IEnumerable<string> Modules)
	{
		foreach (var module in Modules.Where(m => !string.IsNullOrWhiteSpace(m)))
		{
			if (!PublicDependencyModuleNames.Contains(module))
			{
				PublicDependencyModuleNames.Add(module);
			}
		}
	}

	// One traversal supplies the signature, include paths and the source scan.
	// UBT may evaluate the same module for several project configurations.
	private sealed class SourceTree
	{
		public readonly List<string> IncludePaths = new();
		public readonly List<string> Files = new();
		public readonly string Signature = "";

		public SourceTree(string root)
		{
			if (!Directory.Exists(root)) return;
			var stamps = new List<string>();
			var hidden = new HashSet<string>();
			IncludePaths.Add(root);
			foreach (var entry in new DirectoryInfo(root).EnumerateFileSystemInfos("*", SearchOption.AllDirectories))
			{
				if (entry is DirectoryInfo)
				{
					IncludePaths.Add(entry.FullName);
				}
				else if (entry.Name.Equals(".noexpose", OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal))
					hidden.Add(Path.GetDirectoryName(entry.FullName)!);
				else if (entry is FileInfo file && file.Extension.ToLowerInvariant() is ".h" or ".hpp" or ".inl" or ".cpp")
				{
					Files.Add(file.FullName);
					stamps.Add($"{file.FullName}|{file.LastWriteTimeUtc.Ticks}|{file.Length}");
				}
			}
			if (hidden.Count != 0) IncludePaths.RemoveAll(path => path != root && hidden.Contains(path));
			stamps.Sort(StringComparer.Ordinal);
			Signature = HashText(string.Join("\n", stamps));
		}
	}

	private static readonly Dictionary<string, Lazy<SourceTree>> SourceTrees = new();
	private SourceTree Sources(string folder)
	{
		string path = Path.Combine(ModuleDirectory, folder);
		Lazy<SourceTree> tree;
		lock (SourceTrees)
		{
			if (!SourceTrees.TryGetValue(path, out tree!)) SourceTrees[path] = tree = new Lazy<SourceTree>(() => new SourceTree(path));
		}
		return tree.Value;
	}

	private void ApplyAutoIncludePaths(GorgeousBuildSettings settings)
	{
		string[] Paths(string folder) => Sources(folder).IncludePaths.Where((path, i) =>
			i == 0 || settings.IncludePathsToExclude?.Any(exclude => path.Contains(exclude, StringComparison.OrdinalIgnoreCase)) != true).ToArray();
		var publicPaths = Paths("Public");
		var privatePaths = Paths("Private");
		PublicIncludePaths.AddRange(publicPaths);
		PrivateIncludePaths.AddRange(privatePaths);
		if (Target.bGenerateProjectFiles || !GorgeousBuildDiagnostics.IsEnabled(Target.Configuration)) return;
		TryWriteAllLines(Path.Combine(ModuleDirectory, "Intermediate", "GorgeousIncludeDebug.json"),
			new[] { JsonSerializer.Serialize(new { PublicIncludePaths = publicPaths, PrivateIncludePaths = privatePaths }) });
	}

	protected void AddPrivateDependency(IEnumerable<string> Modules)
	{
		foreach (var module in Modules.Where(m => !string.IsNullOrWhiteSpace(m)))
		{
			if (!PrivateDependencyModuleNames.Contains(module))
			{
				PrivateDependencyModuleNames.Add(module);
			}
		}
	}

	private void ApplyAutoDependencies(GorgeousBuildSettings Settings)
	{
		var exclusions = new HashSet<string>(Settings.ModulesToExclude ?? Array.Empty<string>(), StringComparer.OrdinalIgnoreCase);
		var isEditor = Settings.TargetModuleType == GorgeousModuleType.Editor || Target.Type == TargetType.Editor;
		var isProgram = Settings.TargetModuleType == GorgeousModuleType.Program;
		var isServer = Settings.TargetModuleType == GorgeousModuleType.Server;
		var isGameLike = Settings.TargetModuleType == GorgeousModuleType.Game || Settings.TargetModuleType == GorgeousModuleType.Client;

		var publicModules = new List<string>();
		var privateModules = new List<string>();

		if (isGameLike)
		{
			publicModules.AddRange(new[] { "EnhancedInput" });
		}

		if (isServer)
		{
			privateModules.Add("OnlineSubsystemUtils");
		}

		if (isEditor)
		{
			privateModules.AddRange(new[] { "UnrealEd", "Blutility", "UnrealEdMessages", "PropertyEditor", "BlueprintGraph", "KismetCompiler", "Kismet" });
		}

        publicModules.AddRange(new[] { "InputCore", "GameplayTags" });

		if (!isProgram)
		{
			privateModules.Add("Projects");
		}

		AddPublicDependency(publicModules.Where(m => !exclusions.Contains(m)));
		AddPrivateDependency(privateModules.Where(m => !exclusions.Contains(m)));
	}

	/// <summary>Writes the actual public and private definitions used by this module.</summary>
	protected void WriteDefinitionDebugReport()
	{
		if (Target.bGenerateProjectFiles || !GorgeousBuildDiagnostics.IsEnabled(Target.Configuration)) return;
		string path = Path.Combine(ModuleDirectory, "Intermediate", "GorgeousMacroDebug.json");
		string contents = System.Text.Json.JsonSerializer.Serialize(new {
			Module = Name,
			PublicDefinitions = PublicDefinitions,
			PrivateDefinitions = PrivateDefinitions
		}, new System.Text.Json.JsonSerializerOptions { WriteIndented = true });
		TryWriteAllLines(path, new[] { contents });
	}

	/// <summary>Writes the definition report for modules using the earlier method name.</summary>
	protected void DumpMacroDebug() => WriteDefinitionDebugReport();

	/// <summary>
	/// Applies the StructUtils module dependency only while the engine still exposes
	/// InstancedStruct through the legacy StructUtils plugin. UE 5.6 moved the
	/// required headers into the engine, so later versions must not load the
	/// deprecated plugin merely for those types.
	/// </summary>
	protected void ApplyLegacyStructUtilsRequirement(bool bRequiresStructUtilsEngine = false)
	{
		var bUsesLegacyStructUtils = Target.Version.MajorVersion < 5
			|| (Target.Version.MajorVersion == 5 && Target.Version.MinorVersion < 6);

		PublicDefinitions.Add($"GORGEOUS_WITH_LEGACY_STRUCTUTILS={(bUsesLegacyStructUtils ? 1 : 0)}");
		if (!bUsesLegacyStructUtils)
		{
			return;
		}

		AddPublicDependency(new[] { "StructUtils" });
		if (bRequiresStructUtilsEngine)
		{
			AddPublicDependency(new[] { "StructUtilsEngine" });
		}
	}

	// --------------------------------------------------------------------------------
	// Deep Dependency Resolution
	// --------------------------------------------------------------------------------

	// Publish only complete snapshots, even when parallel UBT invocations share Intermediate.
	private static void WriteSnapshot(string path, byte[] contents)
	{
		string temp = path + "." + Guid.NewGuid().ToString("N") + ".tmp";
		try
		{
			Directory.CreateDirectory(Path.GetDirectoryName(path)!);
			try
			{
				File.WriteAllBytes(temp, contents);
				File.Move(temp, path, true);
			}
			finally { File.Delete(temp); }
		}
		catch (IOException) { }
		catch (UnauthorizedAccessException) { }
	}

	// UBT's rules compiler lacks the System.Memory reference required to resolve
	// JsonDocument.Parse overloads. Read just the DOM and keep typed cache parsing local.
	private static T? ReadSnapshot<T>(string path, Func<JsonElement, T?> read) where T : class
	{
		if (!File.Exists(path)) return null;
		try
		{
			return read(JsonSerializer.Deserialize<JsonElement>(File.ReadAllBytes(path)));
		}
		catch (Exception ex) when (ex is JsonException or IOException or UnauthorizedAccessException
			or KeyNotFoundException or InvalidOperationException or FormatException) { return null; }
	}

	private static string[] Strings(JsonElement data, string key, bool optional = false)
	{
		if (optional && !data.TryGetProperty(key, out _)) return Array.Empty<string>();
		return data.GetProperty(key).EnumerateArray().Select(value => value.GetString() ?? throw new JsonException()).ToArray();
	}

	private void ApplyInferredDependencies(GorgeousBuildSettings settings, bool frozen)
	{
		string path = Path.Combine(ModuleDirectory, "Intermediate", "GorgeousDepsCache.json");
		var exclusions = new HashSet<string>(settings.ModulesToExclude ?? Array.Empty<string>(), StringComparer.OrdinalIgnoreCase);
		bool force = !frozen && ShouldForceDependencyRescan();
		var cache = force ? null : ReadSnapshot(path, DependencyCache.Read);
		// Empty arrays are valid results. A frozen legacy snapshot deliberately ignores signatures.
		if (!frozen || cache == null)
		{
			var definitions = BuildPreprocessorDefinitions();
			var inventory = GorgeousPluginAvailability.ForTarget(Target);
			var index = GetHeaderIndex(inventory, force);
			var graph = GetInferredDependencyGraph(inventory, index);
			var source = Sources("Public").Signature + "|" + Sources("Private").Signature;
			var signature = BuildPreprocessorSignature(definitions);
			var scope = HashText($"v2|{index.MapHash}|{Target.Type}|{string.Join(",", exclusions.OrderBy(x => x, StringComparer.Ordinal))}");
			if (cache == null || cache.SourceSignature != source || cache.PreprocessorSignature != signature || cache.ScopeSignature != scope
				|| cache.SkippedCycles.Any(module => !graph.WouldCreateCycle(Name, module)))
			{
				var diagnostics = new List<string>();
				var cycles = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
				List<string> Scan(string folder) => ScanForModules(Sources(folder).Files, exclusions, index.Headers.Value,
					definitions, graph, cycles, diagnostics).ToList();
				cache = new DependencyCache
				{
					PublicDependencies = Scan("Public"), PrivateDependencies = Scan("Private"),
					SourceSignature = source, PreprocessorSignature = signature, ScopeSignature = scope,
					SkippedCycles = cycles.ToArray(), Diagnostics = diagnostics.Distinct().ToArray()
				};
				WriteSnapshot(path, JsonSerializer.SerializeToUtf8Bytes(cache));
			}
			// A cache hit must also update a graph that has already seen a different target.
			graph.Replace(Name, cache.PublicDependencies.Concat(cache.PrivateDependencies));
			WriteInferenceReport(cache.PublicDependencies, cache.PrivateDependencies, cache.Diagnostics);
		}
		AddPublicDependency(cache.PublicDependencies.Where(dep => !exclusions.Contains(dep)));
		AddPrivateDependency(cache.PrivateDependencies.Where(dep => !exclusions.Contains(dep)));
	}

	private IEnumerable<string> ScanForModules(
		IEnumerable<string> files,
		HashSet<string> Exclusions,
		Dictionary<string, string> HeaderMap,
		IReadOnlyDictionary<string, long> PreprocessorDefinitions,
		GorgeousInferredDependencyGraph graph, HashSet<string> cycles,
		List<string> Diagnostics)
	{
		var discovered = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
		foreach (var file in files)
		{
			foreach (var line in ActiveIncludes(file, PreprocessorDefinitions))
			{
				var headerName = ExtractHeaderCandidate(line);
				if (headerName == null)
				{
					if (line.Contains("#include", StringComparison.Ordinal)) Diagnostics.Add($"Skipped macro or malformed include: {file}: {line.Trim()}");
					continue;
				}

				if (HeaderMap.TryGetValue(headerName, out var moduleName))
				{
					if (moduleName == "COLLISION")
					{
						Diagnostics.Add($"Skipped '{headerName}' because its header name collides between modules.");
						continue;
					}
					if (Exclusions.Contains(moduleName) || string.Equals(moduleName, Name, StringComparison.OrdinalIgnoreCase)) continue;
					if (!IsModuleCompatibleWithTarget(moduleName))
					{
						Diagnostics.Add($"Skipped '{moduleName}' because its name is editor-classed for target '{Target.Name}'.");
						continue;
					}
					if (graph.WouldCreateCycle(Name, moduleName))
					{
						cycles.Add(moduleName);
						Diagnostics.Add($"Skipped '{moduleName}' because inferred dependency would create a cycle back to '{Name}'.");
						continue;
					}
					discovered.Add(moduleName);
				}
			}
		}

		foreach (var module in discovered) yield return module;
	}

	private bool IsModuleCompatibleWithTarget(string ModuleName)
	{
		if (Target.Type == TargetType.Editor) return true;
		return !ModuleName.Contains("Editor", StringComparison.OrdinalIgnoreCase)
			&& !string.Equals(ModuleName, "UnrealEd", StringComparison.OrdinalIgnoreCase);
	}

	private static readonly Dictionary<GorgeousPluginAvailability.TargetPlugins, GorgeousInferredDependencyGraph> InferredGraphsThisRun = new();

	private string[] HeaderSearchRoots(GorgeousPluginAvailability.TargetPlugins inventory)
	{
		var engine = Path.GetFullPath(Target.RelativeEnginePath);
		var project = Target.ProjectFile?.Directory.FullName ?? Path.Combine(engine, "..", "Project");
		return new[] { Path.Combine(engine,"Source","Runtime"), Path.Combine(engine,"Source","Editor"), Path.Combine(engine,"Source","Developer"), Path.Combine(project,"Source") }
			.Concat(inventory.Plugins.Values.Select(plugin => Path.Combine(plugin.Directory.FullName,"Source")))
			.Distinct(StringComparer.OrdinalIgnoreCase).ToArray();
	}

	private static GorgeousInferredDependencyGraph GetInferredDependencyGraph(GorgeousPluginAvailability.TargetPlugins inventory, HeaderIndex index)
	{
		lock (InferredGraphsThisRun)
		{
			if (!InferredGraphsThisRun.TryGetValue(inventory, out var graph))
				InferredGraphsThisRun[inventory] = graph = new GorgeousInferredDependencyGraph(index.CachePaths);
			return graph;
		}
	}

	private void WriteInferenceReport(IEnumerable<string> PublicDependencies, IEnumerable<string> PrivateDependencies, IEnumerable<string> Diagnostics)
	{
		if (Target.bGenerateProjectFiles || !GorgeousBuildDiagnostics.IsEnabled(Target.Configuration)) return;
		var reportPath = Path.Combine(ModuleDirectory, "Intermediate", "GorgeousInferredDependencies.json");
		TryWriteAllLines(reportPath, new[] { JsonSerializer.Serialize(new
		{
			Module = Name,
			PublicDependencies = PublicDependencies.OrderBy(x => x),
			PrivateDependencies = PrivateDependencies.OrderBy(x => x),
			Diagnostics = Diagnostics.OrderBy(x => x)
		}) });
	}

	private static IEnumerable<string> ActiveIncludes(string file, IReadOnlyDictionary<string, long> definitions)
	{
		var preprocessor = new FilePreprocessor(definitions);
		bool inBlockComment = false;
		using var lines = File.ReadLines(file).GetEnumerator();
		while (lines.MoveNext())
		{
			var line = lines.Current;
			// Splice escaped newlines before handling comments or directives.
			if (line.EndsWith('\\'))
			{
				var joined = new System.Text.StringBuilder();
				do
				{
					joined.Append(line, 0, line.Length - 1);
					line = lines.MoveNext() ? lines.Current : "";
				} while (line.EndsWith('\\'));
				line = joined.Append(line).ToString();
			}
			if (!inBlockComment && !line.Contains('#') && !line.Contains("/*", StringComparison.Ordinal)) continue;
			if (inBlockComment || line.Contains('/')) line = StripSourceComments(line, ref inBlockComment);
			if (line.Contains('#') && preprocessor.ShouldScanInclude(line))
				yield return preprocessor.ResolveInclude(line);
		}
	}

	private sealed class PreprocessorConditionFrame
	{
		// null means the guard depends on a macro outside the current file.
		public bool? Parent, Matched, Active;
	}

	// Keep macro bodies as text. Parameter substitution must happen before integer
	// evaluation, including when a macro wraps a second macro or a UE version check.
	private sealed class FilePreprocessor
	{
		private static readonly Regex Directive = new Regex(@"^\s*#\s*(if|ifdef|ifndef|elif|else|endif|define|undef|include)\b(.*)$");
		private static readonly Regex Definition = new Regex(@"^([A-Za-z_]\w*)(?:\(([^)]*)\))?\s*(.*)$");
		private static readonly Regex Identifier = new Regex(@"\b[A-Za-z_]\w*");
		private static readonly Regex IsDefined = new Regex(@"\bdefined(?:\s*\(\s*([A-Za-z_]\w*)\s*\)|\s+([A-Za-z_]\w*))");

		public static readonly Regex Include = new Regex(@"^\s*#\s*include\s*[<""](?<path>[^>""]+)[>""]");

		private readonly IReadOnlyDictionary<string, long> globals;
		private readonly Dictionary<string, (string[]? Parameters, string Body)> macros = new(StringComparer.Ordinal);
		private readonly Stack<PreprocessorConditionFrame> branches = new();
		private bool? Active => branches.Count == 0 ? true : branches.Peek().Active;

		public FilePreprocessor(IReadOnlyDictionary<string, long> definitions) { globals = definitions; }

		// The empty body marks an explicit #undef of a possible global. A mutation
		// inside an uncertain branch cannot be assumed to hold in the other branch.
		private bool? Defined(string name)
		{
			if (!macros.TryGetValue(name, out var macro)) return globals.ContainsKey(name) || IsVersionCheck(name);
			return macro.Body == "?" ? null : macro.Body.Length != 0;
		}

		private static bool IsVersionCheck(string name) =>
			name is "UE_VERSION_NEWER_THAN" or "UE_VERSION_OLDER_THAN" or "UE_VERSION_AT_LEAST";

		public bool ShouldScanInclude(string line)
		{
			var directive = Directive.Match(line);
			if (!directive.Success) return false;
			var op = directive.Groups[1].Value;
			if (op == "include") return Active != false;
			var argument = directive.Groups[2].Value.Trim();
			switch (op)
			{
				case "if":
				case "ifdef":
				case "ifndef":
				{
					bool? condition = Active == false ? false : op switch
					{
						"ifdef" => Defined(argument),
						"ifndef" => !Defined(argument),
						_ => Evaluate(argument)
					};
					branches.Push(new PreprocessorConditionFrame { Parent = Active, Matched = condition, Active = Active & condition });
					break;
				}
				case "elif":
				case "else":
					if (branches.Count != 0)
					{
						var frame = branches.Peek();
						bool? possible = frame.Parent & !frame.Matched;
						bool? condition = op == "else" || possible == false ? true : Evaluate(argument);
						frame.Active = possible & condition;
						frame.Matched |= condition;
					}
					break;
				case "endif":
					if (branches.Count != 0) branches.Pop();
					break;
				case "define":
					if (Active == false) break;
					var match = Definition.Match(argument);
					if (!match.Success) break;
					string[]? parameters = null;
					if (match.Groups[2].Success)
					{
						var names = match.Groups[2].Value.Trim();
						parameters = names.Length == 0 ? Array.Empty<string>() : names.Split(',').Select(s => s.Trim()).ToArray();
					}
					var body = match.Groups[3].Value;
					if (Active == null || match.Groups[2].Value.Contains("...", StringComparison.Ordinal)) body = "?";
					macros[match.Groups[1].Value] = (parameters, body.Length == 0 ? "1" : body);
					break;
				case "undef":
					if (Active != false) macros[argument] = (null, Active == null ? "?" : "");
					break;
			}
			return false;
		}

		private bool? Evaluate(string expression)
		{
			if (globals.TryGetValue(expression, out var flag) && !macros.ContainsKey(expression)) return flag != 0;
			try
			{
				// Bound expansion of recursive or exponentially growing replacements.
				int budget = 65536;
				long? value = new PreprocessorExpressionParser(Expand(expression, 0, ref budget)).Parse();
				return value.HasValue ? value != 0 : null;
			}
			catch (FormatException) { return null; }
			catch (OverflowException) { return null; }
		}

		private string Expand(string text, int depth, ref int budget)
		{
			if (depth > 32 || (budget -= text.Length) < 0) throw new FormatException();
			if (text.Contains("defined", StringComparison.Ordinal))
				text = IsDefined.Replace(text, m => Defined(m.Groups[1].Success ? m.Groups[1].Value : m.Groups[2].Value) switch
				{
					true => "1", false => "0", _ => "?"
				});

			var result = new System.Text.StringBuilder();
			int offset = 0;
			for (var token = Identifier.Match(text); token.Success; token = Identifier.Match(text, offset))
			{
				result.Append(text, offset, token.Index - offset);
				offset = token.Index + token.Length;
				var name = token.Value;
				bool local = macros.TryGetValue(name, out var macro);
				int open = offset;
				while (open < text.Length && char.IsWhiteSpace(text[open])) ++open;
				if (open < text.Length && text[open] == '(')
				{
					offset = open + 1;
					var args = ReadArguments(text, ref offset);
					if (local && macro.Parameters != null && macro.Parameters.Length == args.Count)
					{
						if (macro.Body.Length > budget) throw new FormatException();
						int remaining = budget;
						var body = Identifier.Replace(macro.Body, m =>
						{
							int i = Array.IndexOf(macro.Parameters, m.Value);
							if (i < 0) return m.Value;
							if ((remaining -= args[i].Length) < 0) throw new FormatException();
							return args[i];
						});
						result.Append(Expand(body, depth + 1, ref budget));
					}
					else if (!local && args.Count == 3 && IsVersionCheck(name))
					{
						result.Append(CompareVersion(name, args, depth, ref budget));
					}
					else result.Append('?');
				}
				else if (local)
				{
					result.Append(macro.Parameters == null && macro.Body.Length > 0 ? Expand(macro.Body, depth + 1, ref budget) : "0");
				}
				else result.Append(globals.TryGetValue(name, out var value) ? value : name == "true" ? 1 : 0);
				if (result.Length > 65536) throw new FormatException();
			}
			return result.Append(text, offset, text.Length - offset).ToString();
		}

		private static List<string> ReadArguments(string text, ref int offset)
		{
			var args = new List<string>();
			int start = offset, depth = 0;
			while (offset < text.Length)
			{
				char c = text[offset++];
				if (c == '(') ++depth;
				if (depth == 0 && (c == ',' || c == ')'))
				{
					var arg = text.Substring(start, offset - 1 - start).Trim();
					if (c == ',' || arg.Length != 0 || args.Count != 0) args.Add(arg);
					if (c == ')') return args;
					start = offset;
				}
				if (c == ')') --depth;
			}
			throw new FormatException();
		}

		private long VersionPart(string name)
		{
			if (macros.TryGetValue(name, out var macro)) return ParsePreprocessorInteger(macro.Body);
			return globals.TryGetValue(name, out var value) ? value : 0;
		}

		public string ResolveInclude(string line)
		{
			if (!line.Contains("GORGEOUS_", StringComparison.Ordinal)) return line;
			return Regex.Replace(line, @"GORGEOUS_(\d)(\d+)_SWITCH\s*\(\s*""([^""]+)""\s*,\s*""([^""]+)""\s*\)", m =>
			{
				if (!long.TryParse(m.Groups[1].Value, out var requiredMajor) ||
					!long.TryParse(m.Groups[2].Value, out var requiredMinor)) return m.Value;
				var major = VersionPart("ENGINE_MAJOR_VERSION");
				bool recent = major > requiredMajor || major == requiredMajor && VersionPart("ENGINE_MINOR_VERSION") >= requiredMinor;
				return "\"" + m.Groups[recent ? 4 : 3].Value + "\"";
			});
		}

		private string CompareVersion(string name, List<string> args, int depth, ref int budget)
		{
			int compare = 0;
			for (int i = 0; i < 3 && compare == 0; ++i)
			{
				var key = i == 0 ? "ENGINE_MAJOR_VERSION" : i == 1 ? "ENGINE_MINOR_VERSION" : "ENGINE_PATCH_VERSION";
				long? required = new PreprocessorExpressionParser(Expand(args[i], depth + 1, ref budget)).Parse();
				if (!required.HasValue) return "?";
				compare = VersionPart(key).CompareTo(required.Value);
			}
			bool yes = name == "UE_VERSION_NEWER_THAN" ? compare > 0 : name == "UE_VERSION_OLDER_THAN" ? compare < 0 : compare >= 0;
			return yes ? "1" : "0";
		}
	}

    private static long ParsePreprocessorInteger(string value)
    {
        value=value.Trim().TrimEnd('u','U','l','L');
        if (value.StartsWith("0x",StringComparison.OrdinalIgnoreCase))
            return long.TryParse(value.Substring(2),System.Globalization.NumberStyles.HexNumber,System.Globalization.CultureInfo.InvariantCulture,out var hex)?hex:0;
        if (long.TryParse(value,out var number)) return number;
        return string.Equals(value,"true",StringComparison.OrdinalIgnoreCase)?1:0;
    }

	// Nullable integer evaluation preserves definite outcomes such as
	// WITH_EDITOR && UNKNOWN_GUARD(x) when evaluating a non-editor target.
	private sealed class PreprocessorExpressionParser
	{
		private readonly string text;
		private int position;
		public PreprocessorExpressionParser(string expression) { text = expression; }

		public long? Parse()
		{
			var value = Expression(1, 0);
			Space();
			return position == text.Length ? value : null;
		}

		private long? Expression(int minimum, int depth)
		{
			var left = Unary(depth);
			while (true)
			{
				Space();
				var op = Operator();
				int precedence = op switch
				{
					"||" => 1, "&&" => 2, "|" => 3, "^" => 4, "&" => 5, "==" or "!=" => 6,
					"<=" or ">=" or "<" or ">" => 7, "<<" or ">>" => 8, "+" or "-" => 9,
					"*" or "/" or "%" => 10, _ => 0
				};
				if (precedence < minimum) return left;
				position += op.Length;
				var right = Expression(precedence + 1, depth + 1);
				if (op == "&&" && (left == 0 || right == 0)) left = 0;
				else if (op == "||" && (left.GetValueOrDefault() != 0 || right.GetValueOrDefault() != 0)) left = 1;
				else if (left is long a && right is long b)
				{
					left = op switch
					{
						"||" => 0, "&&" => 1, "|" => a | b, "^" => a ^ b, "&" => a & b,
						"==" => a == b ? 1 : 0, "!=" => a != b ? 1 : 0, "<=" => a <= b ? 1 : 0,
						">=" => a >= b ? 1 : 0, "<" => a < b ? 1 : 0, ">" => a > b ? 1 : 0,
						"<<" => a << (int)b, ">>" => a >> (int)b, "+" => a + b, "-" => a - b,
						"*" => a * b, "/" when b != 0 => a / b, "%" when b != 0 => a % b, _ => null
					};
				}
				else left = null;
			}
		}

		private string Operator()
		{
			if (position == text.Length) return "";
			if (position + 1 < text.Length)
			{
				var pair = text.Substring(position, 2);
				if (pair is "||" or "&&" or "==" or "!=" or "<=" or ">=" or "<<" or ">>") return pair;
			}
			return text[position].ToString();
		}

		private long? Unary(int depth)
		{
			Space();
			if (position == text.Length || depth > 128) throw new FormatException();
			switch (text[position])
			{
				case '?': ++position; return null;
				case '!': ++position; return Unary(depth + 1) switch { null => null, 0 => 1, _ => 0 };
				case '~': ++position; return ~Unary(depth + 1);
				case '-': ++position; return -Unary(depth + 1);
				case '+': ++position; return Unary(depth + 1);
				case '(':
					++position;
					var value = Expression(1, depth + 1);
					Space();
					if (position == text.Length || text[position++] != ')') throw new FormatException();
					return value;
			}
			int start = position;
			while (position < text.Length && char.IsLetterOrDigit(text[position])) ++position;
			if (start == position) throw new FormatException();
			return ParsePreprocessorInteger(text.Substring(start, position - start));
		}

		private void Space() { while (position < text.Length && char.IsWhiteSpace(text[position])) ++position; }
	}

	private Dictionary<string, long> BuildPreprocessorDefinitions()
	{
		var definitions = new Dictionary<string, long>(StringComparer.OrdinalIgnoreCase);
		AddDefinitions(definitions, Target.GlobalDefinitions);
		AddDefinitions(definitions, PublicDefinitions);
		AddDefinitions(definitions, PrivateDefinitions);
        definitions["ENGINE_MAJOR_VERSION"]=Target.Version.MajorVersion;
        definitions["ENGINE_MINOR_VERSION"]=Target.Version.MinorVersion;
        definitions["ENGINE_PATCH_VERSION"]=Target.Version.PatchVersion;
        definitions["WITH_EDITOR"]=Target.bBuildEditor?1:0;
        definitions["WITH_EDITORONLY_DATA"]=Target.bBuildWithEditorOnlyData?1:0;
		return definitions;
	}

	private static void AddDefinitions(Dictionary<string, long> Definitions, IEnumerable<string> RawDefinitions)
	{
		foreach (var rawDefinition in RawDefinitions)
		{
			int separator = rawDefinition.IndexOf('=');
			string name = separator < 0 ? rawDefinition : rawDefinition.Substring(0, separator);
			if (name.Length == 0 || char.IsDigit(name[0]) || name.Any(c => c != '_' && !char.IsLetterOrDigit(c))) continue;
			Definitions[name] = separator < 0 ? 1 : ParsePreprocessorInteger(rawDefinition.Substring(separator + 1));
		}
	}

	// Look up individual switches without parsing every global define again.
	private static bool GetDefinitionValue(IEnumerable<string> definitions, string name, bool defaultValue)
	{
		bool enabled = defaultValue;
		foreach (string raw in definitions)
		{
			if (!raw.StartsWith(name, StringComparison.OrdinalIgnoreCase)) continue;
			if (raw.Length == name.Length) enabled = true;
			else if (raw[name.Length] == '=') enabled = ParsePreprocessorInteger(raw.Substring(name.Length + 1)) != 0;
		}
		return enabled;
	}

	private static string HashText(string text) => Convert.ToHexString(
		System.Security.Cryptography.SHA256.HashData(System.Text.Encoding.UTF8.GetBytes(text)));

	private static string BuildPreprocessorSignature(IReadOnlyDictionary<string, long> Definitions)
	{
		var text = string.Join("\n", Definitions.OrderBy(pair => pair.Key, StringComparer.OrdinalIgnoreCase)
			.Select(pair => $"{pair.Key}={pair.Value}"));
		return HashText(text);
	}

    private static string StripSourceComments(string line, ref bool block)
    {
        var result=new System.Text.StringBuilder(); bool quoted=false, escaped=false;
        for(int i=0;i<line.Length;++i)
        {
            char c=line[i], next=i+1<line.Length?line[i+1]:'\0';
            if(block){if(c=='*'&&next=='/'){block=false;++i;result.Append(' ');}continue;}
            if(!quoted&&c=='/'&&next=='*'){block=true;++i;continue;}
            if(!quoted&&c=='/'&&next=='/')break;
            result.Append(c);
            if(c=='"'&&!escaped)quoted=!quoted;
            escaped=c=='\\'&&!escaped;
        }
        return result.ToString();
    }
	private static string? ExtractHeaderCandidate(string line)
	{
		var match = FilePreprocessor.Include.Match(line);
		if (!match.Success) return null;
		string path = match.Groups["path"].Value;
		return path.Substring(Math.Max(path.LastIndexOf('/'), path.LastIndexOf('\\')) + 1).Trim();
	}

	// One immutable inventory per set of roots for the lifetime of the UBT process.
	// Watch discovery directories as well as header folders, including missing roots.
	// A new module, nested header or collision must invalidate dependent modules even
	// when their own source timestamps have not changed.
	private sealed class HeaderIndex
	{
		public string[] Roots { get; set; } = Array.Empty<string>();
		public Dictionary<string, long> Directories { get; set; } = new();
		public List<string> Rules { get; set; } = new();
		public readonly Dictionary<string, string> CachePaths = new(StringComparer.OrdinalIgnoreCase);
		// Defer parsing the engine-wide header map until a module actually needs a scan.
		public Lazy<Dictionary<string, string>> Headers = new(() => new(StringComparer.OrdinalIgnoreCase));
		public string MapHash { get; set; } = "";

		private static HeaderIndex? Read(JsonElement data, string[] roots)
		{
			if (!Strings(data, "Roots").SequenceEqual(roots)) return null;
			foreach (var pair in data.GetProperty("Directories").EnumerateObject())
				if (Directory.GetLastWriteTimeUtc(pair.Name).Ticks != pair.Value.GetInt64()) return null;

			var result = new HeaderIndex { MapHash = data.GetProperty("MapHash").GetString() ?? "" };
			foreach (string file in Strings(data, "Rules"))
			{
				if (!File.Exists(file)) return null;
				result.RegisterModule(file);
			}
			return result;
		}

		private void Watch(string directory) => Directories[directory] = Directory.GetLastWriteTimeUtc(directory).Ticks;

		private void IndexFolder(string folder, string module)
		{
			Watch(folder);
			if (!Directory.Exists(folder)) return;
			foreach (var entry in new DirectoryInfo(folder).EnumerateFileSystemInfos("*", SearchOption.AllDirectories))
			{
				// Enumeration can return a cached NTFS timestamp. Use the same query as Read.
				if (entry is DirectoryInfo) Watch(entry.FullName);
				else if (entry.Extension.Equals(".h", StringComparison.OrdinalIgnoreCase))
				{
					if (!Headers.Value.TryAdd(entry.Name, module) && Headers.Value[entry.Name] != module)
						Headers.Value[entry.Name] = "COLLISION";
				}
			}
		}

		private string RegisterModule(string rules)
		{
			string module = Path.GetFileNameWithoutExtension(Path.GetFileNameWithoutExtension(rules));
			CachePaths[module] = Path.Combine(Path.GetDirectoryName(rules)!, "Intermediate", "GorgeousDepsCache.json");
			return module;
		}

		public static HeaderIndex Load(string path, string[] roots, bool force)
		{
			// Module roots are deliberately tracked by their Build.cs file. Writing
			// Intermediate next to Public and Private must not cause another full scan.
			string metadata = path + ".signature";
			var saved = force ? null : ReadSnapshot(metadata, data => Read(data, roots));
			if (saved != null)
			{
				try
				{
					var bytes = File.ReadAllBytes(path);
					if (saved.MapHash == Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(bytes)))
					{
						saved.Headers = new(() => new Dictionary<string, string>(
							JsonSerializer.Deserialize<Dictionary<string, string>>(bytes)!, StringComparer.OrdinalIgnoreCase));
						return saved;
					}
				}
				catch (JsonException) { }
				catch (IOException) { }
				catch (UnauthorizedAccessException) { }
			}

			var index = new HeaderIndex { Roots = roots };
			bool complete = true;
			foreach (string root in roots)
			{
				try
				{
					foreach (string rules in GorgeousRuleFiles.Enumerate(root, "*.Build.cs", visitDirectory: index.Watch))
					{
						index.Rules.Add(rules);
						string module = index.RegisterModule(rules);
						string directory = Path.GetDirectoryName(rules)!;
						foreach (string folder in new[] { "Public", "Private", "Classes" })
							index.IndexFolder(Path.Combine(directory, folder), module);
					}
				}
				catch (Exception ex) when (ex is IOException || ex is UnauthorizedAccessException)
				{
					complete = false;
					Console.WriteLine($"[GorgeousBuildPipeline] Incomplete header scan of {root}: {ex.Message}");
				}
			}

			// Keep the public header map format and verify the pair when reading.
			var map = JsonSerializer.SerializeToUtf8Bytes(index.Headers.Value);
			index.MapHash = Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(map));
			if (complete)
			{
				WriteSnapshot(path, map);
				WriteSnapshot(metadata, JsonSerializer.SerializeToUtf8Bytes(index));
			}
			return index;
		}
	}

	private static readonly Dictionary<string, Lazy<HeaderIndex>> HeaderIndexes = new();
	private static readonly Dictionary<(GorgeousPluginAvailability.TargetPlugins, bool), Lazy<HeaderIndex>> TargetIndexes = new();

	private HeaderIndex GetHeaderIndex(GorgeousPluginAvailability.TargetPlugins inventory, bool force)
	{
		Lazy<HeaderIndex> index;
		lock (HeaderIndexes)
		{
			if (!TargetIndexes.TryGetValue((inventory, force), out index!))
			{
				string engine = Path.GetFullPath(Target.RelativeEnginePath);
				string project = Target.ProjectFile?.Directory.FullName ?? Path.Combine(engine, "..", "Project");
				string path = Path.Combine(project, "Intermediate", "GorgeousHeaderMapCache.json");
				var roots = HeaderSearchRoots(inventory).OrderBy(x => x, StringComparer.Ordinal).ToArray();
				string key = path + "|" + force + "|" + string.Join("|", roots);
				if (!HeaderIndexes.TryGetValue(key, out index!))
					HeaderIndexes[key] = index = new Lazy<HeaderIndex>(() => HeaderIndex.Load(path, roots, force));
				TargetIndexes[(inventory, force)] = index;
			}
		}
		return index.Value;
	}

	private bool ShouldForceDependencyRescan()
	{
		return GetDefinitionValue(Target.GlobalDefinitions, "GORGEOUS_FORCE_DEPENDENCY_RESCAN", false)
			|| string.Equals(Environment.GetEnvironmentVariable("GORGEOUS_FORCE_DEPENDENCY_RESCAN"), "1", StringComparison.Ordinal);
	}

	private sealed class DependencyCache
	{
		public static DependencyCache? Read(JsonElement data)
		{
			if (data.GetProperty("SourceSignature").GetString() is not string source || source.Length == 0) return null;
			return new DependencyCache
			{
				PublicDependencies = Strings(data, "PublicDependencies").ToList(),
				PrivateDependencies = Strings(data, "PrivateDependencies").ToList(),
				SourceSignature = source,
				PreprocessorSignature = data.TryGetProperty("PreprocessorSignature", out var defs) ? defs.GetString() ?? "" : "",
				ScopeSignature = data.TryGetProperty("ScopeSignature", out var scope) ? scope.GetString() ?? "" : "",
				SkippedCycles = Strings(data, "SkippedCycles", optional: true),
				Diagnostics = Strings(data, "Diagnostics", optional: true)
			};
		}

		public string[] SkippedCycles { get; set; } = Array.Empty<string>();
		public string[] Diagnostics { get; set; } = Array.Empty<string>();
		public string ScopeSignature { get; set; } = string.Empty;
		public List<string> PublicDependencies { get; set; } = null!;
		public List<string> PrivateDependencies { get; set; } = null!;
		public string SourceSignature { get; set; } = string.Empty;
		public string PreprocessorSignature { get; set; } = string.Empty;
	}
}
