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

using System.IO;
using UnrealBuildTool;

public class GorgeousCoreEditor : GorgeousModuleRules
{
    public GorgeousCoreEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        ApplyGorgeousBuildSettings(new GorgeousBuildSettings {
            TargetModuleType = GorgeousModuleType.Editor,
            ModulesToExclude = new[] { "GorgeousCoreEditor" }
        });
        PublicDependencyModuleNames.Add("FunctionalTesting");

        AddPublicDependency(new[] { "GraphEditor", "PropertyEditor", "Slate", "SlateCore", "UnrealEd" });
        PrivateDependencyModuleNames.Remove("GraphEditor");
        PrivateDependencyModuleNames.Remove("PropertyEditor");
        PrivateDependencyModuleNames.Remove("Slate");
        PrivateDependencyModuleNames.Remove("SlateCore");
        PrivateDependencyModuleNames.Remove("UnrealEd");

        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        SharedPCHHeaderFile = "../GorgeousCoreRuntimeUtilities/Public/GorgeousCoreRuntimeSharedPCH.h";
        PrivatePCHHeaderFile = SharedPCHHeaderFile;

        PrecompileForTargets = PrecompileTargetsType.Any;
        bUsePrecompiled = false;


        WriteDefinitionDebugReport();

        // The base class handles core Unreal dependencies automatically based on headers.
        // We explicitly include non-header dependencies or third-party crypto here:
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "PlatformCryptoContext", 
            "OpenSSL",
            "HTTP",
            "ToolWidgets",
            "KismetWidgets",
            "ContentBrowser",
            "InputCore",
            "GameplayTags",
            "DeveloperSettings",
            // Editor lifecycle fixtures directly use these exported engine APIs.
            "EngineSettings",
            "ReplicationGraph",
            "OnlineSubsystemUtils",
            "WebBrowser"
        });
    }
}
