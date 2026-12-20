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
#include "LibraryWizard/GorgeousUpdateManager.h"

//<=============================--- Includes ---=============================>
//<--------------------------=== Module Includes ===------------------------->
#include "LibraryWizard/GorgeousLibrarySettings.h"
#include "LibraryWizard/GorgeousNetworkConsent.h"
#include "NudgeHelper/GorgeousNudgeSubsystem.h"
#include "NudgeHelper/GorgeousNudgeDeveloperSettings.h"
#include "LibraryWizard/GorgeousReleaseVerification.h"
#include "Helpers/GorgeousVersionComparison.h"
#include "IGorgeousThingsModuleInterface.h"
#include "LibraryWizard/GorgeousApiEndpoints.h"
#include "Helpers/Macros/GorgeousLoggingHelperMacros.h"
#include "Helpers/GorgeousLoggingHelper.h"
#include "Helpers/GorgeousPluginHelper.h"
#include "Helpers/GorgeousPersistentData.h"
//<--------------------------=== Engine Includes ===------------------------->
#include "HttpModule.h"
#include "Editor.h"
#include "FileHelpers.h"
#include "Widgets/Input/SButton.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "Misc/MessageDialog.h"
#include "Misc/ScopeExit.h"
#include "Algo/AllOf.h"
#include "Interfaces/IPluginManager.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/SecureHash.h"
#include "Misc/Guid.h"
#include "GenericPlatform/GenericPlatformMisc.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Notifications/NotificationManager.h"
#include "Interfaces/IHttpResponse.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SWindow.h"
#include "Containers/Ticker.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
//--------------=== Third Party & Miscellaneous Includes ===-----------------
THIRD_PARTY_INCLUDES_START
#include "openssl/sha.h"
THIRD_PARTY_INCLUDES_END
//<-------------------------------------------------------------------------->

//=============================================================================
// Helpers
//=============================================================================

/** One authenticated transfer. Only the installer reads the signed URLs from stdin. */
struct FGorgeousUpdatePreparation
{
    FString Installer;
    FString Plugin;
    FString Checksum;
    FString Directory;
    FString Zip;
    FProcHandle Process;
    void* Output = nullptr;
    bool bHandedOff = false;

    /** Stops an unfinished transfer and discards only this invocation's scratch files. */
    ~FGorgeousUpdatePreparation()
    {
        if (Process.IsValid())
        {
            if (FPlatformProcess::IsProcRunning(Process))
            {
                FPlatformProcess::TerminateProc(Process);
                FPlatformProcess::WaitForProc(Process);
            }
            FPlatformProcess::CloseProc(Process);
        }
        FPlatformProcess::ClosePipe(Output, nullptr);
        if (!bHandedOff && !Directory.IsEmpty())
        {
            IFileManager::Get().DeleteDirectory(*Directory, false, true);
        }
    }

    /**
     * Sends the release identity over an inherited pipe. Only non-secret options go to argv.
     *
     * @param URL The resolved download URL.
     * @param Token The signed catalog URL or one-time token.
     * @param Version The expected release version.
     * @param Signature The detached release signature.
     * @param Origin The configured HTTPS API origin for opaque tokens.
     * @return Whether the installer accepted the complete request on its input pipe.
     */
    bool Start(const FString& URL, const FString& Token, const FString& Version, const FString& Signature, const FString& Origin)
    {
        if (!FPaths::FileExists(Installer) || Origin.Contains(TEXT("\"")) || Origin.Contains(TEXT("\\"))) return false;
        const TSharedRef<FJsonObject> Identity = MakeShared<FJsonObject>();
        Identity->SetStringField(TEXT("DownloadUrl"), URL);
        Identity->SetStringField(TEXT("DownloadToken"), Token);
        Identity->SetStringField(TEXT("LatestVersion"), Version);
        Identity->SetStringField(TEXT("ChecksumSha256"), Checksum);
        Identity->SetStringField(TEXT("SignatureEd25519"), Signature);
        FString Json;
        const auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Json);
        if (!FJsonSerializer::Serialize(Identity, Writer)) return false;

        const FString Root = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Temp/GorgeousUpdates"));
        const FString Candidate = Root / FGuid::NewGuid().ToString(EGuidFormats::Digits);
        if (!IFileManager::Get().MakeDirectory(*Root, true) || !IFileManager::Get().MakeDirectory(*Candidate)) return false;
        Directory = Candidate;
        Zip = Directory / TEXT("payload.zip");

        void* ChildInput = nullptr;
        void* ParentInput = nullptr;
        void* ChildOutput = nullptr;
        ON_SCOPE_EXIT
        {
            FPlatformProcess::ClosePipe(ChildInput, ParentInput);
            FPlatformProcess::ClosePipe(nullptr, ChildOutput);
        };
        if (!FPlatformProcess::CreatePipe(ChildInput, ParentInput, true) ||
            !FPlatformProcess::CreatePipe(Output, ChildOutput)) return false;

