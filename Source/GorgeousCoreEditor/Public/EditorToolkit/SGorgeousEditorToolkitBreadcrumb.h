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
#include "Widgets/SCompoundWidget.h"
//<-------------------------------------------------------------------------->

//<===========--- Forward Declarations ---===========>
class SScrollBox;
//<-------------------------------------------------->

// Describes one level in an editor navigation path.
struct FGorgeousEditorToolkitBreadcrumbSegment
{
	//<============================--- Variables ---============================>
	#pragma region Variables

	// Stable identifier for this level in the widget tree.
	FName Id;

	// Displays the level name in the path and its tooltip.
	FText Label;

	// Navigates to this level when it is an ancestor and the action is bound.
	FSimpleDelegate OnNavigate;
	//<------------------------------------------------------------------------->
	#pragma endregion Variables
};

// Displays a horizontally scrollable path with a distinct current level and clickable ancestors.
class GORGEOUSCOREEDITOR_API SGorgeousEditorToolkitBreadcrumb : public SCompoundWidget
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:

	SLATE_BEGIN_ARGS(SGorgeousEditorToolkitBreadcrumb) {}
		SLATE_ARGUMENT(TArray<FGorgeousEditorToolkitBreadcrumbSegment>, Segments)
	SLATE_END_ARGS()

	/**
	 * Builds the navigation bar and displays the initial path.
	 *
	 * @param InArgs Optional initial segments from the root to the current level.
	 */
	void Construct(const FArguments& InArgs);

	/**
	 * Replaces the displayed path and scrolls the current level into view.
	 *
	 * @param InSegments Ordered path from the root to the current level, which is the final segment.
	 */
	void SetSegments(TArray<FGorgeousEditorToolkitBreadcrumbSegment> InSegments);
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only


	//<============================--- Variables ---============================>
	#pragma region Variables
private:

	// Displays path segments and scrolls to the focused or current level when space is limited.
	TSharedPtr<SScrollBox> PathScrollBox;

	// Collapses the path chrome when the consumer has no current location.
	bool bHasSegments = false;
	//<------------------------------------------------------------------------->
	#pragma endregion Variables
};