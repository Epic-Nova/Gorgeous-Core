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
#include "EditorToolkit/GorgeousEditorToolkit.h"
#include "EditorToolkit/GorgeousEditorToolkitInspector.h"

//<=============================--- Includes ---=============================>
//<--------------------------=== Engine Includes ===------------------------->
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/AppStyle.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SWindow.h"
//<-------------------------------------------------------------------------->

//=============================================================================
// Helpers
//=============================================================================

namespace
{
	const FSlateBrush& GetStudioBackgroundBrush()
	{
		static const FSlateColorBrush BackgroundBrush(FGorgeousEditorToolkitStyle::GetBackground());
		return BackgroundBrush;
	}

	const FWindowStyle& GetStudioWindowStyle()
	{
		static const FWindowStyle WindowStyle = []
		{
			FWindowStyle Style = FCoreStyle::Get().GetWidgetStyle<FWindowStyle>("Window");
			Style.TitleTextStyle.SetColorAndOpacity(FGorgeousEditorToolkitStyle::GetText());
			Style.SetActiveTitleBrush(FSlateColorBrush(FGorgeousEditorToolkitStyle::GetSurface()))
				.SetInactiveTitleBrush(FSlateColorBrush(FGorgeousEditorToolkitStyle::GetBackground()))
				.SetFlashTitleBrush(FSlateColorBrush(FGorgeousEditorToolkitStyle::GetElevated()))
				.SetOutlineBrush(FSlateColorBrush(FGorgeousEditorToolkitStyle::GetElevated()))
				.SetBorderBrush(FSlateColorBrush(FGorgeousEditorToolkitStyle::GetBackground()))
				.SetBackgroundBrush(GetStudioBackgroundBrush());
			return Style;
		}();
		return WindowStyle;
	}
}

//=============================================================================
// FGorgeousEditorToolkitStyle Implementation
//=============================================================================

const FLinearColor& FGorgeousEditorToolkitStyle::GetBackground()
{
	static const FLinearColor Background(0.009f, 0.013f, 0.021f);
	return Background;
}

const FLinearColor& FGorgeousEditorToolkitStyle::GetSurface()
{
	static const FLinearColor Surface(0.018f, 0.025f, 0.037f);
	return Surface;
}

const FLinearColor& FGorgeousEditorToolkitStyle::GetElevated()
{
	static const FLinearColor Elevated(0.032f, 0.044f, 0.061f);
	return Elevated;
}

const FLinearColor& FGorgeousEditorToolkitStyle::GetText()
{
	static const FLinearColor Text(0.84f, 0.89f, 0.95f);
	return Text;
}

const FLinearColor& FGorgeousEditorToolkitStyle::GetMuted()
{
	static const FLinearColor Muted(0.38f, 0.46f, 0.55f);
	return Muted;
}

const FLinearColor& FGorgeousEditorToolkitStyle::GetAccent()
{
	static const FLinearColor Accent(0.13f, 0.83f, 0.70f);
	return Accent;
}

const FLinearColor& FGorgeousEditorToolkitStyle::GetViolet()
{
	static const FLinearColor Violet(0.56f, 0.43f, 1.f);
	return Violet;
}

const FSlateBrush& FGorgeousEditorToolkitStyle::GetCardBrush()
{
	static const FSlateRoundedBoxBrush CardBrush(FLinearColor::White, 6.f);
	return CardBrush;
}

const FButtonStyle& FGorgeousEditorToolkitStyle::GetButtonStyle()
{
	static const FButtonStyle ButtonStyle = []
	{
		FButtonStyle Style = FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button");
		Style.SetNormal(FSlateRoundedBoxBrush(GetElevated(), 5.f))
			.SetHovered(FSlateRoundedBoxBrush(FLinearColor(0.07f, 0.11f, 0.15f), 5.f))
			.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.035f, 0.17f, 0.15f), 5.f))
			.SetNormalForeground(GetText())
			.SetHoveredForeground(GetText())
			.SetPressedForeground(GetText())
			.SetNormalPadding(FMargin(10.f, 7.f))
			.SetPressedPadding(FMargin(10.f, 7.f));
		return Style;
	}();
	return ButtonStyle;
}