        FString Params = FString::Printf(TEXT("prepare-update --allow-network --output \"%s\" --target-plugin \"%s\""), *Zip, *Plugin);
        if (!Token.Equals(URL, ESearchCase::CaseSensitive))
        {
            Params += FString::Printf(TEXT(" --api-origin \"%s\""), *Origin);
        }
        Process = FPlatformProcess::CreateProc(*Installer, *Params, false, true, true, nullptr, 0, nullptr, ChildOutput, ChildInput);
        if (!Process.IsValid()) return false;
        const FTCHARToUTF8 Bytes(*Json);
        int32 Written = 0;
        return FPlatformProcess::WritePipe(ParentInput, reinterpret_cast<const uint8*>(Bytes.Get()), Bytes.Length(), &Written)
            && Written == Bytes.Length();
    }

    /**
     * Hands the prepared file to the normal ZIP installer. The digest is checked again after the editor exits.
     *
     * @return Whether the installer took ownership of the staged ZIP.
     */
    bool Install()
    {
        const FString Project = FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath());
        const FString Params = FString::Printf(
            TEXT("--install-zip \"%s\" --expected-sha256 %s --project \"%s\" --wait-for-pid %u --reopen-project --target-plugin \"%s\""),
            *Zip, *Checksum, *Project, FPlatformProcess::GetCurrentProcessId(), *Plugin);
        FProcHandle Handoff = FPlatformProcess::CreateProc(*Installer, *Params, true, false, false, nullptr, 0, nullptr, nullptr);
        if (!Handoff.IsValid()) return false;
        FPlatformProcess::CloseProc(Handoff);
        bHandedOff = true;
        return true;
    }
};

//=============================================================================
// UGorgeousUpdateManager Implementation
//=============================================================================

void UGorgeousUpdateManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    GorgeousNetworkConsent::ScheduleStartupPrompt(FSimpleDelegate::CreateWeakLambda(this, [this]
    {
        ProbeConnection();
        if (GEditor && UGorgeousNudgeDeveloperSettings::Get()->bEnableAutomaticNudges)
        {
            if (auto* Nudges = GEditor->GetEditorSubsystem<UGorgeousNudgeSubsystem>()) Nudges->CheckForNudgesNow();
        }
    }));
    ProbeConnection();
}

void UGorgeousUpdateManager::ProbeConnection()
{
    if (!GorgeousNetworkConsent::IsAllowed()) return;

    TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
    Request->OnProcessRequestComplete().BindUObject(this, &UGorgeousUpdateManager::OnProbeConnectionResponse);
    Request->SetURL(GorgeousApiEndpoints::GetEndpoint());
    Request->SetVerb("GET");
    Request->ProcessRequest();
}

void UGorgeousUpdateManager::OnProbeConnectionResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
    if (!GorgeousNetworkConsent::IsAllowed()) return;
    if (!bWasSuccessful || !Response.IsValid() || !EHttpResponseCodes::IsOk(Response->GetResponseCode())
        || !GorgeousApiEndpoints::IsAllowedURL(Response->GetEffectiveURL())) return;

    if (Request->GetURL().StartsWith(TEXT("http://"), ESearchCase::IgnoreCase))
    {
        GT_W_LOG("GT.DevelopmentMode.Activated", TEXT("Gorgeous API development origin uses HTTP."));
    }
    FetchSystemsCatalog();
}

FString UGorgeousUpdateManager::HashDirectory(const FString& DirectoryPath)
{
    TArray<FString> Files;
    IFileManager::Get().FindFilesRecursive(Files, *DirectoryPath, TEXT("*.h"), true, false, false);
    
    Files.Sort();

    FMD5 MD5Gen;
    for (const FString& FilePath : Files)
    {
        FString FileContent;
        if (FFileHelper::LoadFileToString(FileContent, *FilePath))
        {
            FString RelPath = FilePath.RightChop(DirectoryPath.Len() + 1);
            RelPath.ReplaceInline(TEXT("\\"), TEXT("/"));
            
            MD5Gen.Update((const uint8*)TCHAR_TO_UTF8(*RelPath), RelPath.Len());
            MD5Gen.Update((const uint8*)TCHAR_TO_UTF8(*FileContent), FileContent.Len());
        }
    }

    FMD5Hash Hash;
    Hash.Set(MD5Gen);
    return LexToString(Hash);
}

