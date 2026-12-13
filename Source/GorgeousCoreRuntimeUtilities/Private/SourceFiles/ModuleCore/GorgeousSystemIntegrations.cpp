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
#include "ModuleCore/GorgeousSystemIntegrations.h"

void FGorgeousSystemIntegrationHost::Startup()
{
	if (bStarted) { return; }
	bStarted = true;
	const auto Snapshot = Features;
	for (FGorgeousSystemIntegration* Feature : Snapshot)
	{
		if (bStarted && Features.Contains(Feature)) { Feature->SetActive(true); }
	}
}

void FGorgeousSystemIntegrationHost::Shutdown()
{
	if (!bStarted) { return; }
	bStarted = false;
	const auto Snapshot = Features;
	for (int32 Index = Snapshot.Num() - 1; Index >= 0; --Index)
	{
		if (!bStarted && Features.Contains(Snapshot[Index])) { Snapshot[Index]->SetActive(false); }
	}
}

FGorgeousSystemIntegration::FGorgeousSystemIntegration(FGorgeousSystemIntegrationHost& InHost, FCallback InStart, FCallback InStop)
	: Host(InHost), Start(InStart), Stop(InStop)
{
	check(Start && Stop);
	Host.Features.Add(this);
	SetActive(Host.bStarted);
}

FGorgeousSystemIntegration::~FGorgeousSystemIntegration()
{
	Host.Features.RemoveSingle(this);
	SetActive(false);
}

void FGorgeousSystemIntegration::SetActive(bool bEnable)
{
	if (bActive == bEnable) { return; }
	bActive = bEnable;
	if (bEnable) { Start(); }
	else { Stop(); }
}
