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
#include "Input/Reply.h"
#include "Widgets/SCompoundWidget.h"
//<-------------------------------------------------------------------------->

//<===========--- Forward Declarations ---===========>
class SScrollBox;
class UEdGraph;
struct FGraphContextMenuBuilder;
struct FSlateBrush;
//<-------------------------------------------------->

// Describes a card and its optional actions in an editor library.
struct FGorgeousEditorToolkitLibraryEntry
{
	//<============================--- C++ Only ---============================>
	#pragma region C++ Only

	using FOnGraphPlacement = TDelegate<void(const FVector2f&)>;

	/**
	 * Starts a native graph drag from this card and delivers the drop in graph coordinates.
	 * @param TargetGraph The editable canvas that accepts this entry.
	 * @param OnPlace Places the entry at the pointer position after a successful drop.
	 */
	GORGEOUSCOREEDITOR_API void BindGraphPlacement(UEdGraph& TargetGraph, FOnGraphPlacement OnPlace);

	/**
	 * Offers this card in the graph's search menu using its existing drop action and placement coordinates.
	 * @param Builder The menu of the target graph.
	 */
	GORGEOUSCOREEDITOR_API void AddPlacementToMenu(FGraphContextMenuBuilder& Builder) const;
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only


	//<============================--- Variables ---============================>
	#pragma region Variables

	// Identifies the entry in the callbacks and the Slate widget tree.
	FName Id;

	// Displays the entry name on its card.
	FText Label;

	// Groups the card under this heading when supplied.
	FText Group;

	// Describes the card and contributes to filtering.
	FText Description;

	// Receives the entry ID when the user clicks or activates the card by keyboard.
	TDelegate<void(FName)> OnActivate;

	// Receives the entry ID and pointer event when the user starts a drag.
	TDelegate<FReply(FName, const FGeometry&, const FPointerEvent&)> OnDragDetected;

	// Tints the card and contributes to the accent of its group.
	TOptional<FLinearColor> AccentColor;

	// Supplies an optional secondary label that also contributes to filtering.
	FText Subtitle;

	// Supplies an optional icon, such as a brush owned by a registered Slate style.
	const FSlateBrush* Icon = nullptr;

	// Retains an optional preview brush for the card or its compact artwork tile.
	TSharedPtr<const FSlateBrush> Preview;

	// Retains the graph-specific placement shared by the drag and the search menu.
	TWeakObjectPtr<UEdGraph> PlacementTarget;
	FOnGraphPlacement Placement;
	//<------------------------------------------------------------------------->
	#pragma endregion Variables
};

// Displays the active editor's library entries as groups of cards with an optional filter.
class GORGEOUSCOREEDITOR_API SGorgeousEditorToolkitLibrary : public SCompoundWidget
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:

	SLATE_BEGIN_ARGS(SGorgeousEditorToolkitLibrary)
		: _EnableSearch(true)
		, _Compact(false)
	{}
		SLATE_ATTRIBUTE(FText, Title)
		SLATE_ARGUMENT(bool, EnableSearch)
		SLATE_ATTRIBUTE(bool, Compact)
	SLATE_END_ARGS()

	/**
	 * Builds the library header and scrollable card groups.
	 *
	 * @param InArgs The title, optional search box and card density to use when entries are rebuilt.
	 */
	void Construct(const FArguments& InArgs);

	/**
	 * Replaces the active entries and reapplies the current search text.
	 *
	 * @param InEntries The entries to show in the library, in display order.
	 */
	void SetEntries(TArray<FGorgeousEditorToolkitLibraryEntry> InEntries);

private:

	/**
	 * Updates the filter and rebuilds the visible card groups.
	 *
	 * @param InText The search text supplied by the search box.
	 */
	void HandleSearchTextChanged(const FText& InText);

	// Replaces the scroll contents with matching groups or an empty state.
	void RebuildEntries();
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only


	//<============================--- Variables ---============================>
	#pragma region Variables

	// Entries supplied by the active editor surface.
	TArray<FGorgeousEditorToolkitLibraryEntry> Entries;

	// Current filter, shared across updates to the entry list.
	FString SearchText;

	// Selects denser cards when rebuilding the visible entries.
	TAttribute<bool> Compact;

	// Hosts the current set of visible cards.
	TSharedPtr<SScrollBox> EntriesScrollBox;
	//<------------------------------------------------------------------------->
	#pragma endregion Variables
};