FString UGorgeousUpdateManager::CalculatePluginModuleCoreHash(const FString& PluginName, const FString& PluginBaseDir)
{
    FString SourceDir = FPaths::Combine(PluginBaseDir, TEXT("Source"));
    
    TArray<FString> ModuleDirs;
    IFileManager::Get().FindFiles(ModuleDirs, *(SourceDir / TEXT("*")), false, true);

    for (const FString& ModuleDirName : ModuleDirs)
    {
        FString ModuleCorePath = FPaths::Combine(SourceDir, ModuleDirName, TEXT("Public"), TEXT("ModuleCore"));
        if (IFileManager::Get().DirectoryExists(*ModuleCorePath))
        {
            return HashDirectory(ModuleCorePath);
        }
    }
    
    return TEXT("");
}

FString UGorgeousUpdateManager::CalculatePluginChecksum(const FString& PluginName, const FString& PluginBaseDir)
{ 
    FString SourceDir = FPaths::Combine(PluginBaseDir, TEXT("Source"));
    TArray<FString> ModuleDirs;
    
    IFileManager::Get().FindFiles(ModuleDirs, *(SourceDir / TEXT("*")), false, true);
    
    TArray<FString> FinalFileHashes;
    
    for (const FString& ModuleDirName : ModuleDirs)
    {
        TArray<FString> SystemManifestPaths;
        IFileManager::Get().FindFilesRecursive(SystemManifestPaths, *(SourceDir / ModuleDirName), TEXT("SystemManifest.json"), true, false, false);
        
        TArray<FString> ExcludePaths;
        for (const FString& ManifestPath : SystemManifestPaths)
        {
            if (FString ManifestContent; FFileHelper::LoadFileToString(ManifestContent, *ManifestPath))
            {
                TSharedPtr<FJsonObject> ManifestJson;

                if (TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ManifestContent); FJsonSerializer::Deserialize(Reader, ManifestJson) && ManifestJson.IsValid())
                {
                    bool bIsCoreSystem = false;
                    if (ManifestJson->TryGetBoolField(TEXT("bIsCoreSystem"), bIsCoreSystem) && !bIsCoreSystem)
                    {
                        const TArray<TSharedPtr<FJsonValue>>* PayloadPaths;
                        if (ManifestJson->TryGetArrayField(TEXT("PayloadPaths"), PayloadPaths))
                        {
                            for (const TSharedPtr<FJsonValue>& Value : *PayloadPaths)
                            {
                                FString Path = Value->AsString();
                                ExcludePaths.Add(Path);
                            }
                        }
                    }
                }
            }
        }
         
        TArray<FString> AllFilesToHash;
        TArray<FString> FilesToExclude;
        
        IFileManager::Get().FindFilesRecursive(AllFilesToHash, *(SourceDir / ModuleDirName), TEXT("*.*"), true, false, false); 
        
        for (const FString& File : AllFilesToHash)
        {
            bool bShouldExclude = false;
            for (const FString& ExcludePath : ExcludePaths)
            {
                if (File.Contains(ExcludePath))
                {
                    bShouldExclude = true;
                    break;
                }
            }

            if (bShouldExclude)
            {
                FilesToExclude.Add(File);
            }
        }
        TArray<FString> FinalFilesToHash = AllFilesToHash.FilterByPredicate([&](const FString& File)
        {
            return !FilesToExclude.Contains(File);
        });
        
        FinalFilesToHash.Sort();
        
        for (const FString& File : FinalFilesToHash)
        {
            IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();

            
            if (TUniquePtr<FArchive> FileReader(IFileManager::Get().CreateFileReader(*File)); FileReader)            
            {
                const int64 FileSize = FileReader->TotalSize();
                TArray<uint8> FileData;
                
                FileData.SetNumUninitialized(FileSize);
                FileReader->Serialize(FileData.GetData(), FileSize);
                
                SHA256_CTX FileHash;
                SHA256_Init(&FileHash);
                SHA256_Update(&FileHash, FileData.GetData(), FileSize);
                
                FSHA256Signature HashDigest;
                SHA256_Final(HashDigest.Signature, &FileHash);
                FinalFileHashes.Add(HashDigest.ToString().ToLower());
            }
        }
    }
    
    FString CombinedHashes;
    for (const FString& Hash : FinalFileHashes)
    {
        CombinedHashes += Hash;
    }
    
    FTCHARToUTF8 Utf8String(*CombinedHashes);
    
    SHA256_CTX FinalHash;
    SHA256_Init(&FinalHash);
    SHA256_Update(&FinalHash, (const uint8*)Utf8String.Get(), Utf8String.Length());
    
    FSHA256Signature FinalDigest;
    SHA256_Final(FinalDigest.Signature, &FinalHash);
    return FinalDigest.ToString().ToLower();
}

void UGorgeousUpdateManager::Deinitialize()
{
    CancelPreparation();
    Super::Deinitialize();
}

