// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Debug/WEVORARenderDebugTypes.h"
#include "WEVORARenderDebugSubsystem.generated.h"

/**
 * Debug-only subsystem that tracks the 12 look + 12 optimization techniques,
 * provides live ON/OFF toggling for 6 core rendering switches with FPS delta measurement,
 * supports Low/Medium/High scalability presets and Niagara quality switching,
 * and strictly restores every overridden CVar when the debug panel closes.
 */
UCLASS()
class WEVORA_API UWEVORARenderDebugSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Opens the debug session, snapshotting current CVars and baseline FPS if not already active. */
	UFUNCTION(BlueprintCallable, Category="WEVORA|RenderDebug")
	void BeginDebugSession(float CurrentFps);

	/** Ends the debug session and restores all modified CVars to their snapshotted values. */
	UFUNCTION(BlueprintCallable, Category="WEVORA|RenderDebug")
	void EndDebugSession();

	/** Returns true while the debug panel session is active. */
	UFUNCTION(BlueprintPure, Category="WEVORA|RenderDebug")
	bool IsDebugSessionActive() const { return bSessionActive; }

	/** Toggles one of the 6 core switches. Returns the new ON/OFF state. */
	UFUNCTION(BlueprintCallable, Category="WEVORA|RenderDebug")
	bool ToggleSwitch(EWEVORARenderSwitch SwitchId);

	/** Explicitly sets one of the 6 core switches ON or OFF. */
	UFUNCTION(BlueprintCallable, Category="WEVORA|RenderDebug")
	void SetSwitchEnabled(EWEVORARenderSwitch SwitchId, bool bEnabled);

	/** Reads the current ON/OFF state of a switch from the live CVar. */
	UFUNCTION(BlueprintPure, Category="WEVORA|RenderDebug")
	bool IsSwitchEnabled(EWEVORARenderSwitch SwitchId) const;

	/** Applies one of the Low / Medium / High presets temporarily (restored on EndDebugSession). */
	UFUNCTION(BlueprintCallable, Category="WEVORA|RenderDebug")
	void ApplyPreset(EWEVORARenderQualityPreset Preset);

	/** Returns the currently active preset name (or "Baseline" / "Custom"). */
	UFUNCTION(BlueprintPure, Category="WEVORA|RenderDebug")
	FString GetActivePresetLabel() const { return ActivePresetLabel; }

	/** Switches Niagara scalability quality level (0..3) temporarily. */
	UFUNCTION(BlueprintCallable, Category="WEVORA|RenderDebug")
	void SetNiagaraQualityLevel(int32 QualityLevel);

	/** Returns current Niagara quality level. */
	UFUNCTION(BlueprintPure, Category="WEVORA|RenderDebug")
	int32 GetNiagaraQualityLevel() const;

	/** Restores all CVars to the exact values captured when the debug session started. */
	UFUNCTION(BlueprintCallable, Category="WEVORA|RenderDebug")
	void RestoreAllDefaults();

	/** Feeds frame delta time (seconds) to update smoothed FPS / frame ms and pending switch deltas. */
	void RecordFrameDeltaTime(float DeltaSeconds);

	UFUNCTION(BlueprintPure, Category="WEVORA|RenderDebug")
	float GetSmoothedFps() const { return SmoothedFps; }

	UFUNCTION(BlueprintPure, Category="WEVORA|RenderDebug")
	float GetSmoothedFrameMs() const { return SmoothedFrameMs; }

	UFUNCTION(BlueprintPure, Category="WEVORA|RenderDebug")
	float GetBaselineFps() const { return BaselineFps; }

	UFUNCTION(BlueprintPure, Category="WEVORA|RenderDebug")
	float GetCurrentFpsDelta() const { return BaselineFps > 0.0f ? (SmoothedFps - BaselineFps) : 0.0f; }

	/** Returns active RHI draw call count (0 if unavailable, e.g. NullRHI). */
	UFUNCTION(BlueprintPure, Category="WEVORA|RenderDebug")
	int32 GetCurrentDrawCalls() const;

	/** Counts active Niagara components in the given world. */
	UFUNCTION(BlueprintPure, Category="WEVORA|RenderDebug")
	int32 CountActiveNiagaraComponents(const UWorld* World) const;

	const TArray<FWEVORARenderSwitchConfig>& GetSwitches() const { return Switches; }
	const TArray<FWEVORARenderTechniqueEntry>& GetLookTechniques() const { return LookTechniques; }
	const TArray<FWEVORARenderTechniqueEntry>& GetOptTechniques() const { return OptTechniques; }
	const TArray<FWEVORARenderPresetData>& GetPresets() const { return Presets; }

	/** Returns true if a specific CVar has been snapshotted for restoration. */
	bool HasSnapshotFor(const FString& CVarName) const { return SavedIntCVars.Contains(CVarName) || SavedFloatCVars.Contains(CVarName); }

	/** Returns the number of CVars currently snapshotted. */
	int32 GetSnapshotCount() const { return SavedIntCVars.Num() + SavedFloatCVars.Num(); }

private:
	void InitSwitchDefinitions();
	void InitTechniqueCatalog();
	void SnapshotCurrentCVars();
	void SetIntCVarTemp(const FString& Name, int32 Value);
	void SetFloatCVarTemp(const FString& Name, float Value);
	int32 GetIntCVar(const FString& Name, int32 Fallback) const;
	float GetFloatCVar(const FString& Name, float Fallback) const;
	FWEVORARenderSwitchConfig* FindSwitch(EWEVORARenderSwitch SwitchId);
	const FWEVORARenderSwitchConfig* FindSwitch(EWEVORARenderSwitch SwitchId) const;
	void ScheduleSwitchDeltaSample(EWEVORARenderSwitch SwitchId);

	UPROPERTY(Transient)
	TArray<FWEVORARenderSwitchConfig> Switches;

	UPROPERTY(Transient)
	TArray<FWEVORARenderTechniqueEntry> LookTechniques;

	UPROPERTY(Transient)
	TArray<FWEVORARenderTechniqueEntry> OptTechniques;

	UPROPERTY(Transient)
	TArray<FWEVORARenderPresetData> Presets;

	TMap<FString, int32> SavedIntCVars;
	TMap<FString, float> SavedFloatCVars;

	bool bSessionActive = false;
	FString ActivePresetLabel = TEXT("Baseline");

	float SmoothedFrameMs = 16.67f;
	float SmoothedFps = 60.0f;
	float BaselineFps = 0.0f;

	/** Pending delta sampling after a switch toggle so GPU/CPU settles before reading fps delta. */
	int32 PendingSampleFrames = 0;
	EWEVORARenderSwitch PendingSampleSwitch = EWEVORARenderSwitch::Count;
	float SampleAccumSeconds = 0.0f;
	int32 SampleAccumFrames = 0;
};
