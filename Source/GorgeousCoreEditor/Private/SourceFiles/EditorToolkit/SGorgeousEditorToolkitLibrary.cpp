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
#include "EditorToolkit/SGorgeousEditorToolkitLibrary.h"
#include "EdGraph/EdGraphSchema.h"
#include "GraphEditor.h"
#include "SGraphPanel.h"

//<=============================--- Includes ---=============================>
//<--------------------------=== Module Includes ===------------------------->
#include "EditorToolkit/GorgeousEditorToolkit.h"
#include "EditorToolkit/GorgeousEditorToolkitControls.h"
#include "EditorToolkit/SGorgeousEditorToolkitSearchBox.h"
//<--------------------------=== Engine Includes ===------------------------->
#include "Algo/AllOf.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "EdGraph/EdGraph.h"
#include "GraphEditorDragDropAction.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Styling/AppStyle.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
//<-------------------------------------------------------------------------->

#define LOCTEXT_NAMESPACE "GorgeousEditorToolkitLibrary"

//=============================================================================
// Helpers
//=============================================================================

namespace
{
	bool CanPlace(const UEdGraph& Graph)
	{
		const TSharedPtr<SGraphEditor> Editor = SGraphEditor::FindGraphEditorForGraph(&Graph);
		const SGraphPanel* Panel = Editor ? Editor->GetGraphPanel() : nullptr;
		return Graph.bEditable && (!Panel || Panel->IsGraphEditable());
	}

	struct FLibraryPlacementAction final : FEdGraphSchemaAction
	{
		explicit FLibraryPlacementAction(const FGorgeousEditorToolkitLibraryEntry& InEntry)
			: FEdGraphSchemaAction(InEntry.Group, InEntry.Label, InEntry.Description, 0), Entry(InEntry) {}

		virtual const FSlateBrush* GetPaletteIcon() const override { return Entry.Icon; }

		virtual UEdGraphNode* PerformAction(UEdGraph* Graph, UEdGraphPin* Pin, const FVector2f& Position, bool bSelectNewNode) override
		{
			if (Graph && !Pin && Entry.PlacementTarget.Get() == Graph && CanPlace(*Graph))
			{
				Entry.Placement.ExecuteIfBound(Position);
			}
			return nullptr;
		}

		FGorgeousEditorToolkitLibraryEntry Entry;
	};

	class FLibraryGraphPlacement final : public FGraphEditorDragDropAction
	{
	public:
		DRAG_DROP_OPERATOR_TYPE(FLibraryGraphPlacement, FGraphEditorDragDropAction)
		using FGraphEditorDragDropAction::Construct;

		FLibraryGraphPlacement(UEdGraph& Graph, FText InLabel, FGorgeousEditorToolkitLibraryEntry::FOnGraphPlacement InAction)
			: Target(&Graph), Label(MoveTemp(InLabel)), Action(MoveTemp(InAction))
		{
		}

		virtual void HoverTargetChanged() override
		{
			SetDropTargetValid(Target.IsValid() && Target.Get() == GetHoveredGraph() && Action.IsBound());
			SetSimpleFeedbackMessage(FAppStyle::GetBrush(TEXT("Graph.ConnectorFeedback.NewNode")), FLinearColor::White, Label);
		}

		virtual FReply DroppedOnPanel(const TSharedRef<SWidget>& Panel, const FVector2f& ScreenPosition,
			const FVector2f& GraphPosition, UEdGraph& Graph) override
		{
			if (Target.Get() != &Graph || !CanPlace(Graph) || !Action.IsBound())
			{
				return FReply::Unhandled();
			}
			Action.Execute(GraphPosition);
			return FReply::Handled();
		}

	private:
		TWeakObjectPtr<UEdGraph> Target;
		FText Label;
		FGorgeousEditorToolkitLibraryEntry::FOnGraphPlacement Action;
	};

	using FLibraryStyle = FGorgeousEditorToolkitStyle;

	const FButtonStyle& GetLibraryCardButtonStyle()
	{
		static const FButtonStyle Style = []
		{
			FButtonStyle Result = FLibraryStyle::GetButtonStyle();
			Result.SetNormal(FSlateRoundedBoxBrush(FLibraryStyle::GetSurface(), 6.f, FLibraryStyle::GetElevated(), 1.f))
				.SetHovered(FSlateRoundedBoxBrush(FLibraryStyle::GetSurface(), 6.f, FLibraryStyle::GetAccent().CopyWithNewOpacity(0.65f), 1.f))
				.SetPressed(FSlateRoundedBoxBrush(FLibraryStyle::GetSurface(), 6.f, FLibraryStyle::GetAccent(), 1.f))
				.SetNormalPadding(FMargin(1.f))
				.SetPressedPadding(FMargin(1.f));
			return Result;
		}();
		return Style;
	}