TSharedRef<FJsonObject> UGorgeousUpdateManager::BuildPluginUpdateEntry(const FString& PluginName,
    const FString& PluginBaseDir, const FString& CurrentVersion)
{
    const FString BaseFootprint = CalculatePluginModuleCoreHash(PluginName, PluginBaseDir);
    const FString Salt = FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString SaltedFootprint = BaseFootprint + Salt;
    const FTCHARToUTF8 Utf8Footprint(*SaltedFootprint);
    const FString LicenseProof = FMD5::HashBytes(reinterpret_cast<const uint8*>(Utf8Footprint.Get()), Utf8Footprint.Length());

    const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
    Entry->SetStringField(TEXT("PluginName"), PluginName);
    Entry->SetStringField(TEXT("Checksum"), LicenseProof);
    Entry->SetStringField(TEXT("Salt"), Salt);
    // Source fingerprints are diagnostic metadata, not the license or archive hash.
    Entry->SetStringField(TEXT("SourceChecksumSha256"), CalculatePluginChecksum(PluginName, PluginBaseDir));
    Entry->SetStringField(TEXT("CurrentVersion"), CurrentVersion);
    return Entry;
}

void UGorgeousUpdateManager::CheckForUpdates()
{
    if (!GorgeousNetworkConsent::IsAllowed(true)) return;
    TArray<TSharedRef<IPlugin>> EnabledPlugins = IPluginManager::Get().GetEnabledPlugins();
    TArray<TSharedPtr<FJsonValue>> PluginJsonArray;

    for (const TSharedRef<IPlugin>& Plugin : EnabledPlugins)
    {
        FString PluginName = Plugin->GetName();

        // Include the plugin itself and all Gorgeous plugins
        if (PluginName.StartsWith(TEXT("Gorgeous"), ESearchCase::IgnoreCase) || PluginName == TEXT("GorgeousCore"))
        {
            PluginJsonArray.Add(MakeShared<FJsonValueObject>(
                BuildPluginUpdateEntry(PluginName, Plugin->GetBaseDir(), Plugin->GetDescriptor().VersionName)));
        }
    }

    TSharedPtr<FJsonObject> PayloadObj = MakeShareable(new FJsonObject());
    PayloadObj->SetArrayField(TEXT("Plugins"), PluginJsonArray);

    FString OutputString;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
    FJsonSerializer::Serialize(PayloadObj.ToSharedRef(), Writer);

    const FString Endpoint = GorgeousApiEndpoints::GetV1Endpoint(TEXT("/plugins/update-check"));
    TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
    Request->OnProcessRequestComplete().BindUObject(this, &UGorgeousUpdateManager::OnUpdateCheckResponse);
    Request->SetURL(Endpoint);
    Request->SetVerb(TEXT("POST"));
    Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
    Request->SetContentAsString(OutputString);
    Request->ProcessRequest();
}

