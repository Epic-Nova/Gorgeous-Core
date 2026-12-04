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
//<-------------------------------------------------------------------------->

// Shares the active surface of one editor instance with its Slate controls.
class FGorgeousEditorToolkitContext
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:

	DECLARE_EVENT(FGorgeousEditorToolkitContext, FActiveSurfaceChanged);

	/**
	 * Gets the identifier supplied by the editor for its active surface.
	 * @return The active surface, or NAME_None when none is active.
	 */
	FName GetActiveSurface() const
	{
		return ActiveSurface;
	}

	/**
	 * Updates the active surface and notifies listeners when it changes.
	 *
	 * @param InActiveSurface The consumer's surface or command context identifier.
	 */
	void SetActiveSurface(FName InActiveSurface)
	{
		if (ActiveSurface != InActiveSurface)
		{
			ActiveSurface = InActiveSurface;
			ActiveSurfaceChanged.Broadcast();
		}
	}

	/**
	 * Gets the event that notifies subscribers to read the current surface.
	 * @return The event owned by this editor context.
	 */
	FActiveSurfaceChanged& OnActiveSurfaceChanged()
	{
		return ActiveSurfaceChanged;
	}
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only


	//<============================--- Variables ---============================>
	#pragma region Variables
private:

	// Identifies the active editor surface for this instance.
	FName ActiveSurface = NAME_None;

	// Notifies the editor and its controls after a surface change.
	FActiveSurfaceChanged ActiveSurfaceChanged;
	//<------------------------------------------------------------------------->
	#pragma endregion Variables
};