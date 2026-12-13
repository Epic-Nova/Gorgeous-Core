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
#include "CoreMinimal.h"
#include "Layout/Margin.h"
//<-------------------------------------------------------------------------->

//<===========--- Forward Declarations ---===========>
class SWidget;
class SWindow;
struct FButtonStyle;
struct FCheckBoxStyle;
struct FComboBoxStyle;
struct FTableRowStyle;
struct FComboButtonStyle;
struct FDockTabStyle;
struct FEditableTextBoxStyle;
struct FScrollBarStyle;
struct FSlateBrush;
struct FSplitterStyle;
//<-------------------------------------------------->

/** Supplies optional widgets for a workspace built around a live preview. */
struct FGorgeousEditorToolkitWorkspace
{
	//<============================--- Variables ---============================>
	#pragma region Variables

	// Editing commands displayed above the workspace.
	TSharedPtr<SWidget> Toolbar;

	// Editable elements displayed to the left of the preview.
	TSharedPtr<SWidget> Library;

	// Properties or editing controls displayed to the right of the preview.
	TSharedPtr<SWidget> Inspector;

	// Playback, status, or navigation controls displayed below the workspace.
	TSharedPtr<SWidget> Footer;
	//<------------------------------------------------------------------------->
	#pragma endregion Variables
};

/** Exposes the palette and widget styles shared by Gorgeous editor surfaces. */
class GORGEOUSCOREEDITOR_API FGorgeousEditorToolkitStyle
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:

	/**
	 * Gets the workspace background color.
	 * @return The studio background color.
	 */
	static const FLinearColor& GetBackground();

	/**
	 * Gets the main panel color.
	 * @return The studio panel color.
	 */
	static const FLinearColor& GetSurface();

	/**
	 * Gets the color for raised controls and cards.
	 * @return The elevated surface color.
	 */
	static const FLinearColor& GetElevated();

	/**
	 * Gets the primary text color.
	 * @return The foreground color for readable content.
	 */
	static const FLinearColor& GetText();

	/**
	 * Gets the secondary text color.
	 * @return The muted foreground color for supporting information.
	 */
	static const FLinearColor& GetMuted();

	/**
	 * Gets the active control color.
	 * @return The studio teal accent.
	 */
	static const FLinearColor& GetAccent();

	/**
	 * Gets the secondary accent color.
	 * @return The studio violet accent.
	 */
	static const FLinearColor& GetViolet();

	/**
	 * Gets the tintable rounded card brush.
	 * @return The brush for grouped or inset controls.
	 */
	static const FSlateBrush& GetCardBrush();

	/**
	 * Gets the command button style.
	 * @return A Slate button style with the studio interaction colors.
	 */
	static const FButtonStyle& GetButtonStyle();

	/**
	 * Gets the toolkit scrollbar track and normal, hovered and dragged thumb brushes.
	 * @return The studio scrollbar style for scroll boxes and item views.
	 */
	static const FScrollBarStyle& GetScrollBarStyle();

	/**
	 * Gets the toolkit divider brushes for resizable panel layouts.
	 * @return The studio splitter style for idle and active handles.
	 */
	static const FSplitterStyle& GetSplitterStyle();

	/**
	 * Gets the toolkit tab header, tab well and content brushes used by native dock stacks.
	 * @return The studio style for dock tabs owned by a Gorgeous workspace.
	 */
	static const FDockTabStyle& GetDockTabStyle();

	/** Width of the painted divider, in Slate units. */
	static constexpr float SplitterHandleSize = 5.f;

	/** Width of the interactive resize target, in Slate units. */
	static constexpr float SplitterHitSize = 10.f;

	/**
	 * Gets the selector style.
	 * @return A Slate combo button style for the trigger and its menu.
	 */
	static const FComboButtonStyle& GetComboButtonStyle();

	/**
	 * Gets the native option selector style.
	 * @return A Slate combo box style with the studio trigger and menu.
	 */
	static const FComboBoxStyle& GetComboBoxStyle();

	/** Styles a dropdown option in its normal, hovered, keyboard-focused and selected states. */
	static const FTableRowStyle& GetComboRowStyle();

	/**
	 * Gets the toolkit's default editable text field style.
	 * @return A Slate style with the studio field, text and focus colors.
	 */
	static const FEditableTextBoxStyle& GetEditableTextBoxStyle();

	/**
	 * Gets the toolkit's default checkbox style.
	 * @return A Slate style with the studio interaction colors and native check marks.
	 */
	static const FCheckBoxStyle& GetCheckBoxStyle();
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only
};

/** Builds reusable Slate layouts and windows for editor-only Gorgeous tools. */
class GORGEOUSCOREEDITOR_API FGorgeousEditorToolkit
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:

	/**
	 * Composes resizable panels around the supplied preview widget.
	 *
	 * @param Preview The live Slate widget that displays and responds to edits.
	 * @param Workspace Optional widgets supplied by the calling editor.
	 * @return The workspace widget, ready to embed in an existing tab or window.
	 */
	static TSharedRef<SWidget> MakeWorkspace(TSharedRef<SWidget> Preview, const FGorgeousEditorToolkitWorkspace& Workspace = {});

	/**
	 * Frames a Slate widget using the studio panel style.
	 *
	 * @param Content The widget to decorate.
	 * @param Padding The spacing between the widget and the frame.
	 * @return The styled panel that hosts the content.
	 */
	static TSharedRef<SWidget> WrapPanel(TSharedRef<SWidget> Content, FMargin Padding = FMargin(12.f));

	/**
	 * Opens a styled editor window on the Slate thread.
	 *
	 * @param Title The window title displayed in the title bar.
	 * @param Content The live editor or child panel content.
	 * @param ClientSize The initial size of the client area in Slate units.
	 * @param ParentWindow The optional native owner of the window.
	 * @return The registered Slate window.
	 */
	static TSharedRef<SWindow> OpenWindow(const FText& Title, TSharedRef<SWidget> Content,
		FVector2D ClientSize = FVector2D(1000.f, 650.f), TSharedPtr<SWindow> ParentWindow = nullptr);
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only
};