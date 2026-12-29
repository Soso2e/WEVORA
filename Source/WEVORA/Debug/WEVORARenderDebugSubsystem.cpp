// Copyright Epic Games, Inc. All Rights Reserved.

#include "Debug/WEVORARenderDebugSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NiagaraComponent.h"
#include "RHI.h"
#include "WEVORA.h"

TArray<FWEVORARenderPresetData> UWEVORARenderPresetAsset::MakeDefaultPresets()
{
	TArray<FWEVORARenderPresetData> Result;

	// Low: Lightweight priority — disables Lumen GI/Reflection, VSM, Volumetric Fog, AO.
	FWEVORARenderPresetData Low;
	Low.Preset = EWEVORARenderQualityPreset::Low;
	Low.DisplayName = TEXT("Low");
	Low.Description = TEXT("軽量優先: Lumen GI/反射・VSM・Volumetric Fog・AOをOFF、解像度75%、Niagara Q0");
	Low.DynamicGIMethod = 0;
	Low.ReflectionMethod = 0;
	Low.VirtualShadowMaps = 0;
	Low.VolumetricFog = 0;
	Low.MotionBlurQuality = 0;
	Low.AmbientOcclusionLevels = 0;
	Low.ScreenPercentage = 75.0f;
	Low.NiagaraQualityLevel = 0;
	Low.EmitterSpawnRateScale = 0.35f;
	Low.ShadowQuality = 1;
	Low.EffectsQuality = 1;
	Low.PostProcessQuality = 1;
	Result.Add(Low);

	// Medium: Balanced — Lumen GI kept, Lumen Reflection & Volumetric Fog off, VSM off (CSM), 85% scale.
	FWEVORARenderPresetData Medium;
	Medium.Preset = EWEVORARenderQualityPreset::Medium;
	Medium.DisplayName = TEXT("Medium");
	Medium.Description = TEXT("バランス: Lumen GI維持・反射/Volumetric Fog OFF・CSM・AO低・解像度85%、Niagara Q2");
	Medium.DynamicGIMethod = 1;
	Medium.ReflectionMethod = 0;
	Medium.VirtualShadowMaps = 0;
	Medium.VolumetricFog = 0;
	Medium.MotionBlurQuality = 0;
	Medium.AmbientOcclusionLevels = 1;
	Medium.ScreenPercentage = 85.0f;
	Medium.NiagaraQualityLevel = 2;
	Medium.EmitterSpawnRateScale = 0.7f;
	Medium.ShadowQuality = 2;
	Medium.EffectsQuality = 2;
	Medium.PostProcessQuality = 2;
	Result.Add(Medium);

	// High: Matches current DefaultEngine.ini baseline exactly.
	FWEVORARenderPresetData High;
	High.Preset = EWEVORARenderQualityPreset::High;
	High.DisplayName = TEXT("High");
	High.Description = TEXT("現行基準: Lumen GI/反射・VSM・Volumetric Fog・AO ON、MotionBlur OFF、解像度100%、Niagara Q3");
	High.DynamicGIMethod = 1;
	High.ReflectionMethod = 1;
	High.VirtualShadowMaps = 1;
	High.VolumetricFog = 1;
	High.MotionBlurQuality = 0;
	High.AmbientOcclusionLevels = -1;
	High.ScreenPercentage = 100.0f;
	High.NiagaraQualityLevel = 3;
	High.EmitterSpawnRateScale = 1.0f;
	High.ShadowQuality = 3;
	High.EffectsQuality = 3;
	High.PostProcessQuality = 3;
	Result.Add(High);

	return Result;
}

void UWEVORARenderDebugSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	InitSwitchDefinitions();
	InitTechniqueCatalog();
	Presets = UWEVORARenderPresetAsset::MakeDefaultPresets();
}

void UWEVORARenderDebugSubsystem::Deinitialize()
{
	// Always restore CVars on shutdown/PIE end so nothing leaks across sessions.
	if (bSessionActive)
	{
		EndDebugSession();
	}
	Super::Deinitialize();
}

