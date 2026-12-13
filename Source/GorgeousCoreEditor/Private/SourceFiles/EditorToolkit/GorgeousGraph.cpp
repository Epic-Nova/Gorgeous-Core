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
#include "EditorToolkit/GorgeousGraph.h"

//<=============================--- Includes ---=============================>
//<--------------------------=== Engine Includes ===------------------------->
#include "Brushes/SlateImageBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "EdGraphSchema_K2.h"
#include "GraphEditorSettings.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"
#include "SGraphActionMenu.h"
#include "Styling/AppStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
//<-------------------------------------------------------------------------->

//=============================================================================
// Helpers
//=============================================================================

namespace
{
	FSlateRoundedBoxBrush MakeGraphBrush(float Radius)
	{
		return FSlateRoundedBoxBrush(FLinearColor::FromSRGBColor(FColor(15, 15, 15)), Radius,
			FLinearColor::FromSRGBColor(FColor(53, 53, 53)), 2.f);
	}
}

//=============================================================================
// FGorgeousGraphStyle Implementation
//=============================================================================

const FSlateBrush& FGorgeousGraphStyle::GetNodeBodyBrush()
{
	static const FSlateRoundedBoxBrush Brush = MakeGraphBrush(10.f);
	return Brush;
}

const FSlateBrush& FGorgeousGraphStyle::GetPaletteBrush()
{
	static const FSlateRoundedBoxBrush Brush = MakeGraphBrush(4.f);
	return Brush;
}

const FSlateBrush& FGorgeousGraphStyle::GetValuePinBrush(bool bConnected)
{
	static const FString IconDirectory = IPluginManager::Get().FindPlugin(TEXT("GorgeousCore"))->GetBaseDir()
		/ TEXT("Resources/GorgeousGraph");
	static const FSlateVectorImageBrush Connected(IconDirectory / TEXT("TG_Pin_Generic_C.svg"), FVector2f(20.45f, 15.f));
	static const FSlateVectorImageBrush Disconnected(IconDirectory / TEXT("TG_Pin_Generic_DC.svg"), FVector2f(15.f, 15.f));
	return bConnected ? Connected : Disconnected;
}

TSharedRef<SWidget> FGorgeousGraphStyle::CreateActionRow(FCreateWidgetForActionData* Data)
{
	const FSlateBrush* Icon = Data->Action->GetPaletteIcon();
	return SNew(SHorizontalBox)
		.ToolTipText(Data->Action->GetTooltipDescription())
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(22.f).HeightOverride(22.f).Padding(3.f)
			[
				SNew(SImage).Image(Icon ? Icon : FAppStyle::GetBrush(TEXT("GraphEditor.EventGraph_16x")))
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(8.f, 0.f, 0.f, 0.f)
		[
			SNew(SDefaultGraphActionWidget, Data)
		];
}

//=============================================================================
// FGorgeousGraphConnectionDrawingPolicy Implementation
//=============================================================================

FGorgeousGraphConnectionDrawingPolicy::FGorgeousGraphConnectionDrawingPolicy(int32 BackLayer, int32 FrontLayer, float Zoom,
	const FSlateRect& ClippingRect, FSlateWindowElementList& DrawElements)
	: FConnectionDrawingPolicy(BackLayer, FrontLayer, Zoom, ClippingRect, DrawElements)
{
	// Both execution and connected data glyphs already indicate direction.
	ArrowImage = nullptr;
	ArrowRadius = FVector2f::ZeroVector;
}

void FGorgeousGraphConnectionDrawingPolicy::DetermineWiringStyle(UEdGraphPin* Output, UEdGraphPin* Input, FConnectionParams& Params)
{
	FConnectionDrawingPolicy::DetermineWiringStyle(Output, Input, Params);
	const UEdGraphPin* Pin = Output ? Output : Input;
	if (const UEdGraphSchema* Schema = Pin ? Pin->GetSchema() : nullptr)
	{
		Params.WireColor = Schema->GetPinColor(Pin);
		Params.WireThickness = Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec
			? Settings->DefaultExecutionWireThickness : Settings->DefaultDataWireThickness;
		if (!HoveredPins.IsEmpty())
		{
			ApplyHoverDeemphasis(Output, Input, Params.WireThickness, Params.WireColor);
		}
	}
}