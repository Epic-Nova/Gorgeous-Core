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
#include "EditorToolkit/SGorgeousEditorToolkitViewport.h"

//<=============================--- Includes ---=============================>
//<--------------------------=== Module Includes ===------------------------->
#include "EditorToolkit/GorgeousEditorToolkit.h"
//<--------------------------=== Engine Includes ===------------------------->
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "CameraController.h"
#include "CanvasTypes.h"
#include "Editor.h"
#include "EditorViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "LevelEditorViewport.h"
#include "Math/TranslationMatrix.h"
#include "PreviewScene.h"
#include "PrimitiveDrawInterface.h"
#include "PrimitiveDrawingUtils.h"
#include "Slate/SceneViewport.h"
//<-------------------------------------------------------------------------->

//=============================================================================
// Helpers
//=============================================================================

namespace
{
	bool IsUsableWorld(const UWorld* World)
	{
		return IsValid(World) && !World->bIsTearingDown;
	}

	bool IsActorInWorld(const AActor* Actor, const UWorld* World)
	{
		return World && IsValid(Actor) && !Actor->IsActorBeingDestroyed() && Actor->GetWorld() == World;
	}
}

//=============================================================================
// FGorgeousEditorToolkitViewportClient Implementation
//=============================================================================

class FGorgeousEditorToolkitViewportClient : public FEditorViewportClient
{
public:
	FGorgeousEditorToolkitViewportClient(const TSharedRef<SEditorViewport>& InViewport,
		TSharedPtr<FPreviewScene> InPreviewScene, const SGorgeousEditorToolkitViewport::FArguments& InArgs)
		: FEditorViewportClient(nullptr, nullptr, InViewport)
		, EditorWorld(InArgs._EditorWorld)
		, PreviewSceneFallback(MoveTemp(InPreviewScene))
		, bShowNativeSelectionOutline(InArgs._ShowNativeSelectionOutline)
		, PointMarkers(InArgs._PointMarkers)
		, OnWorldChanged(InArgs._OnWorldChanged)
		, OnPilotedCameraChanged(InArgs._OnPilotedCameraChanged)
		, OnActorPicked(InArgs._OnActorPicked)
		, DisplayedWorld(GetWorld())
	{
		SetRealtime(true);
		if (bShowNativeSelectionOutline)
		{
			EngineShowFlags.SetSelection(true);
			EngineShowFlags.SetSelectionOutline(true);
		}
		if (const FLevelEditorViewportClient* LevelViewport = GCurrentLevelEditingViewportClient;
			LevelViewport && LevelViewport->IsPerspective() && LevelViewport->GetWorld() == DisplayedWorld.Get())
		{
			SetViewLocation(LevelViewport->GetViewLocation());
			SetViewRotation(LevelViewport->GetViewRotation());
		}
		else
		{
			SnapToTarget();
		}
	}

	virtual UWorld* GetWorld() const override
	{
		UWorld* World = EditorWorld.IsSet() ? EditorWorld.Get() : SGorgeousEditorToolkitViewport::GetActiveEditorWorld();
		if (IsUsableWorld(World))
		{
			return World;
		}
		UWorld* PreviewWorld = PreviewSceneFallback.IsValid() ? PreviewSceneFallback->GetWorld() : nullptr;
		return IsUsableWorld(PreviewWorld) ? PreviewWorld : nullptr;
	}

	virtual void Draw(FViewport* InViewport, FCanvas* Canvas) override
	{
		if (GetScene())
		{
			FEditorViewportClient::Draw(InViewport, Canvas);
		}
		else
		{
			Canvas->Clear(FLinearColor::Black);
		}
	}

