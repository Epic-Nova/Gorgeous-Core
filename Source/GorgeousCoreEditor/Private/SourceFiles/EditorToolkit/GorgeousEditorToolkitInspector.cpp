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
#include "EditorToolkit/GorgeousEditorToolkitInspector.h"

//<=============================--- Includes ---=============================>
//<--------------------------=== Engine Includes ===------------------------->
#include "DetailsViewStyleKey.h"
#include "IStructureDetailsView.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
//<-------------------------------------------------------------------------->

//=============================================================================
// Helpers
//=============================================================================

namespace
{
	void ApplyToolkitInspectorStyle(FDetailsViewArgs& Args)
	{
		if (!Args.StyleKey.IsValid())
		{
			Args.StyleKey = MakeShared<FDetailsViewStyleKey>(FDetailsViewStyleKeys::Card());
		}
	}
}

//=============================================================================
// FGorgeousEditorToolkitInspector Implementation
//=============================================================================

FDetailsViewArgs FGorgeousEditorToolkitInspector::MakeDetailsViewArgs()
{
	FDetailsViewArgs Args;
	Args.bAllowSearch = true;
	Args.bShowPropertyMatrixButton = false;
	Args.bAllowFavoriteSystem = false;
	Args.ColumnWidth = 0.55f;
	Args.bHideSelectionTip = true;
	Args.NameAreaSettings = FDetailsViewArgs::HideNameArea;
	ApplyToolkitInspectorStyle(Args);
	return Args;
}

TSharedRef<IDetailsView> FGorgeousEditorToolkitInspector::CreateDetailsView(FDetailsViewArgs Args)
{
	ApplyToolkitInspectorStyle(Args);
	FPropertyEditorModule& PropertyEditor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
	auto Details = PropertyEditor.CreateDetailView(Args);
	ConfigureNumericDetails(*Details);
	return Details;
}

TSharedRef<IStructureDetailsView> FGorgeousEditorToolkitInspector::CreateStructureDetailsView(FDetailsViewArgs Args,
	const FStructureDetailsViewArgs& StructureArgs, TSharedPtr<FStructOnScope> StructData, const FText& CustomName)
{
	ApplyToolkitInspectorStyle(Args);
	FPropertyEditorModule& PropertyEditor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
	auto Details = PropertyEditor.CreateStructureDetailView(Args, StructureArgs, MoveTemp(StructData), CustomName);
	if (IDetailsView* View = Details->GetDetailsView())
	{
		ConfigureNumericDetails(*View);
	}
	return Details;
}