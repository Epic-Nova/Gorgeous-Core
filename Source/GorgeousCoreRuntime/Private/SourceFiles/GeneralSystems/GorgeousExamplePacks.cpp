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
#include "GeneralSystems/GorgeousExamplePacks.h"

//<=============================--- Includes ---============================>
//<--------------------------=== Engine Includes ===------------------------->
#include "Algo/AllOf.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/OutputDevice.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"
#include "TimerManager.h"
#include "UObject/StructOnScope.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Kismet/KismetSystemLibrary.h"
#endif
//<-------------------------------------------------------------------------->

#if !UE_BUILD_SHIPPING
namespace
{
	const FString ExampleRoot(TEXT("/Game/GorgeousExamples"));
	const FName EntryAsset(TEXT("BP_ExampleEntry"));
	const FName HookName(TEXT("InvokeExample"));
	const FName ContextName(TEXT("WorldContextObject"));

	IConsoleCommand* ListCommand = nullptr;
	IConsoleCommand* LaunchCommand = nullptr;
	FDelegateHandle GameStartHandle;

	// Discover only the launch assets that belong directly to a pack's root.
	bool ResolvePackId(FName PackagePath, FName AssetName, FString& OutPackId)
	{
		OutPackId.Reset();
		if (AssetName != EntryAsset || !PackagePath.ToString().StartsWith(ExampleRoot + TEXT("/"), ESearchCase::CaseSensitive))
		{
			return false;
		}

		FString PackId = PackagePath.ToString().RightChop(ExampleRoot.Len() + 1);
		if (PackId.IsEmpty() || !Algo::AllOf(PackId, [](TCHAR Character) { return FChar::IsAlnum(Character) || Character == TEXT('_'); }))
		{
			return false;
		}

		OutPackId = MoveTemp(PackId);
		return true;
	}

	TMap<FString, FSoftClassPath> DiscoverPacks()
	{
		IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
#if WITH_EDITOR
		if (Registry.IsLoadingAssets())
		{
			Registry.ScanPathsSynchronous({ExampleRoot});
		}
#endif
		TArray<FAssetData> Assets;
		Registry.GetAssetsByPath(FName(*ExampleRoot), Assets, true);
		TMap<FString, FSoftClassPath> Packs;
		for (const FAssetData& Asset : Assets)
		{
			FString PackId;
			if (ResolvePackId(Asset.PackagePath, Asset.AssetName, PackId))
			{
				Packs.Add(MoveTemp(PackId), FSoftClassPath(Asset.GetSoftObjectPath().ToString() + TEXT("_C")));
			}
		}

		return Packs;
	}

	const FName ImplicitContextName(TEXT("__WorldContext"));

	const FObjectProperty* FindObjectParameter(const UFunction* Function, const FName Name)
	{
		const FObjectProperty* Parameter = FindFProperty<FObjectProperty>(Function, Name);
		return Parameter && Parameter->PropertyClass == UObject::StaticClass()
			&& Parameter->HasAnyPropertyFlags(CPF_Parm)
			&& !Parameter->HasAnyPropertyFlags(CPF_ReturnParm | CPF_OutParm | CPF_ReferenceParm) ? Parameter : nullptr;
	}

	// Blueprint function libraries may have one additional context parameter inserted by Kismet.
	const FObjectProperty* GetContextParameter(const UFunction* Function)
	{
		constexpr EFunctionFlags HookFlags = FUNC_Static | FUNC_BlueprintCallable;
		if (!Function || !Function->HasAllFunctionFlags(HookFlags)
			|| (Function->NumParms != 1 && (Function->NumParms != 2 || !FindObjectParameter(Function, ImplicitContextName))))
		{
			return nullptr;
		}

		return FindObjectParameter(Function, ContextName);
	}

	void LaunchExample(const FString& PackId, UWorld* World, FOutputDevice& Output)
	{
		if (!World || !World->IsGameWorld() || World->GetNetMode() != NM_Standalone)
		{
			Output.Log(TEXT("Gorgeous Examples require a local single-player game or Play In Editor world."));
			return;
		}

		const TMap<FString, FSoftClassPath> Packs = DiscoverPacks();
		const FSoftClassPath* EntryPath = Packs.Find(PackId);
		if (!EntryPath)
		{
			Output.Logf(TEXT("Gorgeous example '%s' was not found. Run Gorgeous.Examples.List to see installed packs."), *PackId);
			return;
		}

		UClass* Library = EntryPath->TryLoadClass<UBlueprintFunctionLibrary>();
		UFunction* Hook = Library ? Library->FindFunctionByName(HookName, EIncludeSuperFlag::ExcludeSuper) : nullptr;
		const FObjectProperty* Context = GetContextParameter(Hook);
		if (!Context)
		{
			Output.Logf(TEXT("Gorgeous example '%s' has no compatible InvokeExample hook."), *PackId);
			return;
		}

		FStructOnScope Parameters(Hook);
		Context->SetObjectPropertyValue_InContainer(Parameters.GetStructMemory(), World);
		if (const FObjectProperty* ImplicitContext = FindObjectParameter(Hook, ImplicitContextName))
		{
			ImplicitContext->SetObjectPropertyValue_InContainer(Parameters.GetStructMemory(), World);
		}
		Library->GetDefaultObject()->ProcessEvent(Hook, Parameters.GetStructMemory());
	}