	virtual void Draw(const FSceneView* View, FPrimitiveDrawInterface* PDI) override
	{
		FEditorViewportClient::Draw(View, PDI);
		if (PDI->IsHitTesting())
		{
			return;
		}

		const FLinearColor Accent = FGorgeousEditorToolkitStyle::GetAccent();
		if (const AActor* Actor = bShowNativeSelectionOutline ? nullptr : GetHighlightedActor())
		{
			const FBox Bounds = Actor->GetComponentsBoundingBox(true);
			const FBox Marker = Bounds.IsValid && !Bounds.GetExtent().IsNearlyZero()
				? Bounds.ExpandBy(3.f)
				: FBox::BuildAABB(Actor->GetActorLocation(), FVector(24.f));
			DrawWireBox(PDI, Marker, Accent, SDPG_World, 1.5f);
		}
		if (PointMarkers.IsSet())
		{
			constexpr float DiamondSize = 6.f;
			for (const FVector& Position : PointMarkers.Get())
			{
				if (!Position.ContainsNaN())
				{
					DrawWireDiamond(PDI, FTranslationMatrix(Position), DiamondSize, Accent, SDPG_Foreground);
				}
			}
		}
	}

	virtual void ProcessClick(FSceneView& View, HHitProxy* HitProxy, FKey Key, EInputEvent Event, uint32 HitX, uint32 HitY) override
	{
		if (OnActorPicked.IsBound() && Key == EKeys::LeftMouseButton && Event == IE_Released
			&& !IsAltPressed() && !IsCtrlPressed() && !IsShiftPressed() && !IsCmdPressed()
			&& !Viewport->KeyState(EKeys::RightMouseButton) && !Viewport->KeyState(EKeys::MiddleMouseButton))
		{
			const HActor* ActorProxy = HitProxyCast<HActor>(HitProxy);
			AActor* Actor = ActorProxy ? ActorProxy->Actor.Get() : nullptr;
			if (IsActorInWorld(Actor, GetWorld()))
			{
				const TDelegate<bool(AActor*)> Pick = OnActorPicked;
				if (Pick.Execute(Actor))
				{
					return;
				}
			}
		}

		FEditorViewportClient::ProcessClick(View, HitProxy, Key, Event, HitX, HitY);
	}

	virtual void Tick(float DeltaSeconds) override
	{
		RefreshDisplayedWorld();
		FEditorViewportClient::Tick(DeltaSeconds);

		if (FreeViewBeforePilot.IsSet())
		{
			if (const ACameraActor* Camera = GetPilotedCamera())
			{
				ApplyCameraView(*Camera);
			}
			else
			{
				StopPiloting();
			}
			return;
		}

		if (!ExpectedFrameView.IsSet())
		{
			return;
		}
		// Native controls may move the camera outside the WASD flight state and between ticks.
		const FGorgeousEditorToolkitViewportView& PreviousFrameView = ExpectedFrameView.GetValue();
		if (IsMovingCamera() || !GetViewLocation().Equals(PreviousFrameView.Location) ||
			!GetViewRotation().Equals(PreviousFrameView.Rotation))
		{
			ExpectedFrameView.Reset();
			return;
		}
		if (DeltaSeconds <= 0.f)
		{
			SnapToTarget();
			return;
		}

		const FVector Location = FMath::VInterpTo(GetViewLocation(), DesiredCameraLocation, DeltaSeconds, 4.5f);
		SetViewLocation(Location);
		const FVector Direction = DesiredLookAtLocation - Location;
		if (!Direction.IsNearlyZero())
		{
			SetViewRotation(FMath::RInterpTo(GetViewRotation(), Direction.Rotation(), DeltaSeconds, 6.f));
		}
		if (Location.Equals(DesiredCameraLocation, 0.5f))
		{
			SnapToTarget();
		}
		else
		{
			ExpectedFrameView = GetView();
		}
	}

	FGorgeousEditorToolkitViewportView GetView() const
	{
		return {GetViewLocation(), GetViewRotation(), ViewFOV};
	}

	void SetHighlightedActor(AActor* Actor)
	{
		const TWeakObjectPtr<AActor> NextHighlight = IsActorInWorld(Actor, GetWorld()) ? Actor : nullptr;
		if (!HighlightedActor.HasSameIndexAndSerialNumber(NextHighlight))
		{
			HighlightedActor = NextHighlight;
			if (Viewport)
			{
				Viewport->InvalidateDisplay();
			}
		}
	}

