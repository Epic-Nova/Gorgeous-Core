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
#include "EditorToolkit/GorgeousEditorToolkit.h"
#include "Framework/Application/SlateApplication.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/AppStyle.h"
#include "Styling/CoreStyle.h"
#include "DetailWidgetRow.h"
#include "DetailTreeNode.h"
#include "IDetailsView.h"
#include "IDetailChildrenBuilder.h"
#include "IPropertyTypeCustomization.h"
#include "NumericPropertyParams.h"
#include "PropertyEditorModule.h"
#include "PropertyHandle.h"
#include "ScopedTransaction.h"
#include "Widgets/Input/SNumericEntryBox.h"
#include "Widgets/Input/NumericUnitTypeInterface.inl"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/SWindow.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Views/STableViewBase.h"
#include "Widgets/Views/STreeView.h"
#include "Types/SlateAttributeMetaData.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScrollBar.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Text/STextBlock.h"
//<-------------------------------------------------------------------------->

namespace
{
	const FSpinBoxStyle& SpinBox()
	{
		static const FSpinBoxStyle Style = []
		{
			FSpinBoxStyle Value = FAppStyle::Get().GetWidgetStyle<FSpinBoxStyle>("NumericEntrySpinBox");
			Value.SetBackgroundBrush(FGorgeousEditorToolkitStyle::GetEditableTextBoxStyle().BackgroundImageNormal)
				.SetHoveredBackgroundBrush(FGorgeousEditorToolkitStyle::GetEditableTextBoxStyle().BackgroundImageHovered)
				.SetActiveBackgroundBrush(FGorgeousEditorToolkitStyle::GetEditableTextBoxStyle().BackgroundImageFocused)
				.SetInactiveFillBrush(FSlateRoundedBoxBrush(FGorgeousEditorToolkitStyle::GetAccent().CopyWithNewOpacity(.14f), 4.f))
				.SetHoveredFillBrush(FSlateRoundedBoxBrush(FGorgeousEditorToolkitStyle::GetAccent().CopyWithNewOpacity(.22f), 4.f))
				.SetActiveFillBrush(FSlateRoundedBoxBrush(FGorgeousEditorToolkitStyle::GetAccent().CopyWithNewOpacity(.30f), 4.f))
				.SetForegroundColor(FGorgeousEditorToolkitStyle::GetText())
				.SetTextPadding(FMargin(10,7));
			Value.ArrowsImage.TintColor = FGorgeousEditorToolkitStyle::GetMuted();
			return Value;
		}();
		return Style;
	}

	const FSliderStyle& Slider()
	{
		static const FSliderStyle Style = []
		{
			FSliderStyle Value = FAppStyle::Get().GetWidgetStyle<FSliderStyle>("Slider");
			Value.SetNormalBarImage(FSlateRoundedBoxBrush(FGorgeousEditorToolkitStyle::GetElevated(), 2.f))
				.SetHoveredBarImage(FSlateRoundedBoxBrush(FGorgeousEditorToolkitStyle::GetAccent().CopyWithNewOpacity(.28f), 2.f))
				.SetDisabledBarImage(FSlateRoundedBoxBrush(FGorgeousEditorToolkitStyle::GetSurface(), 2.f))
				.SetNormalThumbImage(FSlateRoundedBoxBrush(FGorgeousEditorToolkitStyle::GetAccent(), 5.f, FVector2D(10, 18)))
				.SetHoveredThumbImage(FSlateRoundedBoxBrush(FLinearColor(.35f, 1.f, .85f), 5.f, FVector2D(10, 18)))
				.SetDisabledThumbImage(FSlateRoundedBoxBrush(FGorgeousEditorToolkitStyle::GetMuted().CopyWithNewOpacity(.45f), 5.f, FVector2D(10, 18)))
				.SetBarThickness(4.f);
			return Value;
		}();
		return Style;
	}

