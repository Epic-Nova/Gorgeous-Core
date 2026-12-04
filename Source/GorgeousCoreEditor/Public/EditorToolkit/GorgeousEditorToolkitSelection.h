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
//<--------------------------=== Engine Includes ===------------------------->
#include "Containers/Array.h"
#include "CoreGlobals.h"
#include "Delegates/Delegate.h"
#include "Templates/UnrealTemplate.h"
//<-------------------------------------------------------------------------->

/** Publishes a consumer-defined selection and change reason within one editor instance. */
template <typename TContext, typename TReason>
class TGorgeousEditorToolkitSelection : private FNoncopyable
{
	//<============================--- C++ Only ---=============================>
	#pragma region C++ Only
public:

	DECLARE_EVENT_TwoParams(TGorgeousEditorToolkitSelection, FContextChanged, const TContext&, TReason);

	/**
	 * Copies the latest selection for a newly opened panel or a command.
	 * @return The current context, initially the default-constructed payload.
	 */
	TContext GetCurrentContext() const
	{
		check(IsInGameThread());
		return CurrentContext;
	}

	/**
	 * Publishes a selection on the editor thread. Updates published by a listener
	 * wait until every listener has received the current change.
	 *
	 * @param NewContext The selection to store. The payload must support equality and copying.
	 * @param Reason The consumer-defined reason sent to listeners.
	 * @param bForceNotify Whether to notify even when the selection compares equal.
	 */
	void PushContext(TContext NewContext, TReason Reason, bool bForceNotify = false)
	{
		check(IsInGameThread());
		PendingUpdates.Add({MoveTemp(NewContext), Reason, bForceNotify});
		if (bDispatching)
		{
			return;
		}

		const TGuardValue<bool> DispatchGuard(bDispatching, true);
		for (int32 Index = 0; Index < PendingUpdates.Num(); ++Index)
		{
			// A listener can add updates and relocate the array while a broadcast is in progress.
			FPendingUpdate Update = MoveTemp(PendingUpdates[Index]);
			const bool bNotify = Update.bForceNotify || !(CurrentContext == Update.Context);
			CurrentContext = MoveTemp(Update.Context);
			if (bNotify)
			{
				ContextChanged.Broadcast(CurrentContext, Update.Reason);
			}
		}
		PendingUpdates.Reset();
	}

	/**
	 * Restores the default selection.
	 *
	 * @param Reason The consumer-defined reason sent if the selection changes.
	 */
	void ResetContext(TReason Reason)
	{
		PushContext(TContext{}, Reason);
	}

	/**
	 * Gets the event for future selection updates. Subscribe on the editor thread.
	 * @return The event that delivers the current payload and the reason for the update.
	 */
	FContextChanged& OnContextChanged()
	{
		check(IsInGameThread());
		return ContextChanged;
	}
	//<------------------------------------------------------------------------->
	#pragma endregion C++ Only


	//<============================--- Variables ---============================>
	#pragma region Variables
private:

	// Holds a selection published while a previous update is being delivered.
	struct FPendingUpdate
	{
		TContext Context;
		TReason Reason;
		bool bForceNotify;
	};

	// The selection visible to subscribers throughout the current broadcast.
	TContext CurrentContext{};

	// Selection changes queued in publication order.
	TArray<FPendingUpdate, TInlineAllocator<1>> PendingUpdates;

	// Notifies panels after the stored selection changes or is invalidated.
	FContextChanged ContextChanged;

	// Keeps a listener publication from interrupting the current broadcast.
	bool bDispatching = false;
	//<------------------------------------------------------------------------->
	#pragma endregion Variables
};