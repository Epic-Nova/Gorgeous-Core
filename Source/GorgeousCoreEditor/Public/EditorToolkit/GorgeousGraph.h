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
#include "ConnectionDrawingPolicy.h"
//<-------------------------------------------------------------------------->

//<===========--- Forward Declarations ---===========>
struct FCreateWidgetForActionData;
//<-------------------------------------------------->

/** Provides the shared card, connector and action-palette appearance of a Gorgeous Graph. */
class GORGEOUSCOREEDITOR_API FGorgeousGraphStyle
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:

	/**
	 * Gets the graph card background.
	 * @return The rounded body brush with its outline.
	 */
	static const FSlateBrush& GetNodeBodyBrush();

	/**
	 * Gets the graph action menu background.
	 * @return The rounded palette brush with its outline.
	 */
	static const FSlateBrush& GetPaletteBrush();

	/**
	 * Selects the data connector artwork for the current link state.
	 * @param bConnected Whether the value pin has at least one link.
	 * @return The brush to tint with the schema's pin color.
	 */
	static const FSlateBrush& GetValuePinBrush(bool bConnected);

	/**
	 * Constructs an icon and the native searchable action label for a graph menu.
	 * @param Data Action and filter state provided by SGraphActionMenu.
	 * @return A row widget that retains native selection and filtering.
	 */
	static TSharedRef<SWidget> CreateActionRow(FCreateWidgetForActionData* Data);
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only
};

/** Draws schema-colored links between native execution and data connectors. */
class GORGEOUSCOREEDITOR_API FGorgeousGraphConnectionDrawingPolicy : public FConnectionDrawingPolicy
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:

	/**
	 * Constructs a drawing policy for the supplied graph paint pass.
	 * @param BackLayer Layer for connections behind nodes.
	 * @param FrontLayer Layer for connection elements in front of nodes.
	 * @param Zoom Current graph zoom.
	 * @param ClippingRect Visible region for the paint pass.
	 * @param DrawElements Slate draw list for this window.
	 */
	FGorgeousGraphConnectionDrawingPolicy(int32 BackLayer, int32 FrontLayer, float Zoom,
		const FSlateRect& ClippingRect, FSlateWindowElementList& DrawElements);
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only


	//<============================--- Overrides ---============================>
	#pragma region Overrides
protected:

	/**
	 * Applies schema color, editor wire thickness and hover emphasis to a connection or drag preview.
	 * @param Output Output pin, if present.
	 * @param Input Input pin, if present.
	 * @param Params Wire drawing parameters to update.
	 */
	virtual void DetermineWiringStyle(UEdGraphPin* Output, UEdGraphPin* Input, FConnectionParams& Params) override;
	//<------------------------------------------------------------------------->
	#pragma endregion Overrides
};