void UWEVORARenderDebugSubsystem::InitSwitchDefinitions()
{
	Switches.Empty();

	auto AddSwitch = [this](EWEVORARenderSwitch Id, const TCHAR* Label, const TCHAR* CVar, int32 OnVal, int32 OffVal)
	{
		FWEVORARenderSwitchConfig Cfg;
		Cfg.SwitchId = Id;
		Cfg.Label = Label;
		Cfg.ConsoleVariable = CVar;
		Cfg.OnValue = OnVal;
		Cfg.OffValue = OffVal;
		Switches.Add(Cfg);
	};

	AddSwitch(EWEVORARenderSwitch::LumenGI, TEXT("Lumen GI"), TEXT("r.DynamicGlobalIlluminationMethod"), 1, 0);
	AddSwitch(EWEVORARenderSwitch::LumenReflection, TEXT("Lumen Reflection"), TEXT("r.ReflectionMethod"), 1, 0);
	AddSwitch(EWEVORARenderSwitch::VirtualShadowMaps, TEXT("VSM (Virtual Shadow Maps)"), TEXT("r.Shadow.Virtual.Enable"), 1, 0);
	AddSwitch(EWEVORARenderSwitch::VolumetricFog, TEXT("Volumetric Fog"), TEXT("r.VolumetricFog"), 1, 0);
	AddSwitch(EWEVORARenderSwitch::MotionBlur, TEXT("Motion Blur"), TEXT("r.MotionBlurQuality"), 4, 0);
	AddSwitch(EWEVORARenderSwitch::AmbientOcclusion, TEXT("Ambient Occlusion (AO)"), TEXT("r.AmbientOcclusionLevels"), -1, 0);
}

void UWEVORARenderDebugSubsystem::InitTechniqueCatalog()
{
	LookTechniques.Empty();
	OptTechniques.Empty();

	auto AddLook = [this](const TCHAR* Name, const TCHAR* CVar, const TCHAR* Status, const TCHAR* Note)
	{
		FWEVORARenderTechniqueEntry E;
		E.Name = Name;
		E.bIsLookTechnique = true;
		E.ConsoleVariable = CVar;
		E.BaselineStatus = Status;
		E.Note = Note;
		LookTechniques.Add(E);
	};

	auto AddOpt = [this](const TCHAR* Name, const TCHAR* CVar, const TCHAR* Status, const TCHAR* Note)
	{
		FWEVORARenderTechniqueEntry E;
		E.Name = Name;
		E.bIsLookTechnique = false;
		E.ConsoleVariable = CVar;
		E.BaselineStatus = Status;
		E.Note = Note;
		OptTechniques.Add(E);
	};

	// --- 12 Look / Visual Techniques ---
	AddLook(TEXT("Procedural Noise"), TEXT(""), TEXT("Partial"), TEXT("マテリアル側で必要に応じて利用"));
	AddLook(TEXT("Normal Maps"), TEXT("r.NormalMapsForStaticLighting"), TEXT("ON (Dynamic)"), TEXT("動的ライティング用法線マップ使用"));
	AddLook(TEXT("Roughness"), TEXT("r.ReflectionEnvironmentLightmapMixBasedOnRoughness"), TEXT("ON"), TEXT("PBR基本構成（Playground床はmatte）"));
	AddLook(TEXT("Ambient Occlusion"), TEXT("r.AmbientOcclusionLevels"), TEXT("ON (Auto)"), TEXT("パネルのAOスイッチで切替可"));
	AddLook(TEXT("HDRI Sky"), TEXT("r.SupportSkyAtmosphere"), TEXT("ON"), TEXT("SkyAtmosphere + SkyLight基準"));
	AddLook(TEXT("Soft Shadows"), TEXT("r.Shadow.Virtual.Enable"), TEXT("ON (VSM)"), TEXT("パネルのVSMスイッチで切替可"));
	AddLook(TEXT("Planar Reflection"), TEXT("r.ReflectionMethod"), TEXT("Lumen"), TEXT("Planar無効、Lumen反射スイッチで切替可"));
	AddLook(TEXT("Subsurface Scattering"), TEXT("r.Substrate"), TEXT("Substrate"), TEXT("現行Substrate有効・SSS専用アセットなし"));
	AddLook(TEXT("Particles (Niagara)"), TEXT("fx.Niagara.QualityLevel"), TEXT("Hook Ready"), TEXT("実NiagaraSystem 0件（仮Mesh+Light運用）"));
	AddLook(TEXT("Volumetric Light"), TEXT("r.VolumetricFog"), TEXT("ON"), TEXT("パネルのVolumetric Fogスイッチで切替可"));
	AddLook(TEXT("Motion Blur"), TEXT("r.MotionBlurQuality"), TEXT("OFF"), TEXT("既定OFF（パネルでON比較可）"));
	AddLook(TEXT("Color Grade"), TEXT("r.DefaultFeature.AutoExposure"), TEXT("ToneMap"), TEXT("AutoExposure OFF・標準Tonemapper"));

	// --- 12 Optimization Techniques ---
	AddOpt(TEXT("Frustum Culling"), TEXT("r.AllowOcclusionQueries"), TEXT("ON"), TEXT("UE標準で常時有効"));
	AddOpt(TEXT("Light Baking"), TEXT("r.AllowStaticLighting"), TEXT("OFF"), TEXT("Lumen前提のためStaticLighting無効"));
	AddOpt(TEXT("Mesh Quantization (Nanite)"), TEXT("r.Nanite.ProjectEnabled"), TEXT("Project ON"), TEXT("プロジェクト有効（個別Mesh棚卸し済み）"));
	AddOpt(TEXT("Procedural Generation (PCG)"), TEXT(""), TEXT("N/A"), TEXT("未導入（プロトタイプは手動/スクリプト配置）"));
	AddOpt(TEXT("Instancing"), TEXT(""), TEXT("Engine"), TEXT("標準StaticMesh自動インスタンシング"));
	AddOpt(TEXT("LOD"), TEXT("r.SkeletalMeshLODBias"), TEXT("Engine"), TEXT("静的/骨格メッシュ標準LOD"));
	AddOpt(TEXT("Texture Compression / VT"), TEXT("r.VirtualTextures"), TEXT("VT ON"), TEXT("VT有効・個別テクスチャ設定は棚卸し済み"));
	AddOpt(TEXT("Occlusion Culling"), TEXT("r.AllowOcclusionQueries"), TEXT("ON"), TEXT("Hardware Occlusion Query有効"));
	AddOpt(TEXT("Object Pooling"), TEXT(""), TEXT("Partial"), TEXT("弾/Burstに上限あり（48/32）。プール未導入"));
	AddOpt(TEXT("Spatial Partitioning (World Partition)"), TEXT(""), TEXT("Map依存"), TEXT("ThirdPersonのみWP。Arena系は小規模単一レベル"));
	AddOpt(TEXT("Shader Simplification"), TEXT("r.Material.RoughDiffuse"), TEXT("Baseline"), TEXT("RoughDiffuse/EnergyConservation OFF"));
	AddOpt(TEXT("Asset Streaming"), TEXT("r.TextureStreaming"), TEXT("ON"), TEXT("TextureStreaming ON / MeshStreaming OFF"));
}

