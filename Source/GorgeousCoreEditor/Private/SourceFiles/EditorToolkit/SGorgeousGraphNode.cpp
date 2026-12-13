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
#include "EditorToolkit/SGorgeousGraphNode.h"

//<=============================--- Includes ---=============================>
//<--------------------------=== Module Includes ===------------------------->
#include "EditorToolkit/GorgeousGraph.h"
//<--------------------------=== Engine Includes ===------------------------->
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraphSchema_K2.h"
#include "KismetPins/SGraphPinExec.h"
#include "SGraphPin.h"
#include "SLevelOfDetailBranchNode.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
//<-------------------------------------------------------------------------->

//=============================================================================
// SGorgeousGraphNode Implementation
//=============================================================================

void SGorgeousGraphNode::Construct(const FArguments& InArgs, UEdGraphNode* InNode)
{
	GraphNode = InNode;
	Summary = InArgs._Summary;
	MinWidth = InArgs._MinWidth;
	SetCursor(EMouseCursor::CardinalCross);
	SetToolTipText(TAttribute<FText>::CreateSP(this, &SGorgeousGraphNode::GetNodeTooltip));
	UpdateGraphNode();
}

void SGorgeousGraphNode::UpdateGraphNode()
{
	InputPins.Reset();
	OutputPins.Reset();
	LeftNodeBox.Reset();
	RightNodeBox.Reset();
	ContentScale.Bind(this, &SGraphNode::GetContentScale);

	const FLinearColor CategoryColor = GraphNode->GetNodeTitleColor();
	// Texture Graph uses a dark category fill with a brighter outline in the same hue.
	const FLinearColor HeaderColor = (CategoryColor * 0.13f).CopyWithNewOpacity(1.f);
	HeaderBrush.TintColor = HeaderColor;
	HeaderBrush.OutlineSettings.Color = (HeaderColor * 2.2f).CopyWithNewOpacity(1.f);

	TSharedPtr<SVerticalBox> Body;
	const TSharedRef<SWidget> Card = SNew(SBox)
	.MinDesiredWidth(MinWidth)
	[
		SNew(SBorder)
		.BorderImage(&FGorgeousGraphStyle::GetNodeBodyBrush())
		.Padding(0.f)
		[
			SAssignNew(Body, SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(4.f)
			[
				BuildTitleArea()
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(FMargin(2.f, 3.f, 2.f, 5.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.FillWidth(1.f)
				.HAlign(HAlign_Left)
				[ SAssignNew(LeftNodeBox, SVerticalBox) ]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.HAlign(HAlign_Right)
				[ SAssignNew(RightNodeBox, SVerticalBox) ]
			]
		]
	];
	GetOrAddSlot(ENodeZone::Center)[DecorateCard(Card)];
	CreatePinWidgets();
	CreateBelowPinControls(Body);
}

TSharedPtr<SGraphPin> SGorgeousGraphNode::CreatePinWidget(UEdGraphPin* Pin) const
{
	if (Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec)
	{
		return SNew(SGraphPinExec, Pin);
	}

	TSharedPtr<SGraphPin> Widget = SGraphNode::CreatePinWidget(Pin);
	Widget->SetCustomPinIcon(&FGorgeousGraphStyle::GetValuePinBrush(true), &FGorgeousGraphStyle::GetValuePinBrush(false));
	return Widget;
}

TSharedRef<SWidget> SGorgeousGraphNode::BuildTitleArea()
{
	return SNew(SBorder)
		.BorderImage(&HeaderBrush)
		.Padding(FMargin(12.f, 8.f))
		[
			SNew(SLevelOfDetailBranchNode)
			.UseLowDetailSlot_Lambda([this] { return GetCurrentLOD() <= EGraphRenderingLOD::LowestDetail; })
			.LowDetail()
			[
				SNew(SBox).HeightOverride(26.f)
			]
			.HighDetail()
			[
				CreateCardHeading()
			]
		];
}

TSharedRef<SWidget> SGorgeousGraphNode::CreateCardHeading()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SNew(STextBlock)
			.ColorAndOpacity(FLinearColor::White)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
			.WrapTextAt(228.f)
			.Text_Lambda([this] { return GraphNode->GetNodeTitle(ENodeTitleType::FullTitle); })
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SNew(STextBlock)
			.Visibility_Lambda([this] { return Summary.Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			.Margin(FMargin(0.f, 4.f, 0.f, 0.f))
			.ColorAndOpacity(FLinearColor::FromSRGBColor(FColor(203, 203, 203)))
			.Font(FCoreStyle::GetDefaultFontStyle("Italic", 8))
			.WrapTextAt(228.f)
			.Text(Summary)
		];
}
