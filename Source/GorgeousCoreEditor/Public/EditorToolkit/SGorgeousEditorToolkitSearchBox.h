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
#include "Types/SlateEnums.h"
#include "Widgets/SCompoundWidget.h"
//<-------------------------------------------------------------------------->

//<===========--- Forward Declarations ---===========>
class SGorgeousEditorToolkitSuggestionTextBox;
class SSearchBox;
//<-------------------------------------------------->

// Provides a styled text filter with optional, caller-supplied completions.
class GORGEOUSCOREEDITOR_API SGorgeousEditorToolkitSearchBox : public SCompoundWidget
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:

	SLATE_BEGIN_ARGS(SGorgeousEditorToolkitSearchBox)
		: _EnableSuggestions(false)
	{}
		SLATE_ATTRIBUTE(FText, Text)
		SLATE_ATTRIBUTE(FText, HintText)
		SLATE_ARGUMENT(bool, EnableSuggestions)
		SLATE_EVENT(TDelegate<void(const FString&, TArray<FString>&)>, OnGetSuggestions)
		SLATE_EVENT(TDelegate<void(const FText&)>, OnTextChanged)
		SLATE_EVENT(TDelegate<void(const FText&, ETextCommit::Type)>, OnTextCommitted)
	SLATE_END_ARGS()

	/**
	 * Builds the search field and enables completions when requested with a bound provider.
	 *
	 * @param InArgs Input text, callbacks, and the optional provider for full completion strings.
	 */
	void Construct(const FArguments& InArgs);

	/**
	 * Gets the current input text.
	 * @return The text currently shown in the field.
	 */
	FText GetText() const;

	/**
	 * Replaces the input text and clears any open suggestions.
	 *
	 * @param InText The text to display in the field.
	 */
	void SetText(const FText& InText);
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only


	//<============================--- Variables ---============================>
	#pragma region Variables
private:

	// Hosts plain input when the caller uses the field as a filter.
	TSharedPtr<SSearchBox> SearchBox;

	// Hosts input when the caller enables suggestions.
	TSharedPtr<SGorgeousEditorToolkitSuggestionTextBox> SuggestionTextBox;
	//<------------------------------------------------------------------------->
	#pragma endregion Variables
};