void UWEVORARenderDebugSubsystem::SnapshotCurrentCVars()
{
	SavedIntCVars.Empty();
	SavedFloatCVars.Empty();

	auto SaveInt = [this](const FString& Name)
	{
		if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(*Name))
		{
			SavedIntCVars.Add(Name, CVar->GetInt());
		}
	};
	auto SaveFloat = [this](const FString& Name)
	{
		if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(*Name))
		{
			SavedFloatCVars.Add(Name, CVar->GetFloat());
		}
	};

	for (const FWEVORARenderSwitchConfig& Sw : Switches)
	{
		SaveInt(Sw.ConsoleVariable);
	}
	SaveFloat(TEXT("r.ScreenPercentage"));
	SaveInt(TEXT("fx.Niagara.QualityLevel"));
	SaveFloat(TEXT("r.EmitterSpawnRateScale"));
	SaveInt(TEXT("sg.ShadowQuality"));
	SaveInt(TEXT("sg.EffectsQuality"));
	SaveInt(TEXT("sg.PostProcessQuality"));
}

void UWEVORARenderDebugSubsystem::BeginDebugSession(float CurrentFps)
{
	if (!bSessionActive)
	{
		SnapshotCurrentCVars();
		bSessionActive = true;
		BaselineFps = CurrentFps > 0.1f ? CurrentFps : SmoothedFps;
		ActivePresetLabel = TEXT("Baseline");
		for (FWEVORARenderSwitchConfig& Sw : Switches)
		{
			Sw.bHasDeltaSample = false;
			Sw.LastSampledFps = 0.0f;
			Sw.LastFpsDelta = 0.0f;
		}
		UE_LOG(LogWEVORA, Log, TEXT("RenderDebug session started (baseline=%.1f fps, snapshots=%d)"),
			BaselineFps, GetSnapshotCount());
	}
}

void UWEVORARenderDebugSubsystem::EndDebugSession()
{
	if (!bSessionActive)
	{
		return;
	}
	RestoreAllDefaults();
	SavedIntCVars.Empty();
	SavedFloatCVars.Empty();
	bSessionActive = false;
	BaselineFps = 0.0f;
	PendingSampleFrames = 0;
	PendingSampleSwitch = EWEVORARenderSwitch::Count;
	ActivePresetLabel = TEXT("Baseline");
	UE_LOG(LogWEVORA, Log, TEXT("RenderDebug session ended; all CVars restored."));
}

