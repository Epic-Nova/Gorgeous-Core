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
#include "EditorToolkit/GorgeousEditorToolkitShell.h"

//<=============================--- Includes ---=============================>
//<--------------------------=== Module Includes ===------------------------->
#include "EditorToolkit/GorgeousEditorToolkit.h"
#include "EditorToolkit/GorgeousEditorToolkitContext.h"
#include "EditorToolkit/GorgeousEditorDockArea.h"
//<--------------------------=== Engine Includes ===------------------------->
#include "Containers/Ticker.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/LayoutService.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Layout/WidgetPath.h"
#include "Misc/NamePermissionList.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SNullWidget.h"
//<-------------------------------------------------------------------------->

//=============================================================================
// SGorgeousEditorToolkitShell Implementation
//=============================================================================

SGorgeousEditorToolkitShell::~SGorgeousEditorToolkitShell()
{
	Shutdown();
}

void SGorgeousEditorToolkitShell::Construct(const FArguments& InArgs)
{
	ChildSlot
	[
		FGorgeousEditorToolkit::WrapPanel(SAssignNew(DockHost, SBox), FMargin(0.f))
	];

	const TSharedPtr<SDockTab>& OwnerTab = InArgs._OwnerTab;
	if (!ensureMsgf(OwnerTab.IsValid(), TEXT("A Gorgeous editor shell requires an owning dock tab.")))
	{
		return;
	}

	ParentWindow = InArgs._ParentWindow;
	Context = InArgs._Context;
	MakeDefaultLayout = InArgs._MakeDefaultLayout;
	if (MakeDefaultLayout)
	{
		LayoutConfig = InArgs._LayoutConfig;
	}

	const TSharedRef<FGlobalTabmanager> GlobalTabManager = FGlobalTabmanager::Get();
	TabManager = GlobalTabManager->GetTabManagerForMajorTab(OwnerTab);
	if (!TabManager)
	{
		TabManager = GlobalTabManager->NewTabManager(OwnerTab.ToSharedRef());
	}

	for (const FGorgeousEditorToolkitPanel& Panel : InArgs._Panels)
	{
		if (!ensureMsgf(!Panel.Id.IsNone() && Panel.MakeContent && !FindDescriptor(Panel.Id),
			TEXT("Gorgeous editor panel '%s' requires a unique ID and a content factory."), *Panel.Id.ToString()))
		{
			continue;
		}

		Panels.Add(Panel);
		TabManager->RegisterTabSpawner(Panel.Id,
			FOnSpawnTab::CreateSP(this, &SGorgeousEditorToolkitShell::SpawnPanel, Panel.Id))
			.SetDisplayName(Panel.Label)
			.SetTooltipText(Panel.Tooltip)
			.SetReuseTabMethod(FOnFindTabToReuse::CreateSP(this, &SGorgeousEditorToolkitShell::FindLiveTabForReuse));
	}

	if (!LayoutConfig.IsEmpty())
	{
		TabManager->SetOnPersistLayout(FTabManager::FOnPersistLayout::CreateLambda(
			[ConfigFile = LayoutConfig](const TSharedRef<FTabManager::FLayout>& Layout)
			{
				if (Layout->GetPrimaryArea().IsValid())
				{
					FLayoutSaveRestore::SaveToConfig(ConfigFile, Layout);
				}
			}));
	}

	if (Context && FSlateApplication::IsInitialized())
	{
		FocusChangingHandle = FSlateApplication::Get().OnFocusChanging().AddSP(this,
			&SGorgeousEditorToolkitShell::HandleFocusChanging);
	}
	RestoreLayout(true);
}

TSharedPtr<SDockTab> SGorgeousEditorToolkitShell::FindPanel(FName PanelId) const
{
	return TabManager && FindDescriptor(PanelId) ? TabManager->FindExistingLiveTab(FTabId(PanelId)) : nullptr;
}

