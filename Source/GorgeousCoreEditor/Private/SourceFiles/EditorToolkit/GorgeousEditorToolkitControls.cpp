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
#include "EditorToolkit/GorgeousEditorToolkitControls.h"

//<=============================--- Includes ---=============================>
//<--------------------------=== Engine Includes ===------------------------->
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/AppStyle.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
//<-------------------------------------------------------------------------->

//=============================================================================
// Helpers
//=============================================================================

namespace
{
	const FCheckBoxStyle& GetToolkitViewButtonStyle()
	{
		static const FCheckBoxStyle Style = []
		{
			using FStyle = FGorgeousEditorToolkitStyle;
			const FLinearColor Surface = FStyle::GetSurface();
			const FLinearColor Elevated = FStyle::GetElevated();
			const FLinearColor Accent = FStyle::GetAccent();
			const FLinearColor Active = FMath::Lerp(Elevated, Accent, 0.13f);
			FCheckBoxStyle Result = FAppStyle::Get().GetWidgetStyle<FCheckBoxStyle>("ToggleButtonCheckBox");
			Result.SetCheckBoxType(ESlateCheckBoxType::ToggleButton)
				.SetUncheckedImage(FSlateRoundedBoxBrush(Surface, 5.f, Elevated, 1.f))
				.SetUncheckedHoveredImage(FSlateRoundedBoxBrush(Elevated, 5.f, Accent.CopyWithNewOpacity(0.55f), 1.f))
				.SetUncheckedPressedImage(FSlateRoundedBoxBrush(Active, 5.f, Accent, 1.f))
				.SetCheckedImage(FSlateRoundedBoxBrush(Active, 5.f, Accent.CopyWithNewOpacity(0.8f), 1.f))
				.SetCheckedHoveredImage(FSlateRoundedBoxBrush(FMath::Lerp(Active, Accent, 0.12f), 5.f, Accent, 1.f))
				.SetCheckedPressedImage(FSlateRoundedBoxBrush(Active, 5.f, Accent, 1.5f))
				.SetForegroundColor(FStyle::GetText())
				.SetHoveredForegroundColor(FStyle::GetText())
				.SetPressedForegroundColor(FStyle::GetText())
				.SetCheckedForegroundColor(FStyle::GetText())
				.SetCheckedHoveredForegroundColor(FStyle::GetText())
				.SetCheckedPressedForegroundColor(FStyle::GetText())
				.SetPadding(FMargin(9.f, 3.f));
			return Result;
		}();
		return Style;
	}
}

//=============================================================================
// SGorgeousEditorToolkitButton Implementation
//=============================================================================

void SGorgeousEditorToolkitButton::Construct(const FArguments& InArgs)
{
	FArguments Args = InArgs;
	if (Args._ButtonStyle == FArguments()._ButtonStyle)
	{
		Args.ButtonStyle(&FGorgeousEditorToolkitStyle::GetButtonStyle());
	}
	SButton::Construct(Args);
}

//=============================================================================
// SGorgeousEditorToolkitCheckBox Implementation
//=============================================================================

void SGorgeousEditorToolkitCheckBox::Construct(const FArguments& InArgs)
{
	FArguments Args = InArgs;
	if (Args._Style == FArguments()._Style)
	{
		Args.Style(&FGorgeousEditorToolkitStyle::GetCheckBoxStyle());
	}
	SCheckBox::Construct(Args);
}

//=============================================================================
// SGorgeousEditorToolkitViewButton Implementation
//=============================================================================

void SGorgeousEditorToolkitViewButton::Construct(const FArguments& InArgs)
{
	FArguments Args = InArgs;
	if (Args._Style == FArguments()._Style)
	{
		Args.Style(&GetToolkitViewButtonStyle());
	}
	Args.Type(ESlateCheckBoxType::ToggleButton).HAlign(HAlign_Center)
	[
		SNew(SBox)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			InArgs._Content.Widget
		]
	];
	SCheckBox::Construct(Args);
}

//=============================================================================
// SGorgeousEditorToolkitEditableTextBox Implementation
//=============================================================================

void SGorgeousEditorToolkitEditableTextBox::Construct(const FArguments& InArgs)
{
	FArguments Args = InArgs;
	if (Args._Style == FArguments()._Style)
	{
		Args.Style(&FGorgeousEditorToolkitStyle::GetEditableTextBoxStyle());
	}
	SEditableTextBox::Construct(Args);
}

//=============================================================================
// SGorgeousEditorToolkitCard Implementation
//=============================================================================

void SGorgeousEditorToolkitCard::Construct(const FArguments& InArgs)
{
	const TSharedRef<SVerticalBox> Layout = SNew(SVerticalBox);
	if (InArgs._Title.IsSet())
	{
		Layout->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			SNew(STextBlock)
			.Text(InArgs._Title)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
			.ColorAndOpacity(FGorgeousEditorToolkitStyle::GetText())
			.AutoWrapText(true)
			.Visibility_Lambda([Title = InArgs._Title]()
			{
				return Title.Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible;
			})
		];
	}

	Layout->AddSlot().FillHeight(1.f)
	[
		InArgs._Content.Widget
	];
	ChildSlot
	[
		FGorgeousEditorToolkit::WrapPanel(Layout, InArgs._Padding)
	];
}