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
//<--------------------------=== Module Includes ===------------------------->
#include "EditorToolkit/GorgeousEditorToolkit.h"
//<--------------------------=== Engine Includes ===------------------------->
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/SCompoundWidget.h"
//<-------------------------------------------------------------------------->

// Adds the toolkit's default styling to a native Slate button.
class GORGEOUSCOREEDITOR_API SGorgeousEditorToolkitButton : public SButton
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:

	/**
	 * Builds the button with native Slate behavior and toolkit styling by default.
	 *
	 * @param InArgs Native button arguments, including any caller-provided style.
	 */
	void Construct(const FArguments& InArgs);
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only
};

// Adds the toolkit's default styling to a native Slate checkbox.
class GORGEOUSCOREEDITOR_API SGorgeousEditorToolkitCheckBox : public SCheckBox
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:

	/**
	 * Builds a checkbox that uses the toolkit style by default.
	 *
	 * @param InArgs Native checkbox arguments, including any caller-provided style.
	 */
	void Construct(const FArguments& InArgs);
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only
};

// Displays a native toggle for a view or mode with centered content.
class GORGEOUSCOREEDITOR_API SGorgeousEditorToolkitViewButton : public SCheckBox
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:

	/**
	 * Builds a view button with native toggle input and toolkit styling.
	 *
	 * @param InArgs Native checkbox arguments for the checked state, selection action and content.
	 */
	void Construct(const FArguments& InArgs);
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only
};

// Adds the toolkit's default styling to a native Slate text field.
class GORGEOUSCOREEDITOR_API SGorgeousEditorToolkitEditableTextBox : public SEditableTextBox
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:

	/**
	 * Builds an editable text box that uses the toolkit style by default.
	 *
	 * @param InArgs Native text box arguments, including any caller-provided style.
	 */
	void Construct(const FArguments& InArgs);
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only
};

// Frames independent editor content such as an inspector or compact tool panel.
class GORGEOUSCOREEDITOR_API SGorgeousEditorToolkitCard : public SCompoundWidget
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:

	SLATE_BEGIN_ARGS(SGorgeousEditorToolkitCard)
		: _Padding(8.f)
	{}
		SLATE_ATTRIBUTE(FText, Title)
		SLATE_ARGUMENT(FMargin, Padding)
		SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_END_ARGS()

	/**
	 * Frames the supplied content with an optional heading.
	 *
	 * @param InArgs The content, title and inner padding of the card.
	 */
	void Construct(const FArguments& InArgs);
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only
};

// Adds the toolkit's default styling to a native Slate combo box.
template <typename OptionType>
class SGorgeousEditorToolkitComboBox : public SComboBox<OptionType>
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:

	/**
	 * Builds the combo box with native options, selection, and toolkit styling by default.
	 *
	 * @param InArgs Native combo box arguments, including any caller-provided style.
	 */
	void Construct(const typename SComboBox<OptionType>::FArguments& InArgs)
	{
		typename SComboBox<OptionType>::FArguments Args = InArgs;
		if (Args._ComboBoxStyle == typename SComboBox<OptionType>::FArguments()._ComboBoxStyle)
		{
			Args.ComboBoxStyle(&FGorgeousEditorToolkitStyle::GetComboBoxStyle());
		}
		if (Args._ItemStyle == typename SComboBox<OptionType>::FArguments()._ItemStyle)
		{
			Args.ItemStyle(&FGorgeousEditorToolkitStyle::GetComboRowStyle());
		}
		SComboBox<OptionType>::Construct(Args);
	}
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only
};