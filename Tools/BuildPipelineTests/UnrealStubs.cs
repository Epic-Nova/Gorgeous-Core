// Minimal API surface to compile the real Build.cs without an engine checkout.
// The fixture has no plugins or guard manifests. It exercises the rules, not UBT.
using EpicGames.Core;
using System.Text.Json;

namespace EpicGames.Core
{
    public record DirectoryReference(string FullName);
    public record FileReference(string FullName)
    {
        public DirectoryReference Directory => new(Path.GetDirectoryName(FullName)!);
    }

    public record JsonObject(JsonElement Data)
    {
        public static bool TryRead(FileReference file, out JsonObject result)
        {
            result = null!;
            if (!File.Exists(file.FullName)) return false;
            try { result = new(JsonSerializer.Deserialize<JsonElement>(File.ReadAllText(file.FullName))); }
            catch (JsonException) { return false; }
            return true;
        }

        public bool TryGetStringArrayField(string key, out string[] values)
        {
            bool found = Data.TryGetProperty(key, out var value);
            values = found ? value.Deserialize<string[]>()! : [];
            return found;
        }

        public bool TryGetBoolField(string key, out bool value) => throw new NotSupportedException();
        public bool GetBoolField(string key) => throw new NotSupportedException();
        public int GetIntegerField(string key) => throw new NotSupportedException();
        public string GetStringField(string key) => throw new NotSupportedException();
        public string[] GetStringArrayField(string key) => throw new NotSupportedException();
        public JsonObject[] GetObjectArrayField(string key) => throw new NotSupportedException();
    }
}

namespace UnrealBuildTool
{
    public enum UnrealTargetConfiguration { Development, Test, Shipping }
    public enum UnrealTargetPlatform { Win64 }
    public enum TargetType { Game, Editor }
    public enum ModuleLoadingPhase { EarliestPossible, PostConfigInit, PostSplashScreen, PreEarlyLoadingScreen, PreLoadingScreen }
    public record ModuleDescriptor(string Name, ModuleLoadingPhase LoadingPhase, string Type);
    public record ProjectDescriptor
    {
        public static ProjectDescriptor FromFile(FileReference file) => new();
        public bool DisableEnginePluginsByDefault => false;
        public IEnumerable<PluginReferenceDescriptor> Plugins => [];
        public List<ModuleDescriptor> Modules => [];
        public bool SupportsTargetPlatform(UnrealTargetPlatform platform) => true;
    }
    public record PluginReferenceDescriptor(string Name, string? Description, bool bEnabled)
    {
        public bool IsEnabledForPlatform(UnrealTargetPlatform platform) => true;
        public bool IsEnabledForTargetConfiguration(UnrealTargetConfiguration configuration) => true;
        public bool IsEnabledForTarget(TargetType target) => true;
        public bool IsSupportedTargetPlatform(UnrealTargetPlatform platform) => true;
    }
    public record PluginInfo(string Name, DirectoryReference Directory, FileReference File, ProjectDescriptor Descriptor)
    {
        public bool IsEnabledByDefault(bool enabled) => enabled;
    }
    public static class Plugins
    {
        public static PluginInfo[] ReadAvailablePlugins(DirectoryReference engine, DirectoryReference? project,
            List<DirectoryReference> additional) => [];
        public static Dictionary<string, (PluginInfo? ChoiceVersion, PluginInfo[] KnownVersions)>
            ToFilteredDictionary(PluginInfo[] plugins) => new();
    }

    public record ReadOnlyTargetRules(string Root)
    {
        public string Name => "TestTarget";
        public string RelativeEnginePath => Path.Combine(Root, "Engine");
        public FileReference ProjectFile => new(Path.Combine(Root, "Test.uproject"));
        public (int MajorVersion, int MinorVersion, int PatchVersion) Version => (5, 8, 0);
        public UnrealTargetPlatform Platform => UnrealTargetPlatform.Win64;
        public UnrealTargetConfiguration Configuration => UnrealTargetConfiguration.Development;
        public TargetType Type => TargetType.Editor;
        public bool bGenerateProjectFiles = true, bBuildEditor = true, bBuildWithEditorOnlyData = true, bCompileAgainstEngine = true,
            bCompileWithPluginSupport = true, bIncludePluginsForTargetPlatforms;
        public List<string> GlobalDefinitions = [], EnablePlugins = [], DisablePlugins = [], OptionalPlugins = [], BuildPlugins = [];
    }

    public class ModuleRules(ReadOnlyTargetRules target)
    {
        public enum PCHUsageMode { UseExplicitOrSharedPCHs }
        public enum CodeOptimization { Default, InNonDebugBuilds, InShippingBuildsOnly }
        public PCHUsageMode PCHUsage;
        public CodeOptimization OptimizeCode;
        public bool bUsePrecompiled;
        public ReadOnlyTargetRules Target => target;
        public string Name = "";
        public string ModuleDirectory => Path.Combine(Target.Root, "Source", Name);
        public List<string> PublicDefinitions = [], PrivateDefinitions = [], PublicIncludePaths = [], PrivateIncludePaths = [],
            PublicDependencyModuleNames = [], PrivateDependencyModuleNames = [], PublicAdditionalLibraries = [],
            PublicDelayLoadDLLs = [], RuntimeDependencies = [], ExternalDependencies = [];
        public List<(string, Action<object, DirectoryReference>)> GenerateHeaderFuncs = [];
    }
}
