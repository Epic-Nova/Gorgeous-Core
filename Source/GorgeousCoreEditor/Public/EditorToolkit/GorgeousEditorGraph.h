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
#include "EdGraph/EdGraph.h"
#include "GorgeousEditorGraph.generated.h"
//<-------------------------------------------------------------------------->

struct FGorgeousEditorToolkitLibraryEntry;
struct FGraphContextMenuBuilder;

/** Base for Gorgeous editor projections whose authored data lives outside the Slate canvas. */
UCLASS(Abstract)
class GORGEOUSCOREEDITOR_API UGorgeousEditorGraph : public UEdGraph
{
	GENERATED_BODY()

public:
	/** Resolves the placement entries from the active provider and selection when the user requests a menu. */
	TDelegate<void(TArray<FGorgeousEditorToolkitLibraryEntry>&)> OnGatherLibraryEntries;

	/**
	 * Appends the active library's placement actions when opening a canvas menu on empty space.
	 * @param Builder The native menu for this graph and optional origin pin.
	 * @return Whether an active library supplied the background actions for this canvas.
	 */
	bool AppendLibraryActions(FGraphContextMenuBuilder& Builder) const;

protected:
	/** Projects one authored destination while retaining stable pins and existing connections where possible. */
	static void ProjectDestination(UEdGraphPin& Output, UEdGraphPin* Destination);
};