const FScrollBarStyle& FGorgeousEditorToolkitStyle::GetScrollBarStyle()
{
	static const FScrollBarStyle Style = []
	{
		FScrollBarStyle Scroll = FAppStyle::Get().GetWidgetStyle<FScrollBarStyle>("ScrollBar");
		const FSlateRoundedBoxBrush Track(GetBackground(), 4.f);
		Scroll.SetHorizontalBackgroundImage(Track).SetVerticalBackgroundImage(Track)
			.SetNormalThumbImage(FSlateRoundedBoxBrush(FLinearColor(.13f, .22f, .26f), 4.f))
			.SetHoveredThumbImage(FSlateRoundedBoxBrush(FLinearColor(.14f, .58f, .52f), 4.f))
			.SetDraggedThumbImage(FSlateRoundedBoxBrush(GetAccent(), 4.f))
			.SetThickness(8.f);
		return Scroll;
	}();
	return Style;
}

const FSplitterStyle& FGorgeousEditorToolkitStyle::GetSplitterStyle()
{
	static const FSplitterStyle Style = FSplitterStyle()
		.SetHandleNormalBrush(FSlateRoundedBoxBrush(FLinearColor(.065f, .105f, .13f), 2.f))
		.SetHandleHighlightBrush(FSlateRoundedBoxBrush(GetAccent(), 2.f));
	return Style;
}

const FDockTabStyle& FGorgeousEditorToolkitStyle::GetDockTabStyle()
{
	static const FDockTabStyle Style = []
	{
		FDockTabStyle Tab = FAppStyle::Get().GetWidgetStyle<FDockTabStyle>("Docking.Tab");
		const FVector4 Corners(5., 5., 0., 0.);
		Tab.SetNormalBrush(FSlateRoundedBoxBrush(GetSurface(), Corners))
			.SetHoveredBrush(FSlateRoundedBoxBrush(FLinearColor(.07f, .11f, .15f), Corners))
			.SetForegroundBrush(FSlateRoundedBoxBrush(FLinearColor(.035f, .13f, .125f), Corners, GetAccent().CopyWithNewOpacity(.65f), 1.f))
			.SetTabWellBrush(FSlateColorBrush(GetBackground()))
			.SetContentAreaBrush(FSlateColorBrush(GetSurface()))
			.SetNormalForegroundColor(GetMuted()).SetForegroundForegroundColor(GetText())
			.SetActiveForegroundColor(GetText()).SetHoveredForegroundColor(GetText());
		return Tab;
	}();
	return Style;
}

const FComboButtonStyle& FGorgeousEditorToolkitStyle::GetComboButtonStyle()
{
	static const FComboButtonStyle ComboButtonStyle = []
	{
		FComboButtonStyle Style = FAppStyle::Get().GetWidgetStyle<FComboButtonStyle>("ComboButton");
		FButtonStyle Trigger = GetButtonStyle();
		Trigger.SetNormal(FSlateRoundedBoxBrush(GetBackground(), 5.f, FLinearColor(.08f, .12f, .16f), 1.f))
			.SetHovered(FSlateRoundedBoxBrush(GetSurface(), 5.f, GetAccent().CopyWithNewOpacity(0.6f), 1.f))
			.SetPressed(FSlateRoundedBoxBrush(GetSurface(), 5.f, GetAccent(), 1.5f))
			.SetNormalPadding(FMargin(8.f, 3.f))
			.SetPressedPadding(FMargin(8.f, 3.f));
		Style.SetButtonStyle(Trigger)
			.SetContentPadding(FMargin(10.f, 7.f))
			.SetMenuBorderBrush(FSlateRoundedBoxBrush(GetSurface(), 6.f, FLinearColor(.12f, .24f, .26f), 1.f))
			.SetMenuBorderPadding(FMargin(6.f))
			.SetDownArrowPadding(FMargin(10.f, 0.f, 0.f, 0.f));
		Style.DownArrowImage.TintColor = GetAccent();
		return Style;
	}();
	return ComboButtonStyle;
}

