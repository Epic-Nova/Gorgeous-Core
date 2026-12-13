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

//<=============================--- Includes ---=============================>
#include "EditorToolkit/GorgeousEditorToolkit.h"
#include "EditorToolkit/GorgeousEditorToolkitShell.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/HittestGrid.h"
#include "Layout/WidgetPath.h"
#include "Misc/ScopeExit.h"
#include "Widgets/Docking/SDockTab.h"
#include "EditorToolkit/SGorgeousEditorToolkitLibrary.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"
#include "Layout/ArrangedChildren.h"
#include "Layout/Children.h"
#include "Misc/AutomationTest.h"
#include "Rendering/DrawElements.h"
#include "Styling/AppStyle.h"
#include "Types/PaintArgs.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScrollBar.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/SWindow.h"
//<-------------------------------------------------------------------------->

namespace GorgeousToolkitScrollingTest
{
	TSharedPtr<SWidget> Find(const TSharedRef<SWidget>& Root, TFunctionRef<bool(SWidget&)> Matches)
	{
		if (Matches(Root.Get()))
		{
			return Root;
		}
		FChildren* Children = Root->GetAllChildren();
		for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
		{
			if (TSharedPtr<SWidget> Match = Find(Children->GetChildAt(Index), Matches))
			{
				return Match;
			}
		}
		return nullptr;
	}

	bool UsesThumbBrush(SScrollBar& Bar, const FGeometry& Geometry, const FSlateBrush& Expected)
	{
		Bar.Tick(Geometry, 1., 1.f / 60.f);
		return Find(Bar.AsShared(), [&Expected](SWidget& Widget)
		{
			return Widget.GetType() == TEXT("SBorder") && static_cast<SBorder&>(Widget).GetBorderImage() == &Expected;
		}).IsValid();
	}