	void HandleGameStart(UGameInstance* GameInstance)
	{
		FString PackId;
		UWorld* World = GameInstance ? GameInstance->GetWorld() : nullptr;
		if (!World || World->WorldType != EWorldType::Game || !FParse::Value(FCommandLine::Get(), TEXT("GorgeousExample="), PackId))
		{
			return;
		}

		const TWeakObjectPtr<UWorld> WeakWorld(World);
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateLambda([WeakWorld, PackId]()
		{
			if (WeakWorld.IsValid() && GLog)
			{
				LaunchExample(PackId, WeakWorld.Get(), *GLog);
			}
		}));
	}
}
#endif

void GorgeousExamplePacks::Register()
{
#if !UE_BUILD_SHIPPING
	IConsoleManager& Console = IConsoleManager::Get();
	ListCommand = Console.RegisterConsoleCommand(TEXT("Gorgeous.Examples.List"), TEXT("Lists installed Gorgeous example packs."),
		FConsoleCommandWithOutputDeviceDelegate::CreateLambda([](FOutputDevice& Output)
		{
			TArray<FString> PackIds;
			DiscoverPacks().GetKeys(PackIds);
			PackIds.Sort();
			Output.Log(PackIds.IsEmpty() ? TEXT("No Gorgeous example packs were found.") : *FString::Join(PackIds, TEXT(", ")));
		}));
	LaunchCommand = Console.RegisterConsoleCommand(TEXT("Gorgeous.Examples.Open"), TEXT("Opens an installed Gorgeous example pack by ID."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World, FOutputDevice& Output)
		{
			if (Args.Num() != 1)
			{
				Output.Log(TEXT("Usage: Gorgeous.Examples.Open <PackId>"));
				return;
			}

			LaunchExample(Args[0], World, Output);
		}));

	GameStartHandle = FWorldDelegates::OnStartGameInstance.AddStatic(&HandleGameStart);
#endif
}

void GorgeousExamplePacks::Unregister()
{
#if !UE_BUILD_SHIPPING
	FWorldDelegates::OnStartGameInstance.Remove(GameStartHandle);
	GameStartHandle.Reset();
	IConsoleManager& Console = IConsoleManager::Get();
	Console.UnregisterConsoleObject(ListCommand, false);
	Console.UnregisterConsoleObject(LaunchCommand, false);
	ListCommand = nullptr;
	LaunchCommand = nullptr;
#endif
}

#if WITH_DEV_AUTOMATION_TESTS && !UE_BUILD_SHIPPING
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGorgeousExamplePackContractTest, "Gorgeous.Core.ExamplePacks.Contract", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGorgeousExamplePackContractTest::RunTest(const FString& Parameters)
{
	FString PackId;
	TestTrue(TEXT("Direct entry is discoverable"), ResolvePackId(TEXT("/Game/GorgeousExamples/LoadingScreens"), EntryAsset, PackId));
	TestEqual(TEXT("Returns the folder's pack ID"), PackId, FString(TEXT("LoadingScreens")));
	TestFalse(TEXT("Assets in nested folders are ignored"), ResolvePackId(TEXT("/Game/GorgeousExamples/LoadingScreens/Maps"), EntryAsset, PackId));
	TestFalse(TEXT("Other content roots are ignored"), ResolvePackId(TEXT("/Game/Other/LoadingScreens"), EntryAsset, PackId));
	TestFalse(TEXT("Unrelated assets are ignored"), ResolvePackId(TEXT("/Game/GorgeousExamples/LoadingScreens"), TEXT("OtherAsset"), PackId));
	TestNull(TEXT("A missing function is rejected"), GetContextParameter(nullptr));
	TestNull(TEXT("A function with extra parameters is rejected"), GetContextParameter(UKismetSystemLibrary::StaticClass()->FindFunctionByName(TEXT("PrintString"))));
	return true;
}
#endif
