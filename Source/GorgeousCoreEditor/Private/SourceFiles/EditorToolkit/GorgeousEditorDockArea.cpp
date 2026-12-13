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
#include "EditorToolkit/GorgeousEditorDockArea.h"

//<=============================--- Includes ---=============================>
#include "EditorToolkit/GorgeousEditorToolkit.h"
#include "Layout/ArrangedChildren.h"
#include "Layout/Children.h"
#include "Layout/WidgetPath.h"
#include "Rendering/DrawElements.h"
#include "Styling/AppStyle.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
//<-------------------------------------------------------------------------->

void SGorgeousEditorDockTab::Construct(const FArguments& InArgs)
{
	SDockTab::Construct(InArgs);
	GenericTabStyle = MajorTabStyle = &FGorgeousEditorToolkitStyle::GetDockTabStyle();
}

void SGorgeousEditorDockTab::Tick(const FGeometry& Geometry, double Time, float DeltaTime)
{
	SDockTab::Tick(Geometry, Time, DeltaTime);
	const TSharedPtr<SWidget> Well = GetParentWidget();
	if (!Well || StyledWell == Well)
	{
		return;
	}
	// The native stack draws a separate full-width header behind its well. Follow its foreground tab
	// so mixed stacks return to their native header as soon as a foreign tab is active.
	for (TSharedPtr<SWidget> Parent = Well; Parent; Parent = Parent->GetParentWidget())
	{
		if (Parent->GetType() != TEXT("SDockingTabStack"))
		{
			continue;
		}
		StyledWell = Well;
		FChildren* Stack = Parent->GetChildren();
		if (Stack->Num() != 1 || Stack->GetChildAt(0)->GetType() != TEXT("SVerticalBox")) { break; }
		FChildren* Sections = Stack->GetChildAt(0)->GetChildren();
		if (!Sections->Num() || Sections->GetChildAt(0)->GetType() != TEXT("SBorder")) { break; }
		const auto Header = StaticCastSharedRef<SBorder>(Sections->GetChildAt(0));
		const FSlateBrush* Original = Header->GetBorderImage();
		if (Original != FAppStyle::GetBrush("Brushes.Background") && Original != FAppStyle::GetBrush("Brushes.Title")) { break; }
		const TWeakPtr<SWidget> WeakWell = Well;
		Header->SetBorderImage(TAttribute<const FSlateBrush*>::CreateLambda([Original, WeakWell]
		{
			if (const auto Tabs = WeakWell.Pin())
			{
				FChildren* Children = Tabs->GetChildren();
				for (int32 Index = 0; Index < Children->Num(); ++Index)
				{
					const auto Child = Children->GetChildAt(Index);
					if (Child->GetType() == TEXT("SGorgeousEditorDockTab") && StaticCastSharedRef<SDockTab>(Child)->IsForeground())
					{
						return &FGorgeousEditorToolkitStyle::GetDockTabStyle().TabWellBrush;
					}
				}
			}
			return Original;
		}));
		break;
	}
}

namespace GorgeousEditorDockArea
{
	// A restored SDockingArea nests its splitter in layout boxes. SDockingSplitter owns its splitter directly.
	// Only inspect docking chrome. Each tab stack is a leaf regardless of the widgets in its tabs.
	static TSharedPtr<SSplitter> FindSplitter(const TSharedRef<SWidget>& Widget)
	{
		const FName Type = Widget->GetType();
		if (Type == TEXT("SSplitter"))
		{
			return StaticCastSharedRef<SSplitter>(Widget);
		}
		if (Type == TEXT("SDockingArea") || Type == TEXT("SDockingSplitter") || Type == TEXT("SOverlay") || Type == TEXT("SHorizontalBox"))
		{
			FChildren* Children = Widget->GetChildren();
			for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
			{
				if (const auto Found = FindSplitter(Children->GetChildAt(Index)))
				{
					return Found;
				}
			}
		}
		return nullptr;
	}

	static FSlateRect GetGap(const FArrangedWidget& Before, const FArrangedWidget& After, EOrientation Orientation)
	{
		const FSlateRect A = Before.Geometry.GetLayoutBoundingRect();
		const FSlateRect B = After.Geometry.GetLayoutBoundingRect();
		return Orientation == Orient_Horizontal
			? FSlateRect(A.Right, FMath::Max(A.Top, B.Top), B.Left, FMath::Min(A.Bottom, B.Bottom))
			: FSlateRect(FMath::Max(A.Left, B.Left), A.Bottom, FMath::Min(A.Right, B.Right), B.Top);
	}

