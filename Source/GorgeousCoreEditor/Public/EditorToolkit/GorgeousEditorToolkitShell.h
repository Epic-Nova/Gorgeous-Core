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
//<--------------------------=== Engine Includes ===------------------------->
#include "Framework/Docking/TabManager.h"
#include "Widgets/SCompoundWidget.h"
//<-------------------------------------------------------------------------->

//<===========--- Forward Declarations ---===========>
class FGorgeousEditorToolkitContext;
class FMenuBuilder;
class FWeakWidgetPath;
class FWidgetPath;
class SBox;
class SDockTab;
class SWindow;
struct FFocusEvent;
enum ETabActivationCause : uint8;
//<-------------------------------------------------->

// Describes one native dock and the Slate widget created when it opens.
struct FGorgeousEditorToolkitPanel
{
	//<============================--- Variables ---============================>
	#pragma region Variables

	// Stable, consumer-specific ID also used in the default layout.
	FName Id;

	// Label displayed by the dock and the native Window menu.
	FText Label;

	// Builds the dock content, or returns a consumer-owned host for changing content.
	TFunction<TSharedRef<SWidget>()> MakeContent;

	// Enables this panel to drive the active editor surface on interaction.
	bool bTracksActiveSurface = true;

	// Optional description displayed by the native tab spawner.
	FText Tooltip;
	//<------------------------------------------------------------------------->
	#pragma endregion Variables
};

/**
 * Hosts an editor workspace in a native child tab manager. Each workspace owns
 * its panel registrations and may share its active surface with its controls.
 */
class GORGEOUSCOREEDITOR_API SGorgeousEditorToolkitShell : public SCompoundWidget
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:
	SLATE_BEGIN_ARGS(SGorgeousEditorToolkitShell) {}
		// Outer dock tab for this workspace. Use one shell per owning tab.
		SLATE_ARGUMENT(TSharedPtr<SDockTab>, OwnerTab)
		// Native parent for floated panels. Defaults to the owning tab's parent window.
		SLATE_ARGUMENT(TSharedPtr<SWindow>, ParentWindow)
		// Optional editor-instance context for active surface updates.
		SLATE_ARGUMENT(TSharedPtr<FGorgeousEditorToolkitContext>, Context)
		// Descriptors in fallback order. Supply a Library descriptor to include it.
		SLATE_ARGUMENT(TArray<FGorgeousEditorToolkitPanel>, Panels)
		// Builds a fresh native layout. Omit for a stack of all supplied panels.
		SLATE_ARGUMENT(TFunction<TSharedRef<FTabManager::FLayout>()>, MakeDefaultLayout)
		// Optional config file for saving a supplied, uniquely named default layout.
		SLATE_ARGUMENT(FString, LayoutConfig)
	SLATE_END_ARGS()

	// Releases the workspace even when its consumer has no explicit closing callback.
	virtual ~SGorgeousEditorToolkitShell() override;

	/**
	 * Registers panel factories and restores the dock workspace on the Slate thread.
	 *
	 * @param InArgs Describes the owner, panels, layout and optional context.
	 */
	void Construct(const FArguments& InArgs);

	/**
	 * Finds a currently open workspace panel.
	 *
	 * @param PanelId The descriptor ID to find.
	 * @return The live dock tab, or null when the panel is unavailable or closed.
	 */
	TSharedPtr<SDockTab> FindPanel(FName PanelId) const;

	/**
	 * Opens or activates a dock tab and updates the context for an authoring panel.
	 *
	 * @param PanelId The descriptor ID to open.
	 * @return The dock tab, or null when the panel could not be opened.
	 */
	TSharedPtr<SDockTab> OpenPanel(FName PanelId) const;

	/**
	 * Requests a native close of an open panel.
	 *
	 * @param PanelId The descriptor ID to close.
	 * @return True when a live dock tab accepted the request.
	 */
	bool ClosePanel(FName PanelId) const;

	/**
	 * Gets the native child manager for integration with the owning tab's menu bar.
	 * @return The manager for the current workspace, or null after shutdown.
	 */
	TSharedPtr<FTabManager> GetTabManager() const;

	/**
	 * Adds menu commands that open this workspace's panels and update its active surface.
	 *
	 * @param MenuBuilder The Slate menu receiving the panel commands.
	 */
	void PopulatePanelMenu(FMenuBuilder& MenuBuilder) const;

	// Restores the supplied default layout and saves it when persistence is enabled.
	void ResetLayout();

	/**
	 * Saves the layout, closes floating panels and releases the panel registrations.
	 * Call before closing the owning tab if the consumer retains the shell.
	 */
	void Shutdown();