void UGorgeousUpdateManager::OnUpdateCheckResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
    if (!GorgeousNetworkConsent::IsAllowed()) return;
    bool bUpdatesAvailable = false;

    if (bWasSuccessful && Response.IsValid() && GorgeousApiEndpoints::IsAllowedURL(Response->GetEffectiveURL()))
    {
        if (EHttpResponseCodes::IsOk(Response->GetResponseCode()))
        {
            GT_I_LOG("GT.Updates", TEXT("Successfully checked for Gorgeous Plugin updates."));
            
            FString CurrentCoreVersion = TEXT("0.0.0");
            if (TSharedPtr<IPlugin> CorePlugin = IPluginManager::Get().FindPlugin(TEXT("GorgeousCore")); CorePlugin.IsValid())
            {
                CurrentCoreVersion = CorePlugin->GetDescriptor().VersionName;
            }
            
            TSharedPtr<FJsonObject> JsonObject;
            TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
            
            if (FJsonSerializer::Deserialize(Reader, JsonObject) && JsonObject.IsValid())
            {
                TArray<FGorgeousPluginUpdateCacheEntry> PluginCache;
                for (auto& Elem : JsonObject->Values)
                {
                    TSharedPtr<FJsonObject> PluginData = Elem.Value->AsObject();
                    if (PluginData.IsValid())
                    {
                        bool bAvail = false;
                        if (PluginData->TryGetBoolField(TEXT("UpdateAvailable"), bAvail) && bAvail)
                        {
                            FString MinCoreVer;
                            if (PluginData->TryGetStringField(TEXT("MinimumCoreVersion"), MinCoreVer) && !MinCoreVer.IsEmpty())
                            {
                                if (GorgeousVersionComparison::IsOlder(CurrentCoreVersion, MinCoreVer))
                                {
                                    //@TODO: Replace with the gorgeous toast system
                                    FString ToastMsg = FString::Printf(TEXT("Update blocked for %s: Minimum Core Version %s required."), *Elem.Key, *MinCoreVer);
                                    GT_W_LOG("GT.Updates", TEXT("%s"), *ToastMsg);
                                    FNotificationInfo Info(FText::FromString(ToastMsg));
                                    Info.ExpireDuration = 5.0f;
                                    FSlateNotificationManager::Get().AddNotification(Info);
                                    continue;
                                }
                            }
                            
                            bUpdatesAvailable = true;
                            
                            FGorgeousPluginUpdateCacheEntry Entry;
                            Entry.PluginName = Elem.Key;
                            
                            FString LatestVer, ChangelogUrlStr;
                            if (PluginData->TryGetStringField(TEXT("LatestVersion"), LatestVer))
                            {
                                Entry.AvailableVersion = LatestVer;
                            }
                            Entry.MinimumCoreVersion = MinCoreVer;
                            if (PluginData->TryGetStringField(TEXT("ChangelogUrl"), ChangelogUrlStr) && ChangelogUrlStr != TEXT("null"))
                            {
                                Entry.ChangelogUrl = ChangelogUrlStr;
                            }
                            Entry.DownloadToken = PluginData->GetStringField(TEXT("DownloadToken"));
                            PluginData->TryGetStringField(TEXT("ChecksumSha256"), Entry.ChecksumSha256);
                            PluginData->TryGetStringField(TEXT("SignatureEd25519"), Entry.SignatureEd25519);
                            PluginCache.Add(Entry);
                            
                            GT_I_LOG("GT.Updates", TEXT("Update available for plugin '%s': latest=%s, minCore=%s"), 
                                *Elem.Key, *Entry.AvailableVersion, *Entry.MinimumCoreVersion);
                        }
                    }
                }

                FGorgeousPersistentData::Get().SetPluginUpdateCache(PluginCache);
            }
        }
        else
        {
            GT_W_LOG("GT.Updates", TEXT("Failed to check for updates. Response code: %d"), Response->GetResponseCode());
        }
    }
    else
    {
        GT_E_LOG("GT.Updates", TEXT("Failed to connect to Gorgeous API."));
    }

    OnUpdateCheckCompleted.Broadcast(bUpdatesAvailable);
}

void UGorgeousUpdateManager::FetchSystemsCatalog()
{
    if (!GorgeousNetworkConsent::IsAllowed(false)) return;
    const FString Endpoint = GorgeousApiEndpoints::GetV1Endpoint(TEXT("/systems"));
    TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
    Request->OnProcessRequestComplete().BindUObject(this, &UGorgeousUpdateManager::OnFetchSystemsCatalogResponse);
    Request->SetURL(Endpoint);
    Request->SetVerb("GET");
    Request->ProcessRequest();
}

