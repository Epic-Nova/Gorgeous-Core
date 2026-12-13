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
#include "EditorToolkit/GorgeousEditorToolkit.h"

//<=============================--- Includes ---=============================>
//<--------------------------=== Module Includes ===------------------------->
#include "EditorToolkit/GorgeousEditorToolkitContext.h"
#include "EditorToolkit/GorgeousEditorToolkitControls.h"
#include "EditorToolkit/GorgeousEditorToolkitInspector.h"
#include "EditorToolkit/GorgeousGraphEditor.h"
#include "EditorToolkit/GorgeousEditorToolkitSelection.h"
#include "EditorToolkit/GorgeousEditorToolkitShell.h"
#include "EditorToolkit/SGorgeousEditorToolkitBreadcrumb.h"
#include "EditorToolkit/SGorgeousEditorToolkitLibrary.h"
#include "EditorToolkit/SGorgeousEditorToolkitSearchBox.h"
#include "EditorToolkit/SGorgeousEditorToolkitViewport.h"
//<--------------------------=== Engine Includes ===------------------------->
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraphSchema_K2.h"
#include "IDetailsView.h"
#include "IStructureDetailsView.h"
#include "EditorViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/MultiBox/MultiBox.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"
#include "Layout/Children.h"
#include "Misc/AutomationTest.h"
#include "PreviewScene.h"
#include "PropertyEditorModule.h"
#include "SceneManagement.h"
#include "SceneView.h"
#include "UObject/NoExportTypes.h"
#include "UObject/StructOnScope.h"
#include "Widgets/Docking/SDockTab.h"
#include "Slate/SceneViewport.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SComboButton.h"
#include "Types/SlateAttributeMetaData.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Text/STextBlock.h"
//<-------------------------------------------------------------------------->

#if WITH_DEV_AUTOMATION_TESTS

//=============================================================================
// Helpers
//=============================================================================

namespace
{
	TSharedPtr<SWidget> FindStudioWidget(const TSharedRef<SWidget>& Root, TFunctionRef<bool(const SWidget&)> Matches)
	{
		if (Matches(Root.Get()))
		{
			return Root;
		}
		if (FChildren* Children = Root->GetAllChildren())
		{
			for (int32 Index = 0; Index < Children->Num(); ++Index)
			{
				if (const TSharedPtr<SWidget> Match = FindStudioWidget(Children->GetChildAt(Index), Matches))
				{
					return Match;
				}
			}
		}
		return nullptr;
	}

	bool ContainsStudioWidget(const TSharedRef<SWidget>& Root, const SWidget& Target)
	{
		return FindStudioWidget(Root, [&Target](const SWidget& Widget)
		{
			return &Widget == &Target;
		}).IsValid();
	}

