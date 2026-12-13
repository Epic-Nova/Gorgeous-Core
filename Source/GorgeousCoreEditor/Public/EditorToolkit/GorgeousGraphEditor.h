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
#include "GraphEditor.h"
//<-------------------------------------------------------------------------->

//<===========--- Forward Declarations ---===========>
class SGraphEditorActionMenu;
//<-------------------------------------------------->

/** Builds Gorgeous Graph canvases and their searchable node menus for toolkit consumers. */
class GORGEOUSCOREEDITOR_API FGorgeousGraphEditor
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:

	/**
	 * Creates a native graph canvas with an expanded node menu and a graph name in the corner.
	 * @param Graph The editor graph whose schema owns authoring, pins and persistence.
	 * @param Args Commands, events and optional appearance or menu supplied by the owning toolkit.
	 * @return The live graph editor for selection, framing and navigation.
	 */
	static TSharedRef<SGraphEditor> Create(UEdGraph& Graph, SGraphEditor::FArguments Args = SGraphEditor::FArguments());

	/**
	 * Creates the standard Gorgeous Graph action list, which consumers can embed alongside their own pickers.
	 * @param Graph The graph whose schema provides the available actions.
	 * @param Position The spawn location in graph coordinates.
	 * @param Pins The pins from which the user opened the menu.
	 * @param bAutoExpand Whether to expand the action categories.
	 * @param OnClosed Notification sent when the popup closes.
	 * @return A searchable action menu using the toolkit's graph palette.
	 */
	static TSharedRef<SGraphEditorActionMenu> CreateActionMenu(UEdGraph* Graph, const FVector2f& Position,
		const TArray<UEdGraphPin*>& Pins, bool bAutoExpand, SGraphEditor::FActionMenuClosed OnClosed);
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only
};