void UWEVORARenderDebugSubsystem::RestoreAllDefaults()
{
	for (const TPair<FString, int32>& Pair : SavedIntCVars)
	{
		SetIntCVarTemp(Pair.Key, Pair.Value);
	}
	for (const TPair<FString, float>& Pair : SavedFloatCVars)
	{
		SetFloatCVarTemp(Pair.Key, Pair.Value);
	}
	ActivePresetLabel = TEXT("Baseline");
	PendingSampleFrames = 0;
	PendingSampleSwitch = EWEVORARenderSwitch::Count;
	for (FWEVORARenderSwitchConfig& Sw : Switches)
	{
		Sw.bHasDeltaSample = false;
		Sw.LastSampledFps = 0.0f;
		Sw.LastFpsDelta = 0.0f;
	}
}

bool UWEVORARenderDebugSubsystem::ToggleSwitch(EWEVORARenderSwitch SwitchId)
{
	const bool bNewState = !IsSwitchEnabled(SwitchId);
	SetSwitchEnabled(SwitchId, bNewState);
	return bNewState;
}

void UWEVORARenderDebugSubsystem::SetSwitchEnabled(EWEVORARenderSwitch SwitchId, bool bEnabled)
{
	if (!bSessionActive)
	{
		BeginDebugSession(SmoothedFps);
	}
	FWEVORARenderSwitchConfig* Sw = FindSwitch(SwitchId);
	if (!Sw)
	{
		return;
	}
	SetIntCVarTemp(Sw->ConsoleVariable, bEnabled ? Sw->OnValue : Sw->OffValue);
	ActivePresetLabel = TEXT("Custom");
	ScheduleSwitchDeltaSample(SwitchId);
}

bool UWEVORARenderDebugSubsystem::IsSwitchEnabled(EWEVORARenderSwitch SwitchId) const
{
	const FWEVORARenderSwitchConfig* Sw = FindSwitch(SwitchId);
	if (!Sw)
	{
		return false;
	}
	const int32 Val = GetIntCVar(Sw->ConsoleVariable, Sw->OnValue);
	return Val != Sw->OffValue;
}

void UWEVORARenderDebugSubsystem::ApplyPreset(EWEVORARenderQualityPreset Preset)
{
	if (!bSessionActive)
	{
		BeginDebugSession(SmoothedFps);
	}
	const FWEVORARenderPresetData* Found = Presets.FindByPredicate(
		[Preset](const FWEVORARenderPresetData& P) { return P.Preset == Preset; });
	if (!Found)
	{
		return;
	}

	SetIntCVarTemp(TEXT("r.DynamicGlobalIlluminationMethod"), Found->DynamicGIMethod);
	SetIntCVarTemp(TEXT("r.ReflectionMethod"), Found->ReflectionMethod);
	SetIntCVarTemp(TEXT("r.Shadow.Virtual.Enable"), Found->VirtualShadowMaps);
	SetIntCVarTemp(TEXT("r.VolumetricFog"), Found->VolumetricFog);
	SetIntCVarTemp(TEXT("r.MotionBlurQuality"), Found->MotionBlurQuality);
	SetIntCVarTemp(TEXT("r.AmbientOcclusionLevels"), Found->AmbientOcclusionLevels);
	SetFloatCVarTemp(TEXT("r.ScreenPercentage"), Found->ScreenPercentage);
	SetIntCVarTemp(TEXT("fx.Niagara.QualityLevel"), Found->NiagaraQualityLevel);
	SetFloatCVarTemp(TEXT("r.EmitterSpawnRateScale"), Found->EmitterSpawnRateScale);
	SetIntCVarTemp(TEXT("sg.ShadowQuality"), Found->ShadowQuality);
	SetIntCVarTemp(TEXT("sg.EffectsQuality"), Found->EffectsQuality);
	SetIntCVarTemp(TEXT("sg.PostProcessQuality"), Found->PostProcessQuality);

	ActivePresetLabel = Found->DisplayName;
	ScheduleSwitchDeltaSample(EWEVORARenderSwitch::Count);
}

void UWEVORARenderDebugSubsystem::SetNiagaraQualityLevel(int32 QualityLevel)
{
	if (!bSessionActive)
	{
		BeginDebugSession(SmoothedFps);
	}
	const int32 Clamped = FMath::Clamp(QualityLevel, 0, 3);
	SetIntCVarTemp(TEXT("fx.Niagara.QualityLevel"), Clamped);
	static const float SpawnScales[4] = { 0.35f, 0.55f, 0.75f, 1.0f };
	SetFloatCVarTemp(TEXT("r.EmitterSpawnRateScale"), SpawnScales[Clamped]);
	ActivePresetLabel = TEXT("Custom");
}

