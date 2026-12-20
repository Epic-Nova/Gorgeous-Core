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
#pragma once

//<=============================--- Includes ---=============================>
//<--------------------------=== Module Includes ===------------------------->
#include "Interfaces/IHttpRequest.h"
//<--------------------------=== Engine Includes ===------------------------->
#include "CoreMinimal.h"
#include "EditorSubsystem.h"
//--------------=== Third Party & Miscellaneous Includes ===-----------------
#include "GorgeousUpdateManager.generated.h"
//<-------------------------------------------------------------------------->

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGorgeousUpdateCheckCompleted, bool, bUpdatesAvailable);

//<=================--- Forward Declarations ---=================>
struct FGorgeousUpdatePreparation;
class FJsonObject;
class SProgressBar;
class STextBlock;
class SWindow;
//<------------------------------------------------------------->

/**
 * Subsystem responsible for communicating with the Gorgeous API
 * to verify plugin version hashes and detect available updates.
 */
UCLASS()
class GORGEOUSCOREEDITOR_API UGorgeousUpdateManager : public UEditorSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    /**
     * Scans all installed Gorgeous plugins (including Core), calculates the MD5
     * hash of their ModuleCore directory, and polls the remote API for updates.
     */
    UFUNCTION(BlueprintCallable, Category = "Gorgeous|Updates")
    void CheckForUpdates();

    /** Fetches the public catalog of available plugins and saves it offline. */
    UFUNCTION(BlueprintCallable, Category = "Gorgeous|Updates")
    void FetchSystemsCatalog();

    /** Fired when the update check finishes. */
    UPROPERTY(BlueprintAssignable, Category = "Gorgeous|Updates")
    FOnGorgeousUpdateCheckCompleted OnUpdateCheckCompleted;

    /**
     * Downloads a plugin update using the provided download token.
     */
    UFUNCTION(BlueprintCallable, Category = "Gorgeous|Updates")
    void DownloadPluginUpdate(const FString& PluginName, const FString& DownloadToken);

    /**
     * Asks Gorgeous Installer to prepare a signed update before closing the editor.
     *
     * @param URL The HTTPS catalog URL or one-time token endpoint.
     * @param PluginName The local plugin to update.
     * @param ExpectedSHA256 The digest of the final ZIP.
     * @param Token The exact signed URL or opaque download token.
     * @param Version The signed target version.
     * @param SignatureEd25519 The detached signature of the release identity.
     */
    void DownloadZipAndInstall(const FString& URL, const FString& PluginName, const FString& ExpectedSHA256, const FString& Token, const FString& Version, const FString& SignatureEd25519);

private:
    // Owns the preparation process and its private staging directory until installation starts.
    TSharedPtr<FGorgeousUpdatePreparation> ActivePreparation;

    /** Cancels any pending preparation and releases the progress window. */
    void CancelPreparation();

    /**
     * Checks installer progress on the editor thread.
     *
     * @return Whether this preparation should remain on the ticker.
     */
    bool PollPreparation();

    /**
     * Builds the plugin-check entry with a fresh salted ModuleCore license proof.
     * @param PluginName The plugin identity used by the API catalog.
     * @param PluginBaseDir The installed plugin directory to fingerprint.
     * @param CurrentVersion The installed descriptor version.
     * @return The wire entry, keeping the diagnostic source SHA-256 separate.
     */
    TSharedRef<FJsonObject> BuildPluginUpdateEntry(const FString& PluginName, const FString& PluginBaseDir, const FString& CurrentVersion);

#if WITH_DEV_AUTOMATION_TESTS
    friend class FGorgeousNativeUpdatePayloadTest;
#endif

    void ProbeConnection();
    void OnProbeConnectionResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);

    void OnUpdateCheckResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
    void OnFetchSystemsCatalogResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);

    FString HashDirectory(const FString& DirectoryPath);

    FString CalculatePluginModuleCoreHash(const FString& PluginName, const FString& PluginBaseDir);

    FString CalculatePluginChecksum(const FString& PluginName, const FString& PluginBaseDir);

    TSharedPtr<class SWindow> ActiveProgressWindow;
    TSharedPtr<class SProgressBar> ActiveProgressBar;
    TSharedPtr<class STextBlock> ActiveProgressStatusText;
};