	AActor* GetHighlightedActor() const
	{
		AActor* Actor = HighlightedActor.Get();
		return IsActorInWorld(Actor, GetWorld()) ? Actor : nullptr;
	}

	void FrameTarget(const FVector& FocusLocation, const FVector& ForwardVector, bool bSnapImmediately,
		float BackDistance, float UpOffset)
	{
		RefreshDisplayedWorld();
		if (GetPilotedCamera())
		{
			return;
		}
		StopPiloting();

		const FVector Forward = ForwardVector.IsNearlyZero() ? FVector::ForwardVector : ForwardVector.GetSafeNormal();
		DesiredLookAtLocation = FocusLocation;
		DesiredCameraLocation = FocusLocation - Forward * BackDistance + FVector(0.f, 0.f, UpOffset);
		if (bSnapImmediately)
		{
			SnapToTarget();
		}
		else
		{
			ExpectedFrameView = GetView();
		}
	}

	bool PilotCamera(ACameraActor* Camera)
	{
		RefreshDisplayedWorld();
		if (!IsActorInWorld(Camera, GetWorld()))
		{
			return false;
		}
		if (!FreeViewBeforePilot.IsSet())
		{
			FreeViewBeforePilot = GetView();
		}

		const bool bCameraChanged = PilotedCamera.Get() != Camera;
		PilotedCamera = Camera;
		ExpectedFrameView.Reset();
		ApplyCameraView(*Camera);
		if (bCameraChanged)
		{
			OnPilotedCameraChanged.ExecuteIfBound(Camera);
		}
		return true;
	}

	void StopPiloting()
	{
		if (!FreeViewBeforePilot.IsSet())
		{
			return;
		}

		const FGorgeousEditorToolkitViewportView SavedView = FreeViewBeforePilot.GetValue();
		FreeViewBeforePilot.Reset();
		PilotedCamera.Reset();
		GetCameraController()->ResetVelocity();
		SetViewLocation(SavedView.Location);
		SetViewRotation(SavedView.Rotation);
		ViewFOV = SavedView.FieldOfView;
		OnPilotedCameraChanged.ExecuteIfBound(nullptr);
	}

	ACameraActor* GetPilotedCamera() const
	{
		ACameraActor* Camera = PilotedCamera.Get();
		return IsActorInWorld(Camera, GetWorld()) ? Camera : nullptr;
	}

private:
	void RefreshDisplayedWorld()
	{
		const TWeakObjectPtr<UWorld> CurrentWorld = GetWorld();
		if (CurrentWorld.HasSameIndexAndSerialNumber(DisplayedWorld))
		{
			return;
		}

		DisplayedWorld = CurrentWorld;
		ExpectedFrameView.Reset();
		if (!IsActorInWorld(HighlightedActor.Get(), DisplayedWorld.Get()))
		{
			HighlightedActor.Reset();
		}
		if (!GetPilotedCamera())
		{
			StopPiloting();
		}
		OnWorldChanged.ExecuteIfBound(DisplayedWorld.Get());
	}

	void SnapToTarget()
	{
		ExpectedFrameView.Reset();
		SetViewLocation(DesiredCameraLocation);
		const FVector Direction = DesiredLookAtLocation - DesiredCameraLocation;
		if (!Direction.IsNearlyZero())
		{
			SetViewRotation(Direction.Rotation());
		}
	}

	void ApplyCameraView(const ACameraActor& Camera)
	{
		if (const UCameraComponent* CameraComponent = Camera.GetCameraComponent(); IsValid(CameraComponent))
		{
			SetViewLocation(CameraComponent->GetComponentLocation());
			SetViewRotation(CameraComponent->GetComponentRotation());
			ViewFOV = CameraComponent->FieldOfView;
		}
		else
		{
			SetViewLocation(Camera.GetActorLocation());
			SetViewRotation(Camera.GetActorRotation());
		}
	}