	const FSlateBrush& SurfaceListBrush()
	{
		static const FSlateRoundedBoxBrush Brush(FGorgeousEditorToolkitStyle::GetSurface(), 4.f);
		return Brush;
	}

	const FEditableTextBoxStyle& DetailsTextBox()
	{
		static const FEditableTextBoxStyle Style = FEditableTextBoxStyle(FGorgeousEditorToolkitStyle::GetEditableTextBoxStyle()).SetPadding(FMargin(7, 4));
		return Style;
	}

	const FButtonStyle& DetailsButton()
	{
		static const FButtonStyle Style = FButtonStyle(FGorgeousEditorToolkitStyle::GetButtonStyle())
			.SetNormalForeground(FGorgeousEditorToolkitStyle::GetText()).SetHoveredForeground(FGorgeousEditorToolkitStyle::GetText()).SetPressedForeground(FGorgeousEditorToolkitStyle::GetAccent())
			.SetNormalPadding(FMargin(6, 3)).SetPressedPadding(FMargin(6, 3));
		return Style;
	}

	const FEditableTextBoxStyle& SearchField()
	{
		static const FEditableTextBoxStyle Style = FEditableTextBoxStyle(FGorgeousEditorToolkitStyle::GetEditableTextBoxStyle()).SetPadding(FMargin(6,5));
		return Style;
	}

	// Native numeric widgets cache their brushes at construction. A per-view scalar
	// customization supplies those brushes without changing the editor-wide style.
	class FNumericPropertyIdentifier final : public IPropertyTypeIdentifier
	{
	public:
		virtual bool IsPropertyTypeCustomized(const IPropertyHandle& Handle) const override
		{
			const FNumericProperty* Property = CastField<FNumericProperty>(Handle.GetProperty());
			return Property && !Property->IsEnum() && !Handle.HasMetaData(TEXT("Bitmask"));
		}
	};

	template<typename NumericType>
	struct TInspectorNumericState
	{
		explicit TInspectorNumericState(TSharedRef<IPropertyHandle> InHandle) : Handle(InHandle) {}

		TOptional<NumericType> GetValue() const
		{
			NumericType Value{};
			return Handle->IsValidHandle() && Handle->GetProperty()
				&& Handle->GetValue(Value) == FPropertyAccess::Success ? TOptional<NumericType>(Value) : TOptional<NumericType>();
		}

		bool CanEdit() const
		{
			return Handle->IsValidHandle() && Handle->GetProperty() && !Handle->IsEditConst();
		}

		void BeginSlider()
		{
			if (bSliding || !CanEdit()) return;
			bSliding = true;
			Transaction = MakeUnique<FScopedTransaction>(TEXT("GorgeousEditorToolkit"),
				FText::Format(NSLOCTEXT("GorgeousEditorToolkit", "EditNumeric", "Edit {0}"), Handle->GetPropertyDisplayName()), nullptr);
			TArray<UObject*> OuterObjects;
			Handle->GetOuterObjects(OuterObjects);
			for (UObject* Object : OuterObjects) if (Object) Object->Modify();
		}

		void ChangeValue(NumericType Value)
		{
			if (!bSliding || !CanEdit() || GetValue() == TOptional<NumericType>(Value)) return;
			Handle->SetValue(Value, EPropertyValueSetFlags::InteractiveChange | EPropertyValueSetFlags::NotTransactable);
			TypeInterface->SetupFixedDisplay(Value);
		}

		void CommitValue(NumericType Value)
		{
			if (bSliding || !CanEdit()) return;
			if (GetValue() != TOptional<NumericType>(Value)) Handle->SetValue(Value);
			TypeInterface->SetupFixedDisplay(Value);
		}

		void EndSlider(NumericType Value)
		{
			if (!bSliding) return;
			bSliding = false;
			// Finalize the property notification while keeping ownership of our one
			// transaction. SetValue(DefaultFlags) can otherwise end that transaction.
			if (CanEdit()) Handle->SetValue(Value, EPropertyValueSetFlags::NotTransactable);
			Transaction.Reset();
			TypeInterface->SetupFixedDisplay(Value);
		}

