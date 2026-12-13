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
#include "EditorToolkit/GorgeousGraphEditor.h"

//<=============================--- Includes ---=============================>
//<--------------------------=== Module Includes ===------------------------->
#include "EditorToolkit/GorgeousGraph.h"
//<--------------------------=== Engine Includes ===------------------------->
#include "SGraphEditorActionMenu.h"
#include "Widgets/Input/SEditableTextBox.h"
//<-------------------------------------------------------------------------->

#define LOCTEXT_NAMESPACE "GorgeousGraphEditor"

//=============================================================================
// FGorgeousGraphEditor Implementation
//=============================================================================

TSharedRef<SGraphEditor> FGorgeousGraphEditor::Create(UEdGraph& Graph, SGraphEditor::FArguments Args)
{
	if (!Args._Appearance.IsSet())
	{
		FGraphAppearanceInfo Appearance;
		Appearance.CornerText = LOCTEXT("GraphName", "GORGEOUS GRAPH");
		Args.Appearance(Appearance);
	}
	if (!Args._GraphEvents.OnCreateActionMenuAtLocation.IsBound() && !Args._GraphEvents.OnCreateActionMenu.IsBound())
	{
		Args._GraphEvents.OnCreateActionMenuAtLocation.BindLambda([](UEdGraph* Target, const FVector2f& Position,
			const TArray<UEdGraphPin*>& Pins, bool bAutoExpand, SGraphEditor::FActionMenuClosed OnClosed)
		{
			const TSharedRef<SGraphEditorActionMenu> Menu = CreateActionMenu(Target, Position, Pins, bAutoExpand, MoveTemp(OnClosed));
			return FActionMenuContent(Menu, Menu->GetFilterTextBox());
		});
	}
	Args.GraphToEdit(&Graph).ShowGraphStateOverlay(false).AutoExpandActionMenu(true);
	return SArgumentNew(Args, SGraphEditor);
}

TSharedRef<SGraphEditorActionMenu> FGorgeousGraphEditor::CreateActionMenu(UEdGraph* Graph, const FVector2f& Position,
	const TArray<UEdGraphPin*>& Pins, bool bAutoExpand, SGraphEditor::FActionMenuClosed OnClosed)
{
	const TSharedRef<SGraphEditorActionMenu> Menu = SNew(SGraphEditorActionMenu)
		.GraphObj(Graph).NewNodePosition(Position).DraggedFromPins(Pins)
		.OnClosedCallback(MoveTemp(OnClosed)).AutoExpandActionMenu(bAutoExpand)
		.OnCreateWidgetForAction_Static(&FGorgeousGraphStyle::CreateActionRow);
	Menu->SetBorderImage(&FGorgeousGraphStyle::GetPaletteBrush());
	Menu->SetPadding(FMargin(2.f));
	return Menu;
}

#undef LOCTEXT_NAMESPACE