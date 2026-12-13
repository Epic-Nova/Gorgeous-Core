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
#include "EditorToolkit/GorgeousEditorGraph.h"

#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "EditorToolkit/SGorgeousEditorToolkitLibrary.h"
#include UE_INLINE_GENERATED_CPP_BY_NAME(GorgeousEditorGraph)

bool UGorgeousEditorGraph::AppendLibraryActions(FGraphContextMenuBuilder& Builder) const
{
	if (Builder.FromPin || !OnGatherLibraryEntries.IsBound())
	{
		return false;
	}
	if (bEditable)
	{
		TArray<FGorgeousEditorToolkitLibraryEntry> Entries;
		OnGatherLibraryEntries.Execute(Entries);
		for (const FGorgeousEditorToolkitLibraryEntry& Entry : Entries)
		{
			Entry.AddPlacementToMenu(Builder);
		}
	}
	return true;
}

void UGorgeousEditorGraph::ProjectDestination(UEdGraphPin& Output, UEdGraphPin* Destination)
{
	if (Destination ? Output.LinkedTo.Num() == 1 && Output.LinkedTo[0] == Destination : Output.LinkedTo.IsEmpty())
	{
		return;
	}
	Output.BreakAllPinLinks(false);
	if (Destination)
	{
		Output.MakeLinkTo(Destination, false);
	}
}