	bool PaintsHandle(SSplitter& Splitter, const TSharedRef<SWindow>& Window, const FGeometry& Geometry, FLinearColor Color)
	{
		FSlateWindowElementList Elements(Window);
		const FPaintArgs Args(&Window.Get(), Window->GetHittestGrid(), FVector2f::ZeroVector, 1., 1.f / 60.f);
		Splitter.OnPaint(Args, Geometry, Geometry.GetLayoutBoundingRect(), Elements, 0, FWidgetStyle(), true);
		const auto& Boxes = Elements.GetUncachedDrawElements().Get<static_cast<uint8>(EElementType::ET_RoundedBox)>();
		return Boxes.ContainsByPredicate([Color](const FSlateRoundedBoxElement& Box)
		{
			return Box.GetTint().Equals(Color) && FMath::IsNearlyEqual(Box.GetLocalSize().X, FGorgeousEditorToolkitStyle::SplitterHandleSize);
		});
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGorgeousEditorToolkitScrollingTest, "GorgeousCore.EditorToolkit.ScrollingAndSplitters",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGorgeousEditorToolkitScrollingTest::RunTest(const FString& Parameters)
{
	using namespace GorgeousToolkitScrollingTest;

	const FScrollBarStyle& Native = FAppStyle::Get().GetWidgetStyle<FScrollBarStyle>("ScrollBar");
	const FLinearColor NativeThumb = Native.NormalThumbImage.TintColor.GetSpecifiedColor();
	const FLinearColor NativeHandle = FCoreStyle::Get().GetWidgetStyle<FSplitterStyle>("Splitter").HandleNormalBrush.TintColor.GetSpecifiedColor();
	const auto& StudioBar = FGorgeousEditorToolkitStyle::GetScrollBarStyle();
	const auto& StudioDivider = FGorgeousEditorToolkitStyle::GetSplitterStyle();

	const TSharedRef<SGorgeousEditorToolkitLibrary> Library = SNew(SGorgeousEditorToolkitLibrary).EnableSearch(false);
	FGorgeousEditorToolkitWorkspace Workspace;
	Workspace.Library = Library;
	const TSharedRef<SWidget> Content = FGorgeousEditorToolkit::MakeWorkspace(SNew(SSpacer), Workspace);
	const TSharedPtr<SSplitter> Divider = StaticCastSharedPtr<SSplitter>(Find(Content, [](SWidget& W) { return W.GetType() == TEXT("SSplitter"); }));
	const TSharedPtr<SScrollBox> Scroll = StaticCastSharedPtr<SScrollBox>(Find(Library, [](SWidget& W) { return W.GetType() == TEXT("SScrollBox"); }));
	const TSharedPtr<SScrollBar> Bar = StaticCastSharedPtr<SScrollBar>(Find(Library, [](SWidget& W) { return W.GetType() == TEXT("SScrollBar"); }));
	if (!TestTrue(TEXT("The real workspace and its library supply native resize and scroll controls"), Divider && Scroll && Bar))
	{
		return false;
	}

	Scroll->AddSlot()[SNew(SSpacer).Size(FVector2D(40.f, 900.f))];
	const FGeometry Geometry = FGeometry::MakeRoot(FVector2f(850.f, 200.f), FSlateLayoutTransform());
	const TSharedRef<SWindow> Window = SNew(SWindow).ClientSize(Geometry.GetLocalSize());
	Window->SetContent(Content);
	Window->SlatePrepass(1.f);

	FArrangedChildren Slots(EVisibility::Visible);
	Divider->ArrangeChildren(Geometry, Slots);
	if (!TestEqual(TEXT("Two workspace columns are available for real resizing"), Slots.Num(), 2))
	{
		return false;
	}
	const float StartWidth = Slots[0].Geometry.GetLocalSize().X;
	const float StartOfPreview = Slots[1].Geometry.GetAbsolutePosition().X;
	TestTrue(TEXT("The idle divider is visible between both columns"), FMath::IsNearlyEqual(StartOfPreview - StartWidth, FGorgeousEditorToolkitStyle::SplitterHandleSize, 1.f)
		&& PaintsHandle(*Divider, Window, Geometry, StudioDivider.HandleNormalBrush.TintColor.GetSpecifiedColor()));

	const TSet<FKey> Held{EKeys::LeftMouseButton};
	const TSet<FKey> Released;
	const FVector2f Edge(StartWidth - 1.f, 40.f);
	const FPointerEvent Hover(0, Edge, Edge - FVector2f(5.f, 0.f), Released, EKeys::Invalid, 0.f, FModifierKeysState());
	Divider->OnMouseMove(Geometry, Hover);
	TestTrue(TEXT("Hovering the larger hit target paints the studio highlight"), PaintsHandle(*Divider, Window, Geometry, FGorgeousEditorToolkitStyle::GetAccent()));
	const FPointerEvent Press(0, Edge, Edge, Held, EKeys::LeftMouseButton, 0.f, FModifierKeysState());
	TestTrue(TEXT("Pressing the grip captures the pointer for resizing"), Divider->OnMouseButtonDown(Geometry, Press).GetMouseCaptor() == Divider);
	const FVector2f Moved = Edge + FVector2f(70.f, 0.f);
	const FPointerEvent Drag(0, Moved, Edge, Held, EKeys::Invalid, 0.f, FModifierKeysState());
	Divider->OnMouseMove(Geometry, Drag);
	FArrangedChildren Resized(EVisibility::Visible);
	Divider->ArrangeChildren(Geometry, Resized);
	TestTrue(TEXT("Dragging resizes the library and keeps the grip highlighted"), Resized[0].Geometry.GetLocalSize().X > StartWidth + 50.f
		&& PaintsHandle(*Divider, Window, Geometry, FGorgeousEditorToolkitStyle::GetAccent()));
	const FPointerEvent Release(0, Moved, Moved, Released, EKeys::LeftMouseButton, 0.f, FModifierKeysState());
	TestTrue(TEXT("Releasing finishes the resize"), Divider->OnMouseButtonUp(Geometry, Release).IsEventHandled());
	Divider->OnMouseLeave(Release);
	TestTrue(TEXT("The released divider returns to the idle brush"), PaintsHandle(*Divider, Window, Geometry, StudioDivider.HandleNormalBrush.TintColor.GetSpecifiedColor()));

	Scroll->Tick(Geometry, 1., 1.f / 60.f);
	const FGeometry BarGeometry = FGeometry::MakeRoot(FVector2f(16.f, 200.f), FSlateLayoutTransform());
	TestTrue(TEXT("The library's scroll thumb uses the normal studio brush"), Bar->IsNeeded() && UsesThumbBrush(*Bar, BarGeometry, StudioBar.NormalThumbImage));
	const FPointerEvent Wheel(0, Edge, Edge, Released, EKeys::Invalid, -1.f, FModifierKeysState());
	TestTrue(TEXT("Wheel input scrolls overflowing library content"), Scroll->OnMouseWheel(Geometry, Wheel).IsEventHandled() && Scroll->GetScrollOffset() > 0.f);
	Scroll->Tick(Geometry, 1., 1.f / 60.f);
	Bar->OnMouseEnter(BarGeometry, Hover);
	TestTrue(TEXT("Pointer entry selects the hovered studio thumb"), UsesThumbBrush(*Bar, BarGeometry, StudioBar.HoveredThumbImage));
	const FVector2f TrackPoint(8.f, 144.f);
	const FPointerEvent TrackPress(0, TrackPoint, TrackPoint, Held, EKeys::LeftMouseButton, 0.f, FModifierKeysState());
	const float BeforeTrackPress = Scroll->GetScrollOffset();
	TestTrue(TEXT("Pressing the scroll track captures it and moves the actual library"), Bar->OnMouseButtonDown(BarGeometry, TrackPress).GetMouseCaptor() == Bar
		&& Scroll->GetScrollOffset() > BeforeTrackPress);
	TestTrue(TEXT("The captured thumb paints the dragged studio brush"), Bar->IsScrolling() && UsesThumbBrush(*Bar, BarGeometry, StudioBar.DraggedThumbImage));
	Bar->OnMouseButtonUp(BarGeometry, Release);
	Bar->OnMouseLeave(Release);
	TestTrue(TEXT("The released thumb returns to its normal brush"), !Bar->IsScrolling() && UsesThumbBrush(*Bar, BarGeometry, StudioBar.NormalThumbImage));

	const TSharedRef<SScrollBar> Unrelated = SNew(SScrollBar);
	TestTrue(TEXT("A separate native widget keeps the engine brush"), UsesThumbBrush(Unrelated.Get(), BarGeometry, Native.NormalThumbImage));
	TestTrue(TEXT("The engine scrollbar and splitter styles retain their original colors"), Native.NormalThumbImage.TintColor.GetSpecifiedColor() == NativeThumb
		&& FCoreStyle::Get().GetWidgetStyle<FSplitterStyle>("Splitter").HandleNormalBrush.TintColor.GetSpecifiedColor() == NativeHandle);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGorgeousEditorDockAreaTest, "GorgeousCore.EditorToolkit.DockTabAppearance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGorgeousEditorDockAreaTest::RunTest(const FString& Parameters)
{
	using namespace GorgeousToolkitScrollingTest;

	const FName Left(TEXT("GorgeousDockAppearance.Library"));
	const FName Right(TEXT("GorgeousDockAppearance.Story"));
	const FName Extra(TEXT("GorgeousDockAppearance.Details"));
	const FName Bottom(TEXT("GorgeousDockAppearance.Timeline"));
	const auto Pane = []() -> TSharedRef<SWidget> { return SNew(SSpacer); };
	const TArray<FGorgeousEditorToolkitPanel> Panels{
		{Left, FText::FromName(Left), Pane}, {Right, FText::FromName(Right), Pane},
		{Extra, FText::FromName(Extra), Pane}, {Bottom, FText::FromName(Bottom), Pane}
	};
	const auto Window = SNew(SWindow).ClientSize(FVector2D(820.f, 390.f)).CreateTitleBar(false)
		.SupportsMaximize(false).SupportsMinimize(false).ActivationPolicy(EWindowActivationPolicy::Never);
	auto& Slate = FSlateApplication::Get();
	Slate.AddWindow(Window);
	const auto Owner = SNew(SDockTab).TabRole(ETabRole::NomadTab);
	const auto Shell = SNew(SGorgeousEditorToolkitShell).OwnerTab(Owner).ParentWindow(Window).Panels(Panels)
		.MakeDefaultLayout([=]
		{
			return FTabManager::NewLayout(TEXT("GorgeousDockAppearance.Test"))->AddArea(FTabManager::NewPrimaryArea()
				->SetOrientation(Orient_Horizontal)
				->Split(FTabManager::NewStack()->AddTab(Left, ETabState::OpenedTab))
				->Split(FTabManager::NewSplitter()->SetOrientation(Orient_Vertical)
					->Split(FTabManager::NewStack()->AddTab(Right, ETabState::OpenedTab)->AddTab(Extra, ETabState::OpenedTab))
					->Split(FTabManager::NewStack()->AddTab(Bottom, ETabState::OpenedTab))));
		});
	Window->SetContent(Shell);
	ON_SCOPE_EXIT { Shell->Shutdown(); Slate.DestroyWindowImmediately(Window); };
	Slate.Tick(ESlateTickType::Widgets);
	Slate.Tick(ESlateTickType::Widgets);

	const auto Root = StaticCastSharedPtr<SSplitter>(Find(Shell, [](SWidget& W) { return W.GetType() == TEXT("SSplitter"); }));
	const auto Ink = Find(Shell, [](SWidget& W) { return W.GetType() == TEXT("SGorgeousDockDividers"); });
	const auto Tab = Shell->FindPanel(Right);
	const auto Other = Shell->FindPanel(Extra);
	if (!TestTrue(TEXT("The actual primary dock area contains a native horizontal divider, paint layer and sibling tabs"),
		Root && Root->GetOrientation() == Orient_Horizontal && Ink && Tab && Other))
	{
		return false;
	}
	TestTrue(TEXT("The divider layer is excluded from all hit tests"), Ink->GetVisibility() == EVisibility::HitTestInvisible);
	const auto& Style = FGorgeousEditorToolkitStyle::GetDockTabStyle();
	TestTrue(TEXT("The child tab supplies studio surfaces to its native stack and the unrelated owner keeps engine brushes"),
		Tab->GetContentAreaBrush() == &Style.ContentAreaBrush && Tab->GetTabWellBrush() == &Style.TabWellBrush
		&& Owner->GetContentAreaBrush() != &Style.ContentAreaBrush && Owner->GetTabWellBrush() != &Style.TabWellBrush);

	const auto WellBackground = Find(Shell, [&Style](SWidget& Widget)
	{
		return Widget.GetType() == TEXT("SBorder") && static_cast<SBorder&>(Widget).GetBorderImage() == &Style.TabWellBrush;
	});
	TestTrue(TEXT("The actual spare width of the dock tab header paints the studio well background"), WellBackground.IsValid());

	const auto UsesHeader = [&](const TSharedRef<SDockTab>& Target, const FSlateBrush& Expected)
	{
		FSlateWindowElementList Draw(Window);
		const FGeometry& Geometry = Target->GetPaintSpaceGeometry();
		const FPaintArgs Args(&Window.Get(), Window->GetHittestGrid(), FVector2f::ZeroVector, 2., 1.f / 60.f);
		Target->MarkPrepassAsDirty();
		Target->SlatePrepass(1.f);
		Target->Paint(Args, Geometry, Geometry.GetLayoutBoundingRect(), Draw, 0, FWidgetStyle(), true);
		const auto& Boxes = Draw.GetUncachedDrawElements().Get<static_cast<uint8>(EElementType::ET_RoundedBox)>();
		return Boxes.ContainsByPredicate([&Expected](const FSlateRoundedBoxElement& Box)
		{
			return Box.GetTint().Equals(Expected.TintColor.GetSpecifiedColor());
		});
	};
	Tab->ActivateInParent(ETabActivationCause::UserClickedOnTab);
	TestTrue(TEXT("Native activation paints the active and inactive tab headers"), UsesHeader(Tab.ToSharedRef(), Style.ForegroundBrush)
		&& UsesHeader(Other.ToSharedRef(), Style.NormalBrush));
	const TSet<FKey> Up;
	const TSet<FKey> Held{EKeys::LeftMouseButton};
	const FPointerEvent Enter(0, FVector2f::ZeroVector, FVector2f::ZeroVector, Up, EKeys::Invalid, 0.f, FModifierKeysState());
	Other->OnMouseEnter(Other->GetTickSpaceGeometry(), Enter);
	TestTrue(TEXT("An inactive native tab paints its hover brush"), UsesHeader(Other.ToSharedRef(), Style.HoveredBrush));
	Other->OnMouseLeave(Enter);

	auto CountDividers = [&](FLinearColor Color)
	{
		FSlateWindowElementList Draw(Window);
		const FGeometry& Geometry = Ink->GetPaintSpaceGeometry();
		const FPaintArgs Args(&Window.Get(), Window->GetHittestGrid(), FVector2f::ZeroVector, 2., 1.f / 60.f);
		Ink->Paint(Args, Geometry, Geometry.GetLayoutBoundingRect(), Draw, 0, FWidgetStyle(), true);
		int32 Count = 0;
		const auto& Boxes = Draw.GetUncachedDrawElements().Get<static_cast<uint8>(EElementType::ET_RoundedBox)>();
		for (const auto& Box : Boxes)
		{
			if (Box.GetTint().Equals(Color)) { ++Count; }
		}
		return Count;
	};
	const auto& Handles = FGorgeousEditorToolkitStyle::GetSplitterStyle();
	TestEqual(TEXT("The decorator draws only the two actual nested docking gaps"), CountDividers(Handles.HandleNormalBrush.TintColor.GetSpecifiedColor()), 2);

	FArrangedChildren Slots(EVisibility::Visible);
	Root->ArrangeChildren(Root->GetTickSpaceGeometry(), Slots);
	if (!TestEqual(TEXT("The native primary split retains both dock stacks"), Slots.Num(), 2)) { return false; }
	const FSlateRect A = Slots[0].Geometry.GetLayoutBoundingRect();
	const FSlateRect B = Slots[1].Geometry.GetLayoutBoundingRect();
	const FVector2f Grip((A.Right + B.Left) * .5f, (A.Top + A.Bottom) * .5f);
	auto Hit = Window->GetHittestGrid().GetBubblePath(Grip, 0.f, false);
	const FWidgetPath Path(Hit);
	if (!TestTrue(TEXT("Hit testing the painted divider reaches the native splitter"), Path.IsValid() && Path.GetLastWidget() == Root)) { return false; }
	const FPointerEvent Hover(0, Grip, Grip - FVector2f(5.f, 0.f), Up, EKeys::Invalid, 0.f, FModifierKeysState());
	Slate.RoutePointerMoveEvent(Path, Hover, false);
	TestEqual(TEXT("Only the native divider under the pointer gains the hover accent"), CountDividers(FGorgeousEditorToolkitStyle::GetAccent()), 1);
	const FPointerEvent Press(0, Grip, Grip, Held, EKeys::LeftMouseButton, 0.f, FModifierKeysState());
	Slate.RoutePointerDownEvent(Path, Press);
	const float Before = Root->SlotAt(0).GetSizeValue();
	const FVector2f End = Grip + FVector2f(62.f, 0.f);
	const FPointerEvent Move(0, End, Grip, Held, EKeys::Invalid, 0.f, FModifierKeysState());
	Slate.RoutePointerMoveEvent(Path, Move, false);
	TestTrue(TEXT("The captured native splitter modifies its persistent ratio while its painted grip remains active"),
		Root->HasMouseCapture() && Root->SlotAt(0).GetSizeValue() > Before && CountDividers(FGorgeousEditorToolkitStyle::GetAccent()) == 1);
	const FPointerEvent Release(0, End, End, Up, EKeys::LeftMouseButton, 0.f, FModifierKeysState());
	Slate.RoutePointerUpEvent(Path, Release);
	TestFalse(TEXT("Native resize releases mouse capture"), Root->HasMouseCapture());
	return true;
}

#endif