		TSharedRef<IPropertyHandle> Handle;
		TSharedPtr<TNumericUnitTypeInterface<NumericType>> TypeInterface;
		TUniquePtr<FScopedTransaction> Transaction;
		bool bSliding = false;
	};

	template<typename NumericType>
	TSharedRef<SWidget> MakeNumericEditor(TSharedRef<IPropertyHandle> Handle, bool bComponentLabel = false)
	{
		const auto State = MakeShared<TInspectorNumericState<NumericType>>(Handle);
		using FMetaDataGetter = typename TNumericPropertyParams<NumericType>::FMetaDataGetter;
		const auto MetaData = FMetaDataGetter::CreateLambda([Handle](FName Key)
		{
			const FString* Instance = Handle->GetInstanceMetaData(Key);
			return Instance ? *Instance : Handle->GetMetaData(Key);
		});
		const TNumericPropertyParams<NumericType> Params(Handle->GetProperty(), MetaData);
		const auto ForcedUnits = FUnitConversion::UnitFromString(*MetaData.Execute(TEXT("ForceUnits")));
		auto Units = ForcedUnits;
		if (!Units.IsSet() && FUnitConversion::Settings().ShouldDisplayUnits())
			Units = FUnitConversion::UnitFromString(*MetaData.Execute(TEXT("Units")));
		State->TypeInterface = MakeShared<TNumericUnitTypeInterface<NumericType>>(Units.Get(EUnit::Unspecified));
		if (ForcedUnits.IsSet()) State->TypeInterface->FixedDisplayUnits = ForcedUnits.GetValue();
		else if (const auto Value = State->GetValue(); Value.IsSet()) State->TypeInterface->SetupFixedDisplay(Value.GetValue());
		int32 MaxFractionalDigits = 0;
		if (LexTryParseString(MaxFractionalDigits, *MetaData.Execute(TEXT("MaxFractionalDigits"))) && MaxFractionalDigits > 0)
			State->TypeInterface->SetMaxFractionalDigits(MaxFractionalDigits);

		const bool bAllowSpin = Handle->GetNumPerObjectValues() == 1 && !Handle->GetBoolMetaData(TEXT("NoSpinbox"));
		return
			SNew(SNumericEntryBox<NumericType>)
			.Tag(FName(*FString::Printf(TEXT("GorgeousToolkit.Numeric.%s"), *Handle->GetProperty()->GetName())))
			.EditableTextBoxStyle(&DetailsTextBox()).SpinBoxStyle(&SpinBox())
			.BorderForegroundColor(FGorgeousEditorToolkitStyle::GetText())
			.Font(IPropertyTypeCustomizationUtils::GetRegularFont())
			.IsEnabled_Lambda([State] { return State->CanEdit(); })
			.Value_Lambda([State] { return State->GetValue(); })
			.AllowSpin(bAllowSpin).AllowWheel(bAllowSpin)
			.MinValue(Params.MinValue).MaxValue(Params.MaxValue)
			.MinSliderValue(Params.MinSliderValue).MaxSliderValue(Params.MaxSliderValue)
			.Delta(Params.Delta).SliderExponent(Params.SliderExponent)
			.LinearDeltaSensitivity(Params.GetLinearDeltaSensitivityAttribute()).WheelStep(Params.WheelStep)
			.UndeterminedString(NSLOCTEXT("GorgeousEditorToolkit", "MultipleNumericValues", "Multiple Values"))
			.OnValueChanged_Lambda([State](NumericType Value) { State->ChangeValue(Value); })
			.OnValueCommitted_Lambda([State](NumericType Value, ETextCommit::Type) { State->CommitValue(Value); })
			.OnBeginSliderMovement_Lambda([State] { State->BeginSlider(); })
			.OnEndSliderMovement_Lambda([State](NumericType Value) { State->EndSlider(Value); })
			.TypeInterface(State->TypeInterface)
			.LabelPadding(FMargin(3.f, 0.f))
			.Label()
			[
				SNew(STextBlock).Text(Handle->GetPropertyDisplayName()).ColorAndOpacity(FGorgeousEditorToolkitStyle::GetMuted())
				.Font(IPropertyTypeCustomizationUtils::GetRegularFont())
				.Visibility(bComponentLabel ? EVisibility::Visible : EVisibility::Collapsed)
			];
	}