void UGorgeousUpdateManager::OnFetchSystemsCatalogResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
    if (!GorgeousNetworkConsent::IsAllowed()) return;
    if (bWasSuccessful && Response.IsValid() && GorgeousApiEndpoints::IsAllowedURL(Response->GetEffectiveURL())
        && EHttpResponseCodes::IsOk(Response->GetResponseCode()))
    {
        TSharedPtr<FJsonObject> JsonObject;
        TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
        
        if (FJsonSerializer::Deserialize(Reader, JsonObject) && JsonObject.IsValid())
        {
            const TArray<TSharedPtr<FJsonValue>>* OfflineCacheArray;
            if (JsonObject->TryGetArrayField(TEXT("OfflineSystemCache"), OfflineCacheArray))
            {
                TArray<FGorgeousOfflineSystemCacheEntry> ExistingCache = FGorgeousPersistentData::Get().GetOfflineSystemCache();
                TMap<FString, FGorgeousOfflineSystemCacheEntry> MergedCacheMap;

                // Retain existing core systems from cache
                for (const FGorgeousOfflineSystemCacheEntry& Existing : ExistingCache)
                {
                    if (Existing.bIsCoreSystem)
                    {
                        MergedCacheMap.Add(Existing.SystemId, Existing);
                    }
                }

                // Parse the API results and merge
                for (const TSharedPtr<FJsonValue>& Value : *OfflineCacheArray)
                {
                    const TSharedPtr<FJsonObject> Obj = Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : nullptr;
                    if (Obj.IsValid())
                    {
                        const auto ReadString = [&Obj](const TCHAR* FieldName)
                        {
                            FString Value;
                            Obj->TryGetStringField(FieldName, Value);
                            return Value;
                        };
                        const FString SysId = ReadString(TEXT("SystemId"));
                        if (SysId.IsEmpty()) continue;
                        FGorgeousOfflineSystemCacheEntry Entry;

                        // Inherit properties like bIsCoreSystem from existing cache if it exists
                        if (MergedCacheMap.Contains(SysId))
                        {
                            Entry = MergedCacheMap[SysId];
                        }

                        Entry.SystemId = SysId;
                        Entry.TargetPluginName = ReadString(TEXT("TargetPluginName"));
                        Entry.DisplayName = ReadString(TEXT("DisplayName"));
                        Entry.Description = ReadString(TEXT("Description"));
                        Entry.Version = ReadString(TEXT("Version"));
                        Entry.DownloadUrl = ReadString(TEXT("DownloadUrl"));
                        Entry.ChecksumSha256 = ReadString(TEXT("ChecksumSha256"));
                        Entry.SignatureEd25519 = ReadString(TEXT("SignatureEd25519"));
                        Entry.DownloadToken = ReadString(TEXT("DownloadToken"));

                        Entry.ChangelogUrl = ReadString(TEXT("ChangelogUrl"));

                        Entry.SourcePaths.Empty();
                        const TArray<TSharedPtr<FJsonValue>>* SourcePaths;
                        if (Obj->TryGetArrayField(TEXT("SourcePaths"), SourcePaths))
                        {
                            for (const TSharedPtr<FJsonValue>& PathVal : *SourcePaths) { if (PathVal.IsValid() && PathVal->Type == EJson::String) Entry.SourcePaths.Add(PathVal->AsString()); }
                        }

                        Entry.ContentPaths.Empty();
                        const TArray<TSharedPtr<FJsonValue>>* ContentPaths;
                        if (Obj->TryGetArrayField(TEXT("ContentPaths"), ContentPaths))
                        {
                            for (const TSharedPtr<FJsonValue>& PathVal : *ContentPaths) { if (PathVal.IsValid() && PathVal->Type == EJson::String) Entry.ContentPaths.Add(PathVal->AsString()); }
                        }

                        MergedCacheMap.Add(SysId, Entry);
                    }
                }

                TArray<FGorgeousOfflineSystemCacheEntry> FinalCache;
                MergedCacheMap.GenerateValueArray(FinalCache);
                FGorgeousPersistentData::Get().SetOfflineSystemCache(FinalCache);
            }
        }
        GT_I_LOG("GT.Updates", TEXT("Successfully fetched and cached Gorgeous Systems Catalog."));

        // Automatically chain into plugin update check so PluginUpdateCache
        // is populated on every editor startup (not just on manual refresh).
        CheckForUpdates();
    }
    else
    {
        GT_E_LOG("GT.Updates", TEXT("Failed to fetch Gorgeous Systems Catalog."));
    }
}

void UGorgeousUpdateManager::DownloadPluginUpdate(const FString& PluginName, const FString& DownloadToken)
{
    if (!GorgeousNetworkConsent::IsAllowed(true)) return;
    if (DownloadToken.IsEmpty())
    {
        GT_E_LOG("GT.Updates", TEXT("Download token is empty for plugin %s"), *PluginName);
        return;
    }

    const FString URL = GorgeousApiEndpoints::GetV1Endpoint(TEXT("/downloads/") + FGenericPlatformHttp::UrlEncode(DownloadToken));
    for (const auto& Entry : FGorgeousPersistentData::Get().GetPluginUpdateCache())
    {
        if (Entry.PluginName==PluginName && Entry.DownloadToken==DownloadToken)
        {
            DownloadZipAndInstall(URL,PluginName,Entry.ChecksumSha256,DownloadToken,Entry.AvailableVersion,Entry.SignatureEd25519);
            return;
        }
    }
    GT_E_LOG("GT.Updates", TEXT("Download rejected: no matching signed catalog entry."));
}

