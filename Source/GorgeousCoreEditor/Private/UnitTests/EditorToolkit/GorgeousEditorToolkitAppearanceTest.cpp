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
#if WITH_DEV_AUTOMATION_TESTS

#include "EditorToolkit/GorgeousEditorToolkitControls.h"
#include "EditorToolkit/GorgeousEditorToolkitInspector.h"
#include "Camera/CameraComponent.h"
#include "DetailTreeNode.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "IDetailsView.h"
#include "ImageUtils.h"
#include "Input/Events.h"
#include "Input/PopupMethodReply.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "Tests/GorgeousDetailExtensionAuditTypes.h"
#include "Types/SlateAttributeMetaData.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/STreeView.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGorgeousEditorToolkitAppearanceTest, "GorgeousCore.EditorToolkit.Appearance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace
{
	// A real hosted popup lets the screenshot capture the property rows and their menu in one frame.
	class SAppearanceTestHost final : public SBox
	{
	public:
		virtual FPopupMethodReply OnQueryPopupMethod() const override
		{
			return FPopupMethodReply::UseMethod(EPopupMethod::UseCurrentWindow);
		}
	};

	TSharedPtr<SWidget> FindAppearanceWidget(const TSharedRef<SWidget>& Root, TFunctionRef<bool(SWidget&)> Matches)
	{
		if (Matches(Root.Get())) { return Root; }
		FChildren* Children = Root->GetChildren();
		for (int32 Index = 0; Index < Children->Num(); ++Index)
		{
			if (auto Found = FindAppearanceWidget(Children->GetChildAt(Index), Matches)) { return Found; }
		}
		return nullptr;
	}

	TSharedPtr<SWidget> FindAppearanceType(const TSharedRef<SWidget>& Root, FName Type)
	{
		return FindAppearanceWidget(Root, [Type](SWidget& Widget) { return Widget.GetType() == Type; });
	}

	void SettleAppearanceSurface(const TSharedRef<SWidget>& Surface)
	{
		// Native details and popup lists virtualize their rows on their first layout pass.
		Surface->SlatePrepass(1.f);
		FSlateApplication::Get().Tick(ESlateTickType::Widgets);
		FSlateApplication::Get().Tick(ESlateTickType::Widgets);
	}

	void CaptureAppearance(FAutomationTestBase& Test, const TSharedRef<SWidget>& Surface, const TCHAR* Filename)
	{
		if (!FParse::Param(FCommandLine::Get(), TEXT("StoryGraphScreenshot")) &&
			!FParse::Param(FCommandLine::Get(), TEXT("GorgeousToolkitScreenshot"))) { return; }
		TArray<FColor> Pixels;
		FIntVector Size = FIntVector::ZeroValue;
		if (!Test.TestTrue(TEXT("The actual popup and inspectors can be read from the mounted window"),
			FSlateApplication::Get().TakeScreenshot(Surface, Pixels, Size))) { return; }
		for (FColor& Pixel : Pixels) { Pixel.A = 255; }
		const FString Folder = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Automation"));
		IFileManager::Get().MakeDirectory(*Folder, true);
		Test.TestTrue(TEXT("The mounted inspector screenshot is saved"),
			FImageUtils::SaveImageByExtension(*FPaths::Combine(Folder, Filename),
				FImageView(Pixels.GetData(), Size.X, Size.Y)));
	}

	using FAppearanceList = SListView<TSharedPtr<FString>>;

	TSharedPtr<FAppearanceList> OpenAppearanceList(const TSharedRef<SComboButton>& Combo, const TSharedRef<SWidget>& Surface)
	{
		Combo->SetIsOpen(true, false);
		SettleAppearanceSurface(Surface);
		return StaticCastSharedPtr<FAppearanceList>(FindAppearanceType(Combo, TEXT("SComboListType")));
	}
}