TSharedPtr<SDockTab> SGorgeousEditorToolkitShell::OpenPanel(FName PanelId) const
{
	if (!CanOpenPanel(PanelId))
	{
		return nullptr;
	}

	const TSharedPtr<SDockTab> Tab = TabManager->TryInvokeTab(FTabId(PanelId));
	if (Tab)
	{
		SetActiveFromPanel(PanelId);
	}
	return Tab;
}

bool SGorgeousEditorToolkitShell::ClosePanel(FName PanelId) const
{
	if (!bUpdatingLayout)
	{
		const TSharedPtr<SDockTab> Panel = FindPanel(PanelId);
		if (Panel && Panel->RequestCloseTab())
		{
			RefreshSurfaceAfterClose(PanelId);
			return true;
		}
	}
	return false;
}

TSharedPtr<FTabManager> SGorgeousEditorToolkitShell::GetTabManager() const
{
	return TabManager;
}

void SGorgeousEditorToolkitShell::PopulatePanelMenu(FMenuBuilder& MenuBuilder) const
{
	for (const FGorgeousEditorToolkitPanel& Panel : Panels)
	{
		const FName PanelId = Panel.Id;
		if (!CanOpenPanel(PanelId))
		{
			continue;
		}

		const FUIAction Action(
			FExecuteAction::CreateSPLambda(SharedThis(this), [this, PanelId] { OpenPanel(PanelId); }),
			FCanExecuteAction::CreateSP(SharedThis(this), &SGorgeousEditorToolkitShell::CanOpenPanel, PanelId),
			FIsActionChecked::CreateSPLambda(SharedThis(this), [this, PanelId] { return FindPanel(PanelId).IsValid(); }));
		MenuBuilder.AddMenuEntry(Panel.Label, Panel.Tooltip, FSlateIcon(), Action, PanelId, EUserInterfaceActionType::Check);
	}
}

void SGorgeousEditorToolkitShell::ResetLayout()
{
	if (!TabManager || bUpdatingLayout)
	{
		return;
	}

	RestoreLayout(false);
	if (TabManager && !LayoutConfig.IsEmpty())
	{
		TabManager->SavePersistentLayout();
	}
}

void SGorgeousEditorToolkitShell::Shutdown()
{
	if (!TabManager || bUpdatingLayout)
	{
		return;
	}

	TGuardValue<bool> UpdatingLayout(bUpdatingLayout, true);
	if (FocusChangingHandle.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().OnFocusChanging().Remove(FocusChangingHandle);
	}
	FocusChangingHandle.Reset();

	if (!LayoutConfig.IsEmpty())
	{
		TabManager->SavePersistentLayout();
		TabManager->SetOnPersistLayout({});
	}
	ReleaseDockAreas();
	for (const FGorgeousEditorToolkitPanel& Panel : Panels)
	{
		TabManager->UnregisterTabSpawner(Panel.Id);
	}

	TabManager.Reset();
	Panels.Reset();
	MakeDefaultLayout = nullptr;
	if (const TSharedPtr<FGorgeousEditorToolkitContext> PreviousContext = MoveTemp(Context))
	{
		PreviousContext->SetActiveSurface(NAME_None);
	}
}

bool SGorgeousEditorToolkitShell::CanOpenPanel(FName PanelId) const
{
	return !bUpdatingLayout && TabManager && FindDescriptor(PanelId)
		&& TabManager->GetTabPermissionList()->PassesFilter(PanelId);
}

