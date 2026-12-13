// Copyright (c) 2026 Simsalabim Studios (Nils Bergemann). All rights reserved.
#include "GeneralSystems/SignalBridge/SignalBridgeStorage_OV.h"
#include "GeneralSystems/SignalBridge/SignalBridgeListenerStructures.h"
#include "ModuleCore/GorgeousCoreRuntimeGlobals.h"
#include "QualityOfLife/GorgeousWorldSettings.h"
#include "QualityOfLife/GorgeousPlayerController.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "AutoReplication/GorgeousAutoReplicationRPCRelayComponent.h"

DECLARE_STATS_GROUP(TEXT("Gorgeous Signal Bridge"), STATGROUP_GorgeousSignalBridge, STATCAT_Advanced);
DECLARE_DWORD_COUNTER_STAT(TEXT("Local Signals Fired"), STAT_SignalBridge_LocalFired, STATGROUP_GorgeousSignalBridge);
DECLARE_DWORD_COUNTER_STAT(TEXT("No Local Listeners"), STAT_SignalBridge_NoListeners, STATGROUP_GorgeousSignalBridge);

static int64 GSignalBridgeLocalFiredCount = 0;
static int64 GSignalBridgeNoListenersCount = 0;

USignalBridgeStorage_OV::USignalBridgeStorage_OV()
{
	bSupportsNetworking = true;
	ReplicationMode = EGorgeousObjectVariableReplicationMode::EFullAutoReplication;
}

void USignalBridgeStorage_OV::OnReplicationActivated_Implementation(const FGorgeousAutoReplicationContext& Context)
{
	Super::OnReplicationActivated_Implementation(Context);
	RegisterReplicatedProperty(GET_MEMBER_NAME_CHECKED(USignalBridgeStorage_OV, AccessRules));
}

bool USignalBridgeStorage_OV::CanControllerAccessVariable_Implementation(AGorgeousPlayerController* Controller, FName PropertyName) const
{
	if (PropertyName.IsNone()) return true;

	FGameplayTag Tag = FGameplayTag::RequestGameplayTag(PropertyName, false);
	if (Tag.IsValid())
	{
		return EvaluateTagAccess(Controller, Tag);
	}

	return true;
}

void USignalBridgeStorage_OV::RegisterSignal(FGameplayTag Tag, const FGorgeousSignalBridgeAccessRules_S& Rules, AGorgeousPlayerController* Requester)
{
	if (HasAuthority())
	{
		FGorgeousSignalBridgeAccessRules_S NormalizedRules = Rules;
		if (!NormalizedRules.RegisteredBy && Requester)
		{
			NormalizedRules.RegisteredBy = Requester;
		}

		// Only mark dirty if the rules are actually different
		if (!AccessRules.Contains(Tag) || !(AccessRules[Tag] == NormalizedRules))
		{
			AccessRules.Add(Tag, NormalizedRules);
			MarkPropertyDirty(GET_MEMBER_NAME_CHECKED(USignalBridgeStorage_OV, AccessRules));
		}
	}
}

bool USignalBridgeStorage_OV::Listen(FGameplayTag Tag, AGorgeousPlayerController* Controller, const FSignalBridgeEventDelegate& Delegate)
{
	if (!Tag.IsValid() || !Delegate.IsBound())
	{
		return false;
	}

	// Bind local delegate - Always allowed locally
	LocalBindings.FindOrAdd(Tag).AddUnique({Delegate, Controller, nullptr, false});
	GT_I_LOG("GT.SignalBridge", TEXT("[%s] Registered local listener for tag %s."), *GetName(), *Tag.ToString());

	if (!Controller) return true; // Local only success

	// Register with server if we are a client
	if (!HasAuthority())
	{
		if (auto* Relay = Controller->FindComponentByClass<UGorgeousAutoReplicationRPCRelayComponent>()) Relay->ServerRelaySignalBridge(0, Tag, nullptr, FInstancedStruct());
	}
	else
	{
		FGorgeousSignalBridgeListener_S& Registry = GetOrCreateListenerRegistry(Tag);
		Registry.RegisteredListeners.AddUnique(Controller);
	}

	return true;
}

