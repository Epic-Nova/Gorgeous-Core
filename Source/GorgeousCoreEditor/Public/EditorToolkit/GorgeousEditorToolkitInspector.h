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
class IStructureDetailsView;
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

	/**
	 * Creates a native property view for the editor's objects.
	 *
	 * @param Args The native details settings, with the toolkit's style applied when no style key is supplied.
	 * @return The native details view for setting objects, filters and customizations.
	 */
	static TSharedRef<IDetailsView> CreateDetailsView(FDetailsViewArgs Args = MakeDetailsViewArgs());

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
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only
};