void SGorgeousEditorToolkitShell::RestoreLayout(bool bLoadSavedLayout)
{
	{
		TGuardValue<bool> UpdatingLayout(bUpdatingLayout, true);
		ReleaseDockAreas();
		const TSharedRef<FTabManager::FLayout> DefaultLayout = MakeDefaultLayout
			? MakeDefaultLayout() : MakeStackLayout(TEXT("GorgeousEditorToolkitShell.Default"));
		const TSharedRef<FTabManager::FLayout> LayoutToRestore = bLoadSavedLayout && !LayoutConfig.IsEmpty()
			? FLayoutSaveRestore::LoadFromConfig(LayoutConfig, DefaultLayout) : DefaultLayout;
		TSharedPtr<SWindow> NativeParent = ParentWindow.Pin();
		if (!NativeParent)
		{
			if (const TSharedPtr<SDockTab> OwningTab = TabManager->GetOwnerTab())
			{
				NativeParent = OwningTab->GetParentWindow();
			}
		}

		TSharedPtr<SWidget> RestoredContent = TabManager->RestoreFrom(LayoutToRestore, NativeParent);
		if (!RestoredContent && LayoutToRestore != DefaultLayout)
		{
			ReleaseDockAreas();
			RestoredContent = TabManager->RestoreFrom(DefaultLayout, NativeParent);
		}
		if (!RestoredContent)
		{
			ReleaseDockAreas();
			RestoredContent = TabManager->RestoreFrom(MakeStackLayout(DefaultLayout->GetLayoutName()), NativeParent);
		}

		DockHost->SetContent(RestoredContent ? GorgeousEditorDockArea::Decorate(RestoredContent.ToSharedRef()) : SNullWidget::NullWidget);
	}

	if (const TSharedPtr<FGorgeousEditorToolkitContext> ActiveContext = Context)
	{
		ActiveContext->SetActiveSurface(FindForegroundSurface());
	}
}

void SGorgeousEditorToolkitShell::ReleaseDockAreas()
{
	// Floatable tabs can outlive the primary widget until Slate closes their windows.
	for (const FGorgeousEditorToolkitPanel& Descriptor : Panels)
	{
		if (const TSharedPtr<SDockTab> Panel = FindPanel(Descriptor.Id))
		{
			Panel->SetOnTabActivated({});
			Panel->SetOnTabClosed({});
			Panel->SetContent(SNullWidget::NullWidget);
		}
	}
	TabManager->ClearPendingLayoutSave();
	TabManager->CloseAllAreas();
	DockHost->SetContent(SNullWidget::NullWidget);
}

const FGorgeousEditorToolkitPanel* SGorgeousEditorToolkitShell::FindDescriptor(FName PanelId) const
{
	return Panels.FindByPredicate([PanelId](const FGorgeousEditorToolkitPanel& Panel) { return Panel.Id == PanelId; });
}

TSharedRef<FTabManager::FLayout> SGorgeousEditorToolkitShell::MakeStackLayout(FName LayoutName) const
{
	const TSharedRef<FTabManager::FStack> Stack = FTabManager::NewStack();
	for (const FGorgeousEditorToolkitPanel& Panel : Panels)
	{
		Stack->AddTab(Panel.Id, ETabState::OpenedTab);
	}
	if (const FGorgeousEditorToolkitPanel* InitialPanel = Panels.FindByPredicate(
		[](const FGorgeousEditorToolkitPanel& Panel) { return Panel.bTracksActiveSurface; }))
	{
		Stack->SetForegroundTab(InitialPanel->Id);
	}
	return FTabManager::NewLayout(LayoutName)->AddArea(FTabManager::NewPrimaryArea()->Split(Stack));
}

FName SGorgeousEditorToolkitShell::FindForegroundSurface(bool bPreferActivePanel) const
{
	FName FirstForegroundSurface = NAME_None;
	for (const FGorgeousEditorToolkitPanel& Descriptor : Panels)
	{
		if (!Descriptor.bTracksActiveSurface)
		{
			continue;
		}

		const TSharedPtr<SDockTab> Tab = FindPanel(Descriptor.Id);
		if (!Tab || !Tab->IsForeground())
		{
			continue;
		}
		if (!bPreferActivePanel || Tab->IsActive())
		{
			return Descriptor.Id;
		}
		if (FirstForegroundSurface.IsNone())
		{
			FirstForegroundSurface = Descriptor.Id;
		}
	}
	return FirstForegroundSurface;
}