void UGorgeousUpdateManager::DownloadZipAndInstall(const FString& URL, const FString& PluginName, const FString& ExpectedSHA256, const FString& Token, const FString& Version, const FString& SignatureEd25519)
{
    if (!GorgeousNetworkConsent::IsAllowed(true)) return;
    const bool bValidPluginName = !PluginName.IsEmpty() && Algo::AllOf(PluginName, [](TCHAR C) { return (C >= 'A' && C <= 'Z') || (C >= 'a' && C <= 'z') || (C >= '0' && C <= '9') || C=='_' || C=='-'; });
    if (!GorgeousReleaseVerification::VerifyWithPinnedKey(Token,Version,ExpectedSHA256,SignatureEd25519) ||
        !bValidPluginName || !GorgeousApiEndpoints::IsAllowedURL(URL, false) || ExpectedSHA256.Len()!=64 ||
        PluginName.IsEmpty() || PluginName.Contains(TEXT("/")) || PluginName.Contains(TEXT("\\")) || PluginName.Contains(TEXT(":")))
    {
        FMessageDialog::Open(EAppMsgType::Ok, NSLOCTEXT("GorgeousUpdates", "InvalidCatalog", "Download unavailable: configure the trusted release public key and use a valid signed catalog entry with an allowed URL and target plugin name."));
        return;
    }
    if (ActivePreparation.IsValid()) return;

    const FString Origin = GorgeousApiEndpoints::GetEndpoint();
    const bool bSignedUrl = Token.Equals(URL, ESearchCase::CaseSensitive);
    const FString TokenUrl = GorgeousApiEndpoints::GetV1Endpoint(TEXT("/downloads/") + FGenericPlatformHttp::UrlEncode(Token));
    if (!GorgeousApiEndpoints::IsAllowedURL(URL, false) || (!bSignedUrl && !URL.Equals(TokenUrl, ESearchCase::CaseSensitive)))
    {
        FMessageDialog::Open(EAppMsgType::Ok, NSLOCTEXT("GorgeousUpdates", "InvalidEndpoint",
            "The installer requires a signed HTTPS URL or a download token from the configured HTTPS API."));
        return;
    }
    const TSharedPtr<IPlugin> Core = IPluginManager::Get().FindPlugin(TEXT("GorgeousCore"));
    if (!Core.IsValid()) return;
    auto Job = MakeShared<FGorgeousUpdatePreparation>();
    Job->Plugin = PluginName;
    Job->Checksum = ExpectedSHA256;
    Job->Installer = FPaths::ConvertRelativePathToFull(Core->GetBaseDir() / TEXT("Binaries") /
        FPlatformProcess::GetBinariesSubdirectory() / TEXT("gorgeous-installer"));
#if PLATFORM_WINDOWS
    Job->Installer += TEXT(".exe");
#endif
    if (!Job->Start(URL, Token, Version, SignatureEd25519, Origin))
    {
        FMessageDialog::Open(EAppMsgType::Ok, NSLOCTEXT("GorgeousUpdates", "MissingInstaller",
            "Could not start update preparation. Install the current Gorgeous Installer in the Core binaries folder and check your project's Saved folder."));
        return;
    }

    ActivePreparation = Job;
    const TWeakPtr<FGorgeousUpdatePreparation> WeakJob = Job;
    const TWeakObjectPtr<UGorgeousUpdateManager> WeakThis(this);
    ActiveProgressWindow = SNew(SWindow)
        .Title(FText::Format(NSLOCTEXT("GorgeousUpdates", "PreparingTitle", "Updating {0}"), FText::FromString(PluginName)))
        .SizingRule(ESizingRule::FixedSize)
        .ClientSize(FVector2D(420.f, 125.f))
        .SupportsMinimize(false)
        .SupportsMaximize(false)
        .AutoCenter(EAutoCenter::PreferredWorkArea)
        [
            SNew(SBorder).Padding(20.f)
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot()
                [
                    SAssignNew(ActiveProgressStatusText, STextBlock)
                    .Text(NSLOCTEXT("GorgeousUpdates", "Preparing", "Preparing the signed update…"))
                ]
                + SVerticalBox::Slot()
                [
                    SAssignNew(ActiveProgressBar, SProgressBar).Percent(TOptional<float>())
                ]
                + SVerticalBox::Slot().AutoHeight()
                [
                    SNew(SButton).Text(NSLOCTEXT("GorgeousUpdates", "Cancel", "Cancel"))
                    .OnClicked_Lambda([WeakThis, WeakJob]()
                    {
                        if (auto* Self = WeakThis.Get(); Self && Self->ActivePreparation == WeakJob.Pin())
                        {
                            Self->CancelPreparation();
                        }
                        return FReply::Handled();
                    })
                ]
            ]
        ];
    ActiveProgressWindow->SetOnWindowClosed(FOnWindowClosed::CreateLambda([WeakThis, WeakJob](const TSharedRef<SWindow>&)
    {
        if (auto* Self = WeakThis.Get(); Self && WeakJob.IsValid() && Self->ActivePreparation == WeakJob.Pin())
        {
            Self->ActiveProgressWindow.Reset();
            Self->CancelPreparation();
        }
    }));
    FSlateApplication::Get().AddWindow(ActiveProgressWindow.ToSharedRef());
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakThis, WeakJob](float)
    {
        auto* Self = WeakThis.Get();
        return Self && WeakJob.IsValid() && Self->ActivePreparation == WeakJob.Pin() && Self->PollPreparation();
    }), 0.15f);
}

void UGorgeousUpdateManager::CancelPreparation()
{
    ActivePreparation.Reset();
    if (ActiveProgressWindow.IsValid()) ActiveProgressWindow->RequestDestroyWindow();
    ActiveProgressWindow.Reset();
    ActiveProgressBar.Reset();
    ActiveProgressStatusText.Reset();
}