bool USignalBridgeStorage_OV::ListenToActor(FGameplayTag Tag, AActor* TargetActor, AGorgeousPlayerController* Controller, const FSignalBridgeEventDelegate& Delegate)
{
	if (!Controller || !TargetActor || !Tag.IsValid() || !Delegate.IsBound()) return false;

    LocalBindings.FindOrAdd(Tag).AddUnique({Delegate, Controller, TargetActor, true});

	if (!HasAuthority())
	{
		if (auto* Relay = Controller->FindComponentByClass<UGorgeousAutoReplicationRPCRelayComponent>()) Relay->ServerRelaySignalBridge(1, Tag, TargetActor, FInstancedStruct());
	}
	else
	{
		FGorgeousSignalBridgeListener_S& Registry = GetOrCreateListenerRegistry(Tag);
		Registry.ActorScopedListeners.FindOrAdd(TargetActor).Controllers.AddUnique(Controller);
	}

	return true;
}

void USignalBridgeStorage_OV::Dispatch(FGameplayTag Tag, const FInstancedStruct& Payload)
{
	// 1. Fire local bindings first
	FireLocalSignal(Tag, Payload);

    const FGorgeousSignalBridgeAccessRules_S* Rules = AccessRules.Find(Tag);
    if (Rules && !Rules->bNetworked) return;
	// 2. Relay through the owning player connection.
	if (!HasAuthority() && IsReplicationActive())
	{
		if (UWorld* World = GetWorld())
		{
			if (AGorgeousPlayerController* PC = Cast<AGorgeousPlayerController>(World->GetFirstPlayerController()))
			{
				if (auto* Relay = PC->FindComponentByClass<UGorgeousAutoReplicationRPCRelayComponent>()) Relay->ServerRelaySignalBridge(3, Tag, nullptr, Payload);
			}
		}
	}
	else
	{
		// 3. Authority: Resolve listeners and RPC them
		if (FGorgeousSignalBridgeListener_S* Registry = DictionaryAssociations.Find(Tag))
		{
			TSet<AGorgeousPlayerController*> Targets;

			// Global listeners
			for (TObjectPtr<AGorgeousPlayerController> Listener : Registry->RegisteredListeners)
			{
				if (Listener && EvaluateTagAccess(Listener, Tag))
				{
					Targets.Add(Listener);
				}
			}

			// Actor-scoped listeners: Try to find Source in payload
			AActor* SourceActor = nullptr;
			if (const UScriptStruct* Struct = Payload.GetScriptStruct())
			{
				if (FObjectProperty* SourceProp = CastField<FObjectProperty>(Struct->FindPropertyByName(TEXT("Source"))))
				{
					if (UObject* Value = SourceProp->GetObjectPropertyValue_InContainer(Payload.GetMemory()))
					{
						SourceActor = Cast<AActor>(Value);
					}
				}
			}
			
			if (SourceActor)
			{
				if (FGorgeousControllerArray_S* Scoped = Registry->ActorScopedListeners.Find(SourceActor))
				{
					for (TObjectPtr<AGorgeousPlayerController> Listener : Scoped->Controllers)
					{
						if (Listener && EvaluateTagAccess(Listener, Tag))
						{
							Targets.Add(Listener);
						}
					}
				}
			}

			// SEND RPCs
			for (AGorgeousPlayerController* Target : Targets)
			{
				if (!Target->IsLocalController()) Target->Client_ReceiveSignal(Tag, Payload);
			}
		}
	}
}

void USignalBridgeStorage_OV::DispatchToController(FGameplayTag Tag, const FInstancedStruct& Payload, AGorgeousPlayerController* Recipient)
{
	const UWorld* World = GetWorld();
	if (!IsInGameThread() || !Tag.IsValid() || !IsValid(Recipient) || !World || !World->IsGameWorld() ||
		World->bIsTearingDown || World->GetNetMode() == NM_Client || Recipient->GetWorld() != World ||
		!Recipient->HasAuthority() || !EvaluateTagAccess(Recipient, Tag))
	{
		return;
	}

	if (Recipient->IsLocalController())
	{
		FireLocalSignalForController(Tag, Payload, Recipient);
	}
	else
	{
		const FGorgeousSignalBridgeAccessRules_S* Rules = AccessRules.Find(Tag);
		if ((!Rules || Rules->bNetworked) && Recipient->GetNetConnection())
		{
			Recipient->Client_ReceiveControllerSignal(Tag, Payload);
		}
	}
}