const FComboBoxStyle& FGorgeousEditorToolkitStyle::GetComboBoxStyle()
{
	static const FComboBoxStyle ComboBoxStyle = []
	{
		FComboBoxStyle Style = FAppStyle::Get().GetWidgetStyle<FComboBoxStyle>("ComboBox");
		Style.SetComboButtonStyle(GetComboButtonStyle());
		return Style;
	}();
	return ComboBoxStyle;
}

const FTableRowStyle& FGorgeousEditorToolkitStyle::GetComboRowStyle()
{
	static const FTableRowStyle Style = []
	{
		FTableRowStyle Row = FAppStyle::Get().GetWidgetStyle<FTableRowStyle>("ComboBox.Row");
		const FSlateRoundedBoxBrush Surface(GetSurface(), 4.f);
		const FSlateRoundedBoxBrush Hovered(FMath::Lerp(GetSurface(), GetAccent(), .12f), 4.f);
		const FSlateRoundedBoxBrush Selected(FMath::Lerp(GetSurface(), GetAccent(), .22f), 4.f);
		Row.SetEvenRowBackgroundBrush(Surface).SetOddRowBackgroundBrush(Surface)
			.SetEvenRowBackgroundHoveredBrush(Hovered).SetOddRowBackgroundHoveredBrush(Hovered)
			.SetActiveBrush(Selected).SetActiveHoveredBrush(Selected)
			.SetInactiveBrush(Hovered).SetInactiveHoveredBrush(Selected)
			.SetSelectorFocusedBrush(FSlateRoundedBoxBrush(FLinearColor::Transparent, 4.f, GetAccent(), 1.f))
			.SetTextColor(GetText()).SetSelectedTextColor(GetText());
		return Row;
	}();
	return Style;
}

const FEditableTextBoxStyle& FGorgeousEditorToolkitStyle::GetEditableTextBoxStyle()
{
	static const FEditableTextBoxStyle Style = []
	{
		FEditableTextBoxStyle Field = FAppStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
		Field.SetBackgroundImageNormal(FSlateRoundedBoxBrush(GetBackground(), 5.f, FLinearColor(.08f, .12f, .16f), 1.f))
			.SetBackgroundImageHovered(FSlateRoundedBoxBrush(GetSurface(), 5.f, FLinearColor(.16f, .27f, .31f), 1.f))
			.SetBackgroundImageFocused(FSlateRoundedBoxBrush(GetSurface(), 5.f, GetAccent(), 1.5f))
			.SetBackgroundImageReadOnly(FSlateRoundedBoxBrush(GetBackground(), 5.f))
			.SetPadding(FMargin(9.f, 6.f))
			.SetForegroundColor(GetText())
			.SetFocusedForegroundColor(GetText())
			.SetReadOnlyForegroundColor(GetMuted())
			.SetBackgroundColor(FLinearColor::White);
		Field.TextStyle.SetColorAndOpacity(GetText()).SetHighlightColor(GetAccent().CopyWithNewOpacity(0.25f));
		return Field;
	}();
	return Style;
}

const FCheckBoxStyle& FGorgeousEditorToolkitStyle::GetCheckBoxStyle()
{
	static const FCheckBoxStyle Style = []
	{
		FCheckBoxStyle Check = FAppStyle::Get().GetWidgetStyle<FCheckBoxStyle>("Checkbox");
		Check.SetUncheckedImage(FSlateRoundedBoxBrush(GetBackground(), 4.f, GetMuted(), 1.f, FVector2D(18.f, 18.f)))
			.SetUncheckedHoveredImage(FSlateRoundedBoxBrush(GetSurface(), 4.f, GetAccent(), 1.f, FVector2D(18.f, 18.f)))
			.SetUncheckedPressedImage(FSlateRoundedBoxBrush(GetElevated(), 4.f, GetAccent(), 1.5f, FVector2D(18.f, 18.f)))
			.SetForegroundColor(GetText())
			.SetHoveredForegroundColor(GetText())
			.SetPressedForegroundColor(GetAccent())
			.SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
		Check.CheckedImage.TintColor = GetAccent();
		Check.CheckedHoveredImage.TintColor = FMath::Lerp(GetAccent(), FLinearColor::White, 0.26f);
		Check.CheckedPressedImage.TintColor = GetAccent();
		Check.UndeterminedImage.TintColor = GetAccent();
		return Check;
	}();
	return Style;
}