	template<typename NumericType>
	class TInspectorNumericProperty final : public IPropertyTypeCustomization
	{
	public:
		static TSharedRef<IPropertyTypeCustomization> MakeInstance() { return MakeShared<TInspectorNumericProperty>(); }
		virtual void CustomizeHeader(TSharedRef<IPropertyHandle> Handle, FDetailWidgetRow& Row, IPropertyTypeCustomizationUtils&) override
		{
			Row.NameContent()[Handle->CreatePropertyNameWidget()];
			Row.ValueContent().MinDesiredWidth(110.f).MaxDesiredWidth(240.f)[MakeNumericEditor<NumericType>(Handle)];
		}
		virtual void CustomizeChildren(TSharedRef<IPropertyHandle>, IDetailChildrenBuilder&, IPropertyTypeCustomizationUtils&) override {}
	};

	// These two native struct customizations construct numeric children directly,
	// bypassing primitive property callbacks. Keep their component fields local too.
	class FInspectorNumericStruct final : public IPropertyTypeCustomization
	{
	public:
		static TSharedRef<IPropertyTypeCustomization> MakeInstance() { return MakeShared<FInspectorNumericStruct>(); }
		virtual void CustomizeHeader(TSharedRef<IPropertyHandle> Handle, FDetailWidgetRow& Row, IPropertyTypeCustomizationUtils&) override
		{
			Children.Reset();
			uint32 Count = 0;
			Handle->GetNumChildren(Count);
			const auto Components = SNew(SHorizontalBox);
			for (uint32 Index = 0; Index < Count; ++Index)
			{
				const auto Child = Handle->GetChildHandle(Index);
				if (!Child.IsValid() || !Child->GetProperty()) continue;
				// UIMin/Max and units generally live on the containing vector/margin.
				// Instance metadata belongs to this handle/view, never to global UProperty metadata.
				static const FName Keys[] = { TEXT("UIMin"), TEXT("UIMax"), TEXT("ClampMin"), TEXT("ClampMax"),
					TEXT("Delta"), TEXT("SliderExponent"), TEXT("LinearDeltaSensitivity"), TEXT("WheelStep"),
					TEXT("ForceUnits"), TEXT("Units"), TEXT("MaxFractionalDigits"), TEXT("NoSpinbox") };
				for (FName Key : Keys)
				{
					if (Child->GetInstanceMetaData(Key) || Child->HasMetaData(Key)) continue;
					const FString* Instance = Handle->GetInstanceMetaData(Key);
					if (Instance || Handle->HasMetaData(Key))
						Child->SetInstanceMetaData(Key, Instance ? *Instance : Handle->GetMetaData(Key));
				}
				if (Handle->GetBoolMetaData(TEXT("UVSpace")))
				{
					Child->SetInstanceMetaData(TEXT("ClampMin"), TEXT("0"));
					Child->SetInstanceMetaData(TEXT("ClampMax"), TEXT("1"));
				}
				Children.Add(Child.ToSharedRef());
				TSharedPtr<SWidget> Input;
				if (Child->GetProperty()->IsA<FDoubleProperty>()) Input = MakeNumericEditor<double>(Child.ToSharedRef(), true);
				else Input = MakeNumericEditor<float>(Child.ToSharedRef(), true);
				Components->AddSlot().FillWidth(1.f).Padding(Index == 0 ? 0.f : 3.f, 0.f)[Input.ToSharedRef()];
			}
			Row.NameContent()[Handle->CreatePropertyNameWidget()];
			Row.ValueContent().MinDesiredWidth(180.f).MaxDesiredWidth(440.f)[Components];
		}
		virtual void CustomizeChildren(TSharedRef<IPropertyHandle>, IDetailChildrenBuilder& Builder, IPropertyTypeCustomizationUtils&) override
		{
			for (const auto& Child : Children) Builder.AddProperty(Child);
		}
	private:
		TArray<TSharedRef<IPropertyHandle>> Children;
	};

