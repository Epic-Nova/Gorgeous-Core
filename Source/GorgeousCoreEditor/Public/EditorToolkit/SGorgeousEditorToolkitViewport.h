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
//<--------------------------=== Engine Includes ===------------------------->
#include "CoreMinimal.h"
#include "Delegates/Delegate.h"
#include "SEditorViewport.h"
//<-------------------------------------------------------------------------->

//<===========--- Forward Declarations ---===========>
class AActor;
class ACameraActor;
class FGorgeousEditorToolkitViewportClient;
class FPreviewScene;
class UWorld;
//<-------------------------------------------------->

// Captures the location, rotation and field of view of the perspective camera.
struct FGorgeousEditorToolkitViewportView
{
	//<============================--- Variables ---============================>
	#pragma region Variables

	// Position of the perspective camera in world space.
	FVector Location = FVector::ZeroVector;

	// Orientation of the perspective camera in world space.
	FRotator Rotation = FRotator::ZeroRotator;

	// Perspective field of view in degrees.
	float FieldOfView = 90.f;
	//<------------------------------------------------------------------------->
	#pragma endregion Variables
};

// Hosts a native viewport for editor worlds with free flight, framing and camera piloting.
class GORGEOUSCOREEDITOR_API SGorgeousEditorToolkitViewport : public SEditorViewport
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:

	SLATE_BEGIN_ARGS(SGorgeousEditorToolkitViewport)
		: _UsePreviewSceneFallback(true)
		, _ShowNativeSelectionOutline(false)
	{}
		// Overrides the active editor-world lookup when supplied.
		SLATE_ATTRIBUTE(UWorld*, EditorWorld)
		// Falls back to a preview scene when the bound world is unavailable.
		SLATE_ARGUMENT(bool, UsePreviewSceneFallback)
		// Provides a caller-owned scene for use as the fallback.
		SLATE_ARGUMENT(TSharedPtr<FPreviewScene>, PreviewScene)
		// Uses Unreal's selection outline for the level selection in place of the local bounds marker.
		SLATE_ARGUMENT(bool, ShowNativeSelectionOutline)
		// Supplies world-space positions for wire diamonds that render above the scene.
		SLATE_ATTRIBUTE(TArray<FVector>, PointMarkers)
		// Reports a change to the world displayed by the viewport.
		SLATE_EVENT(TDelegate<void(UWorld*)>, OnWorldChanged)
		// Reports the new pilot camera or null when free flight resumes.
		SLATE_EVENT(TDelegate<void(ACameraActor*)>, OnPilotedCameraChanged)
		// Returns true to handle an unmodified click on a valid actor in the displayed world.
		SLATE_EVENT(TDelegate<bool(AActor*)>, OnActorPicked)
	SLATE_END_ARGS()

	/**
	 * Builds the native viewport with an optional world binding and preview scene.
	 *
	 * @param InArgs World binding, preview fallback, overlays and viewport callbacks.
	 */
	void Construct(const FArguments& InArgs);

	/**
	 * Resolves the active Unreal editor level world.
	 * @return The current editor world, or null while no editor level can be used.
	 */
	static UWorld* GetActiveEditorWorld();

	/**
	 * Gets the current perspective camera state.
	 * @return The location, rotation and field of view shown by the viewport.
	 */
	FGorgeousEditorToolkitViewportView GetView() const;

	/**
	 * Gets the size of the scene viewport.
	 * @return The rendered size in pixels.
	 */
	FVector2D GetViewportSize() const;

	/**
	 * Tracks an actor for the local bounds marker when native selection outlines are disabled.
	 *
	 * @param Actor The actor to highlight, or null to clear the marker.
	 */
	void SetHighlightedActor(AActor* Actor);

	/**
	 * Gets the actor currently marked in this viewport.
	 * @return The highlighted actor when it is still valid in the displayed world, or null.
	 */
	AActor* GetHighlightedActor() const;

	/**
	 * Frames a target in the free view and lets manual navigation cancel an animated frame.
	 *
	 * @param FocusLocation The world-space point to frame.
	 * @param ForwardVector The forward direction of the target.
	 * @param bSnapImmediately Whether to snap instead of animating.
	 * @param BackDistance The distance to place the camera behind the target.
	 * @param UpOffset The vertical offset for the camera.
	 */
	void FrameTarget(const FVector& FocusLocation, const FVector& ForwardVector, bool bSnapImmediately = false,
		float BackDistance = 520.f, float UpOffset = 220.f);

	/**
	 * Follows a camera in the displayed world and saves the previous free view.
	 *
	 * @param Camera The camera actor to pilot in the current world.
	 * @return True when the camera is valid and can be piloted.
	 */
	bool PilotCamera(ACameraActor* Camera);

	// Restores the free view saved before the first active pilot.
	void StopPiloting();

	/**
	 * Gets the camera currently followed by the viewport.
	 * @return The valid piloted camera, or null when the viewport is in free flight.
	 */
	ACameraActor* GetPilotedCamera() const;

	/**
	 * Checks whether the viewport is following the given actor.
	 *
	 * @param Actor The actor to compare with the current pilot.
	 * @return True when the actor is the current valid piloted camera.
	 */
	bool IsPilotingActor(const AActor* Actor) const;
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only


	//<============================--- Overrides ---============================>
	#pragma region Overrides
public:

	// Returns the world currently displayed in the viewport.
	virtual UWorld* GetWorld() const override;

protected:

	// Passes the Core client to the native Slate viewport host.
	virtual TSharedRef<FEditorViewportClient> MakeEditorViewportClient() override;
	//<------------------------------------------------------------------------->
	#pragma endregion Overrides


	//<============================--- Variables ---============================>
	#pragma region Variables
private:

	// Owns the client used for rendering and camera navigation.
	TSharedPtr<FGorgeousEditorToolkitViewportClient> ToolkitClient;
	//<------------------------------------------------------------------------->
	#pragma endregion Variables
};