	bool ContainsStudioText(const TSharedRef<SWidget>& Root, const FText& Text)
	{
		return FindStudioWidget(Root, [&Text](const SWidget& Widget)
		{
			return Widget.GetType() == FName(TEXT("STextBlock")) && static_cast<const STextBlock&>(Widget).GetText().EqualTo(Text);
		}).IsValid();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGorgeousEditorToolkitWorkspaceTest, "GorgeousCore.EditorToolkit.LivePreview",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

//=============================================================================
// FGorgeousEditorToolkitWorkspaceTest Implementation
//=============================================================================

bool FGorgeousEditorToolkitWorkspaceTest::RunTest(const FString& Parameters)
{
	const TSharedRef<SWidget> OriginalPreview = SNew(SSpacer);
	const TSharedRef<SWidget> EditedPreview = SNew(SSpacer);
	const TSharedRef<SBox> Preview = SNew(SBox)[OriginalPreview];
	const TSharedRef<SGorgeousEditorToolkitButton> EditButton = SNew(SGorgeousEditorToolkitButton)
		.OnClicked_Lambda([Preview, EditedPreview]
		{
			Preview->SetContent(EditedPreview);
			return FReply::Handled();
		});

	FGorgeousEditorToolkitWorkspace Workspace;
	Workspace.Toolbar = SNew(SSpacer);
	Workspace.Library = SNew(SSpacer);
	Workspace.Inspector = EditButton;
	Workspace.Footer = SNew(SSpacer);
	const TSharedRef<SWidget> Studio = FGorgeousEditorToolkit::MakeWorkspace(Preview, Workspace);

	TestTrue(TEXT("Toolbar is mounted"), ContainsStudioWidget(Studio, *Workspace.Toolbar));
	TestTrue(TEXT("Library is mounted"), ContainsStudioWidget(Studio, *Workspace.Library));
	TestTrue(TEXT("Preview is mounted"), ContainsStudioWidget(Studio, OriginalPreview.Get()));
	TestTrue(TEXT("Inspector is mounted"), ContainsStudioWidget(Studio, EditButton.Get()));
	TestTrue(TEXT("Footer is mounted"), ContainsStudioWidget(Studio, *Workspace.Footer));

	EditButton->SimulateClick();
	TestTrue(TEXT("An inspector edit updates the mounted preview"), ContainsStudioWidget(Studio, EditedPreview.Get()));
	TestFalse(TEXT("The original preview was replaced"), ContainsStudioWidget(Studio, OriginalPreview.Get()));

	const TSharedRef<SWidget> StandalonePreview = SNew(SSpacer);
	const TSharedRef<SWidget> PreviewOnlyStudio = FGorgeousEditorToolkit::MakeWorkspace(StandalonePreview);
	TestTrue(TEXT("A workspace can supply only a preview"), ContainsStudioWidget(PreviewOnlyStudio, StandalonePreview.Get()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGorgeousEditorToolkitShellTest, "GorgeousCore.EditorToolkit.DockingShell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

//=============================================================================
// FGorgeousEditorToolkitShellTest Implementation
//=============================================================================

bool FGorgeousEditorToolkitShellTest::RunTest(const FString& Parameters)
{
	const FName ViewId(TEXT("GorgeousToolkitTest.View"));
	const FName GraphId(TEXT("GorgeousToolkitTest.Graph"));
	const FName LibraryId(TEXT("GorgeousToolkitTest.Library"));
	const TSharedRef<SWidget> Graph = SNew(SSpacer);
	const TSharedRef<SWidget> Composer = SNew(SSpacer);
	const TSharedRef<SBox> GraphHost = SNew(SBox)[Graph];
	const TSharedRef<SDockTab> Owner = SNew(SDockTab).TabRole(ETabRole::NomadTab);
	const TSharedRef<SDockTab> OtherOwner = SNew(SDockTab).TabRole(ETabRole::NomadTab);
	const TSharedRef<FGorgeousEditorToolkitContext> Context = MakeShared<FGorgeousEditorToolkitContext>();
	const TSharedRef<FGorgeousEditorToolkitContext> OtherContext = MakeShared<FGorgeousEditorToolkitContext>();
	const auto MakeSpacer = []() -> TSharedRef<SWidget> { return SNew(SSpacer); };
	const FGorgeousEditorToolkitPanel View{ViewId, FText::FromName(ViewId), MakeSpacer};
	TArray<FGorgeousEditorToolkitPanel> Panels{
		View,
		{GraphId, FText::FromName(GraphId), [GraphHost]() -> TSharedRef<SWidget> { return GraphHost; }},
		{LibraryId, FText::FromName(LibraryId), MakeSpacer, false}
	};

	const TSharedRef<SGorgeousEditorToolkitShell> Shell = SNew(SGorgeousEditorToolkitShell)
		.OwnerTab(Owner).Context(Context).Panels(MoveTemp(Panels));
	Owner->SetContent(Shell);
	const TSharedRef<SGorgeousEditorToolkitShell> OtherShell = SNew(SGorgeousEditorToolkitShell)
		.OwnerTab(OtherOwner).Context(OtherContext).Panels(TArray<FGorgeousEditorToolkitPanel>{View});
	OtherOwner->SetContent(OtherShell);

	TestEqual(TEXT("The default layout selects the first authoring panel"), Context->GetActiveSurface(), ViewId);
	TestFalse(TEXT("A shell does not supply a library on its own"), OtherShell->OpenPanel(LibraryId).IsValid());

	FMenuBuilder PanelMenu(true, nullptr);
	Shell->PopulatePanelMenu(PanelMenu);
	const auto* GraphMenuEntry = PanelMenu.GetMultiBox()->GetBlocks().FindByPredicate(
		[GraphId](const TSharedRef<const FMultiBlock>& Block) { return Block->GetExtensionHook() == GraphId; });
	if (!TestNotNull(TEXT("The panel menu offers the graph command"), GraphMenuEntry))
	{
		return false;
	}
	const FUIAction& GraphMenuAction = (*GraphMenuEntry)->GetDirectActions();
	TestTrue(TEXT("The panel menu executes the graph command"), GraphMenuAction.Execute());
	const TSharedPtr<SDockTab> GraphTab = Shell->FindPanel(GraphId);
	if (!TestTrue(TEXT("A consumer can open its graph in a native dock"), GraphTab.IsValid()))
	{
		return false;
	}
	TestEqual(TEXT("Opening an authoring panel updates the active surface"), Context->GetActiveSurface(), GraphId);
	TestEqual(TEXT("Another shell with the same view ID keeps its own context"), OtherContext->GetActiveSurface(), ViewId);
	TestTrue(TEXT("The graph dock mounts the supplied content host"), ContainsStudioWidget(GraphTab->GetContent(), Graph.Get()));
	GraphHost->SetContent(Composer);
	TestTrue(TEXT("The same graph dock can display the composer"), ContainsStudioWidget(GraphTab->GetContent(), Composer.Get()));

	TestTrue(TEXT("The configured library is an ordinary dock"), Shell->OpenPanel(LibraryId).IsValid());
	TestEqual(TEXT("An auxiliary dock preserves the last authoring context"), Context->GetActiveSurface(), GraphId);
	TestTrue(TEXT("The library can close independently"), Shell->ClosePanel(LibraryId));
	Shell->OpenPanel(GraphId);
	TestTrue(TEXT("The active authoring dock can close"), Shell->ClosePanel(GraphId));
	TestFalse(TEXT("A closed panel is absent even while a caller holds its reference"), Shell->FindPanel(GraphId).IsValid());
	TestFalse(TEXT("Closing detaches the consumer's widget from the retained dock"),
		ContainsStudioWidget(GraphTab->GetContent(), Composer.Get()));
	TestEqual(TEXT("Closing the active dock selects the remaining authoring panel"), Context->GetActiveSurface(), ViewId);

	const TSharedPtr<SDockTab> ReopenedGraph = Shell->OpenPanel(GraphId);
	TestTrue(TEXT("Reopening mounts a live tab even if the old tab is still referenced"),
		ReopenedGraph.IsValid() && Shell->FindPanel(GraphId) == ReopenedGraph
		&& ContainsStudioWidget(ReopenedGraph->GetContent(), Composer.Get()));
	Shell->ResetLayout();
	TestTrue(TEXT("Reset restores the declared graph and library docks"),
		Shell->FindPanel(GraphId).IsValid() && Shell->FindPanel(LibraryId).IsValid());
	TestEqual(TEXT("Reset restores the default authoring surface"), Context->GetActiveSurface(), ViewId);

	Shell->Shutdown();
	TestFalse(TEXT("Shutdown releases the child manager"), Shell->GetTabManager().IsValid());
	TestFalse(TEXT("Shutdown disables the existing panel menu actions"), GraphMenuAction.CanExecute());
	TestEqual(TEXT("Shutdown clears the active surface"), Context->GetActiveSurface(), NAME_None);
	TestEqual(TEXT("Shutdown leaves another workspace active"), OtherContext->GetActiveSurface(), ViewId);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGorgeousEditorToolkitLibraryTest, "GorgeousCore.EditorToolkit.ActiveLibrary",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

//=============================================================================
// FGorgeousEditorToolkitLibraryTest Implementation
//=============================================================================

bool FGorgeousEditorToolkitLibraryTest::RunTest(const FString& Parameters)
{
	FName ActivatedId;
	FName DraggedId;
	const TSharedRef<SGorgeousEditorToolkitLibrary> Library = SNew(SGorgeousEditorToolkitLibrary);
	const TSharedRef<SWidget> Preview = SNew(SSpacer);
	FGorgeousEditorToolkitWorkspace Workspace;
	Workspace.Library = Library;
	const TSharedRef<SWidget> Studio = FGorgeousEditorToolkit::MakeWorkspace(Preview, Workspace);

	FGorgeousEditorToolkitLibraryEntry First;
	First.Id = TEXT("FirstEntry");
	First.Label = FText::FromString(TEXT("Start"));
	First.Group = FText::FromString(TEXT("Graph"));
	First.Subtitle = FText::FromString(TEXT("Chapter"));
	First.Description = FText::FromString(TEXT("Opens the first branch"));
	First.OnActivate.BindLambda([&ActivatedId](FName Id) { ActivatedId = Id; });
	First.OnDragDetected.BindLambda([&DraggedId](FName Id, const FGeometry&, const FPointerEvent&)
	{
		DraggedId = Id;
		return FReply::Handled();
	});

	FGorgeousEditorToolkitLibraryEntry Second;
	Second.Id = TEXT("SecondEntry");
	Second.Label = FText::FromString(TEXT("Dialogue"));
	Second.Group = FText::FromString(TEXT("Presentation"));
	Second.OnActivate.BindLambda([&ActivatedId, &Library](FName Id)
	{
		Library->SetEntries({});
		ActivatedId = Id;
	});

	const auto FindCard = [&Library](FName Id)
	{
		return FindStudioWidget(Library, [Id](const SWidget& Widget)
		{
			return Widget.GetTag() == Id;
		});
	};

	Library->SetEntries({First});
	const TSharedPtr<SWidget> FirstCard = FindCard(First.Id);
	if (!TestTrue(TEXT("The active entry is mounted"), FirstCard.IsValid()))
	{
		return false;
	}
	TestTrue(TEXT("The active group heading is visible"), ContainsStudioText(Library, First.Group));
	TestTrue(TEXT("The card contains its subtitle"), ContainsStudioText(FirstCard.ToSharedRef(), First.Subtitle));
	TestTrue(TEXT("The card contains its description"), ContainsStudioText(FirstCard.ToSharedRef(), First.Description));
	TestTrue(TEXT("The card remains keyboard focusable"), FirstCard->SupportsKeyboardFocus());

	const TSet<FKey> HeldButtons{EKeys::LeftMouseButton};
	const FPointerEvent DragEvent(0, FVector2D(12.f, 0.f), FVector2D::ZeroVector, HeldButtons,
		EKeys::LeftMouseButton, 0.f, FModifierKeysState());
	const FReply PressReply = FirstCard->OnMouseButtonDown(FGeometry(), DragEvent);
	TestTrue(TEXT("The card requests native drag detection"), PressReply.GetDetectDragRequest() == FirstCard);
	TestTrue(TEXT("The card forwards the drag event"), FirstCard->OnDragDetected(FGeometry(), DragEvent).IsEventHandled());
	TestEqual(TEXT("Dragging sends the original card ID"), DraggedId, First.Id);
	TestEqual(TEXT("Dragging does not invoke the card"), ActivatedId, NAME_None);

	const TSharedPtr<SWidget> SearchWidget = FindStudioWidget(Library, [](const SWidget& Widget)
	{
		return Widget.GetType() == FName(TEXT("SGorgeousEditorToolkitSearchBox"));
	});
	if (!TestTrue(TEXT("The library uses the toolkit search box"), SearchWidget.IsValid()))
	{
		return false;
	}
	const TSharedPtr<SGorgeousEditorToolkitSearchBox> SearchBox = StaticCastSharedPtr<SGorgeousEditorToolkitSearchBox>(SearchWidget);
	SearchBox->SetText(FText::FromString(TEXT("gRaPh chapter branch")));
	TestTrue(TEXT("Search matches terms in the group, subtitle and description"), FindCard(First.Id).IsValid());

	Library->SetEntries({Second});
	TestFalse(TEXT("Replacing the active entries removes the old card"), FindCard(First.Id).IsValid());
	TestFalse(TEXT("Replacing the active entries removes the old group"), ContainsStudioText(Library, First.Group));
	TestFalse(TEXT("The active filter applies to the replacement set"), FindCard(Second.Id).IsValid());
	TestTrue(TEXT("A filtered set has a no-results state"), ContainsStudioText(Library,
		NSLOCTEXT("GorgeousEditorToolkitLibrary", "NoMatches", "No matching items")));

	SearchBox->SetText(FText::GetEmpty());
	if (const TSharedPtr<SWidget> Card = FindCard(Second.Id))
	{
		StaticCastSharedPtr<SButton>(Card)->SimulateClick();
	}
	TestEqual(TEXT("Activating a replacement card sends its ID"), ActivatedId, Second.Id);

	TestFalse(TEXT("An activation that empties the active set removes the card"), FindCard(Second.Id).IsValid());
	TestTrue(TEXT("An empty active set has an empty state"), ContainsStudioText(Library,
		NSLOCTEXT("GorgeousEditorToolkitLibrary", "Empty", "No items available")));
	TestTrue(TEXT("The library stays mounted through active set changes"), ContainsStudioWidget(Studio, Library.Get()));
	TestTrue(TEXT("The preview stays mounted through active set changes"), ContainsStudioWidget(Studio, Preview.Get()));

	const TSharedRef<SGorgeousEditorToolkitLibrary> LibraryWithoutSearch = SNew(SGorgeousEditorToolkitLibrary).EnableSearch(false);
	LibraryWithoutSearch->SetEntries({First});
	TestFalse(TEXT("The search field can be omitted from the library"), FindStudioWidget(LibraryWithoutSearch, [](const SWidget& Widget)
	{
		return Widget.GetType() == FName(TEXT("SGorgeousEditorToolkitSearchBox"));
	}).IsValid());
	TestTrue(TEXT("Disabling search still displays the library entries"), ContainsStudioText(LibraryWithoutSearch, First.Label));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGorgeousEditorToolkitBreadcrumbTest, "GorgeousCore.EditorToolkit.Breadcrumb",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

//=============================================================================
// FGorgeousEditorToolkitBreadcrumbTest Implementation
//=============================================================================

bool FGorgeousEditorToolkitBreadcrumbTest::RunTest(const FString& Parameters)
{
	const TSharedRef<SGorgeousEditorToolkitBreadcrumb> Breadcrumb = SNew(SGorgeousEditorToolkitBreadcrumb);
	FGorgeousEditorToolkitBreadcrumbSegment Root{TEXT("Root"), FText::FromString(TEXT("Story"))};
	FGorgeousEditorToolkitBreadcrumbSegment Act{TEXT("Act"), FText::FromString(TEXT("Act One"))};
	FGorgeousEditorToolkitBreadcrumbSegment Scene{TEXT("Beat"), FText::FromString(TEXT("A Scene"))};
	FName ActivatedId;
	Root.OnNavigate.BindLambda([&Breadcrumb, &Root, &ActivatedId]()
	{
		ActivatedId = Root.Id;
		Breadcrumb->SetSegments({Root});
	});
	Act.OnNavigate.BindLambda([&Act, &ActivatedId]() { ActivatedId = Act.Id; });
	Scene.OnNavigate.BindLambda([&Scene, &ActivatedId]() { ActivatedId = Scene.Id; });
	Breadcrumb->SetSegments({Root, Act, Scene});

	const auto FindSegment = [&Breadcrumb](FName Id)
	{
		return FindStudioWidget(Breadcrumb, [Id](const SWidget& Widget) { return Widget.GetTag() == Id; });
	};
	const TSharedPtr<SWidget> RootWidget = FindSegment(Root.Id);
	const TSharedPtr<SWidget> ActWidget = FindSegment(Act.Id);
	const TSharedPtr<SWidget> SceneWidget = FindSegment(Scene.Id);
	if (!TestTrue(TEXT("The path mounts all three levels"), RootWidget && ActWidget && SceneWidget))
	{
		return false;
	}
	TestTrue(TEXT("Both ancestor levels can receive focus"), RootWidget->SupportsKeyboardFocus() && ActWidget->SupportsKeyboardFocus());
	TestFalse(TEXT("The current level is a label even when given an action"), SceneWidget->SupportsKeyboardFocus());
	StaticCastSharedPtr<SButton>(ActWidget)->SimulateClick();
	TestEqual(TEXT("An ancestor invokes its own action"), ActivatedId, Act.Id);
	StaticCastSharedPtr<SButton>(RootWidget)->SimulateClick();
	TestEqual(TEXT("Navigating still works when the action replaces the path"), ActivatedId, Root.Id);
	TestFalse(TEXT("The old descendants leave the path"), FindSegment(Scene.Id).IsValid() || FindSegment(Act.Id).IsValid());
	const TSharedPtr<SWidget> CurrentRoot = FindSegment(Root.Id);
	TestTrue(TEXT("The replacement path marks the root as current"), CurrentRoot && !CurrentRoot->SupportsKeyboardFocus());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGorgeousEditorToolkitInspectorTest, "GorgeousCore.EditorToolkit.Inspector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGorgeousGraphDetailsTest, "GorgeousCore.EditorToolkit.GraphDetails",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGorgeousGraphDetailsTest::RunTest(const FString& Parameters)
{
	UEdGraph* Graph = NewObject<UEdGraph>();
	Graph->Schema = UEdGraphSchema_K2::StaticClass();
	UEdGraphNode* Reader = NewObject<UEdGraphNode>(Graph);
	UEdGraphNode* Target = NewObject<UEdGraphNode>(Graph);
	Reader->CreateNewGuid();
	Target->CreateNewGuid();
	Graph->AddNode(Reader);
	Graph->AddNode(Target);
	const FName PropertyName = GET_MEMBER_NAME_CHECKED(UCameraComponent, FieldOfView);
	UEdGraphPin* Output = Reader->CreatePin(EGPD_Output, UEdGraphSchema_K2::PC_Real, TEXT("Value"));
	UEdGraphPin* Input = Target->CreatePin(EGPD_Input, UEdGraphSchema_K2::PC_Real, PropertyName);
	Output->MakeLinkTo(Input);

	const TSharedRef<SGraphEditor> Editor = FGorgeousGraphEditor::Create(*Graph);
	TestTrue(TEXT("The toolkit opens the supplied graph"), Editor->GetCurrentGraph() == Graph);
	const TSharedRef<IDetailsView> Details = FGorgeousEditorToolkitInspector::CreateGraphDetailsView(Target);
	const FIsPropertyReadOnly IsReadOnly = Details->GetIsPropertyReadOnlyDelegate();
	TOptional<bool> Observed;
	Details->SetIsPropertyVisibleDelegate(FIsPropertyVisible::CreateLambda([&Observed, PropertyName, IsReadOnly](const FPropertyAndParent& Item)
	{
		if (Item.Property.GetFName() == PropertyName)
		{
			Observed = IsReadOnly.Execute(Item);
		}
		return true;
	}));
	UCameraComponent* Payload = NewObject<UCameraComponent>();
	Details->SetObject(Payload);
	TestTrue(TEXT("A connected graph input locks its corresponding payload property"), Observed.Get(false));
	Output->BreakLinkTo(Input);
	Observed.Reset();
	Details->ForceRefresh();
	TestTrue(TEXT("Disconnecting restores the stored property editor"), Observed.IsSet() && !Observed.GetValue());
	Details->SetIsPropertyVisibleDelegate(FIsPropertyVisible());
	return true;
}

//=============================================================================
// FGorgeousEditorToolkitInspectorTest Implementation
//=============================================================================

bool FGorgeousEditorToolkitInspectorTest::RunTest(const FString& Parameters)
{
	FDetailsViewArgs Args = FGorgeousEditorToolkitInspector::MakeDetailsViewArgs();
	TestTrue(TEXT("The inspector defaults to native category cards"),
		Args.StyleKey.IsValid() && *Args.StyleKey == FDetailsViewStyleKeys::Card());
	TestTrue(TEXT("The inspector supports search and hides duplicate selection chrome"),
		Args.bAllowSearch && Args.bHideSelectionTip && Args.NameAreaSettings == FDetailsViewArgs::HideNameArea);

	UCameraComponent* Camera = NewObject<UCameraComponent>();
	const TSharedRef<IDetailsView> ObjectDetails = FGorgeousEditorToolkitInspector::CreateDetailsView(Args);
	ObjectDetails->SetObject(Camera);
	TestTrue(TEXT("The object inspector retains native selection"),
		ObjectDetails->GetSelectedObjects().ContainsByPredicate([Camera](const TWeakObjectPtr<UObject>& Object)
		{
			return Object.Get() == Camera;
		}));

	Args.bAllowSearch = false;
	const TSharedRef<IStructureDetailsView> StructureDetails = FGorgeousEditorToolkitInspector::CreateStructureDetailsView(
		Args, FStructureDetailsViewArgs(), MakeShared<FStructOnScope>(TBaseStructure<FVector>::Get()));
	TestNotNull(TEXT("The structure inspector exposes the native property view"), StructureDetails->GetDetailsView());

	const auto Unrelated = SNew(SComboButton);
	const auto Dropdown = SNew(SComboButton);
	const auto Trigger = [](const TSharedRef<SComboButton>& Combo)
	{
		return StaticCastSharedRef<SButton>(StaticCastSharedRef<SWidget>(Combo)->GetChildren()->GetChildAt(0));
	};
	const auto NativeTrigger = Trigger(Unrelated);
	const auto LocalTrigger = Trigger(Dropdown);
	const auto InspectorSurface = FGorgeousEditorToolkitInspector::WrapDetails(Dropdown);
	FSlateAttributeMetaData::UpdateAllAttributes(*LocalTrigger, FSlateAttributeMetaData::EInvalidationPermission::AllowInvalidation);
	FSlateAttributeMetaData::UpdateAllAttributes(*NativeTrigger, FSlateAttributeMetaData::EInvalidationPermission::AllowInvalidation);
	const auto& StudioTriggerStyle = FGorgeousEditorToolkitStyle::GetComboButtonStyle().ButtonStyle;
	TestTrue(TEXT("Generated dropdown trigger uses the local toolkit field border"),
		StaticCastSharedRef<SBorder>(LocalTrigger)->GetBorderImage() == &StudioTriggerStyle.Normal);
	TestTrue(TEXT("A dropdown outside this inspector retains the native theme"),
		StaticCastSharedRef<SBorder>(NativeTrigger)->GetBorderImage() != &StudioTriggerStyle.Normal);
	TestTrue(TEXT("Property search and keyboard focus remain available"), Dropdown->SupportsKeyboardFocus() || LocalTrigger->SupportsKeyboardFocus());

	const FText Caption = FText::FromString(TEXT("Camera Settings"));
	const TSharedRef<SGorgeousEditorToolkitCard> Card = SNew(SGorgeousEditorToolkitCard)
		.Title(Caption)
		[
			ObjectDetails
		];
	TestTrue(TEXT("The card mounts the inspector"), ContainsStudioWidget(Card, ObjectDetails.Get()));
	TestTrue(TEXT("The card displays its heading"), ContainsStudioText(Card, Caption));

	const TSharedRef<SGorgeousEditorToolkitCheckBox> CheckBox = SNew(SGorgeousEditorToolkitCheckBox)
		.IsChecked(ECheckBoxState::Checked);
	TestTrue(TEXT("The styled checkbox keeps the native checked state"), CheckBox->IsChecked());
	ECheckBoxState ViewState = ECheckBoxState::Unchecked;
	const TSharedRef<SGorgeousEditorToolkitViewButton> ViewButton = SNew(SGorgeousEditorToolkitViewButton)
		.OnCheckStateChanged_Lambda([&ViewState](ECheckBoxState State) { ViewState = State; })
		[
			SNew(STextBlock).Text(Caption)
		];
	const FKeyEvent AcceptView(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
	TestTrue(TEXT("The view button supports keyboard focus"), ViewButton->SupportsKeyboardFocus());
	ViewButton->OnKeyDown(FGeometry(), AcceptView);
	ViewButton->OnKeyUp(FGeometry(), AcceptView);
	TestTrue(TEXT("Native keyboard activation selects the view"), ViewState == ECheckBoxState::Checked && ViewButton->IsChecked());

	FText ChangedText;
	const TSharedRef<SGorgeousEditorToolkitEditableTextBox> TextBox = SNew(SGorgeousEditorToolkitEditableTextBox)
		.OnTextChanged_Lambda([&ChangedText](const FText& Value) { ChangedText = Value; });
	TextBox->SetText(Caption);
	TestTrue(TEXT("The styled field retains the native text change event"), ChangedText.EqualTo(Caption));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGorgeousEditorToolkitContextControlsTest, "GorgeousCore.EditorToolkit.ContextControls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

//=============================================================================
// FGorgeousEditorToolkitContextControlsTest Implementation
//=============================================================================

bool FGorgeousEditorToolkitContextControlsTest::RunTest(const FString& Parameters)
{
	const TSharedRef<FGorgeousEditorToolkitContext> Context = MakeShared<FGorgeousEditorToolkitContext>();
	const TSharedRef<FGorgeousEditorToolkitContext> OtherContext = MakeShared<FGorgeousEditorToolkitContext>();
	const TSharedPtr<FName> PreviewSurface = MakeShared<FName>(TEXT("Preview"));
	const TSharedPtr<FName> GraphSurface = MakeShared<FName>(TEXT("Graph"));
	const TArray<TSharedPtr<FName>> Options{PreviewSurface, GraphSurface};
	Context->SetActiveSurface(*PreviewSurface);

	FName InvokedSurface;
	const TSharedRef<SGorgeousEditorToolkitButton> Button = SNew(SGorgeousEditorToolkitButton)
		.Text(FText::FromString(TEXT("Run command")))
		.IsEnabled(false)
		.OnClicked_Lambda([&Context, &InvokedSurface]
		{
			InvokedSurface = Context->GetActiveSurface();
			return FReply::Handled();
		});
	int32 Changes = 0;
	const FDelegateHandle Subscription = Context->OnActiveSurfaceChanged().AddLambda([&Context, &Button, &Changes, &GraphSurface]
	{
		++Changes;
		Button->SetEnabled(Context->GetActiveSurface() == *GraphSurface);
	});

	const TSharedRef<SGorgeousEditorToolkitComboBox<TSharedPtr<FName>>> ComboBox = SNew(SGorgeousEditorToolkitComboBox<TSharedPtr<FName>>)
		.OptionsSource(&Options)
		.InitiallySelectedItem(PreviewSurface)
		.OnGenerateWidget_Lambda([](TSharedPtr<FName> Option) -> TSharedRef<SWidget>
		{
			return SNew(STextBlock).Text(FText::FromName(*Option));
		})
		.OnSelectionChanged_Lambda([&Context](TSharedPtr<FName> Option, ESelectInfo::Type)
		{
			Context->SetActiveSurface(Option.IsValid() ? *Option : NAME_None);
		})
		[
			SNew(STextBlock).Text_Lambda([&Context]() { return FText::FromName(Context->GetActiveSurface()); })
		];

	TestTrue(TEXT("The combo box keeps the native initial selection"), ComboBox->GetSelectedItem() == PreviewSurface);
	TestFalse(TEXT("The command is initially disabled for the preview surface"), Button->IsEnabled());
	ComboBox->SetSelectedItem(GraphSurface);
	TestEqual(TEXT("Native combo selection updates the active surface"), Context->GetActiveSurface(), *GraphSurface);
	TestTrue(TEXT("The context change enables the corresponding command"), Button->IsEnabled());
	Button->SimulateClick();
	TestEqual(TEXT("The command executes against the current surface"), InvokedSurface, *GraphSurface);
	Context->SetActiveSurface(*GraphSurface);
	TestEqual(TEXT("The same active surface does not broadcast another change"), Changes, 1);
	TestEqual(TEXT("Each editor owns an independent context"), OtherContext->GetActiveSurface(), NAME_None);

	Context->OnActiveSurfaceChanged().Remove(Subscription);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGorgeousEditorToolkitSelectionTest, "GorgeousCore.EditorToolkit.Selection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

//=============================================================================
// FGorgeousEditorToolkitSelectionTest Implementation
//=============================================================================

bool FGorgeousEditorToolkitSelectionTest::RunTest(const FString& Parameters)
{
	enum class EChangeReason : uint8
	{
		Picked,
		Invalidated,
		Cleared
	};

	TGorgeousEditorToolkitSelection<FName, EChangeReason> Selection;
	const TGorgeousEditorToolkitSelection<FName, EChangeReason> OtherSelection;
	const FName First(TEXT("First"));
	const FName Next(TEXT("Next"));
	const FName Last(TEXT("Last"));
	TArray<FName> ReceivedSelections;
	TArray<EChangeReason> ReceivedReasons;
	bool bKeptCurrentSnapshot = false;

	const FDelegateHandle Subscription = Selection.OnContextChanged().AddLambda([&](const FName& Value, EChangeReason Reason)
	{
		ReceivedSelections.Add(Value);
		ReceivedReasons.Add(Reason);
	});

	Selection.OnContextChanged().AddLambda([&](const FName& Value, EChangeReason Reason)
	{
		if (Value == First)
		{
			Selection.PushContext(Next, Reason);
			Selection.PushContext(Last, Reason);
			bKeptCurrentSnapshot = Value == First && Selection.GetCurrentContext() == First;
		}
	});

	Selection.PushContext(First, EChangeReason::Picked);
	TestTrue(TEXT("A listener can read the original selection throughout its callback"), bKeptCurrentSnapshot);
	TestTrue(TEXT("Nested publications reach all listeners in publication order"),
		ReceivedSelections == TArray<FName>{First, Next, Last});
	TestEqual(TEXT("A late subscriber can read the latest selection"), Selection.GetCurrentContext(), Last);
	TestEqual(TEXT("A second editor holds its own selection"), OtherSelection.GetCurrentContext(), NAME_None);

	Selection.PushContext(Last, EChangeReason::Picked);
	TestEqual(TEXT("An equal selection is silent"), ReceivedSelections.Num(), 3);
	Selection.PushContext(Last, EChangeReason::Invalidated, true);
	Selection.ResetContext(EChangeReason::Cleared);
	TestTrue(TEXT("Invalidation can replay an equal selection and reset restores the default"),
		ReceivedSelections == TArray<FName>{First, Next, Last, Last, NAME_None});
	TestTrue(TEXT("Each notification retains the consumer's reason"), ReceivedReasons == TArray<EChangeReason>{
		EChangeReason::Picked, EChangeReason::Picked, EChangeReason::Picked, EChangeReason::Invalidated, EChangeReason::Cleared});

	Selection.OnContextChanged().Remove(Subscription);
	Selection.PushContext(Last, EChangeReason::Picked);
	TestEqual(TEXT("Removed subscribers stop receiving updates"), ReceivedSelections.Num(), 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGorgeousEditorToolkitSearchSuggestionsTest, "GorgeousCore.EditorToolkit.SearchSuggestions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

//=============================================================================
// FGorgeousEditorToolkitSearchSuggestionsTest Implementation
//=============================================================================

bool FGorgeousEditorToolkitSearchSuggestionsTest::RunTest(const FString& Parameters)
{
	int32 ProviderCalls = 0;
	FString LastQuery;
	FText CommittedText;
	const auto GetSuggestions = [&ProviderCalls, &LastQuery](const FString& Query, TArray<FString>&)
	{
		++ProviderCalls;
		LastQuery = Query;
	};

	const TSharedRef<SGorgeousEditorToolkitSearchBox> PlainSearch = SNew(SGorgeousEditorToolkitSearchBox)
		.OnGetSuggestions_Lambda(GetSuggestions);
	const FText Query = FText::FromString(TEXT("search term"));
	PlainSearch->SetText(Query);
	TestTrue(TEXT("Plain search keeps the input text"), PlainSearch->GetText().EqualTo(Query));
	TestEqual(TEXT("Suggestions remain disabled with only a provider"), ProviderCalls, 0);
	TestFalse(TEXT("Plain search has no suggestion popup"), FindStudioWidget(PlainSearch, [](const SWidget& Widget)
	{
		return Widget.GetType() == FName(TEXT("SMenuAnchor"));
	}).IsValid());

	const TSharedRef<SGorgeousEditorToolkitSearchBox> SuggestionsSearch = SNew(SGorgeousEditorToolkitSearchBox)
		.EnableSuggestions(true)
		.OnGetSuggestions_Lambda(GetSuggestions)
		.OnTextCommitted_Lambda([&CommittedText](const FText& Text, ETextCommit::Type CommitType)
		{
			if (CommitType == ETextCommit::OnEnter)
			{
				CommittedText = Text;
			}
		});
	const TSharedPtr<SWidget> EditableWidget = FindStudioWidget(SuggestionsSearch, [](const SWidget& Widget)
	{
		return Widget.GetType() == FName(TEXT("SEditableTextBox"));
	});
	if (!TestTrue(TEXT("Opt-in creates the editable suggestion field"), EditableWidget.IsValid()))
	{
		return false;
	}
	const TSharedPtr<SEditableTextBox> EditableText = StaticCastSharedPtr<SEditableTextBox>(EditableWidget);
	// Update the editable field directly to exercise its typing notification without mounting a popup window.
	EditableText->SetText(Query);
	TestEqual(TEXT("Opt-in asks the provider for suggestions"), ProviderCalls, 1);
	TestEqual(TEXT("The provider receives the current input"), LastQuery, Query.ToString());
	TestTrue(TEXT("Suggestion mode exposes the same input text"), SuggestionsSearch->GetText().EqualTo(Query));

	const TSharedPtr<SWidget> Input = FindStudioWidget(EditableText.ToSharedRef(), [](const SWidget& Widget)
	{
		return Widget.GetType() == FName(TEXT("SEditableText"));
	});
	if (TestTrue(TEXT("The suggestion input supports keyboard events"), Input.IsValid()))
	{
		const FKeyEvent Enter(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
		Input->OnKeyDown(FGeometry(), Enter);
	}
	TestTrue(TEXT("Enter commits the current suggestion input"), CommittedText.EqualTo(Query));

	EditableText->SetText(FText::GetEmpty());
	TestEqual(TEXT("Clearing the field skips a suggestion query"), ProviderCalls, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGorgeousEditorToolkitViewportTest, "GorgeousCore.EditorToolkit.Viewport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

//=============================================================================
// FGorgeousEditorToolkitViewportTest Implementation
//=============================================================================

bool FGorgeousEditorToolkitViewportTest::RunTest(const FString& Parameters)
{
	const FPreviewScene::ConstructionValues SceneSettings = FPreviewScene::ConstructionValues().SetCreatePhysicsScene(false);
	const TSharedRef<FPreviewScene> BoundScene = MakeShared<FPreviewScene>(SceneSettings);
	const TSharedRef<FPreviewScene> FallbackScene = MakeShared<FPreviewScene>(SceneSettings);
	UWorld* BoundWorld = BoundScene->GetWorld();
	UWorld* FallbackWorld = FallbackScene->GetWorld();
	ACameraActor* FirstCamera = BoundWorld->SpawnActor<ACameraActor>();
	ACameraActor* SecondCamera = BoundWorld->SpawnActor<ACameraActor>();
	ACameraActor* OtherWorldCamera = FallbackWorld->SpawnActor<ACameraActor>();
	if (!TestNotNull(TEXT("First camera exists"), FirstCamera) || !TestNotNull(TEXT("Second camera exists"), SecondCamera)
		|| !TestNotNull(TEXT("Fallback camera exists"), OtherWorldCamera))
	{
		return false;
	}
	FirstCamera->SetActorLocation(FVector(400.f, 500.f, 600.f));
	FirstCamera->GetCameraComponent()->SetFieldOfView(35.f);
	SecondCamera->SetActorLocation(FVector(600.f, 500.f, 400.f));
	SecondCamera->GetCameraComponent()->SetFieldOfView(52.f);

	UWorld* ActiveWorld = BoundWorld;
	UWorld* ObservedWorld = nullptr;
	ACameraActor* ObservedPilot = nullptr;
	const TSharedRef<SGorgeousEditorToolkitViewport> Viewport = SNew(SGorgeousEditorToolkitViewport)
		.EditorWorld_Lambda([&ActiveWorld]() { return ActiveWorld; })
		.PreviewScene(FallbackScene)
		.OnWorldChanged_Lambda([&ObservedWorld](UWorld* World) { ObservedWorld = World; })
		.OnPilotedCameraChanged_Lambda([&ObservedPilot](ACameraActor* Camera) { ObservedPilot = Camera; });
	TestTrue(TEXT("The viewport uses a native focusable surface"), Viewport->SupportsKeyboardFocus());
	TestFalse(TEXT("The native selection outline is opt-in"), Viewport->GetViewportClient()->EngineShowFlags.SelectionOutline);
	TestTrue(TEXT("The explicit world takes precedence over the fallback"), Viewport->GetWorld() == BoundWorld);
	Viewport->FrameTarget(FVector(100.f, 200.f, 300.f), FVector::ForwardVector, true);
	const FGorgeousEditorToolkitViewportView FreeView = Viewport->GetView();
	TestTrue(TEXT("The free view frames the requested target"), FreeView.Location.Equals(FVector(-420.f, 200.f, 520.f)));

	TestTrue(TEXT("The viewport pilots a camera in the displayed world"), Viewport->PilotCamera(FirstCamera));
	TestTrue(TEXT("The pilot callback reports the first camera"), ObservedPilot == FirstCamera);
	TestFalse(TEXT("A camera from another world is rejected"), Viewport->PilotCamera(OtherWorldCamera));
	TestTrue(TEXT("A rejected request keeps the current pilot"), Viewport->IsPilotingActor(FirstCamera));
	FirstCamera->SetActorLocation(FVector(450.f, 550.f, 650.f));
	Viewport->GetViewportClient()->Tick(0.f);
	TestTrue(TEXT("The viewport tracks the active camera component"),
		Viewport->GetView().Location.Equals(FirstCamera->GetCameraComponent()->GetComponentLocation()));
	TestTrue(TEXT("Piloting can switch to a second camera"), Viewport->PilotCamera(SecondCamera));
	TestEqual(TEXT("The second camera controls the viewport field of view"), Viewport->GetView().FieldOfView, 52.f);
	Viewport->StopPiloting();
	TestTrue(TEXT("Leaving a switched pilot restores the original free view"), Viewport->GetView().Location.Equals(FreeView.Location)
		&& Viewport->GetView().Rotation.Equals(FreeView.Rotation) && FMath::IsNearlyEqual(Viewport->GetView().FieldOfView, FreeView.FieldOfView));
	TestNull(TEXT("The pilot callback reports the return to free flight"), ObservedPilot);

	TestTrue(TEXT("The original camera can be piloted again"), Viewport->PilotCamera(FirstCamera));
	ActiveWorld = nullptr;
	Viewport->GetViewportClient()->Tick(0.f);
	TestTrue(TEXT("Losing the bound world uses the supplied preview scene"), Viewport->GetWorld() == FallbackWorld);
	TestTrue(TEXT("The world callback reports the replacement world"), ObservedWorld == FallbackWorld);
	TestNull(TEXT("Changing worlds clears the previous pilot"), Viewport->GetPilotedCamera());
	TestTrue(TEXT("Changing worlds restores the previous free view"), Viewport->GetView().Location.Equals(FreeView.Location));
	TestTrue(TEXT("A camera in the displayed preview scene can be piloted"), Viewport->PilotCamera(OtherWorldCamera));
	FallbackWorld->DestroyActor(OtherWorldCamera);
	Viewport->GetViewportClient()->Tick(0.f);
	TestNull(TEXT("Destroying the piloted camera clears the pilot"), Viewport->GetPilotedCamera());
	TestTrue(TEXT("Camera removal restores the free view"), Viewport->GetView().Location.Equals(FreeView.Location));

	const FVector LocationBeforeNavigation = Viewport->GetView().Location;
	Viewport->FrameTarget(LocationBeforeNavigation + FVector(100000.0, 0.0, 0.0), FVector::ForwardVector, false, 0.f, 0.f);
	const FKeyEvent RaiseCamera(EKeys::PageUp, FModifierKeysState(), 0, false, 0, 0);
	// The native viewport records the key state even without a painted window.
	Viewport->GetSceneViewport()->OnKeyDown(FGeometry(), RaiseCamera);
	Viewport->GetViewportClient()->Tick(1.f / 30.f);
	Viewport->GetSceneViewport()->OnKeyUp(FGeometry(), RaiseCamera);
	const FVector LocationAfterNavigation = Viewport->GetView().Location;
	TestTrue(TEXT("The native keyboard control moves the camera up"), LocationAfterNavigation.Z > LocationBeforeNavigation.Z);
	TestTrue(TEXT("Native movement takes priority over animated framing"),
		FMath::IsNearlyEqual(LocationAfterNavigation.X, LocationBeforeNavigation.X));
	Viewport->GetViewportClient()->Tick(1.f / 30.f);
	TestTrue(TEXT("The canceled framing does not resume when the key is released"),
		FMath::IsNearlyEqual(Viewport->GetView().Location.X, LocationAfterNavigation.X));

	const TSharedRef<SGorgeousEditorToolkitViewport> ViewportWithoutFallback = SNew(SGorgeousEditorToolkitViewport)
		.EditorWorld(nullptr)
		.UsePreviewSceneFallback(false);
	TestNull(TEXT("The preview fallback can be disabled"), ViewportWithoutFallback->GetWorld());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGorgeousEditorToolkitViewportActorPickingTest, "GorgeousCore.EditorToolkit.ViewportActorPicking",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

//=============================================================================
// FGorgeousEditorToolkitViewportActorPickingTest Implementation
//=============================================================================

bool FGorgeousEditorToolkitViewportActorPickingTest::RunTest(const FString& Parameters)
{
	const FPreviewScene::ConstructionValues SceneSettings = FPreviewScene::ConstructionValues().SetCreatePhysicsScene(false);
	const TSharedRef<FPreviewScene> Scene = MakeShared<FPreviewScene>(SceneSettings);
	const TSharedRef<FPreviewScene> OtherScene = MakeShared<FPreviewScene>(SceneSettings);
	UWorld* ActiveWorld = Scene->GetWorld();
	ACameraActor* Camera = ActiveWorld->SpawnActor<ACameraActor>();
	AActor* OtherActor = OtherScene->GetWorld()->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("The displayed scene contains a camera"), Camera)
		|| !TestNotNull(TEXT("Another world contains an actor"), OtherActor))
	{
		return false;
	}

	AActor* PickedActor = nullptr;
	int32 PickCount = 0;
	int32 MarkerQueryCount = 0;
	const TSharedRef<SGorgeousEditorToolkitViewport> Viewport = SNew(SGorgeousEditorToolkitViewport)
		.EditorWorld_Lambda([&ActiveWorld]() { return ActiveWorld; })
		.PreviewScene(Scene)
		.ShowNativeSelectionOutline(true)
		.PointMarkers_Lambda([&MarkerQueryCount]() -> TArray<FVector>
		{
			++MarkerQueryCount;
			return { FVector(100.f, 200.f, 300.f) };
		})
		.OnActorPicked_Lambda([&](AActor* Actor)
		{
			++PickCount;
			PickedActor = Actor;
			return PickCount == 1;
		});

	const TSharedPtr<FEditorViewportClient> Client = Viewport->GetViewportClient();
	TestTrue(TEXT("The opt-in enables the native selection render pass"),
		Client->EngineShowFlags.Selection && Client->EngineShowFlags.SelectionOutline);
	FSceneViewFamilyContext ViewFamily(FSceneViewFamily::ConstructionValues(
		Viewport->GetSceneViewport().Get(), Scene->GetScene(), Client->EngineShowFlags));
	FSceneViewInitOptions ViewOptions;
	ViewOptions.ViewFamily = &ViewFamily;
	ViewOptions.SetViewRectangle(FIntRect(0, 0, 320, 200));
	FSceneView View(ViewOptions);
	const TRefCountPtr<HActor> CameraHit = new HActor(Camera, nullptr);
	const TRefCountPtr<HActor> ForeignHit = new HActor(OtherActor, nullptr);
	const FGorgeousEditorToolkitViewportView FreeView = Viewport->GetView();

	// Drive the viewport client's native hit-proxy callback without requiring a rendered hit buffer.
	Client->ProcessClick(View, CameraHit.GetReference(), EKeys::LeftMouseButton, IE_Released, 20, 20);
	TestEqual(TEXT("An unmodified left click reports the rendered camera"), PickedActor, static_cast<AActor*>(Camera));
	TestNull(TEXT("Picking a camera never starts piloting"), Viewport->GetPilotedCamera());
	TestTrue(TEXT("Picking preserves the free camera pose"), Viewport->GetView().Location.Equals(FreeView.Location)
		&& Viewport->GetView().Rotation.Equals(FreeView.Rotation));
	TestNull(TEXT("The consumer can choose when to display a highlight"), Viewport->GetHighlightedActor());

	Client->ProcessClick(View, CameraHit.GetReference(), EKeys::RightMouseButton, IE_Released, 20, 20);
	Client->ProcessClick(View, CameraHit.GetReference(), EKeys::LeftMouseButton, IE_Pressed, 20, 20);
	Client->ProcessClick(View, nullptr, EKeys::LeftMouseButton, IE_Released, 20, 20);
	Client->ProcessClick(View, ForeignHit.GetReference(), EKeys::LeftMouseButton, IE_Released, 20, 20);
	const FKeyEvent Alt(EKeys::LeftAlt, FModifierKeysState(), 0, false, 0, 0);
	Viewport->GetSceneViewport()->OnKeyDown(FGeometry(), Alt);
	Client->ProcessClick(View, CameraHit.GetReference(), EKeys::LeftMouseButton, IE_Released, 20, 20);
	Viewport->GetSceneViewport()->OnKeyUp(FGeometry(), Alt);
	TestEqual(TEXT("Right click, modifiers, empty hits and foreign actors bypass the picker"), PickCount, 1);
	Client->ProcessClick(View, CameraHit.GetReference(), EKeys::LeftMouseButton, IE_Released, 20, 20);
	TestEqual(TEXT("The consumer can decline a valid actor pick"), PickCount, 2);
	TestNull(TEXT("A declined pick does not display a highlight"), Viewport->GetHighlightedActor());

	Viewport->SetHighlightedActor(Camera);
	TestEqual(TEXT("The native viewport retains the local highlight"), Viewport->GetHighlightedActor(), static_cast<AActor*>(Camera));

	struct FOverlayElementCollector final : FSimpleElementCollector
	{
		virtual bool IsHitTesting() override { return bHitTesting; }
		bool bHitTesting = false;
	};
	FOverlayElementCollector ForegroundElements;
	ForegroundElements.View = &View;
	Client->Draw(&View, &ForegroundElements);
	TestEqual(TEXT("The point provider is queried when drawing the viewport"), MarkerQueryCount, 1);
	TestTrue(TEXT("The wire diamond draws in the foreground"), ForegroundElements.HasPrimitives(SDPG_Foreground));
	FOverlayElementCollector HitProxyElements;
	HitProxyElements.View = &View;
	HitProxyElements.bHitTesting = true;
	Client->Draw(&View, &HitProxyElements);
	TestEqual(TEXT("The point provider is skipped during the hit-proxy pass"), MarkerQueryCount, 1);

	ActiveWorld = OtherScene->GetWorld();
	Client->Tick(0.f);
	TestNull(TEXT("A world change clears the local highlight"), Viewport->GetHighlightedActor());
	ActiveWorld = Scene->GetWorld();
	Client->Tick(0.f);
	TestNull(TEXT("Returning to the previous world does not restore its old highlight"), Viewport->GetHighlightedActor());
	Viewport->SetHighlightedActor(Camera);
	Scene->GetWorld()->DestroyActor(Camera);
	TestNull(TEXT("Destroying an actor removes its local highlight"), Viewport->GetHighlightedActor());
	return true;
}

#endif