void SGorgeousEditorToolkitShell::SetActiveFromPanel(FName PanelId) const
{
	const TSharedPtr<FGorgeousEditorToolkitContext> ActiveContext = Context;
	const FGorgeousEditorToolkitPanel* Descriptor = FindDescriptor(PanelId);
	if (ActiveContext && Descriptor && Descriptor->bTracksActiveSurface)
	{
		ActiveContext->SetActiveSurface(PanelId);
	}
}

void SGorgeousEditorToolkitShell::RefreshSurfaceAfterClose(FName ClosedPanelId) const
{
	const TSharedPtr<FGorgeousEditorToolkitContext> ActiveContext = Context;
	if (!bUpdatingLayout && ActiveContext && ActiveContext->GetActiveSurface() == ClosedPanelId && !FindPanel(ClosedPanelId))
	{
		ActiveContext->SetActiveSurface(FindForegroundSurface(true));
	}
}

TSharedRef<SDockTab> SGorgeousEditorToolkitShell::SpawnPanel(const FSpawnTabArgs&, FName PanelId)
{
	const FGorgeousEditorToolkitPanel* Descriptor = FindDescriptor(PanelId);
	check(Descriptor);
	return SNew(SGorgeousEditorDockTab)
		.TabRole(ETabRole::PanelTab)
		.IconColor(FGorgeousEditorToolkitStyle::GetAccent())
		.Label(Descriptor->Label)
		.OnTabActivated(SDockTab::FOnTabActivatedCallback::CreateSP(this, &SGorgeousEditorToolkitShell::HandlePanelActivated))
		.OnTabClosed(SDockTab::FOnTabClosedCallback::CreateSP(this, &SGorgeousEditorToolkitShell::HandlePanelClosed))
		[
			Descriptor->MakeContent()
		];
}

TSharedPtr<SDockTab> SGorgeousEditorToolkitShell::FindLiveTabForReuse(const FTabId& TabId) const
{
	// An external reference may keep a closed dock alive after it leaves the docking tree.
	return TabManager ? TabManager->FindExistingLiveTab(TabId) : nullptr;
}

void SGorgeousEditorToolkitShell::HandlePanelActivated(TSharedRef<SDockTab> Tab, ETabActivationCause Cause)
{
	if (!bUpdatingLayout && Tab->GetTabManagerPtr() == TabManager && Cause == ETabActivationCause::UserClickedOnTab)
	{
		SetActiveFromPanel(Tab->GetLayoutIdentifier().TabType);
	}
}

void SGorgeousEditorToolkitShell::HandlePanelClosed(TSharedRef<SDockTab> Tab)
{
	if (bUpdatingLayout || Tab->GetTabManagerPtr() != TabManager)
	{
		return;
	}

	const FName PanelId = Tab->GetLayoutIdentifier().TabType;
	// A caller can retain the tab itself after closing it. Detach the consumer's widget now.
	Tab->SetContent(SNullWidget::NullWidget);
	if (Context && Context->GetActiveSurface() == PanelId)
	{
		// OnTabClosed runs before Slate removes the tab and foregrounds its successor.
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateSPLambda(SharedThis(this), [this, PanelId](float)
		{
			RefreshSurfaceAfterClose(PanelId);
			return false;
		}));
	}
}

void SGorgeousEditorToolkitShell::HandleFocusChanging(const FFocusEvent&, const FWeakWidgetPath&,
	const TSharedPtr<SWidget>&, const FWidgetPath& NewFocusPath, const TSharedPtr<SWidget>&)
{
	const TSharedPtr<FGorgeousEditorToolkitContext> ActiveContext = Context;
	if (bUpdatingLayout || !ActiveContext || !NewFocusPath.IsValid())
	{
		return;
	}

	for (const FGorgeousEditorToolkitPanel& Descriptor : Panels)
	{
		if (!Descriptor.bTracksActiveSurface)
		{
			continue;
		}

		const TSharedPtr<SDockTab> Panel = FindPanel(Descriptor.Id);
		if (Panel && NewFocusPath.ContainsWidget(&Panel->GetContent().Get()))
		{
			ActiveContext->SetActiveSurface(Descriptor.Id);
			return;
		}
	}
}