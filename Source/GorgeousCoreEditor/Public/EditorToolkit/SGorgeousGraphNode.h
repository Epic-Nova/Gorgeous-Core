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
#include "Brushes/SlateRoundedBoxBrush.h"
#include "SGraphNode.h"
//<-------------------------------------------------------------------------->

/** Displays a graph node with its authored title, optional summary and schema-colored pins. */
class GORGEOUSCOREEDITOR_API SGorgeousGraphNode : public SGraphNode
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:

	SLATE_BEGIN_ARGS(SGorgeousGraphNode) : _Summary(FText::GetEmpty()), _MinWidth(192.f) {}
		SLATE_ATTRIBUTE(FText, Summary)
		SLATE_ARGUMENT(float, MinWidth)
	SLATE_END_ARGS()

	/**
	 * Builds a card using the supplied editor node's title, category color and pins.
	 * @param InArgs Optional summary shown below the title and minimum card width.
	 * @param InNode Graph node represented by the widget.
	 */
	void Construct(const FArguments& InArgs, UEdGraphNode* InNode);

private:

	/**
	 * Builds the title contents for the current graph zoom level.
	 * @return The inset header widget.
	 */
	TSharedRef<SWidget> BuildTitleArea();
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only


	//<============================--- Overrides ---============================>
	#pragma region Overrides
public:

	// Rebuilds the title and pin columns from the current node.
	virtual void UpdateGraphNode() override;

protected:

	/** Creates the detailed heading inside the category frame. */
	virtual TSharedRef<SWidget> CreateCardHeading();

	/** Decorates the card silhouette while retaining its normal pin and title layout. */
	virtual TSharedRef<SWidget> DecorateCard(const TSharedRef<SWidget>& Card) { return Card; }

	/**
	 * Selects native execution arrows or applies data artwork to the pin widget.
	 * @param Pin Pin created by the owning node's schema.
	 * @return The interactive pin widget.
	 */
	virtual TSharedPtr<SGraphPin> CreatePinWidget(UEdGraphPin* Pin) const override;
	//<------------------------------------------------------------------------->
	#pragma endregion Overrides


	//<============================--- Variables ---============================>
	#pragma region Variables
private:

	// Optional supporting text supplied by the graph.
	TAttribute<FText> Summary;

	// Lower width bound for the card.
	float MinWidth = 192.f;

	// Stores this card's category tint and lighter outline.
	FSlateRoundedBoxBrush HeaderBrush{ FLinearColor::White, 7.f, FLinearColor::White, 2.f };
	//<------------------------------------------------------------------------->
	#pragma endregion Variables
};