int32 UWEVORARenderDebugSubsystem::GetNiagaraQualityLevel() const
{
	return GetIntCVar(TEXT("fx.Niagara.QualityLevel"), 3);
}

void UWEVORARenderDebugSubsystem::ScheduleSwitchDeltaSample(EWEVORARenderSwitch SwitchId)
{
	PendingSampleSwitch = SwitchId;
	// Wait ~15 warmup frames, then average over 20 frames (handled in RecordFrameDeltaTime).
	PendingSampleFrames = 35;
	SampleAccumSeconds = 0.0f;
	SampleAccumFrames = 0;
}

void UWEVORARenderDebugSubsystem::RecordFrameDeltaTime(float DeltaSeconds)
{
	if (DeltaSeconds <= 0.0001f || DeltaSeconds > 1.0f)
	{
		return;
	}
	const float FrameMs = DeltaSeconds * 1000.0f;
	const float Alpha = 0.1f;
	SmoothedFrameMs = FMath::Lerp(SmoothedFrameMs, FrameMs, Alpha);
	SmoothedFps = SmoothedFrameMs > 0.01f ? (1000.0f / SmoothedFrameMs) : 0.0f;

	if (PendingSampleFrames > 0)
	{
		--PendingSampleFrames;
		if (PendingSampleFrames < 20)
		{
			SampleAccumSeconds += DeltaSeconds;
			++SampleAccumFrames;
		}
		if (PendingSampleFrames == 0 && SampleAccumFrames > 0 && SampleAccumSeconds > 0.0f)
		{
			const float MeasuredFps = SampleAccumFrames / SampleAccumSeconds;
			if (FWEVORARenderSwitchConfig* Sw = FindSwitch(PendingSampleSwitch))
			{
				Sw->LastSampledFps = MeasuredFps;
				Sw->LastFpsDelta = BaselineFps > 0.0f ? (MeasuredFps - BaselineFps) : 0.0f;
				Sw->bHasDeltaSample = true;
			}
			PendingSampleSwitch = EWEVORARenderSwitch::Count;
		}
	}
}

int32 UWEVORARenderDebugSubsystem::GetCurrentDrawCalls() const
{
#if STATS
	return GNumDrawCallsRHI[0];
#else
	return 0;
#endif
}

int32 UWEVORARenderDebugSubsystem::CountActiveNiagaraComponents(const UWorld* World) const
{
	if (!World)
	{
		return 0;
	}
	int32 Count = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		TInlineComponentArray<UNiagaraComponent*> Comps;
		It->GetComponents<UNiagaraComponent>(Comps);
		for (const UNiagaraComponent* Comp : Comps)
		{
			if (Comp && Comp->IsActive())
			{
				++Count;
			}
		}
	}
	return Count;
}

void UWEVORARenderDebugSubsystem::SetIntCVarTemp(const FString& Name, int32 Value)
{
	if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(*Name))
	{
		CVar->Set(Value, ECVF_SetByConsole);
	}
}

void UWEVORARenderDebugSubsystem::SetFloatCVarTemp(const FString& Name, float Value)
{
	if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(*Name))
	{
		CVar->Set(Value, ECVF_SetByConsole);
	}
}

int32 UWEVORARenderDebugSubsystem::GetIntCVar(const FString& Name, int32 Fallback) const
{
	if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(*Name))
	{
		return CVar->GetInt();
	}
	return Fallback;
}

float UWEVORARenderDebugSubsystem::GetFloatCVar(const FString& Name, float Fallback) const
{
	if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(*Name))
	{
		return CVar->GetFloat();
	}
	return Fallback;
}

FWEVORARenderSwitchConfig* UWEVORARenderDebugSubsystem::FindSwitch(EWEVORARenderSwitch SwitchId)
{
	return Switches.FindByPredicate([SwitchId](const FWEVORARenderSwitchConfig& Sw) { return Sw.SwitchId == SwitchId; });
}

const FWEVORARenderSwitchConfig* UWEVORARenderDebugSubsystem::FindSwitch(EWEVORARenderSwitch SwitchId) const
{
	return Switches.FindByPredicate([SwitchId](const FWEVORARenderSwitchConfig& Sw) { return Sw.SwitchId == SwitchId; });
}
