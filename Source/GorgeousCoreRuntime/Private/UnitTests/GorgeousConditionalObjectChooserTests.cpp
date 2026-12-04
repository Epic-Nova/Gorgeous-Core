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
#include "GorgeousConditionalObjectChooserTestCondition.h"

//<=============================--- Includes ---=============================>
//<--------------------------=== Module Includes ===------------------------->
#include "ConditionalObjectChoosers/GorgeousConditionalObjectChooser.h"
#include "ObjectVariables/GorgeousRootObjectVariable.h"
#include "ObjectVariables/NativeObjectVariableDefinitions.h"
//<--------------------------=== Engine Includes ===------------------------->
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "PreviewScene.h"
//<-------------------------------------------------------------------------->

//=============================================================================
// UGorgeousConditionalObjectChooserTestCondition Implementation
//=============================================================================

uint8 UGorgeousConditionalObjectChooserTestCondition::CheckCondition_Implementation()
{
	return LegacyEvaluationCount++;
}

int32 UGorgeousConditionalObjectChooserTestCondition::CheckConditionWithContext_Implementation(const FGorgeousConditionContext& Context)
{
	if (!bUseContext)
	{
		return Super::CheckConditionWithContext_Implementation(Context);
	}

	const UWorld* World = IsValid(Context.WorldContextObject) ? Context.WorldContextObject->GetWorld() : nullptr;
	if (!World || Context.ContextObjects.Num() != 1 || Context.ContextObjects[0].Get() != World || Context.ObjectVariables.Num() != 1)
	{
		return INDEX_NONE;
	}
	const UInteger_SOV* Input = Cast<UInteger_SOV>(Context.ObjectVariables[0].Get());
	return Input ? Input->Value : INDEX_NONE;
}

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGorgeousConditionalObjectChooserContextTest, "GorgeousCore.ConditionalObjectChoosers.ContextEvaluation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

//=============================================================================
// FGorgeousConditionalObjectChooserContextTest Implementation
//=============================================================================

bool FGorgeousConditionalObjectChooserContextTest::RunTest(const FString& Parameters)
{
	UGorgeousConditionalObjectChooser* Chooser = NewObject<UGorgeousConditionalObjectChooser>();
	UGorgeousConditionalObjectChooserTestCondition* Condition = NewObject<UGorgeousConditionalObjectChooserTestCondition>(Chooser);
	UInteger_SOV* Fallback = NewObject<UInteger_SOV>(Chooser);
	UInteger_SOV* Selected = NewObject<UInteger_SOV>(Chooser);
	const FGuid SelectedIdentifier = FGuid::NewGuid();
	Selected->UniqueIdentifier = SelectedIdentifier;
	Selected->Value = 57;
	Chooser->ConditionCheck = Condition;
	Chooser->Conditions = { Fallback, Selected, nullptr };

	FGorgeousConditionContext Context;
	TestEqual(TEXT("The default context hook delegates to the legacy check"), Chooser->EvaluateConditionIndex(Context), 0);
	TestEqual(TEXT("A subsequent evaluation sees the original authored state"), Chooser->EvaluateConditionIndex(Context), 0);
	TestEqual(TEXT("The legacy check mutates only its evaluation copy"), Condition->LegacyEvaluationCount, uint8(0));

	const FPreviewScene Scene(FPreviewScene::ConstructionValues().SetCreatePhysicsScene(false));
	UWorld* World = Scene.GetWorld();
	AActor* WorldContext = World ? World->SpawnActor<AActor>() : nullptr;
	if (!TestNotNull(TEXT("The evaluation has an actor in the preview world"), WorldContext))
	{
		return false;
	}
	UInteger_SOV* Input = NewObject<UInteger_SOV>();
	Condition->bUseContext = true;
	Context.WorldContextObject = WorldContext;
	Context.ContextObjects.Add(World);
	Context.ObjectVariables.Add(Input);
	Input->Value = 1;
	TestEqual(TEXT("The condition receives the caller's world, objects and typed variable"), Chooser->EvaluateConditionIndex(Context), 1);
	TestEqual(TEXT("The chosen variable retains its identifier"), Selected->UniqueIdentifier, SelectedIdentifier);
	TestEqual(TEXT("The chosen variable retains its value"), Selected->Value, 57);
	TestFalse(TEXT("Evaluating a condition does not register the chosen variable"), UGorgeousRootObjectVariable::IsVariableRegistered(Selected));

	Input->Value = 2;
	TestEqual(TEXT("An empty slot yields no result"), Chooser->EvaluateConditionIndex(Context), INDEX_NONE);
	Input->Value = 9;
	TestEqual(TEXT("An out-of-range slot yields no result"), Chooser->EvaluateConditionIndex(Context), INDEX_NONE);
	Input->Value = 1;
	Context.WorldContextObject = nullptr;
	TestEqual(TEXT("The condition can reject a missing world context"), Chooser->EvaluateConditionIndex(Context), INDEX_NONE);
	Chooser->ConditionCheck = nullptr;
	TestEqual(TEXT("A missing condition yields no result"), Chooser->EvaluateConditionIndex(Context), INDEX_NONE);
	return true;
}

#endif