	template<typename NumericType, typename PropertyType>
	void RegisterNumericDetails(IDetailsView& Details, const TSharedRef<IPropertyTypeIdentifier>& Identifier)
	{
		Details.RegisterInstancedCustomPropertyTypeLayout(PropertyType::StaticClass()->GetFName(),
			FOnGetPropertyTypeCustomizationInstance::CreateStatic(&TInspectorNumericProperty<NumericType>::MakeInstance), Identifier);
	}

	void StyleBorder(SBorder& Border)
	{
		static const FSlateRoundedBoxBrush Header(FGorgeousEditorToolkitStyle::GetElevated(), 5.f);
		static const FSlateRoundedBoxBrush Row(FGorgeousEditorToolkitStyle::GetSurface(), 0.f);
		static const FSlateRoundedBoxBrush Separator(FGorgeousEditorToolkitStyle::GetElevated(), 0.f);
		static const FSlateRoundedBoxBrush Highlight(FGorgeousEditorToolkitStyle::GetAccent().CopyWithNewOpacity(.12f), 3.f);

		// At entry initialization the row is registered, but its bound category brush may
		// not have been evaluated by Slate yet. Resolve it before its first draw.
		FSlateAttributeMetaData::UpdateAllAttributes(Border, FSlateAttributeMetaData::EInvalidationPermission::DelayInvalidation);
		const FSlateBrush* Existing = Border.GetBorderImage();
		const auto Matches = [Existing](const TCHAR* Name) { return Existing == FAppStyle::Get().GetBrush(Name); };
		const FSlateBrush* Replacement = nullptr;
		// The native scrollbar's track retains the brush supplied when PropertyEditor constructed it.
		const auto& NativeScroll = FAppStyle::Get().GetWidgetStyle<FScrollBarStyle>("ScrollBar");
		if (Existing == &NativeScroll.HorizontalBackgroundImage) Replacement = &FGorgeousEditorToolkitStyle::GetScrollBarStyle().HorizontalBackgroundImage;
		else if (Existing == &NativeScroll.VerticalBackgroundImage) Replacement = &FGorgeousEditorToolkitStyle::GetScrollBarStyle().VerticalBackgroundImage;
		else if (Matches(TEXT("DetailsView.CategoryTop")) || Matches(TEXT("DetailsView.CollapsedCategory"))
			|| Matches(TEXT("DetailsView.CardHeaderRounded")) || Matches(TEXT("DetailsView.CardHeaderTopRounded"))
			|| Matches(TEXT("DetailsView.CardHeaderRightSideRounded")) || Matches(TEXT("DetailsView.CardHeaderTopRightSideRounded")))
			Replacement = &Header;
		else if (Matches(TEXT("DetailsView.CategoryMiddle")) || Matches(TEXT("DetailsView.CategoryBottom")))
			Replacement = &Row;
		else if (Matches(TEXT("DetailsView.GridLine")))
			Replacement = &Separator;
		else if (Matches(TEXT("DetailsView.Highlight")))
			Replacement = &Highlight;
		if (Replacement)
		{
			Border.SetBorderImage(Replacement);
			Border.SetBorderBackgroundColor(FLinearColor::White);
		}
	}