private:
	/**
	 * Checks whether a registered panel can be opened in the current layout.
	 *
	 * @param PanelId The descriptor ID to check.
	 * @return True when the workspace is ready and the native manager allows the panel.
	 */
	bool CanOpenPanel(FName PanelId) const;

	/**
	 * Restores the selected layout and resolves the initial authoring surface.
	 *
	 * @param bLoadSavedLayout Whether to load a saved layout before trying the default.
	 */
	void RestoreLayout(bool bLoadSavedLayout);

	// Detaches current widgets and releases their native docking areas.
	void ReleaseDockAreas();

	/**
	 * Locates the descriptor for a supplied panel ID.
	 *
	 * @param PanelId The panel ID to look up.
	 * @return The descriptor when it was supplied by this workspace.
	 */
	const FGorgeousEditorToolkitPanel* FindDescriptor(FName PanelId) const;

	/**
	 * Builds a tab stack from every panel descriptor in its supplied order.
	 *
	 * @param LayoutName The native layout name to use for this stack.
	 * @return A layout with an embedded primary area.
	 */
	TSharedRef<FTabManager::FLayout> MakeStackLayout(FName LayoutName) const;

	/**
	 * Resolves an open authoring panel that is in the foreground of its stack.
	 *
	 * @param bPreferActivePanel Whether to prefer the native active tab among this workspace's panels.
	 * @return An authoring panel ID, or NAME_None when none is available.
	 */
	FName FindForegroundSurface(bool bPreferActivePanel = false) const;

	/**
	 * Publishes a panel to the context when it drives the active surface.
	 *
	 * @param PanelId The descriptor ID of the newly active panel.
	 */
	void SetActiveFromPanel(FName PanelId) const;

	/**
	 * Refreshes the active surface after the native tab manager has closed a panel.
	 *
	 * @param ClosedPanelId The descriptor ID whose dock was closed.
	 */
	void RefreshSurfaceAfterClose(FName ClosedPanelId) const;
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only


	//<============================--- Callbacks ---============================>
	#pragma region Callbacks
private:
	/**
	 * Builds a native dock tab with the registered panel factory.
	 *
	 * @param SpawnArgs Native spawner arguments.
	 * @param PanelId The ID bound to this spawner.
	 * @return A dock tab for the registered panel.
	 */
	TSharedRef<SDockTab> SpawnPanel(const FSpawnTabArgs& SpawnArgs, FName PanelId);

	/**
	 * Provides the tab manager with a live dock to reuse for an invocation.
	 *
	 * @param TabId The native ID to find in the current docking tree.
	 * @return The live dock tab, or null to let the manager spawn the panel again.
	 */
	TSharedPtr<SDockTab> FindLiveTabForReuse(const FTabId& TabId) const;

	/**
	 * Routes an explicit tab click to the context when the tab drives it.
	 *
	 * @param Tab The native tab being activated.
	 * @param Cause The reason the tab was activated.
	 */
	void HandlePanelActivated(TSharedRef<SDockTab> Tab, ETabActivationCause Cause);

	/**
	 * Schedules a context refresh when a closing tab owns the active surface.
	 *
	 * @param Tab The native tab that is about to leave its stack.
	 */
	void HandlePanelClosed(TSharedRef<SDockTab> Tab);

	/**
	 * Identifies focus entering one of this workspace's docked or floated panels.
	 *
	 * @param FocusEvent The Slate focus change event.
	 * @param OldFocusPath The path to the previously focused widget.
	 * @param OldFocusedWidget The previously focused widget.
	 * @param NewFocusPath The path to the newly focused widget.
	 * @param NewFocusedWidget The newly focused widget.
	 */
	void HandleFocusChanging(const FFocusEvent& FocusEvent, const FWeakWidgetPath& OldFocusPath,
		const TSharedPtr<SWidget>& OldFocusedWidget, const FWidgetPath& NewFocusPath,
		const TSharedPtr<SWidget>& NewFocusedWidget);
	//<------------------------------------------------------------------------->
	#pragma endregion Callbacks


	//<============================--- Variables ---============================>
	#pragma region Variables
private:
	// Stores the panel factories and their initial fallback order.
	TArray<FGorgeousEditorToolkitPanel> Panels;

	// Returns a fresh layout for default initialization and layout resets.
	TFunction<TSharedRef<FTabManager::FLayout>()> MakeDefaultLayout;

	// Stores the optional config file used for layout persistence.
	FString LayoutConfig;

	// Owns the native dock manager associated with the outer tab.
	TSharedPtr<FTabManager> TabManager;

	// Mounts the native primary area without retaining the owning major tab.
	TSharedPtr<SBox> DockHost;

	// The native parent supplied by the consumer, when one is already known.
	TWeakPtr<SWindow> ParentWindow;

	// The editor context observed by authoring commands and auxiliary panels.
	TSharedPtr<FGorgeousEditorToolkitContext> Context;

	// Subscription used to detect focus in authoring panel content.
	FDelegateHandle FocusChangingHandle;

	// Suppresses activation while the native docking tree is being replaced.
	bool bUpdatingLayout = false;
	//<------------------------------------------------------------------------->
	#pragma endregion Variables
};