bool UGorgeousUpdateManager::PollPreparation()
{
    if (!GorgeousNetworkConsent::IsAllowed())
    {
        CancelPreparation();
        return false;
    }

    // Treat stdout as stage notifications only. Never display raw output or signed URLs.
    const FString Output = FPlatformProcess::ReadPipe(ActivePreparation->Output);
    if (FPlatformProcess::IsProcRunning(ActivePreparation->Process))
    {
        if (Output.Contains(TEXT("VERIFY")))
        {
            ActiveProgressStatusText->SetText(NSLOCTEXT("GorgeousUpdates", "CheckingArchive", "Checking the update archive…"));
        }
        else if (Output.Contains(TEXT("PATCH")))
        {
            ActiveProgressStatusText->SetText(NSLOCTEXT("GorgeousUpdates", "Patching", "Preparing the update from the base and patch…"));
        }
        else if (Output.Contains(TEXT("FETCH")))
        {
            ActiveProgressStatusText->SetText(NSLOCTEXT("GorgeousUpdates", "Fetching", "Downloading the update…"));
        }
        return true;
    }

    const TSharedPtr<FGorgeousUpdatePreparation> Job = MoveTemp(ActivePreparation);
    CancelPreparation();
    int32 Code = -1;
    if (!FPlatformProcess::GetProcReturnCode(Job->Process, &Code) || Code != 0 || IFileManager::Get().FileSize(*Job->Zip) <= 0)
    {
        GT_E_LOG("GT.Updates", TEXT("Update preparation failed for %s (code %d)."), *Job->Plugin, Code);
        const FText Reason = Code == 2 || Code == 4
            ? NSLOCTEXT("GorgeousUpdates", "UpgradeRequired", "This update requires the current Gorgeous Installer. Update the copy in the Core binaries folder.")
            : Code == 5
            ? NSLOCTEXT("GorgeousUpdates", "Offline", "Gorgeous Installer is offline. Enable network access and try again.")
            : NSLOCTEXT("GorgeousUpdates", "PreparationFailed", "Gorgeous Installer could not download or verify this update. Refresh the catalog and try again. Your project was not changed.");
        FMessageDialog::Open(EAppMsgType::Ok, Reason);
        return false;
    }

    if (!FEditorFileUtils::SaveDirtyPackages(true, true, true, false, false, false)) return false;
    if (!Job->Install())
    {
        FMessageDialog::Open(EAppMsgType::Ok, NSLOCTEXT("GorgeousUpdates", "LaunchFailed",
            "Could not start Gorgeous Installer. The editor will stay open."));
        return false;
    }
    if (UGorgeousPluginHelper* DiscoveryHelper = UGorgeousPluginHelper::GetSingleton())
    {
        FGorgeousPersistentData::Get().InvalidatePersistedChecksum(DiscoveryHelper->GetKnownGorgeousPlugins(false));
    }
    FPlatformMisc::RequestExit(false);
    return false;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGorgeousInstallerPreparationTest, "GorgeousCore.Editor.Updates.InstallerPreparation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGorgeousInstallerPreparationTest::RunTest(const FString&)
{
    FString Executable;
    if (!FParse::Value(FCommandLine::Get(), TEXT("GorgeousTestInstaller="), Executable))
    {
        AddInfo(TEXT("Supply -GorgeousTestInstaller=<path> to exercise the installed update helper."));
        return true;
    }

    // Reject invalid signatures before any HTTP request, without starting an installation.
    const FString Token = FString::ChrN(64, TEXT('a'));
    const FString Origin = TEXT("https://updates.invalid");
    FString Scratch;
    {
        FGorgeousUpdatePreparation Job;
        Job.Plugin = TEXT("GorgeousCore");
        Job.Installer = Executable;
        Job.Checksum = FString::ChrN(64, TEXT('0'));
        if (!TestTrue(TEXT("Deliver the update request through stdin"),
            Job.Start(Origin + TEXT("/api/v1/downloads/") + Token, Token, TEXT("1.2.3"), TEXT("invalid"), Origin))) return false;
        Scratch = Job.Directory;
        const double Deadline = FPlatformTime::Seconds() + 15.0;
        while (FPlatformProcess::IsProcRunning(Job.Process) && FPlatformTime::Seconds() < Deadline)
        {
            FPlatformProcess::Sleep(0.01f);
        }
        int32 Code = -1;
        TestTrue(TEXT("Installer returned an exit code"), FPlatformProcess::GetProcReturnCode(Job.Process, &Code));
        TestEqual(TEXT("Installer declined the invalid signature"), Code, 3);
        TestFalse(TEXT("No token in diagnostics"), FPlatformProcess::ReadPipe(Job.Output).Contains(Token));
        TestFalse(TEXT("No archive published"), FPaths::FileExists(Job.Zip));
    }
    TestFalse(TEXT("Scratch directory discarded"), FPaths::DirectoryExists(Scratch));
    return true;
}
#endif