	// PropertyEditor creates new rows when categories expand or edit conditions change.
	// Restyle only new widgets, retaining weak references so discarded rows can be freed.
	class SGorgeousInspectorSurface final : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SGorgeousInspectorSurface) {}
			SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_END_ARGS()

		void Construct(const FArguments& Args)
		{
			bHasCustomPrepass = true;
			SetTag(TEXT("GorgeousToolkit.Details"));
			SetForegroundColor(FGorgeousEditorToolkitStyle::GetText());
			ChildSlot
			[SNew(SBorder).BorderImage_Lambda([this]() -> const FSlateBrush*
			{
				static const FSlateRoundedBoxBrush Normal(FGorgeousEditorToolkitStyle::GetSurface(), 6.f, FGorgeousEditorToolkitStyle::GetElevated(), 1.f);
				static const FSlateRoundedBoxBrush Focused(FGorgeousEditorToolkitStyle::GetSurface(), 6.f, FGorgeousEditorToolkitStyle::GetAccent().CopyWithNewOpacity(.65f), 1.f);
				return HasFocusedDescendants() ? &Focused : &Normal;
			}).Padding(2)
				[Args._Content.Widget]];
			StyleWidgets(ChildSlot.GetWidget());
		}

		virtual void Tick(const FGeometry& Geometry, double CurrentTime, float DeltaTime) override
		{
			SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
			// A menu can live in its own window, outside this surface's layout pass.
			for (int32 Index = PropertyCombos.Num() - 1; Index >= 0; --Index)
			{
				if (const auto Combo = PropertyCombos[Index].Pin())
				{
					if (const auto Popup = Combo->GetMenuWindow())
					{
						const auto Anchor = StaticCastSharedRef<SWidget>(Combo.ToSharedRef());
						FChildren* Children = Anchor->GetChildren();
						if (Children->Num() > 1 && Children->GetChildAt(1) != SNullWidget::NullWidget)
							StyleWidgets(Children->GetChildAt(1), false, false, true, true);
						else if (Popup != FSlateApplication::Get().FindWidgetWindow(Anchor))
							StyleWidgets(Popup->GetContent(), false, false, true, true);
					}
				}
				else { PropertyCombos.RemoveAtSwap(Index); }
			}
			if (CurrentTime >= NextPruneTime)
			{
				for (auto It = StyledWidgets.CreateIterator(); It; ++It)
					if (!It.Value().IsValid()) It.RemoveCurrent();
				NextPruneTime = CurrentTime + 1.;
			}
		}

	private:
		virtual bool CustomPrepass(float LayoutScaleMultiplier) override
		{
			// Discover replacement views and lazy content as part of their first layout.
			StyleWidgets(ChildSlot.GetWidget(), false, false, false, true);
			return true;
		}

		void StyleWidgets(const TSharedRef<SWidget>& Widget, bool bInSearch = false, bool bComboTrigger = false, bool bEnumOptions = false, bool bDirtyOnly = false)
		{
			if (Widget->GetType() == TEXT("SGorgeousInspectorSurface")) return;
			const FName Type = Widget->GetType();
			bInSearch |= Type == TEXT("SSearchBox");
			const auto* Existing = StyledWidgets.Find(&Widget.Get());
			if (bDirtyOnly && Existing && Existing->Pin() == Widget && !Widget->NeedsPrepass()) return;
			if (!Existing || Existing->Pin() != Widget)
			{
				StyledWidgets.Add(&Widget.Get(), Widget);
				if (Type == TEXT("SSearchBox"))
					StaticCastSharedRef<SSearchBox>(Widget)->SetStyle(&SearchField());
				else if (bInSearch && Type == TEXT("SImage"))
					StaticCastSharedRef<SImage>(Widget)->SetColorAndOpacity(FGorgeousEditorToolkitStyle::GetAccent());
				else if (bInSearch && Type == TEXT("SButton"))
				{
					static const FButtonStyle SearchAction = FButtonStyle(DetailsButton())
						.SetNormal(*FCoreStyle::Get().GetBrush("NoBrush"))
						.SetHovered(FSlateRoundedBoxBrush(FGorgeousEditorToolkitStyle::GetAccent().CopyWithNewOpacity(.15f), 3.f))
						.SetPressed(FSlateRoundedBoxBrush(FGorgeousEditorToolkitStyle::GetAccent().CopyWithNewOpacity(.28f), 3.f))
						.SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
					StaticCastSharedRef<SButton>(Widget)->SetButtonStyle(&SearchAction);
				}
				else if (Type == TEXT("SEditableTextBox"))
					StaticCastSharedRef<SEditableTextBox>(Widget)->SetStyle(&DetailsTextBox());
				else if (Type == TEXT("SMultiLineEditableTextBox"))
					StaticCastSharedRef<SMultiLineEditableTextBox>(Widget)->SetStyle(&DetailsTextBox());
				else if (Type == TEXT("SCheckBox"))
					StaticCastSharedRef<SCheckBox>(Widget)->SetStyle(&FGorgeousEditorToolkitStyle::GetCheckBoxStyle());
				else if (Type == TEXT("SButton") && bComboTrigger)
					StaticCastSharedRef<SButton>(Widget)->SetButtonStyle(&FGorgeousEditorToolkitStyle::GetComboButtonStyle().ButtonStyle);
				else if (Type == TEXT("SButton"))
				{
					const auto Button = StaticCastSharedRef<SButton>(Widget);
					// PropertyEditor places its array icons in fixed 22 x 22 buttons.
					static const FButtonStyle IconButton = FButtonStyle(DetailsButton())
						.SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
					const TSharedPtr<SWidget> Parent = Widget->GetParentWidget();
					const bool bCombo = Parent && Parent->GetTypeAsString().Contains(TEXT("Combo"));
					const bool bIconOnly = Button->GetContent()->GetType() == TEXT("SImage");
					const FButtonStyle& ButtonStyle = bCombo ? FGorgeousEditorToolkitStyle::GetComboButtonStyle().ButtonStyle
						: (bIconOnly ? IconButton : DetailsButton());
					Button->SetButtonStyle(&ButtonStyle);
				}
				else if (Type == TEXT("SSlider"))
					StaticCastSharedRef<SSlider>(Widget)->SetStyle(&Slider());
				else if (Type == TEXT("SScrollBar"))
					StaticCastSharedRef<SScrollBar>(Widget)->SetStyle(&FGorgeousEditorToolkitStyle::GetScrollBarStyle());
				else if (Type == TEXT("SDetailTree"))
				{
					using FDetailsTree = STreeView<TSharedRef<FDetailTreeNode>>;
					const auto Tree = StaticCastSharedRef<FDetailsTree>(Widget);
					Tree->SetBackgroundBrush(&SurfaceListBrush());
					// PropertyEditor owns row creation and release. This hook runs after each row
					// has a valid item association, before it joins the tree or draws.
					Tree->SetOnEntryInitialized(FDetailsTree::FOnEntryInitialized::CreateSPLambda(this,
						[this](TSharedRef<FDetailTreeNode>, const TSharedRef<ITableRow>& Row) { StyleWidgets(Row->AsWidget()); }));
				}
				else if (Type == TEXT("SDetailRowIndent"))
				{
					// This engine leaf directly paints CategoryMiddle and ArrayDropShadow.
					// Hidden reserves its measured nesting width and lets the styled row behind
					// it paint the gutter. The adjacent expander keeps its original hit area.
					Widget->SetVisibility(EVisibility::Hidden);
				}
				else if (Type == TEXT("SPropertyComboBox"))
					PropertyCombos.Add(StaticCastSharedRef<SMenuAnchor>(Widget));
				else if (bEnumOptions && Type == TEXT("SComboListType"))
				{
					using FEnumList = SListView<TSharedPtr<FString>>;
					StaticCastSharedRef<FEnumList>(Widget)->SetOnEntryInitialized(FEnumList::FOnEntryInitialized::CreateSPLambda(this,
						[this](TSharedPtr<FString>, const TSharedRef<ITableRow>& Row) { StyleWidgets(Row->AsWidget(), false, false, true); }));
				}
				else if (bEnumOptions && Widget->GetTypeAsString().StartsWith(TEXT("SComboRow")))
				{
					// PropertyEditor's searchable enum combo builds SComboRow<TSharedPtr<FString>> options.
					const auto Row = StaticCastSharedRef<SComboRow<TSharedPtr<FString>>>(Widget);
					const TWeakPtr<SComboRow<TSharedPtr<FString>>> WeakRow = Row;
					Row->SetBorderImage(TAttribute<const FSlateBrush*>::CreateLambda([WeakRow]()
					{
						const auto Item = WeakRow.Pin();
						const auto& Style = FGorgeousEditorToolkitStyle::GetComboRowStyle();
						if (Item && Item->IsItemSelected()) return &Style.ActiveBrush;
						return Item && Item->IsHovered() ? &Style.EvenRowBackgroundHoveredBrush : &Style.EvenRowBackgroundBrush;
					}));
				}
				else if (Type == TEXT("SBorder"))
					StyleBorder(StaticCastSharedRef<SBorder>(Widget).Get());
				else if (Type == TEXT("STextBlock"))
				{
					const auto Text = StaticCastSharedRef<STextBlock>(Widget);
					Text->SetHighlightColor(FGorgeousEditorToolkitStyle::GetAccent().CopyWithNewOpacity(.25f));
				}
			}

			if (Widget->GetVisibility() == EVisibility::Collapsed) return;
			const bool bPropertyCombo = Type == TEXT("SPropertyComboBox");
			FChildren* Children = Widget->GetChildren();
			for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
				StyleWidgets(Children->GetChildAt(Index), bInSearch, Type == TEXT("SComboButton") || bPropertyCombo,
					bEnumOptions || (bPropertyCombo && Index > 0), bDirtyOnly);
		}

		TMap<const SWidget*, TWeakPtr<SWidget>> StyledWidgets;
		TArray<TWeakPtr<SMenuAnchor>> PropertyCombos;
		double NextPruneTime = 0.;
	};
}

