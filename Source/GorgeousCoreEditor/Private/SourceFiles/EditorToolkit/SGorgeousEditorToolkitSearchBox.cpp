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
#include "EditorToolkit/SGorgeousEditorToolkitSearchBox.h"

//<=============================--- Includes ---=============================>
//<--------------------------=== Module Includes ===------------------------->
#include "EditorToolkit/GorgeousEditorToolkit.h"
//<--------------------------=== Engine Includes ===------------------------->
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Styling/AppStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Input/SSuggestionTextBox.h"
//<-------------------------------------------------------------------------->

#define LOCTEXT_NAMESPACE "GorgeousEditorToolkitSearchBox"

//=============================================================================
// Helpers
//=============================================================================

namespace
{
	const FSearchBoxStyle& GetToolkitSearchStyle()
	{
		static const FSearchBoxStyle SearchStyle = []
		{
			const FEditableTextBoxStyle& Field = FGorgeousEditorToolkitStyle::GetEditableTextBoxStyle();
			FSearchBoxStyle Style = FAppStyle::Get().GetWidgetStyle<FSearchBoxStyle>("SearchBox");
			Style.TextBoxStyle
				.SetBackgroundImageNormal(Field.BackgroundImageNormal)
				.SetBackgroundImageHovered(Field.BackgroundImageHovered)
				.SetBackgroundImageFocused(Field.BackgroundImageFocused)
				.SetBackgroundImageReadOnly(Field.BackgroundImageReadOnly)
				.SetBackgroundColor(Field.BackgroundColor)
				.SetForegroundColor(Field.ForegroundColor)
				.SetFocusedForegroundColor(Field.FocusedForegroundColor);
			return Style;
		}();
		return SearchStyle;
	}
}

//=============================================================================
// SGorgeousEditorToolkitSuggestionTextBox Implementation
//=============================================================================

class SGorgeousEditorToolkitSuggestionTextBox : public SSuggestionTextBox
{
public:
	void ReplaceText(const FText& InText)
	{
		ClearSuggestions();
		SetText(InText);
	}

protected:
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override
	{
		if (Event.GetKey() == EKeys::Enter)
		{
			// The stock suggestion box broadcasts commits only when its popup is closed.
			ClearSuggestions();
			return FReply::Unhandled();
		}
		return SSuggestionTextBox::OnKeyDown(Geometry, Event);
	}
};

//=============================================================================
// SGorgeousEditorToolkitSearchBox Implementation
//=============================================================================

void SGorgeousEditorToolkitSearchBox::Construct(const FArguments& InArgs)
{
	const TAttribute<FText> HintText = InArgs._HintText.IsSet() ? InArgs._HintText : TAttribute<FText>(LOCTEXT("Hint", "Search"));
	const FSearchBoxStyle& Style = GetToolkitSearchStyle();
	if (InArgs._EnableSuggestions && InArgs._OnGetSuggestions.IsBound())
	{
		static const FSlateRoundedBoxBrush SuggestionsBackground(FGorgeousEditorToolkitStyle::GetSurface(), 6.f,
			FGorgeousEditorToolkitStyle::GetElevated(), 1.f);
		ChildSlot
		[
			SAssignNew(SuggestionTextBox, SGorgeousEditorToolkitSuggestionTextBox)
			.TextStyle(&Style.TextBoxStyle)
			.BackgroundImage(&SuggestionsBackground)
			.Font(Style.TextBoxStyle.TextStyle.Font)
			.ForegroundColor(FGorgeousEditorToolkitStyle::GetText())
			.ClearKeyboardFocusOnCommit(false)
			.HintText(HintText)
			.Text(InArgs._Text)
			.OnShowingSuggestions(InArgs._OnGetSuggestions)
			.OnTextChanged(InArgs._OnTextChanged)
			.OnTextCommitted(InArgs._OnTextCommitted)
		];
		return;
	}

	ChildSlot
	[
		SAssignNew(SearchBox, SSearchBox)
		.Style(&Style)
		.HintText(HintText)
		.InitialText(InArgs._Text)
		.OnTextChanged(InArgs._OnTextChanged)
		.OnTextCommitted(InArgs._OnTextCommitted)
	];
}

FText SGorgeousEditorToolkitSearchBox::GetText() const
{
	return SuggestionTextBox.IsValid() ? SuggestionTextBox->GetText() : SearchBox->GetText();
}

void SGorgeousEditorToolkitSearchBox::SetText(const FText& InText)
{
	if (SuggestionTextBox.IsValid())
	{
		SuggestionTextBox->ReplaceText(InText);
	}
	else
	{
		SearchBox->SetText(InText);
	}
}

#undef LOCTEXT_NAMESPACE