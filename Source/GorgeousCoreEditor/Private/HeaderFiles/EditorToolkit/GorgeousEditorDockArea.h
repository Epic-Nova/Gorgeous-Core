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

#include "Templates/SharedPointer.h"
#include "Widgets/Docking/SDockTab.h"

class SWidget;

/** Keeps the native label, action, docking and accessibility behavior with instance-owned studio tab brushes. */
class SGorgeousEditorDockTab : public SDockTab
{
public:
	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& Geometry, double Time, float DeltaTime) override;

private:
	TWeakPtr<SWidget> StyledWell;
};

namespace GorgeousEditorDockArea
{
	/** Adds a paint-only divider layer to the native primary area restored by this toolkit. */
	TSharedRef<SWidget> Decorate(const TSharedRef<SWidget>& DockArea);
}