void USignalBridgeStorage_OV::Clear(FGameplayTag Tag, AGorgeousPlayerController* Controller)
{
    if (TArray<FLocalSignalBinding>* Bindings = LocalBindings.Find(Tag))
    {
        Bindings->RemoveAll([Controller](const FLocalSignalBinding& Binding) { return Binding.Controller.Get() == Controller; });
        if (Bindings->IsEmpty()) LocalBindings.Remove(Tag);
    }

	if (!HasAuthority())
	{
		if (Controller) { if (auto* Relay = Controller->FindComponentByClass<UGorgeousAutoReplicationRPCRelayComponent>()) Relay->ServerRelaySignalBridge(2, Tag, nullptr, FInstancedStruct()); }
	}
	else
	{
		if (FGorgeousSignalBridgeListener_S* Registry = DictionaryAssociations.Find(Tag))
		{
			Registry->RegisteredListeners.Remove(Controller);
			// Also remove from actor scoped
			for (auto& Pair : Registry->ActorScopedListeners)
			{
				Pair.Value.Controllers.Remove(Controller);
			}
		}
	}
}

void USignalBridgeStorage_OV::FireLocalSignal(FGameplayTag Tag, const FInstancedStruct& Payload)
{
	FireLocalSignalForController(Tag, Payload, nullptr);
}

void USignalBridgeStorage_OV::FireLocalSignalForController(FGameplayTag Tag, const FInstancedStruct& Payload,
	const AGorgeousPlayerController* Recipient)
{
    AActor* Source = nullptr;
    if (const UScriptStruct* Struct = Payload.GetScriptStruct())
    {
        if (const FObjectProperty* Prop = CastField<FObjectProperty>(Struct->FindPropertyByName(TEXT("Source"))))
            Source = Cast<AActor>(Prop->GetObjectPropertyValue_InContainer(Payload.GetMemory()));
    }
    bool bFired = false;
    if (const TArray<FLocalSignalBinding>* Bindings = LocalBindings.Find(Tag))
    {
        // Copy because a callback may clear or register listeners while dispatching.
        const TArray<FLocalSignalBinding> Snapshot = *Bindings;
        for (const FLocalSignalBinding& Binding : Snapshot)
        {
            if ((!Recipient || Binding.Controller.Get() == Recipient) &&
                (!Binding.bActorScoped || Binding.Source.Get() == Source) && Binding.Delegate.IsBound())
            {
                Binding.Delegate.ExecuteIfBound(Tag, Payload);
                bFired = true;
            }
        }
    }
    if (bFired) { INC_DWORD_STAT(STAT_SignalBridge_LocalFired); FPlatformAtomics::InterlockedIncrement(&GSignalBridgeLocalFiredCount); }
    else { INC_DWORD_STAT(STAT_SignalBridge_NoListeners); FPlatformAtomics::InterlockedIncrement(&GSignalBridgeNoListenersCount); }
}

int64 USignalBridgeStorage_OV::GetTotalLocalSignalsFired()
{
	return FPlatformAtomics::AtomicRead(&GSignalBridgeLocalFiredCount);
}

int64 USignalBridgeStorage_OV::GetTotalNoListenersFound()
{
	return FPlatformAtomics::AtomicRead(&GSignalBridgeNoListenersCount);
}

int32 USignalBridgeStorage_OV::GetTotalActiveListeners() const
{
	return DictionaryAssociations.Num() + LocalBindings.Num();
}

void USignalBridgeStorage_OV::AddAllowedController(FGameplayTag Tag, AGorgeousPlayerController* Controller)
{
	if (HasAuthority() && Controller)
	{
		FGorgeousSignalBridgeAccessRules_S& Rules = AccessRules.FindOrAdd(Tag);
		Rules.AccessPolicy = EGorgeousObjectVariableAccessPolicy::Custom;
		Rules.AllowedControllers.AddUnique(Controller);
		MarkPropertyDirty(GET_MEMBER_NAME_CHECKED(USignalBridgeStorage_OV, AccessRules));
	}
}

void USignalBridgeStorage_OV::RemoveAllowedController(FGameplayTag Tag, AGorgeousPlayerController* Controller)
{
	if (HasAuthority() && Controller)
	{
		if (FGorgeousSignalBridgeAccessRules_S* Rules = AccessRules.Find(Tag))
		{
			Rules->AllowedControllers.Remove(Controller);
			MarkPropertyDirty(GET_MEMBER_NAME_CHECKED(USignalBridgeStorage_OV, AccessRules));
		}
	}
}

