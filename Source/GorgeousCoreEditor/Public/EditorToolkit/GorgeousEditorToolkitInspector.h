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
#include "DetailsViewArgs.h"
//<-------------------------------------------------------------------------->

//<===========--- Forward Declarations ---===========>
class FStructOnScope;
class IDetailsView;
class SWidget;
class IStructureDetailsView;
class UEdGraphNode;
struct FStructureDetailsViewArgs;
//<-------------------------------------------------->

// Creates native property views with the editor toolkit's local inspector style.
class GORGEOUSCOREEDITOR_API FGorgeousEditorToolkitInspector
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:

	/**
	 * Gets the defaults for an embedded toolkit inspector.
	 * @return Native card-style arguments with search enabled and the name area and empty selection tip hidden.
	 */
	static FDetailsViewArgs MakeDetailsViewArgs();

	/** Frames a local inspector and themes its generated rows and custom controls as they appear. */
	static TSharedRef<SWidget> WrapDetails(const TSharedRef<SWidget>& Content);

	/**
	 * Creates a native property view for the editor's objects.
	 *
	 * @param Args The native details settings, with the toolkit's style applied when no style key is supplied.
	 * @return The native details view for setting objects, filters and customizations.
	 */
	static TSharedRef<IDetailsView> CreateDetailsView(FDetailsViewArgs Args = MakeDetailsViewArgs());

	/**
	 * Creates a searchable graph inspector with native property editors and the selected node's inputs and outputs.
	 * @param ParameterNode Optional graph node representing a separate parameter object. A connected input makes the matching property read-only.
	 * @param bAllowSearch Show a search field when the inspector has enough properties to filter.
	 * @return An instance-local details view. Set its objects to the selection or its parameter object.
	 */
	static TSharedRef<IDetailsView> CreateGraphDetailsView(UEdGraphNode* ParameterNode = nullptr, bool bAllowSearch = true);

	/**
	 * Creates a native property view for a structure.
	 *
	 * @param Args The native details settings, with the toolkit's style applied when no style key is supplied.
	 * @param StructureArgs The native structure-view filtering options.
	 * @param StructData The optional initial structure to display.
	 * @param CustomName The optional display name for the structure.
	 * @return The native structure view with its editable property tree.
	 */
	static TSharedRef<IStructureDetailsView> CreateStructureDetailsView(FDetailsViewArgs Args,
		const FStructureDetailsViewArgs& StructureArgs, TSharedPtr<FStructOnScope> StructData = nullptr,
		const FText& CustomName = FText::GetEmpty());
private:
	static void ConfigureNumericDetails(IDetailsView& Details);
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only
};