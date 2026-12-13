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

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace GorgeousSystemIntegrationTests
{
	TArray<int32> Calls;
	void StartFirst() { Calls.Add(1); }
	void StopFirst() { Calls.Add(-1); }
	void StartSecond() { Calls.Add(2); }
	void StopSecond() { Calls.Add(-2); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGorgeousSystemIntegrationLifecycleTest, "GorgeousCore.SystemIntegrations.Lifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGorgeousSystemIntegrationLifecycleTest::RunTest(const FString& Parameters)
{
	using namespace GorgeousSystemIntegrationTests;
	Calls.Reset();
	FGorgeousSystemIntegrationHost Runtime;
	FGorgeousSystemIntegrationHost Editor;
	FGorgeousSystemIntegration First(Runtime, StartFirst, StopFirst);
	FGorgeousSystemIntegration Second(Runtime, StartSecond, StopSecond);
	{
		FGorgeousSystemIntegration EditorFeature(Editor, StartSecond, StopSecond);
		Runtime.Startup();
		Runtime.Startup();
		TestTrue(TEXT("Starting one module activates only its own features, once"), Calls == TArray<int32>{1, 2});
		Editor.Startup();
	}
	TestTrue(TEXT("Removing a live editor feature unregisters it"), Calls == TArray<int32>{1, 2, 2, -2});
	Runtime.Shutdown();
	Runtime.Shutdown();
	Editor.Shutdown();
	TestTrue(TEXT("Module teardown reverses startup order, once"), Calls == TArray<int32>{1, 2, 2, -2, -2, -1});
	Calls.Reset();
	Runtime.Startup();
	Runtime.Shutdown();
	TestTrue(TEXT("Restart reuses installed features"), Calls == TArray<int32>{1, 2, -2, -1});
	Calls.Reset();
	return true;
}
#endif