void USignalBridgeStorage_OV::Server_RegisterListener_Implementation(FGameplayTag Tag, AGorgeousPlayerController* Controller)
{
    if (!Controller || !Tag.IsValid() || !EvaluateTagAccess(Controller, Tag)) return;
	FGorgeousSignalBridgeListener_S& Registry = GetOrCreateListenerRegistry(Tag);
	Registry.RegisteredListeners.AddUnique(Controller);
}

void USignalBridgeStorage_OV::Server_RegisterActorListener_Implementation(FGameplayTag Tag, AActor* TargetActor, AGorgeousPlayerController* Controller)
{
	if (TargetActor && Controller && Tag.IsValid() && EvaluateTagAccess(Controller, Tag))
	{
		FGorgeousSignalBridgeListener_S& Registry = GetOrCreateListenerRegistry(Tag);
		Registry.ActorScopedListeners.FindOrAdd(TargetActor).Controllers.AddUnique(Controller);
	}
}

void USignalBridgeStorage_OV::Server_UnregisterListener_Implementation(FGameplayTag Tag, AGorgeousPlayerController* Controller)
{
	if (FGorgeousSignalBridgeListener_S* Registry = DictionaryAssociations.Find(Tag))
	{
		Registry->RegisteredListeners.Remove(Controller);
		for (auto& Pair : Registry->ActorScopedListeners)
		{
			Pair.Value.Controllers.Remove(Controller);
		}
	}
}

void USignalBridgeStorage_OV::Server_RequestDispatch_Implementation(FGameplayTag Tag, FInstancedStruct Payload, AGorgeousPlayerController* Requester)
{
	// Validate access before dispatching from client
	if (Requester && Tag.IsValid() && AccessRules.Contains(Tag) && AccessRules[Tag].bNetworked && AccessRules[Tag].bAllowClientDispatch && EvaluateTagAccess(Requester,Tag))
	{
		Dispatch(Tag, Payload);
	}
}

FGorgeousSignalBridgeListener_S& USignalBridgeStorage_OV::GetOrCreateListenerRegistry(FGameplayTag Tag)
{
	if (FGorgeousSignalBridgeListener_S* Existing = DictionaryAssociations.Find(Tag))
	{
		return *Existing;
	}

	FGorgeousSignalBridgeListener_S& NewRegistry = DictionaryAssociations.Add(Tag);
	NewRegistry.ForDispatchTag = Tag;
	return NewRegistry;
}

bool USignalBridgeStorage_OV::EvaluateTagAccess(AGorgeousPlayerController* Controller, FGameplayTag Tag) const
{
	const FGorgeousSignalBridgeAccessRules_S* Rules = AccessRules.Find(Tag);
	if (!Rules) return true; // Default to public

	switch (Rules->AccessPolicy)
	{
	case EGorgeousObjectVariableAccessPolicy::Everyone:
		return true;
	case EGorgeousObjectVariableAccessPolicy::OwningControllerOnly:
		return Controller && Controller == Rules->RegisteredBy;
	case EGorgeousObjectVariableAccessPolicy::Custom:
		{
			if (!Controller) return false;
			if (Rules->AllowedControllers.Contains(Controller)) return true;
			for (const auto& AllowedClass : Rules->AllowedClasses)
			{
				if (Controller->IsA(AllowedClass)) return true;
			}
			return false;
		}
	default:
		break;
	}
	return false;
}

void USignalBridgeStorage_OV::Unlisten(FGameplayTag Tag, AGorgeousPlayerController* Controller, const FSignalBridgeEventDelegate& Delegate)
{
    TArray<FLocalSignalBinding>* Bindings = LocalBindings.Find(Tag);
    if (!Bindings) return;
    Bindings->RemoveAll([&](const FLocalSignalBinding& Binding) { return Binding.Controller.Get() == Controller && Binding.Delegate == Delegate; });
    const bool bHasControllerListeners = Bindings->ContainsByPredicate([Controller](const FLocalSignalBinding& Binding) { return Binding.Controller.Get() == Controller; });
    if (!bHasControllerListeners) Clear(Tag, Controller);
}