	TAttribute<UWorld*> EditorWorld;
	TSharedPtr<FPreviewScene> PreviewSceneFallback;
	const bool bShowNativeSelectionOutline;
	TAttribute<TArray<FVector>> PointMarkers;
	TDelegate<void(UWorld*)> OnWorldChanged;
	TDelegate<void(ACameraActor*)> OnPilotedCameraChanged;
	TDelegate<bool(AActor*)> OnActorPicked;
	TWeakObjectPtr<UWorld> DisplayedWorld;
	TWeakObjectPtr<AActor> HighlightedActor;
	TWeakObjectPtr<ACameraActor> PilotedCamera;
	TOptional<FGorgeousEditorToolkitViewportView> FreeViewBeforePilot;
	TOptional<FGorgeousEditorToolkitViewportView> ExpectedFrameView;
	FVector DesiredCameraLocation = FVector(-520.f, -420.f, 260.f);
	FVector DesiredLookAtLocation = FVector::ZeroVector;
};

//=============================================================================
// SGorgeousEditorToolkitViewport Implementation
//=============================================================================

void SGorgeousEditorToolkitViewport::Construct(const FArguments& InArgs)
{
	TSharedPtr<FPreviewScene> PreviewSceneFallback;
	if (InArgs._UsePreviewSceneFallback)
	{
		PreviewSceneFallback = InArgs._PreviewScene.IsValid() ? InArgs._PreviewScene : MakeShared<FPreviewScene>(FPreviewScene::ConstructionValues());
	}
	ToolkitClient = MakeShared<FGorgeousEditorToolkitViewportClient>(SharedThis(this), MoveTemp(PreviewSceneFallback), InArgs);
	SEditorViewport::Construct(SEditorViewport::FArguments());
}

UWorld* SGorgeousEditorToolkitViewport::GetActiveEditorWorld()
{
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	return IsUsableWorld(World) && World->WorldType == EWorldType::Editor ? World : nullptr;
}

FGorgeousEditorToolkitViewportView SGorgeousEditorToolkitViewport::GetView() const
{
	return ToolkitClient->GetView();
}

FVector2D SGorgeousEditorToolkitViewport::GetViewportSize() const
{
	const FIntPoint Size = SceneViewport->GetSizeXY();
	return FVector2D(Size.X, Size.Y);
}

void SGorgeousEditorToolkitViewport::SetHighlightedActor(AActor* Actor)
{
	ToolkitClient->SetHighlightedActor(Actor);
}

AActor* SGorgeousEditorToolkitViewport::GetHighlightedActor() const
{
	return ToolkitClient->GetHighlightedActor();
}

void SGorgeousEditorToolkitViewport::FrameTarget(const FVector& FocusLocation, const FVector& ForwardVector, bool bSnapImmediately,
	float BackDistance, float UpOffset)
{
	ToolkitClient->FrameTarget(FocusLocation, ForwardVector, bSnapImmediately, BackDistance, UpOffset);
	Invalidate();
}

bool SGorgeousEditorToolkitViewport::PilotCamera(ACameraActor* Camera)
{
	if (!ToolkitClient->PilotCamera(Camera))
	{
		return false;
	}
	Invalidate();
	return true;
}

void SGorgeousEditorToolkitViewport::StopPiloting()
{
	ToolkitClient->StopPiloting();
	Invalidate();
}

ACameraActor* SGorgeousEditorToolkitViewport::GetPilotedCamera() const
{
	return ToolkitClient->GetPilotedCamera();
}

bool SGorgeousEditorToolkitViewport::IsPilotingActor(const AActor* Actor) const
{
	return Actor && GetPilotedCamera() == Actor;
}

UWorld* SGorgeousEditorToolkitViewport::GetWorld() const
{
	return ToolkitClient.IsValid() ? ToolkitClient->GetWorld() : nullptr;
}

TSharedRef<FEditorViewportClient> SGorgeousEditorToolkitViewport::MakeEditorViewportClient()
{
	return ToolkitClient.ToSharedRef();
}