void FGorgeousEditorToolkitInspector::ConfigureNumericDetails(IDetailsView& Details)
{
	const TSharedRef<IPropertyTypeIdentifier> Identifier = MakeShared<FNumericPropertyIdentifier>();
	RegisterNumericDetails<float, FFloatProperty>(Details, Identifier);
	RegisterNumericDetails<double, FDoubleProperty>(Details, Identifier);
	RegisterNumericDetails<int8, FInt8Property>(Details, Identifier);
	RegisterNumericDetails<int16, FInt16Property>(Details, Identifier);
	RegisterNumericDetails<int32, FIntProperty>(Details, Identifier);
	RegisterNumericDetails<int64, FInt64Property>(Details, Identifier);
	RegisterNumericDetails<uint8, FByteProperty>(Details, Identifier);
	RegisterNumericDetails<uint16, FUInt16Property>(Details, Identifier);
	RegisterNumericDetails<uint32, FUInt32Property>(Details, Identifier);
	RegisterNumericDetails<uint64, FUInt64Property>(Details, Identifier);
	Details.RegisterInstancedCustomPropertyTypeLayout(TEXT("Vector2D"),
		FOnGetPropertyTypeCustomizationInstance::CreateStatic(&FInspectorNumericStruct::MakeInstance));
	Details.RegisterInstancedCustomPropertyTypeLayout(TEXT("Margin"),
		FOnGetPropertyTypeCustomizationInstance::CreateStatic(&FInspectorNumericStruct::MakeInstance));
}

TSharedRef<SWidget> FGorgeousEditorToolkitInspector::WrapDetails(const TSharedRef<SWidget>& Details)
{
	return SNew(SGorgeousInspectorSurface)[Details];
}
