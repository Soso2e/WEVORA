// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Debug/WEVORARenderDebugTypes.h"
#include "WEVORARenderDebugWidget.generated.h"

class UWEVORARenderDebugSubsystem;
class STextBlock;
class SVerticalBox;
class SWidget;

/**
 * Debug-only Slate overlay widget toggled via F10.
 * Displays:
 *  - Live FPS / frame ms / delta vs baseline / draw calls / active Niagara count
 *  - Low / Medium / High presets + Restore button
 *  - Niagara quality level buttons (Q0..Q3)
 *  - 6 live-toggle switches with individual FPS delta display
 *  - Named catalog of the 12 Look + 12 Optimization techniques
 *
 * Closing this widget calls EndDebugSession() on UWEVORARenderDebugSubsystem,
 * restoring every overridden CVar back to its exact pre-open value.
 */
UCLASS()
class WEVORA_API UWEVORARenderDebugWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Refreshes displayed metrics and switch labels from the subsystem. */
	void RefreshUI();

private:
	UWEVORARenderDebugSubsystem* GetDebugSubsystem() const;

	FReply OnSwitchClicked(EWEVORARenderSwitch SwitchId);
	FReply OnPresetClicked(EWEVORARenderQualityPreset Preset);
	FReply OnRestoreClicked();
	FReply OnNiagaraQualityClicked(int32 QualityLevel);
	FReply OnToggleCatalogClicked();

	TSharedPtr<STextBlock> HeaderStatsText;
	TSharedPtr<STextBlock> PresetStatusText;
	TSharedPtr<STextBlock> NiagaraStatusText;
	TMap<EWEVORARenderSwitch, TSharedPtr<STextBlock>> SwitchButtonTexts;
	TMap<EWEVORARenderSwitch, TSharedPtr<STextBlock>> SwitchDeltaTexts;
	TSharedPtr<SVerticalBox> CatalogContainer;
	bool bShowCatalog = false;
};