	TSharedRef<SWidget> MakeLibraryGroupHeading(const FText& Label, const FLinearColor& Accent)
	{
		return SNew(SBorder)
			.BorderImage(&FLibraryStyle::GetCardBrush())
			.BorderBackgroundColor(FMath::Lerp(FLibraryStyle::GetElevated(), Accent, 0.10f))
			.Padding(FMargin(7.f, 4.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 6.f, 0.f)
				[
					SNew(SBox).WidthOverride(2.f)
					[
						SNew(SImage)
						.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
						.ColorAndOpacity(Accent)
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text(Label)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
					.ColorAndOpacity(FLibraryStyle::GetText())
					.AutoWrapText(true)
				]
			];
	}

	bool MatchesSearch(const FGorgeousEditorToolkitLibraryEntry& Entry, const TArray<FString>& SearchTerms)
	{
		if (SearchTerms.IsEmpty())
		{
			return true;
		}

		const FString EntryText = Entry.Label.ToString() + TEXT(" ") + Entry.Group.ToString()
			+ TEXT(" ") + Entry.Subtitle.ToString() + TEXT(" ") + Entry.Description.ToString();
		return Algo::AllOf(SearchTerms, [&EntryText](const FString& Term)
		{
			return EntryText.Contains(Term, ESearchCase::IgnoreCase);
		});
	}

	class SGorgeousEditorToolkitLibraryCard : public SGorgeousEditorToolkitButton
	{
	public:
		SLATE_BEGIN_ARGS(SGorgeousEditorToolkitLibraryCard) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, const FGorgeousEditorToolkitLibraryEntry& InEntry, bool bCompact)
		{
			Entry = InEntry;
			const FLinearColor Accent = Entry.AccentColor.Get(FLibraryStyle::GetAccent()).CopyWithNewOpacity(1.f);
			const FText Tooltip = Entry.Description.IsEmpty() ? (Entry.Subtitle.IsEmpty() ? Entry.Label : Entry.Subtitle) : Entry.Description;
			SGorgeousEditorToolkitButton::Construct(SButton::FArguments()
				.ButtonStyle(&GetLibraryCardButtonStyle())
				.IsFocusable(Entry.OnActivate.IsBound())
				.ToolTipText(Tooltip)
				.ContentPadding(FMargin(0.f))
				.OnClicked(this, &SGorgeousEditorToolkitLibraryCard::Activate)
				[
					MakeCardContent(Accent, bCompact)
				]);
		}

		virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
		{
			FReply Reply = SButton::OnMouseButtonDown(Geometry, Event);
			if (Reply.IsEventHandled() && Entry.OnDragDetected.IsBound() && Event.GetEffectingButton() == EKeys::LeftMouseButton)
			{
				Reply.DetectDrag(SharedThis(this), EKeys::LeftMouseButton);
			}
			return Reply;
		}

		virtual FReply OnDragDetected(const FGeometry& Geometry, const FPointerEvent& Event) override
		{
			const FName Id = Entry.Id;
			const auto DragAction = Entry.OnDragDetected;
			if (!IsEnabled() || !DragAction.IsBound())
			{
				return FReply::Unhandled();
			}

			// The gesture has become a drag, so a mouse release can no longer activate this card.
			Release();
			return DragAction.Execute(Id, Geometry, Event);
		}

	private:
		TSharedRef<SWidget> MakeCardContent(const FLinearColor& Accent, bool bCompact) const
		{
			const TSharedRef<SVerticalBox> Content = SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f, 4.f, 0.f)
				[
					SNew(SBox).HeightOverride(bCompact ? 2.f : 3.f)
					[
						SNew(SImage)
						.Image(FCoreStyle::Get().GetBrush("WhiteBrush"))
						.ColorAndOpacity(Accent)
					]
				];

			if (Entry.Preview && !bCompact)
			{
				Content->AddSlot().AutoHeight().Padding(6.f, 5.f, 6.f, 0.f)
				[
					SNew(SBorder)
					.BorderImage(&FLibraryStyle::GetCardBrush())
					.BorderBackgroundColor(FMath::Lerp(FLibraryStyle::GetBackground(), Accent, 0.11f))
					.Padding(2.f)
					[
						SNew(SBox).HeightOverride(62.f)
						[
							SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
							[
								SNew(SImage).Image(Entry.Preview.Get())
							]
						]
					]
				];
			}

			const FSlateBrush* Icon = Entry.Icon ? Entry.Icon : (bCompact ? Entry.Preview.Get() : nullptr);
			const float TileSize = bCompact ? 28.f : 33.f;
			Content->AddSlot().AutoHeight().Padding(bCompact ? FMargin(6.f, 4.f) : FMargin(8.f, 7.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.f, 0.f, 7.f, 0.f)
				[
					SNew(SBorder)
					.BorderImage(&FLibraryStyle::GetCardBrush())
					.BorderBackgroundColor(FMath::Lerp(FLibraryStyle::GetSurface(), Accent, 0.16f))
					.Padding(0.f)
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					[
						SNew(SBox).WidthOverride(TileSize).HeightOverride(TileSize)
						.Padding(Icon ? 6.f : TileSize * 0.34f)
						[
							SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
							[
								SNew(SImage)
								.Image(Icon ? Icon : &FLibraryStyle::GetCardBrush())
								.ColorAndOpacity(Icon ? FLinearColor::White : Accent)
							]
						]
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					MakeCardText(Accent, bCompact)
				]
			];

			return SNew(SBorder)
				.BorderImage(&FLibraryStyle::GetCardBrush())
				.BorderBackgroundColor(FMath::Lerp(FLibraryStyle::GetElevated(), Accent, 0.055f))
				.Padding(0.f)
				.Visibility(EVisibility::HitTestInvisible)
				[
					Content
				];
		}

		TSharedRef<SWidget> MakeCardText(const FLinearColor& Accent, bool bCompact) const
		{
			const TSharedRef<SVerticalBox> Text = SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Text(Entry.Label)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", bCompact ? 9 : 11))
					.ColorAndOpacity(FLibraryStyle::GetText())
					.AutoWrapText(!bCompact)
					.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
				];
			if (!Entry.Subtitle.IsEmpty())
			{
				Text->AddSlot().AutoHeight().Padding(0.f, 1.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Text(Entry.Subtitle)
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
					.ColorAndOpacity(FMath::Lerp(FLibraryStyle::GetText(), Accent, 0.54f))
					.AutoWrapText(!bCompact)
					.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
				];
			}
			if (!Entry.Description.IsEmpty())
			{
				Text->AddSlot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Text(Entry.Description)
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
					.ColorAndOpacity(FMath::Lerp(FLibraryStyle::GetMuted(), FLibraryStyle::GetText(), 0.34f))
					.AutoWrapText(!bCompact)
					.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
				];
			}
			return Text;
		}

		FReply Activate()
		{
			// The callback can replace the active set and remove this card synchronously.
			const FName Id = Entry.Id;
			const auto Action = Entry.OnActivate;
			Action.ExecuteIfBound(Id);
			return FReply::Handled();
		}

		FGorgeousEditorToolkitLibraryEntry Entry;
	};
}