bool FGorgeousEditorToolkitAppearanceTest::RunTest(const FString& Parameters)
{
	auto Args = FGorgeousEditorToolkitInspector::MakeDetailsViewArgs();
	auto Styled = FGorgeousEditorToolkitInspector::CreateDetailsView(Args);
	auto& PropertyEditor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
	auto Native = PropertyEditor.CreateDetailView(Args);
	auto* Camera = NewObject<UCameraComponent>();
	auto* NativeCamera = NewObject<UCameraComponent>();
	auto Configure = [](const TSharedRef<IDetailsView>& View, UCameraComponent* Source)
	{
		View->SetDisableCustomDetailLayouts(true);
		View->SetIsPropertyVisibleDelegate(FIsPropertyVisible::CreateLambda([](const FPropertyAndParent& Item)
		{
			const FName Property = Item.Property.GetFName();
			return Property == GET_MEMBER_NAME_CHECKED(UCameraComponent, ProjectionMode)
				|| Property == GET_MEMBER_NAME_CHECKED(UCameraComponent, FieldOfView)
				|| Property == GET_MEMBER_NAME_CHECKED(UCameraComponent, bConstrainAspectRatio);
		}));
		View->SetObject(Source);
		View->SetRootExpansionStates(true, true);
	};
	Configure(Styled, Camera);
	Configure(Native, NativeCamera);
	TArray<TSharedPtr<FString>> Options = { MakeShared<FString>(TEXT("Perspective")), MakeShared<FString>(TEXT("Orthographic")) };
	const auto Surface = FGorgeousEditorToolkitInspector::WrapDetails(Styled);
	const auto Column = [](FText Title, const TSharedRef<SWidget>& Inspector)
	{
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(8.f)[SNew(STextBlock).Text(Title)]
			+ SVerticalBox::Slot().FillHeight(1.f)[Inspector];
	};
	const auto Host = SNew(SAppearanceTestHost)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(6.f)[Column(FText::FromString(TEXT("Gorgeous Inspector")), Surface)]
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(6.f)[Column(FText::FromString(TEXT("Unreal Inspector")), Native)]
	];
	const auto Window = SNew(SWindow).ClientSize(FVector2D(1200.f, 370.f)).CreateTitleBar(false)
		.SupportsMaximize(false).SupportsMinimize(false).ActivationPolicy(EWindowActivationPolicy::Never)[Host];
	auto& Slate = FSlateApplication::Get();
	Slate.AddWindow(Window);
	ON_SCOPE_EXIT { Slate.DestroyWindowImmediately(Window); };
	SettleAppearanceSurface(Surface);

	auto Category = FindAppearanceType(Styled, TEXT("SDetailCategoryTableRow"));
	auto NativeCategory = FindAppearanceType(Native, TEXT("SDetailCategoryTableRow"));
	if (!TestTrue(TEXT("PropertyEditor generated category headers in both mounted inspectors"), Category && NativeCategory)) { return false; }
	const auto IsStudioHeader = [](SWidget& Widget)
	{
		if (Widget.GetType() != TEXT("SBorder")) { return false; }
		const FSlateBrush* Brush = static_cast<SBorder&>(Widget).GetBorderImage();
		return Brush && Brush->DrawAs == ESlateBrushDrawType::RoundedBox && Brush->OutlineSettings.CornerRadii.X > 0.f
			&& Brush->TintColor.GetSpecifiedColor().Equals(FGorgeousEditorToolkitStyle::GetElevated());
	};
	TestTrue(TEXT("The generated Gorgeous category uses the raised rounded surface"), FindAppearanceWidget(Category.ToSharedRef(), IsStudioHeader).IsValid());
	TestFalse(TEXT("The same category in the independent native view keeps its own surface"), FindAppearanceWidget(NativeCategory.ToSharedRef(), IsStudioHeader).IsValid());

	auto Combo = StaticCastSharedPtr<SComboButton>(FindAppearanceType(Styled, TEXT("SPropertyComboBox")));
	auto NativeCombo = StaticCastSharedPtr<SComboButton>(FindAppearanceType(Native, TEXT("SPropertyComboBox")));
	if (!TestTrue(TEXT("Both views generated their own projection enum control"), Combo && NativeCombo)) { return false; }
	auto Field = StaticCastSharedPtr<SBorder>(FindAppearanceType(Combo.ToSharedRef(), TEXT("SButton")));
	auto NativeField = StaticCastSharedPtr<SBorder>(FindAppearanceType(NativeCombo.ToSharedRef(), TEXT("SButton")));
	const auto& Trigger = FGorgeousEditorToolkitStyle::GetComboButtonStyle().ButtonStyle;
	const auto IsStudioTrigger = [&Trigger](const TSharedPtr<SBorder>& Button)
	{
		if (!Button) { return false; }
		FSlateAttributeMetaData::UpdateAllAttributes(*Button, FSlateAttributeMetaData::EInvalidationPermission::AllowInvalidation);
		const auto* Brush = Button->GetBorderImage();
		return Brush == &Trigger.Normal || Brush == &Trigger.Hovered || Brush == &Trigger.Pressed;
	};
	TestTrue(TEXT("The generated projection dropdown uses its toolkit trigger"), IsStudioTrigger(Field));
	TestFalse(TEXT("The separate projection dropdown retains its native trigger"), IsStudioTrigger(NativeField));

	auto EnumList = OpenAppearanceList(Combo.ToSharedRef(), Surface);
	if (!TestTrue(TEXT("Opening Projection Mode mounts the two real enum options"), EnumList && EnumList->GetItems().Num() == 2)) { return false; }
	const auto AlternateIndex = EnumList->IsItemSelected(EnumList->GetItems()[0]) ? 1 : 0;
	const auto Alternative = EnumList->GetItems()[AlternateIndex];
	if (!TestTrue(TEXT("The second projection mode has a visible Slate row"), EnumList->WidgetFromItem(Alternative).IsValid())) { return false; }
	const auto& Palette = FGorgeousEditorToolkitStyle::GetComboRowStyle();
	const auto IsStudioOption = [&Palette](const TSharedRef<ITableRow>& Row)
	{
		const auto Border = StaticCastSharedRef<SBorder>(Row->AsWidget());
		FSlateAttributeMetaData::UpdateAllAttributes(*Border, FSlateAttributeMetaData::EInvalidationPermission::AllowInvalidation);
		const auto* Brush = Border->GetBorderImage();
		return Brush == &Palette.EvenRowBackgroundBrush || Brush == &Palette.EvenRowBackgroundHoveredBrush
			|| Brush == &Palette.OddRowBackgroundBrush || Brush == &Palette.OddRowBackgroundHoveredBrush || Brush == &Palette.ActiveBrush;
	};
	TestTrue(TEXT("The generated projection option takes its local row palette"), IsStudioOption(EnumList->WidgetFromItem(Alternative).ToSharedRef()));
	CaptureAppearance(*this, Host, TEXT("GorgeousCoreInspectorAppearance.png"));
	EnumList->SetSelection(Alternative, ESelectInfo::OnMouseClick);
	TestTrue(TEXT("Choosing the rendered option commits the authored projection and dismisses its menu"),
		Camera->ProjectionMode == ECameraProjectionMode::Orthographic && !Combo->IsOpen());
	TestTrue(TEXT("The native inspector's separate camera keeps its original projection"),
		NativeCamera->ProjectionMode == ECameraProjectionMode::Perspective);
	auto NativeList = OpenAppearanceList(NativeCombo.ToSharedRef(), Native);
	if (!TestTrue(TEXT("The native view opens its own projection menu"), NativeList && !NativeList->GetItems().IsEmpty())) { return false; }
	const auto NativeOption = NativeList->WidgetFromItem(NativeList->GetItems()[0]);
	TestTrue(TEXT("Unwrapped enum rows retain their native palette"), NativeOption && !IsStudioOption(NativeOption.ToSharedRef()));
	NativeCombo->SetIsOpen(false, false);

	// Change the selected object while retaining the same open inspector. Tick only the tree:
	// this is the point where Slate generates virtualized rows, before the next surface tick or paint.
	auto* Nested = NewObject<UGorgeousDetailAuditOwner>();
	Nested->Adapters.Add(NewObject<UGorgeousDetailAuditWorldAdapter>(Nested));
	for (const auto& View : {Styled, Native})
	{
		View->SetIsPropertyVisibleDelegate(FIsPropertyVisible());
		View->SetObject(Nested);
		View->SetRootExpansionStates(true, true);
	}
	using FDetailTree = STreeView<TSharedRef<FDetailTreeNode>>;
	auto GenerateRows = [&](const TSharedRef<IDetailsView>& View)
	{
		auto Tree = StaticCastSharedPtr<FDetailTree>(FindAppearanceType(View, TEXT("SDetailTree")));
		if (!Tree) { return; }
		const auto Geometry = FGeometry::MakeRoot(FVector2f(560.f, 1400.f), FSlateLayoutTransform());
		Tree->Tick(Geometry, FPlatformTime::Seconds(), 0.f);
		Tree->SlatePrepass(1.f);
	};
	GenerateRows(Styled);
	GenerateRows(Native);
	auto NewCategory = FindAppearanceType(Styled, TEXT("SDetailCategoryTableRow"));
	TestTrue(TEXT("A replacement category already has its local appearance before its first draw"),
		NewCategory && NewCategory != Category && FindAppearanceWidget(NewCategory.ToSharedRef(), IsStudioHeader));
	// PropertyEditor applies recursive expansion requests in its own subsequent layout.
	// Measure those nested gutters once the real rows are arranged on both surfaces.
	SettleAppearanceSurface(Surface);
	const auto NestedIndent = [](SWidget& Widget)
	{
		return Widget.GetType() == TEXT("SDetailRowIndent") && Widget.GetDesiredSize().X > 0;
	};
	auto StudioIndent = FindAppearanceWidget(Styled, NestedIndent);
	auto NativeIndent = FindAppearanceWidget(Native, NestedIndent);
	TestTrue(TEXT("Expanded native rows still paint a nonzero indent"), NativeIndent && NativeIndent->GetVisibility().IsVisible());
	TestTrue(TEXT("Expanded toolkit rows reserve their native nesting width while the row paints the gutter"),
		StudioIndent && StudioIndent->GetVisibility() == EVisibility::Hidden && NativeIndent
		&& FMath::IsNearlyEqual(StudioIndent->GetDesiredSize().X, NativeIndent->GetDesiredSize().X));
	CaptureAppearance(*this, Host, TEXT("GorgeousCoreInspectorIndent.png"));

	const auto Picker = SNew(SGorgeousEditorToolkitComboBox<TSharedPtr<FString>>)
		.OptionsSource(&Options).InitiallySelectedItem(Options[0])
		.OnGenerateWidget_Lambda([](TSharedPtr<FString> Item) { return SNew(STextBlock).Text(FText::FromString(*Item)); })
		[SNew(STextBlock).Text(FText::FromString(*Options[0]))];
	Host->SetContent(SNew(SBox).HAlign(HAlign_Left).VAlign(VAlign_Top)[Picker]);
	SettleAppearanceSurface(Host);
	auto ToolkitList = OpenAppearanceList(Picker, Host);
	if (!TestTrue(TEXT("The toolkit combo generated its displayed options"), ToolkitList && ToolkitList->WidgetFromItem(Options[0]) && ToolkitList->WidgetFromItem(Options[1]))) { return false; }
	auto Selected = StaticCastSharedRef<SBorder>(ToolkitList->WidgetFromItem(Options[0])->AsWidget());
	auto Free = StaticCastSharedRef<SBorder>(ToolkitList->WidgetFromItem(Options[1])->AsWidget());
	const auto ActualBrush = [](const TSharedRef<SBorder>& Row, bool bHover)
	{
		if (bHover) { Row->OnMouseEnter(Row->GetTickSpaceGeometry(), FPointerEvent()); }
		else { Row->OnMouseLeave(FPointerEvent()); }
		FSlateAttributeMetaData::UpdateAllAttributes(*Row, FSlateAttributeMetaData::EInvalidationPermission::AllowInvalidation);
		return Row->GetBorderImage();
	};
	const auto* SelectedBrush = ActualBrush(Selected, false);
	TestTrue(TEXT("The selected toolkit option paints its selected palette"), SelectedBrush == &Palette.ActiveBrush || SelectedBrush == &Palette.InactiveBrush);
	TestTrue(TEXT("The unselected toolkit option paints its normal row"), ActualBrush(Free, false) == &Palette.OddRowBackgroundBrush);
	TestTrue(TEXT("Hover paints the actual unselected row with its toolkit highlight"), ActualBrush(Free, true) == &Palette.OddRowBackgroundHoveredBrush);
	Picker->SetIsOpen(false, false);
	return true;
}
#endif
