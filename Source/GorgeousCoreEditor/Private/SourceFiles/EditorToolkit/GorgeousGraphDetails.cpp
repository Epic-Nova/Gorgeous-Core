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
//<--------------------------=== Module Includes ===------------------------->
#include "EditorToolkit/GorgeousGraph.h"
//<--------------------------=== Engine Includes ===------------------------->
#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraphSchema_K2.h"
#include "IDetailCustomization.h"
#include "IDetailsView.h"
#include "Styling/AppStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
//<-------------------------------------------------------------------------->

#define LOCTEXT_NAMESPACE "GorgeousGraphDetails"

//=============================================================================
// Helpers
//=============================================================================

namespace GorgeousGraphDetails
{
	/** Use node and port labels from the live projection, including renamed nodes and rewired pins. */
	FText DescribeLinks(FEdGraphPinReference Reference)
	{
		const UEdGraphPin* Pin = Reference.Get();
		if (!Pin)
		{
			return FText::GetEmpty();
		}
		TArray<FText> Endpoints;
		for (const UEdGraphPin* Other : Pin->LinkedTo)
		{
			if (Other && Other->GetOwningNode())
			{
				Endpoints.Add(FText::Format(LOCTEXT("Endpoint", "{0} · {1}"),
					Other->GetOwningNode()->GetNodeTitle(ENodeTitleType::ListView), Other->GetDisplayName()));
			}
		}
		return Endpoints.IsEmpty() ? LOCTEXT("Unconnected", "Unconnected") : FText::Join(FText::FromString(TEXT("\n")), Endpoints);
	}

	class FNodeDetails final : public IDetailCustomization
	{
	public:
		explicit FNodeDetails(TWeakObjectPtr<UEdGraphNode> InParameterNode) : ParameterNode(InParameterNode) {}

		virtual void CustomizeDetails(IDetailLayoutBuilder& Layout) override
		{
			TArray<TWeakObjectPtr<UObject>> Objects;
			Layout.GetObjectsBeingCustomized(Objects);
			const UEdGraphNode* Node = ParameterNode.Get();
			if (!Node && Objects.Num() == 1)
			{
				Node = Cast<UEdGraphNode>(Objects[0].Get());
			}
			if (!Node || !Node->GetSchema())
			{
				return;
			}
			for (UEdGraphPin* Pin : Node->Pins)
			{
				if (!Pin || Pin->bHidden || Pin->bOrphanedPin)
				{
					continue;
				}
				const bool bInput = Pin->Direction == EGPD_Input;
				IDetailCategoryBuilder& Category = Layout.EditCategory(bInput ? TEXT("GraphInputs") : TEXT("GraphOutputs"),
					bInput ? LOCTEXT("Inputs", "Inputs") : LOCTEXT("Outputs", "Outputs"), ECategoryPriority::Uncommon);
				const FEdGraphPinReference Reference(Pin);
				const FText Label = Pin->GetDisplayName();
				const FText Type = UEdGraphSchema_K2::TypeToText(Pin->PinType);
				const FLinearColor Color = Node->GetSchema()->GetPinColor(Pin);
				const bool bExec = Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec;
				Category.AddCustomRow(FText::Format(LOCTEXT("PinFilter", "{0} {1}"), Label, Type))
				.RowTag(Pin->PinName)
				.NameContent()
				[
					SNew(SHorizontalBox).ToolTipText(Type)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 5.f, 0.f)
					[
						SNew(SBox).WidthOverride(16.f).HeightOverride(14.f).HAlign(HAlign_Center).VAlign(VAlign_Center)
						[
							SNew(SImage).ColorAndOpacity(Color)
							.Image_Lambda([Reference, bExec]() -> const FSlateBrush*
							{
								const UEdGraphPin* Current = Reference.Get();
								const bool bConnected = Current && !Current->LinkedTo.IsEmpty();
								if (bExec)
								{
									return FAppStyle::GetBrush(bConnected ? "Graph.ExecPin.Connected" : "Graph.ExecPin.Disconnected");
								}
								return &FGorgeousGraphStyle::GetValuePinBrush(bConnected);
							})
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						SNew(STextBlock).Text(Label).Font(IDetailLayoutBuilder::GetDetailFont())
					]
				]
				.ValueContent()
				[
					SNew(STextBlock).Text_Static(&DescribeLinks, Reference)
					.Font(IDetailLayoutBuilder::GetDetailFont()).AutoWrapText(true)
				];
			}
		}
	private:
		TWeakObjectPtr<UEdGraphNode> ParameterNode;
	};
}

//=============================================================================
// FGorgeousEditorToolkitInspector Implementation
//=============================================================================

TSharedRef<IDetailsView> FGorgeousEditorToolkitInspector::CreateGraphDetailsView(UEdGraphNode* ParameterNode, bool bAllowSearch)
{
	FDetailsViewArgs Args = MakeDetailsViewArgs();
	Args.bShowObjectLabel = false;
	Args.bAllowSearch = bAllowSearch;
	Args.ColumnWidth = 0.46f;
	const TSharedRef<IDetailsView> Details = CreateDetailsView(Args);
	const TWeakObjectPtr<UEdGraphNode> WeakNode(ParameterNode);
	Details->SetGenericLayoutDetailsDelegate(FOnGetDetailCustomizationInstance::CreateLambda(
		[WeakNode]() -> TSharedRef<IDetailCustomization> { return MakeShared<GorgeousGraphDetails::FNodeDetails>(WeakNode); }));
	if (ParameterNode)
	{
		Details->SetIsPropertyReadOnlyDelegate(FIsPropertyReadOnly::CreateLambda([WeakNode](const FPropertyAndParent& Item)
		{
			const FProperty* Root = Item.ParentProperties.IsEmpty() ? &Item.Property : Item.ParentProperties.Last();
			const UEdGraphNode* Node = WeakNode.Get();
			const UEdGraphPin* Pin = Node ? Node->FindPin(Root->GetFName(), EGPD_Input) : nullptr;
			return Pin && !Pin->LinkedTo.IsEmpty();
		}));
	}
	return Details;
}

#undef LOCTEXT_NAMESPACE