//=============================================================================
// FGorgeousEditorToolkitLibraryEntry Implementation
//=============================================================================

void FGorgeousEditorToolkitLibraryEntry::BindGraphPlacement(UEdGraph& TargetGraph, FOnGraphPlacement OnPlace)
{
	PlacementTarget = &TargetGraph;
	Placement = MoveTemp(OnPlace);
	OnDragDetected.BindLambda([Target = PlacementTarget, DragLabel = Label, Action = Placement]
		(FName, const FGeometry&, const FPointerEvent&)
	{
		UEdGraph* Graph = Target.Get();
		if (!Graph || !Action.IsBound())
		{
			return FReply::Unhandled();
		}
		const TSharedRef<FLibraryGraphPlacement> Drag = MakeShared<FLibraryGraphPlacement>(*Graph, DragLabel, Action);
		Drag->Construct();
		return FReply::Handled().BeginDragDrop(Drag);
	});
}

void FGorgeousEditorToolkitLibraryEntry::AddPlacementToMenu(FGraphContextMenuBuilder& Builder) const
{
	if (PlacementTarget.IsValid() && PlacementTarget.Get() == Builder.CurrentGraph && Placement.IsBound() && CanPlace(*PlacementTarget.Get()))
	{
		Builder.AddAction(MakeShared<FLibraryPlacementAction>(*this));
	}
}

//=============================================================================
// SGorgeousEditorToolkitLibrary Implementation
//=============================================================================

