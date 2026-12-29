// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "WEVORARenderDebugTypes.generated.h"

/**
 * Core 6 live-toggle switches exposed in the render debug panel.
 * All toggles are debug-only runtime CVar overrides restored on panel close.
 */
UENUM(BlueprintType)
enum class EWEVORARenderSwitch : uint8
{
	LumenGI UMETA(DisplayName="Lumen GI"),
	LumenReflection UMETA(DisplayName="Lumen Reflection"),
	VirtualShadowMaps UMETA(DisplayName="VSM (Virtual Shadow Maps)"),
	VolumetricFog UMETA(DisplayName="Volumetric Fog"),
	MotionBlur UMETA(DisplayName="Motion Blur"),
	AmbientOcclusion UMETA(DisplayName="Ambient Occlusion (AO)"),
	Count UMETA(Hidden)
};

/**
 * 12 Look / Visual techniques tracked by name in the debug panel.
 */
UENUM(BlueprintType)
enum class EWEVORALookTechnique : uint8
{
	ProceduralNoise UMETA(DisplayName="Procedural Noise"),
	NormalMaps UMETA(DisplayName="Normal Maps"),
	Roughness UMETA(DisplayName="Roughness"),
	AmbientOcclusion UMETA(DisplayName="Ambient Occlusion"),
	HDRISky UMETA(DisplayName="HDRI Sky"),
	SoftShadows UMETA(DisplayName="Soft Shadows"),
	PlanarReflection UMETA(DisplayName="Planar Reflection"),
	SubsurfaceScattering UMETA(DisplayName="Subsurface Scattering"),
	ParticlesNiagara UMETA(DisplayName="Particles (Niagara)"),
	VolumetricLight UMETA(DisplayName="Volumetric Light"),
	MotionBlur UMETA(DisplayName="Motion Blur"),
	ColorGrade UMETA(DisplayName="Color Grade"),
	Count UMETA(Hidden)
};

/**
 * 12 Optimization techniques tracked by name in the debug panel.
 */
UENUM(BlueprintType)
enum class EWEVORAOptTechnique : uint8
{
	FrustumCulling UMETA(DisplayName="Frustum Culling"),
	LightBaking UMETA(DisplayName="Light Baking"),
	MeshQuantizationNanite UMETA(DisplayName="Mesh Quantization (Nanite)"),
	ProceduralGenerationPCG UMETA(DisplayName="Procedural Generation (PCG)"),
	Instancing UMETA(DisplayName="Instancing"),
	LOD UMETA(DisplayName="LOD"),
	TextureCompressionVT UMETA(DisplayName="Texture Compression / VT"),
	OcclusionCulling UMETA(DisplayName="Occlusion Culling"),
	ObjectPooling UMETA(DisplayName="Object Pooling"),
	SpatialPartitioningWP UMETA(DisplayName="Spatial Partitioning (World Partition)"),
	ShaderSimplification UMETA(DisplayName="Shader Simplification"),
	AssetStreaming UMETA(DisplayName="Asset Streaming"),
	Count UMETA(Hidden)
};

/**
 * Scalability presets prepared for both the debug panel and a future settings screen.
 */
UENUM(BlueprintType)
enum class EWEVORARenderQualityPreset : uint8
{
	Low UMETA(DisplayName="Low"),
	Medium UMETA(DisplayName="Medium"),
	High UMETA(DisplayName="High")
};

/**
 * Metadata for one named rendering technique (look or optimization).
 */
USTRUCT(BlueprintType)
struct FWEVORARenderTechniqueEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderDebug")
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderDebug")
	bool bIsLookTechnique = true;

	/** Console variable inspected or controlled (empty if architectural/content-level). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderDebug")
	FString ConsoleVariable;

	/** Short baseline status label (e.g. "ON", "OFF", "N/A", "Partial"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderDebug")
	FString BaselineStatus;

	/** Short note explaining WEVORA's current stance/policy. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderDebug")
	FString Note;
};

/**
 * Runtime definition of a single switchable CVar toggle.
 */
USTRUCT(BlueprintType)
struct FWEVORARenderSwitchConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderDebug")
	EWEVORARenderSwitch SwitchId = EWEVORARenderSwitch::LumenGI;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderDebug")
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderDebug")
	FString ConsoleVariable;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderDebug")
	int32 OnValue = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderDebug")
	int32 OffValue = 0;

	/** Cached FPS measured right after last switch toggle (0 if not yet sampled). */
	UPROPERTY(Transient, BlueprintReadOnly, Category="WEVORA|RenderDebug")
	float LastSampledFps = 0.0f;

	/** FPS delta against baseline recorded when panel opened. */
	UPROPERTY(Transient, BlueprintReadOnly, Category="WEVORA|RenderDebug")
	float LastFpsDelta = 0.0f;

	UPROPERTY(Transient, BlueprintReadOnly, Category="WEVORA|RenderDebug")
	bool bHasDeltaSample = false;
};

/**
 * Data-driven preset settings for Low / Medium / High.
 * Reusable by a future player-facing Graphics Settings screen.
 */
USTRUCT(BlueprintType)
struct FWEVORARenderPresetData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderPreset")
	EWEVORARenderQualityPreset Preset = EWEVORARenderQualityPreset::High;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderPreset")
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderPreset")
	FString Description;

	/** 1 = Lumen, 0 = None */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderPreset")
	int32 DynamicGIMethod = 1;

	/** 1 = Lumen, 0 = None */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderPreset")
	int32 ReflectionMethod = 1;

	/** 1 = VSM enabled, 0 = CSM fallback */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderPreset")
	int32 VirtualShadowMaps = 1;

	/** 1 = Enabled, 0 = Disabled */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderPreset")
	int32 VolumetricFog = 1;

	/** 0 = Off, 4 = High */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderPreset")
	int32 MotionBlurQuality = 0;

	/** -1 = Default/Auto ON, 0 = Off, 1 = Low, 2 = Medium, 3 = High */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderPreset")
	int32 AmbientOcclusionLevels = -1;

	/** Resolution scaling percentage (50..100). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderPreset")
	float ScreenPercentage = 100.0f;

	/** Niagara scalability quality level (0 = Low .. 3 = Cinematic). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderPreset")
	int32 NiagaraQualityLevel = 3;

	/** Emitter spawn rate scale (0.25 .. 1.0). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderPreset")
	float EmitterSpawnRateScale = 1.0f;

	/** Engine scalability shadow quality (0..3). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderPreset")
	int32 ShadowQuality = 3;

	/** Engine scalability effects quality (0..3). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderPreset")
	int32 EffectsQuality = 3;

	/** Engine scalability post-processing quality (0..3). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderPreset")
	int32 PostProcessQuality = 3;
};

/**
 * DataAsset container for presets so designers/future settings UI can tune values without C++ changes.
 */
UCLASS(BlueprintType)
class WEVORA_API UWEVORARenderPresetAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="WEVORA|RenderPreset")
	TArray<FWEVORARenderPresetData> Presets;

	/** Builds default Low / Medium / High presets matching WEVORA's baseline (High = current DefaultEngine.ini). */
	static TArray<FWEVORARenderPresetData> MakeDefaultPresets();
};
