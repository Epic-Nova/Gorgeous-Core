# Faster project file generation

For a regular compile, UBT reads the module and target rules directly. Generate IDE files when your IDE needs a refresh. In Visual Studio 2022 17.12 or later with Unreal support, you can also [open the .uproject directly](https://learn.microsoft.com/en-us/visualstudio/gamedev/unreal/get-started/vs-tools-unreal-uproject) and skip the solution refresh for routine file changes.

## Generate a solution

From the Gorgeous Core plugin folder, run this command in PowerShell 7. Adjust the engine and project paths.

```powershell
pwsh -File ./Tools/GenerateGorgeousProjectFiles.ps1 -EngineRoot 'C:\UE_5.8' -ProjectFile 'C:\Games\Demo\Demo.uproject'
```

| Mode | Platforms | IntelliSense data | Build configurations |
| --- | --- | --- | --- |
| Default | Current platform | UBT default | UBT default |
| Add `-Minimal` | Current platform | Omitted | Excludes Shipping and Test |
| Add `-Full` | UBT default | UBT default | UBT default |

Every mode uses [UBT's `-Game` option](https://dev.epicgames.com/documentation/en-us/unreal-engine/how-to-generate-unreal-engine-project-files-for-your-ide?application_version=5.8) to focus on the specified project. Run again without `-Minimal` to restore completion data. Use the engine's normal workspace generator if you need other projects in the same solution. The script prints elapsed time and returns the launcher exit code. It leaves engine files and global configuration alone.

## How dependency inference works in this change for v1.0-Dev

- The rules share header discovery between targets with the same search roots. The map and its signature live in the project's `Intermediate` directory. Module caches still live under each module's `Intermediate` directory.
- Header directory timestamps and the list of module rules detect new, removed and ambiguous headers across UBT runs. A source change can reuse a validated map. If a sync preserves timestamps, set `GORGEOUS_FORCE_DEPENDENCY_RESCAN=1` for one run and then unset it. Modules with inference disabled keep their frozen snapshots.
- The scanner handles local function macros and UE version guards. It considers both possible branches for an unresolved function call. Macros from other headers, token pasting and variadic macros may still need explicit dependencies or exclusions.
- IDE generation keeps dependency inference, include paths and definitions. It skips optional diagnostic reports. Normal Development builds write the reports. Compiler optimization follows UBT target defaults.
- `AdditionalLibraries` contributes to `PublicAdditionalLibraries`. `AdditionalDynamicLibraries` registers delay-load names and runtime paths. These settings already work on the base branch.

## Test the rules

Run from the plugin root with the .NET 8 SDK.

```sh
dotnet run -c Release --project Tools/BuildPipelineTests
dotnet run -c Release --project Tools/BuildPipelineTests -- --benchmark
```

The test compiles the actual Build.cs against a small UBT API fixture. Each benchmark uses three cold and three warm evaluations in separate processes. The timer excludes fixture creation, process startup and cleanup. To measure total project generation, use the PowerShell script on the actual Unreal project and compare the same mode before and after the change. Record the first run separately from repeated runs.
