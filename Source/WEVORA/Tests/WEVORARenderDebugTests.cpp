// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Debug/WEVORARenderDebugSubsystem.h"
#include "Engine/GameInstance.h"
#include "HAL/IConsoleManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FWEVORARenderDebugCatalogTest,
	"WEVORA.RenderDebug.CatalogAndPresets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FWEVORARenderDebugCatalogTest::RunTest(const FString& Parameters)
{
	UGameInstance* GI = NewObject<UGameInstance>();
	GI->Init();
	UWEVORARenderDebugSubsystem* Sub = GI->GetSubsystem<UWEVORARenderDebugSubsystem>();
	if (!Sub)
	{
		AddError(TEXT("UWEVORARenderDebugSubsystem was not created by GameInstance::Init()."));
		GI->Shutdown();
		return false;
	}

	TestEqual(TEXT("Look techniques count == 12"), Sub->GetLookTechniques().Num(), 12);
	TestEqual(TEXT("Opt techniques count == 12"), Sub->GetOptTechniques().Num(), 12);
	TestEqual(TEXT("Core switches count == 6"), Sub->GetSwitches().Num(), 6);
	TestEqual(TEXT("Presets count == 3"), Sub->GetPresets().Num(), 3);

	const TArray<FWEVORARenderPresetData>& Presets = Sub->GetPresets();
	TestEqual(TEXT("Preset 0 is Low"), Presets[0].Preset, EWEVORARenderQualityPreset::Low);
	TestEqual(TEXT("Preset 1 is Medium"), Presets[1].Preset, EWEVORARenderQualityPreset::Medium);
	TestEqual(TEXT("Preset 2 is High"), Presets[2].Preset, EWEVORARenderQualityPreset::High);

	// High must match DefaultEngine.ini baseline.
	TestEqual(TEXT("High GI == Lumen(1)"), Presets[2].DynamicGIMethod, 1);
	TestEqual(TEXT("High Reflection == Lumen(1)"), Presets[2].ReflectionMethod, 1);
	TestEqual(TEXT("High VSM == 1"), Presets[2].VirtualShadowMaps, 1);
	TestEqual(TEXT("High MotionBlur == 0"), Presets[2].MotionBlurQuality, 0);

	GI->Shutdown();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FWEVORARenderDebugToggleAndRestoreTest,
	"WEVORA.RenderDebug.ToggleAndRestoreCVars",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FWEVORARenderDebugToggleAndRestoreTest::RunTest(const FString& Parameters)
{
	IConsoleVariable* GICVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.DynamicGlobalIlluminationMethod"));
	IConsoleVariable* ReflCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ReflectionMethod"));
	IConsoleVariable* VsmCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.Virtual.Enable"));
	IConsoleVariable* FogCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VolumetricFog"));
	IConsoleVariable* BlurCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.MotionBlurQuality"));
	IConsoleVariable* AoCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.AmbientOcclusionLevels"));
	IConsoleVariable* NiagaraCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("fx.Niagara.QualityLevel"));

	if (!GICVar || !ReflCVar || !VsmCVar || !FogCVar || !BlurCVar || !AoCVar)
	{
		AddError(TEXT("Expected rendering CVars were not registered."));
		return false;
	}

	const int32 OrigGI = GICVar->GetInt();
	const int32 OrigRefl = ReflCVar->GetInt();
	const int32 OrigVsm = VsmCVar->GetInt();
	const int32 OrigFog = FogCVar->GetInt();
	const int32 OrigBlur = BlurCVar->GetInt();
	const int32 OrigAo = AoCVar->GetInt();
	const int32 OrigNiagara = NiagaraCVar ? NiagaraCVar->GetInt() : -1;

	UGameInstance* GI = NewObject<UGameInstance>();
	GI->Init();
	UWEVORARenderDebugSubsystem* Sub = GI->GetSubsystem<UWEVORARenderDebugSubsystem>();
	if (!Sub)
	{
		AddError(TEXT("UWEVORARenderDebugSubsystem was not created by GameInstance::Init()."));
		GI->Shutdown();
		return false;
	}

	Sub->BeginDebugSession(60.0f);
	TestTrue(TEXT("Session active"), Sub->IsDebugSessionActive());
	TestTrue(TEXT("Snapshot count > 0"), Sub->GetSnapshotCount() >= 6);

	// Toggle all 6 switches to non-default values.
	Sub->SetSwitchEnabled(EWEVORARenderSwitch::LumenGI, false);
	Sub->SetSwitchEnabled(EWEVORARenderSwitch::LumenReflection, false);
	Sub->SetSwitchEnabled(EWEVORARenderSwitch::VirtualShadowMaps, false);
	Sub->SetSwitchEnabled(EWEVORARenderSwitch::VolumetricFog, false);
	Sub->SetSwitchEnabled(EWEVORARenderSwitch::MotionBlur, true);
	Sub->SetSwitchEnabled(EWEVORARenderSwitch::AmbientOcclusion, false);

	TestEqual(TEXT("GI disabled"), GICVar->GetInt(), 0);
	TestEqual(TEXT("Reflection disabled"), ReflCVar->GetInt(), 0);
	TestEqual(TEXT("VSM disabled"), VsmCVar->GetInt(), 0);
	TestEqual(TEXT("Fog disabled"), FogCVar->GetInt(), 0);
	TestEqual(TEXT("MotionBlur enabled"), BlurCVar->GetInt(), 4);
	TestEqual(TEXT("AO disabled"), AoCVar->GetInt(), 0);

	// Apply Low preset & Niagara quality change.
	Sub->ApplyPreset(EWEVORARenderQualityPreset::Low);
	TestEqual(TEXT("Preset label == Low"), Sub->GetActivePresetLabel(), FString(TEXT("Low")));
	if (NiagaraCVar)
	{
		Sub->SetNiagaraQualityLevel(1);
		TestEqual(TEXT("Niagara Q == 1"), NiagaraCVar->GetInt(), 1);
	}

	// Simulate frame ticks for delta sampling.
	for (int32 i = 0; i < 40; ++i)
	{
		Sub->RecordFrameDeltaTime(1.0f / 75.0f);
	}
	TestTrue(TEXT("Smoothed FPS updated"), Sub->GetSmoothedFps() > 65.0f);

	// Closing session must restore every CVar identically.
	Sub->EndDebugSession();
	TestFalse(TEXT("Session inactive after end"), Sub->IsDebugSessionActive());
	TestEqual(TEXT("GI restored"), GICVar->GetInt(), OrigGI);
	TestEqual(TEXT("Reflection restored"), ReflCVar->GetInt(), OrigRefl);
	TestEqual(TEXT("VSM restored"), VsmCVar->GetInt(), OrigVsm);
	TestEqual(TEXT("Fog restored"), FogCVar->GetInt(), OrigFog);
	TestEqual(TEXT("MotionBlur restored"), BlurCVar->GetInt(), OrigBlur);
	TestEqual(TEXT("AO restored"), AoCVar->GetInt(), OrigAo);
	if (NiagaraCVar)
	{
		TestEqual(TEXT("Niagara Q restored"), NiagaraCVar->GetInt(), OrigNiagara);
	}

	GI->Shutdown();
	return true;
}
