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
#include "ConditionalObjectChoosers/Conditions/GorgeousCondition.h"
//--------------=== Third Party & Miscellaneous Includes ===-----------------
#include "GorgeousConditionalObjectChooserTestCondition.generated.h"
//<-------------------------------------------------------------------------->

// Exercises both legacy checks and checks that read the caller's evaluation inputs.
UCLASS(NotBlueprintable, NotBlueprintType, Hidden)
class UGorgeousConditionalObjectChooserTestCondition final : public UGorgeousCondition
{
	GENERATED_BODY()

public:
	virtual uint8 CheckCondition_Implementation() override;
	virtual int32 CheckConditionWithContext_Implementation(const FGorgeousConditionContext& Context) override;

	// Tracks writes made by the legacy check to its condition instance.
	UPROPERTY()
	uint8 LegacyEvaluationCount = 0;

	// Selects the context-aware branch of the condition.
	UPROPERTY()
	bool bUseContext = false;
};