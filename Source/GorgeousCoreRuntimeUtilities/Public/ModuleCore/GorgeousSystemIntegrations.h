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

#include "IGorgeousThingsModuleInterface.h"

class FGorgeousSystemIntegration;

/** Owns the lifecycle of the optional features compiled into one module. */
class GORGEOUSCORERUNTIMEUTILITIES_API FGorgeousSystemIntegrationHost final
{
public:
	FGorgeousSystemIntegrationHost() = default;
	FGorgeousSystemIntegrationHost(const FGorgeousSystemIntegrationHost&) = delete;
	FGorgeousSystemIntegrationHost& operator=(const FGorgeousSystemIntegrationHost&) = delete;

	void Startup();
	void Shutdown();

private:
	friend class FGorgeousSystemIntegration;
	TArray<FGorgeousSystemIntegration*> Features;
	bool bStarted = false;
};

/**
 * Registers one pack's startup and shutdown callbacks with its owning module.
 * Declare this in a pack-owned source file, inside its system availability guard.
 * Callbacks run during module lifecycle on the game thread.
 */
class GORGEOUSCORERUNTIMEUTILITIES_API FGorgeousSystemIntegration final
{
public:
	using FCallback = void (*)();
	FGorgeousSystemIntegration(FGorgeousSystemIntegrationHost& InHost, FCallback InStart, FCallback InStop);
	~FGorgeousSystemIntegration();
	FGorgeousSystemIntegration(const FGorgeousSystemIntegration&) = delete;
	FGorgeousSystemIntegration& operator=(const FGorgeousSystemIntegration&) = delete;

private:
	friend class FGorgeousSystemIntegrationHost;
	void SetActive(bool bEnable);
	FGorgeousSystemIntegrationHost& Host;
	FCallback Start;
	FCallback Stop;
	bool bActive = false;
};

/**
 * Permanent shell for a runtime or editor integration module. Each concrete module type owns
 * its own host. Pack translation units in that module register with its GetIntegrations().
 */
template<typename TModule>
class TGorgeousSystemIntegrationsModule : public IGorgeousThingsModuleInterface
{
public:
	static FGorgeousSystemIntegrationHost& GetIntegrations()
	{
		static FGorgeousSystemIntegrationHost Host;
		return Host;
	}

	virtual void GorgeousStartupModule() override { GetIntegrations().Startup(); }
	virtual void GorgeousShutdownModule() override { GetIntegrations().Shutdown(); }
};