//=============================================================================
// FGorgeousEditorToolkit Implementation
//=============================================================================

TSharedRef<SWidget> FGorgeousEditorToolkit::MakeWorkspace(TSharedRef<SWidget> Preview, const FGorgeousEditorToolkitWorkspace& Workspace)
{
	TSharedRef<SWidget> Content = WrapPanel(Preview, FMargin(4.f));
	if (Workspace.Library || Workspace.Inspector)
	{
		const TSharedRef<SSplitter> Columns = SNew(SSplitter)
			.Style(&FGorgeousEditorToolkitStyle::GetSplitterStyle())
			.PhysicalSplitterHandleSize(FGorgeousEditorToolkitStyle::SplitterHandleSize)
			.HitDetectionSplitterHandleSize(FGorgeousEditorToolkitStyle::SplitterHitSize);
		if (Workspace.Library)
		{
			Columns->AddSlot().Value(0.19f).MinSize(180.f)
			[
				WrapPanel(Workspace.Library.ToSharedRef())
			];
		}

		Columns->AddSlot().Value(0.55f).MinSize(220.f)
		[
			Content
		];

		if (Workspace.Inspector)
		{
			Columns->AddSlot().Value(0.26f).MinSize(220.f)
			[
				FGorgeousEditorToolkitInspector::WrapDetails(Workspace.Inspector.ToSharedRef())
			];
		}
		Content = Columns;
	}

	const TSharedRef<SVerticalBox> Layout = SNew(SVerticalBox);
	if (Workspace.Toolbar)
	{
		Layout->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
		[
			WrapPanel(Workspace.Toolbar.ToSharedRef(), FMargin(8.f, 4.f))
		];
	}

	Layout->AddSlot().FillHeight(1.f)
	[
		Content
	];

	if (Workspace.Footer)
	{
		Layout->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			WrapPanel(Workspace.Footer.ToSharedRef(), FMargin(8.f, 4.f))
		];
	}

	return SNew(SBorder)
		.BorderImage(&GetStudioBackgroundBrush())
		.ForegroundColor(FGorgeousEditorToolkitStyle::GetText())
		.Padding(8.f)
		[
			Layout
		];
}

TSharedRef<SWidget> FGorgeousEditorToolkit::WrapPanel(TSharedRef<SWidget> Content, FMargin Padding)
{
	static const FSlateRoundedBoxBrush PanelBrush(FGorgeousEditorToolkitStyle::GetSurface(), 8.f);
	return SNew(SBorder)
		.BorderImage(&PanelBrush)
		.ForegroundColor(FGorgeousEditorToolkitStyle::GetText())
		.Padding(Padding)
		.Clipping(EWidgetClipping::ClipToBounds)
		[
			Content
		];
}

TSharedRef<SWindow> FGorgeousEditorToolkit::OpenWindow(const FText& Title, TSharedRef<SWidget> Content,
	FVector2D ClientSize, TSharedPtr<SWindow> ParentWindow)
{
	const FWindowStyle& Style = GetStudioWindowStyle();
	const bool bHasNativeParent = ParentWindow.IsValid() && ParentWindow->GetNativeWindow().IsValid();
	const TSharedRef<SWindow> Window = SNew(SWindow)
		.Style(&Style)
		.LayoutBorder(Style.BorderPadding)
		.Title(Title)
		.ClientSize(ClientSize)
		.SupportsMinimize(!bHasNativeParent)
		.SupportsMaximize(!bHasNativeParent)
		[
			WrapPanel(Content)
		];

	FSlateApplication& SlateApplication = FSlateApplication::Get();
	if (bHasNativeParent)
	{
		return SlateApplication.AddWindowAsNativeChild(Window, ParentWindow.ToSharedRef());
	}
	return SlateApplication.AddWindow(Window);
}