void SGorgeousEditorToolkitLibrary::Construct(const FArguments& InArgs)
{
	Compact = InArgs._Compact;
	const TAttribute<FText> Title = InArgs._Title.IsSet() ? InArgs._Title : TAttribute<FText>(LOCTEXT("Title", "Library"));
	SAssignNew(EntriesScrollBox, SScrollBox)
		.ScrollBarStyle(&FGorgeousEditorToolkitStyle::GetScrollBarStyle());

	const TSharedRef<SVerticalBox> Layout = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(3.f, 0.f, 3.f, 8.f)
		[
			SNew(STextBlock)
			.Text(Title)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
			.ColorAndOpacity(FGorgeousEditorToolkitStyle::GetText())
			.AutoWrapText(true)
		];

	if (InArgs._EnableSearch)
	{
		Layout->AddSlot().AutoHeight().Padding(3.f, 0.f, 3.f, 8.f)
		[
			SNew(SGorgeousEditorToolkitSearchBox)
			.HintText(LOCTEXT("SearchHint", "Filter items"))
			.OnTextChanged(this, &SGorgeousEditorToolkitLibrary::HandleSearchTextChanged)
		];
	}

	Layout->AddSlot().FillHeight(1.f)
	[
		EntriesScrollBox.ToSharedRef()
	];
	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(&FLibraryStyle::GetCardBrush())
		.BorderBackgroundColor(FLibraryStyle::GetBackground())
		.Padding(FMargin(6.f, 7.f))
		[
			Layout
		]
	];
	RebuildEntries();
}

void SGorgeousEditorToolkitLibrary::SetEntries(TArray<FGorgeousEditorToolkitLibraryEntry> InEntries)
{
	Entries = MoveTemp(InEntries);
	RebuildEntries();
}

void SGorgeousEditorToolkitLibrary::HandleSearchTextChanged(const FText& InText)
{
	SearchText = InText.ToString();
	RebuildEntries();
}

void SGorgeousEditorToolkitLibrary::RebuildEntries()
{
	TArray<FString> SearchTerms;
	SearchText.ParseIntoArrayWS(SearchTerms);

	const bool bCompact = Compact.Get(false);
	TMap<FString, FLinearColor> GroupAccents;
	for (const FGorgeousEditorToolkitLibraryEntry& Entry : Entries)
	{
		if (!Entry.Group.IsEmpty() && Entry.AccentColor.IsSet())
		{
			// Keep the first authored accent even when a filter hides the card that supplied it.
			GroupAccents.FindOrAdd(Entry.Group.ToString(), Entry.AccentColor.GetValue().CopyWithNewOpacity(1.f));
		}
	}

	const TSharedRef<SVerticalBox> Results = SNew(SVerticalBox);
	TMap<FString, TSharedRef<SWrapBox>> Groups;
	for (const FGorgeousEditorToolkitLibraryEntry& Entry : Entries)
	{
		if (!MatchesSearch(Entry, SearchTerms))
		{
			continue;
		}

		const FString GroupName = Entry.Group.ToString();
		TSharedRef<SWrapBox>* Group = Groups.Find(GroupName);
		if (!Group)
		{
			const TSharedRef<SVerticalBox> GroupContent = SNew(SVerticalBox);
			if (!Entry.Group.IsEmpty())
			{
				const FLinearColor* GroupAccent = GroupAccents.Find(GroupName);
				GroupContent->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, bCompact ? 4.f : 6.f)
				[
					MakeLibraryGroupHeading(Entry.Group, GroupAccent ? *GroupAccent : FLibraryStyle::GetAccent())
				];
			}

			const TSharedRef<SWrapBox> Cards = SNew(SWrapBox)
				.UseAllottedSize(true)
				.InnerSlotPadding(FVector2D(6.f, bCompact ? 4.f : 6.f));
			GroupContent->AddSlot().AutoHeight()
			[
				Cards
			];
			Results->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, bCompact ? 8.f : 10.f)
			[
				GroupContent
			];
			Group = &Groups.Add(GroupName, Cards);
		}

		constexpr float CardWidth = 176.f;
		constexpr float TwoCardWidth = 2.f * CardWidth + 6.f;
		const TSharedRef<SWrapBox> Cards = *Group;
		Cards->AddSlot().FillLineWhenSizeLessThan(TwoCardWidth).FillEmptySpace(bCompact)
		[
			SNew(SBox).WidthOverride(CardWidth)
			[
				SNew(SGorgeousEditorToolkitLibraryCard, Entry, bCompact).Tag(Entry.Id)
			]
		];
	}

	if (Groups.IsEmpty())
	{
		const FText EmptyMessage = Entries.IsEmpty() ? LOCTEXT("Empty", "No items available") : LOCTEXT("NoMatches", "No matching items");
		Results->AddSlot().AutoHeight().Padding(3.f, 6.f)
		[
			SNew(STextBlock)
			.Text(EmptyMessage)
			.ColorAndOpacity(FGorgeousEditorToolkitStyle::GetMuted())
			.AutoWrapText(true)
		];
	}

	EntriesScrollBox->ClearChildren();
	EntriesScrollBox->AddSlot()
	[
		Results
	];
	EntriesScrollBox->ScrollToStart();
}

#undef LOCTEXT_NAMESPACE