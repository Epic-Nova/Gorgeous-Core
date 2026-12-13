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
#include "EditorToolkit/SGorgeousEditorToolkitBreadcrumb.h"

//<=============================--- Includes ---=============================>
//<--------------------------=== Module Includes ===------------------------->
#include "EditorToolkit/GorgeousEditorToolkit.h"
//<--------------------------=== Engine Includes ===------------------------->
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Text/STextBlock.h"
//<-------------------------------------------------------------------------->

//=============================================================================
// Helpers
//=============================================================================

namespace
{
	const FButtonStyle& GetGorgeousBreadcrumbButtonStyle()
	{
		static const FButtonStyle Style = []
		{
			using FStyle = FGorgeousEditorToolkitStyle;
			FButtonStyle Result = FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("BreadcrumbButton");
			Result.SetNormal(FSlateRoundedBoxBrush(FLinearColor::Transparent, 4.f))
				.SetHovered(FSlateRoundedBoxBrush(FStyle::GetElevated(), 4.f))
				.SetPressed(FSlateRoundedBoxBrush(FMath::Lerp(FStyle::GetElevated(), FStyle::GetAccent(), 0.16f), 4.f))
				.SetNormalPadding(FMargin(0.f))
				.SetPressedPadding(FMargin(0.f));
			return Result;
		}();
		return Style;
	}
}

//=============================================================================
// SGorgeousEditorToolkitBreadcrumb Implementation
//=============================================================================

void SGorgeousEditorToolkitBreadcrumb::Construct(const FArguments& InArgs)
{
	using FStyle = FGorgeousEditorToolkitStyle;
	static const FSlateRoundedBoxBrush PathBrush(FStyle::GetSurface(), 6.f, FStyle::GetElevated(), 1.f);

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(&PathBrush)
		.Padding(FMargin(3.f, 2.f))
		.Visibility_Lambda([this]() { return bHasSegments ? EVisibility::Visible : EVisibility::Collapsed; })
		[
			SAssignNew(PathScrollBox, SScrollBox)
			.ScrollBarStyle(&FGorgeousEditorToolkitStyle::GetScrollBarStyle())
			.Orientation(Orient_Horizontal)
			.ScrollWhenFocusChanges(EScrollWhenFocusChanges::InstantScroll)
			.ScrollBarThickness(FVector2D(4.f, 4.f))
		]
	];
	SetSegments(InArgs._Segments);
}

void SGorgeousEditorToolkitBreadcrumb::SetSegments(TArray<FGorgeousEditorToolkitBreadcrumbSegment> InSegments)
{
	using FStyle = FGorgeousEditorToolkitStyle;
	PathScrollBox->ClearChildren();
	bHasSegments = !InSegments.IsEmpty();

	const FMargin SegmentPadding(8.f, 4.f);
	for (int32 Index = 0; Index < InSegments.Num(); ++Index)
	{
		FGorgeousEditorToolkitBreadcrumbSegment& Segment = InSegments[Index];
		const bool bCurrent = Index == InSegments.Num() - 1;
		if (Index > 0)
		{
			PathScrollBox->AddSlot().VAlign(VAlign_Center)
			[
				SNew(SImage)
				.Image(FCoreStyle::Get().GetBrush("BreadcrumbTrail.Delimiter"))
				.ColorAndOpacity(FStyle::GetMuted())
				.Visibility(EVisibility::HitTestInvisible)
			];
		}

		const TSharedRef<SBox> Label = SNew(SBox)
			.MaxDesiredWidth(220.f)
			[
				SNew(STextBlock)
				.Text(Segment.Label)
				.Font(FCoreStyle::GetDefaultFontStyle(bCurrent ? "Bold" : "Regular", 10))
				.ColorAndOpacity(bCurrent ? FStyle::GetAccent() : FStyle::GetText())
				.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
			];

		if (!bCurrent && Segment.OnNavigate.IsBound())
		{
			PathScrollBox->AddSlot().VAlign(VAlign_Center)
			[
				SNew(SButton)
				.Tag(Segment.Id)
				.ButtonStyle(&GetGorgeousBreadcrumbButtonStyle())
				.ContentPadding(SegmentPadding)
				.ToolTipText(Segment.Label)
				.OnClicked_Lambda([Navigate = MoveTemp(Segment.OnNavigate)]()
				{
					// Navigation can synchronously replace every segment in the path.
					const FSimpleDelegate Action = Navigate;
					Action.ExecuteIfBound();
					return FReply::Handled();
				})
				[
					Label
				]
			];
		}
		else
		{
			PathScrollBox->AddSlot().VAlign(VAlign_Center)
			[
				SNew(SBorder)
				.Tag(Segment.Id)
				.BorderImage(&FStyle::GetCardBrush())
				.BorderBackgroundColor(bCurrent ? FStyle::GetElevated() : FLinearColor::Transparent)
				.Padding(SegmentPadding)
				.ToolTipText(Segment.Label)
				[
					Label
				]
			];
		}
	}

	PathScrollBox->ScrollToEnd();
}