	class SGorgeousDockDividers : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SGorgeousDockDividers) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, const TSharedRef<SSplitter>& InRoot)
		{
			Root = InRoot;
			SetVisibility(EVisibility::HitTestInvisible);
			// Only the ink repaints when a native splitter or tab moves. The dock contents retain their own caches.
			ForceVolatile(true);
		}

		void RememberPointer(const FPointerEvent& Event)
		{
			const FWidgetPath* Path = Event.GetEventPath();
			if (!Path || !Path->IsValid() || Path->GetLastWidget()->GetType() != TEXT("SSplitter"))
			{
				ActiveChild.Reset();
				return;
			}
			const TSharedRef<SSplitter> Splitter = StaticCastSharedRef<SSplitter>(Path->GetLastWidget());
			const FGeometry& Geometry = Splitter->GetTickSpaceGeometry();
			FArrangedChildren Slots(EVisibility::Visible);
			Splitter->ArrangeChildren(Geometry, Slots);
			for (int32 Index = 1; Index < Slots.Num(); ++Index)
			{
				const FSlateRect Gap = GetGap(Slots[Index - 1], Slots[Index], Splitter->GetOrientation());
				if (Gap.ContainsPoint(Event.GetScreenSpacePosition()))
				{
					ActiveChild = Slots[Index].Widget;
					return;
				}
			}
			ActiveChild.Reset();
		}

		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

		virtual int32 OnPaint(const FPaintArgs&, const FGeometry&, const FSlateRect& Cull, FSlateWindowElementList& Out,
			int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override
		{
			if (const auto Native = Root.Pin())
			{
				PaintSplitter(*Native, Cull, Out, Layer, Style, bEnabled);
			}
			return Layer;
		}

	private:
		void PaintSplitter(SSplitter& Splitter, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer,
			const FWidgetStyle& WidgetStyle, bool bEnabled) const
		{
			// The native content is the preceding overlay slot, so these are this paint pass's window coordinates.
			const FGeometry& Geometry = Splitter.GetPaintSpaceGeometry();
			FArrangedChildren Slots(EVisibility::Visible);
			Splitter.ArrangeChildren(Geometry, Slots);
			const auto& Style = FGorgeousEditorToolkitStyle::GetSplitterStyle();
			for (int32 Index = 0; Index < Slots.Num(); ++Index)
			{
				const auto& Slot = Slots[Index];
				if (Slot.Widget->GetType() == TEXT("SDockingSplitter"))
				{
					if (const auto Nested = FindSplitter(Slot.Widget))
					{
						PaintSplitter(*Nested, Cull, Out, Layer, WidgetStyle, bEnabled);
					}
				}
				if (Index == 0)
				{
					continue;
				}
				const FSlateRect Gap = GetGap(Slots[Index - 1], Slot, Splitter.GetOrientation());
				if (Gap.IsEmpty() || !FSlateRect::DoRectanglesIntersect(Gap, Cull))
				{
					continue;
				}
				const bool bActive = ActiveChild == Slot.Widget && (Splitter.IsDirectlyHovered() || Splitter.HasMouseCapture());
				const FSlateBrush& Brush = bActive ? Style.HandleHighlightBrush : Style.HandleNormalBrush;
				const FVector2f Start = Geometry.AbsoluteToLocal(Gap.GetTopLeft());
				const FVector2f Size = FVector2f(Geometry.AbsoluteToLocal(Gap.GetBottomRight())) - Start;
				FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Start)), &Brush,
					bEnabled ? ESlateDrawEffect::None : ESlateDrawEffect::DisabledEffect,
					WidgetStyle.GetColorAndOpacityTint() * Brush.GetTint(WidgetStyle));
			}
		}

		TWeakPtr<SSplitter> Root;
		TWeakPtr<SWidget> ActiveChild;
	};

	class SGorgeousDockFrame : public SOverlay
	{
	public:
		SLATE_BEGIN_ARGS(SGorgeousDockFrame) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, const TSharedRef<SWidget>& Area, const TSharedRef<SSplitter>& Root)
		{
			SetVisibility(EVisibility::SelfHitTestInvisible);
			SOverlay::Construct(SOverlay::FArguments()
				+ SOverlay::Slot()[Area]
				+ SOverlay::Slot()[SAssignNew(Dividers, SGorgeousDockDividers, Root)]);
		}

		virtual FReply OnMouseMove(const FGeometry&, const FPointerEvent& Event) override
		{
			Dividers->RememberPointer(Event);
			return FReply::Unhandled();
		}

		virtual FReply OnPreviewMouseButtonDown(const FGeometry&, const FPointerEvent& Event) override
		{
			Dividers->RememberPointer(Event);
			return FReply::Unhandled();
		}

	private:
		TSharedPtr<SGorgeousDockDividers> Dividers;
	};

	TSharedRef<SWidget> Decorate(const TSharedRef<SWidget>& DockArea)
	{
		if (DockArea->GetType() == TEXT("SDockingArea"))
		{
			if (const auto Root = FindSplitter(DockArea))
			{
				return SNew(SGorgeousDockFrame, DockArea, Root.ToSharedRef());
			}
		}
		return DockArea;
	}
}