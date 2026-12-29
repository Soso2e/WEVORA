// Copyright Epic Games, Inc. All Rights Reserved.

#include "Debug/WEVORARenderDebugWidget.h"
#include "Debug/WEVORARenderDebugSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

namespace
{
	FSlateFontInfo DebugFont(int32 Size, bool bBold = false)
	{
		return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	}

	FLinearColor DeltaColor(float DeltaFps)
	{
		if (DeltaFps > 1.0f) return FLinearColor(0.35f, 1.0f, 0.45f);
		if (DeltaFps < -1.0f) return FLinearColor(1.0f, 0.45f, 0.35f);
		return FLinearColor(0.85f, 0.85f, 0.85f);
	}
}

UWEVORARenderDebugSubsystem* UWEVORARenderDebugWidget::GetDebugSubsystem() const
{
	if (UGameInstance* GI = GetGameInstance())
	{
		return GI->GetSubsystem<UWEVORARenderDebugSubsystem>();
	}
	return nullptr;
}

void UWEVORARenderDebugWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UWEVORARenderDebugSubsystem* Sub = GetDebugSubsystem())
	{
		Sub->BeginDebugSession(Sub->GetSmoothedFps());
	}
	RefreshUI();
}

void UWEVORARenderDebugWidget::NativeDestruct()
{
	if (UWEVORARenderDebugSubsystem* Sub = GetDebugSubsystem())
	{
		Sub->EndDebugSession();
	}
	Super::NativeDestruct();
}

void UWEVORARenderDebugWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (UWEVORARenderDebugSubsystem* Sub = GetDebugSubsystem())
	{
		Sub->RecordFrameDeltaTime(InDeltaTime);
	}
	RefreshUI();
}

TSharedRef<SWidget> UWEVORARenderDebugWidget::RebuildWidget()
{
	SwitchButtonTexts.Empty();
	SwitchDeltaTexts.Empty();

	TSharedRef<SVerticalBox> Root = SNew(SVerticalBox);

	// Header
	Root->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
	[
		SNew(STextBlock)
		.Text(FText::FromString(TEXT("WEVORA Render Debug Panel [F10: 閉じて全設定を元に戻す]")))
		.Font(DebugFont(11, true))
		.ColorAndOpacity(FLinearColor(1.0f, 0.85f, 0.35f))
	];

	// Live Stats
	Root->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 6.0f)
	[
		SAssignNew(HeaderStatsText, STextBlock)
		.Font(DebugFont(9, false))
		.ColorAndOpacity(FLinearColor::White)
	];

	// Presets Row
	Root->AddSlot().AutoHeight().Padding(0.0f, 2.0f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 6.0f, 0.0f)
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("Preset:"))).Font(DebugFont(9, true)).ColorAndOpacity(FLinearColor(0.8f, 0.9f, 1.0f))
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f, 0.0f)
		[
			SNew(SButton).OnClicked_UObject(this, &UWEVORARenderDebugWidget::OnPresetClicked, EWEVORARenderQualityPreset::Low)
			[ SNew(STextBlock).Text(FText::FromString(TEXT("Low"))).Font(DebugFont(9)) ]
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f, 0.0f)
		[
			SNew(SButton).OnClicked_UObject(this, &UWEVORARenderDebugWidget::OnPresetClicked, EWEVORARenderQualityPreset::Medium)
			[ SNew(STextBlock).Text(FText::FromString(TEXT("Medium"))).Font(DebugFont(9)) ]
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f, 0.0f)
		[
			SNew(SButton).OnClicked_UObject(this, &UWEVORARenderDebugWidget::OnPresetClicked, EWEVORARenderQualityPreset::High)
			[ SNew(STextBlock).Text(FText::FromString(TEXT("High"))).Font(DebugFont(9)) ]
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(6.0f, 0.0f, 2.0f, 0.0f)
		[
			SNew(SButton).OnClicked_UObject(this, &UWEVORARenderDebugWidget::OnRestoreClicked)
			[ SNew(STextBlock).Text(FText::FromString(TEXT("Restore"))).Font(DebugFont(9, true)) ]
		]
	];

	Root->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
	[
		SAssignNew(PresetStatusText, STextBlock).Font(DebugFont(8)).ColorAndOpacity(FLinearColor(0.75f, 0.85f, 0.95f))
	];

	// Niagara Quality Row
	Root->AddSlot().AutoHeight().Padding(0.0f, 2.0f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 6.0f, 0.0f)
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("Niagara Q:"))).Font(DebugFont(9, true)).ColorAndOpacity(FLinearColor(0.9f, 0.8f, 1.0f))
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f, 0.0f)
		[ SNew(SButton).OnClicked_UObject(this, &UWEVORARenderDebugWidget::OnNiagaraQualityClicked, 0)[ SNew(STextBlock).Text(FText::FromString(TEXT("Q0"))).Font(DebugFont(8)) ] ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f, 0.0f)
		[ SNew(SButton).OnClicked_UObject(this, &UWEVORARenderDebugWidget::OnNiagaraQualityClicked, 1)[ SNew(STextBlock).Text(FText::FromString(TEXT("Q1"))).Font(DebugFont(8)) ] ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f, 0.0f)
		[ SNew(SButton).OnClicked_UObject(this, &UWEVORARenderDebugWidget::OnNiagaraQualityClicked, 2)[ SNew(STextBlock).Text(FText::FromString(TEXT("Q2"))).Font(DebugFont(8)) ] ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f, 0.0f)
		[ SNew(SButton).OnClicked_UObject(this, &UWEVORARenderDebugWidget::OnNiagaraQualityClicked, 3)[ SNew(STextBlock).Text(FText::FromString(TEXT("Q3"))).Font(DebugFont(8)) ] ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6.0f, 0.0f)
		[ SAssignNew(NiagaraStatusText, STextBlock).Font(DebugFont(8)).ColorAndOpacity(FLinearColor(0.85f, 0.85f, 0.85f)) ]
	];

	// 6 Core Switches
	Root->AddSlot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 2.0f)
	[
		SNew(STextBlock)
		.Text(FText::FromString(TEXT("Core Switches (切替後約35フレームでΔfps表示):")))
		.Font(DebugFont(9, true))
		.ColorAndOpacity(FLinearColor(0.95f, 0.95f, 0.95f))
	];

	UWEVORARenderDebugSubsystem* Sub = GetDebugSubsystem();
	const int32 SwitchCount = static_cast<int32>(EWEVORARenderSwitch::Count);
	for (int32 i = 0; i < SwitchCount; ++i)
	{
		const EWEVORARenderSwitch SwId = static_cast<EWEVORARenderSwitch>(i);
		FString Label = TEXT("Switch");
		if (Sub)
		{
			for (const FWEVORARenderSwitchConfig& Cfg : Sub->GetSwitches())
			{
				if (Cfg.SwitchId == SwId) { Label = Cfg.Label; break; }
			}
		}

		TSharedPtr<STextBlock> BtnText;
		TSharedPtr<STextBlock> DeltaText;

		Root->AddSlot().AutoHeight().Padding(0.0f, 1.5f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(FText::FromString(Label)).Font(DebugFont(9)).ColorAndOpacity(FLinearColor::White)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4.0f, 0.0f)
			[
				SNew(SButton).OnClicked_UObject(this, &UWEVORARenderDebugWidget::OnSwitchClicked, SwId)
				[
					SAssignNew(BtnText, STextBlock).Text(FText::FromString(TEXT("ON"))).Font(DebugFont(8, true))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.0f, 0.0f)
			[
				SNew(SBox).WidthOverride(86.0f)
				[
					SAssignNew(DeltaText, STextBlock).Text(FText::FromString(TEXT("Δ --"))).Font(DebugFont(8))
				]
			]
		];

		SwitchButtonTexts.Add(SwId, BtnText);
		SwitchDeltaTexts.Add(SwId, DeltaText);
	}

	// Named 24-technique catalog toggle
	Root->AddSlot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 2.0f)
	[
		SNew(SButton).OnClicked_UObject(this, &UWEVORARenderDebugWidget::OnToggleCatalogClicked)
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("見た目12 + 軽量化12 テクニック一覧 表示/非表示"))).Font(DebugFont(9, true))
		]
	];

	Root->AddSlot().FillHeight(1.0f)
	[
		SNew(SScrollBox)
		+ SScrollBox::Slot()
		[
			SAssignNew(CatalogContainer, SVerticalBox)
		]
	];

	if (Sub)
	{
		CatalogContainer->AddSlot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 2.0f)
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("[見た目 12テクニック]"))).Font(DebugFont(9, true)).ColorAndOpacity(FLinearColor(1.0f, 0.8f, 0.45f))
		];
		for (const FWEVORARenderTechniqueEntry& Entry : Sub->GetLookTechniques())
		{
			const FString Line = FString::Printf(TEXT("• %s [%s] %s"), *Entry.Name, *Entry.BaselineStatus, *Entry.Note);
			CatalogContainer->AddSlot().AutoHeight().Padding(4.0f, 0.5f)
			[
				SNew(STextBlock).Text(FText::FromString(Line)).Font(DebugFont(8)).ColorAndOpacity(FLinearColor(0.9f, 0.9f, 0.9f))
			];
		}

		CatalogContainer->AddSlot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 2.0f)
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("[軽量化 12テクニック]"))).Font(DebugFont(9, true)).ColorAndOpacity(FLinearColor(0.45f, 0.95f, 0.7f))
		];
		for (const FWEVORARenderTechniqueEntry& Entry : Sub->GetOptTechniques())
		{
			const FString Line = FString::Printf(TEXT("• %s [%s] %s"), *Entry.Name, *Entry.BaselineStatus, *Entry.Note);
			CatalogContainer->AddSlot().AutoHeight().Padding(4.0f, 0.5f)
			[
				SNew(STextBlock).Text(FText::FromString(Line)).Font(DebugFont(8)).ColorAndOpacity(FLinearColor(0.9f, 0.9f, 0.9f))
			];
		}
		CatalogContainer->SetVisibility(bShowCatalog ? EVisibility::Visible : EVisibility::Collapsed);
	}

	return SNew(SBox)
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(FMargin(16.0f))
		[
			SNew(SBox)
			.WidthOverride(430.0f)
			.MaxDesiredHeight(680.0f)
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(0.03f, 0.04f, 0.06f, 0.88f))
				.Padding(FMargin(12.0f))
				[
					Root
				]
			]
		];
}

void UWEVORARenderDebugWidget::RefreshUI()
{
	UWEVORARenderDebugSubsystem* Sub = GetDebugSubsystem();
	if (!Sub)
	{
		return;
	}

	if (HeaderStatsText.IsValid())
	{
		const int32 DrawCalls = Sub->GetCurrentDrawCalls();
		const int32 ActiveNiagara = Sub->CountActiveNiagaraComponents(GetWorld());
		const FString StatsStr = FString::Printf(
			TEXT("FPS: %.1f (%.2f ms) | Base: %.1f | Δ: %+.1f | DC: %d | Niagara: %d"),
			Sub->GetSmoothedFps(),
			Sub->GetSmoothedFrameMs(),
			Sub->GetBaselineFps(),
			Sub->GetCurrentFpsDelta(),
			DrawCalls,
			ActiveNiagara);
		HeaderStatsText->SetText(FText::FromString(StatsStr));
		HeaderStatsText->SetColorAndOpacity(DeltaColor(Sub->GetCurrentFpsDelta()));
	}

	if (PresetStatusText.IsValid())
	{
		PresetStatusText->SetText(FText::FromString(FString::Printf(
			TEXT("Active Preset: %s (Snapshot CVars: %d)"),
			*Sub->GetActivePresetLabel(), Sub->GetSnapshotCount())));
	}

	if (NiagaraStatusText.IsValid())
	{
		NiagaraStatusText->SetText(FText::FromString(FString::Printf(TEXT("Current: Q%d"), Sub->GetNiagaraQualityLevel())));
	}

	for (const FWEVORARenderSwitchConfig& Cfg : Sub->GetSwitches())
	{
		if (TSharedPtr<STextBlock>* BtnPtr = SwitchButtonTexts.Find(Cfg.SwitchId))
		{
			if (BtnPtr->IsValid())
			{
				const bool bOn = Sub->IsSwitchEnabled(Cfg.SwitchId);
				(*BtnPtr)->SetText(FText::FromString(bOn ? TEXT("ON") : TEXT("OFF")));
				(*BtnPtr)->SetColorAndOpacity(bOn ? FLinearColor(0.35f, 1.0f, 0.45f) : FLinearColor(1.0f, 0.45f, 0.35f));
			}
		}
		if (TSharedPtr<STextBlock>* DeltaPtr = SwitchDeltaTexts.Find(Cfg.SwitchId))
		{
			if (DeltaPtr->IsValid())
			{
				if (Cfg.bHasDeltaSample)
				{
					(*DeltaPtr)->SetText(FText::FromString(FString::Printf(TEXT("Δ %+.1f fps"), Cfg.LastFpsDelta)));
					(*DeltaPtr)->SetColorAndOpacity(DeltaColor(Cfg.LastFpsDelta));
				}
				else
				{
					(*DeltaPtr)->SetText(FText::FromString(TEXT("Δ --")));
					(*DeltaPtr)->SetColorAndOpacity(FLinearColor(0.7f, 0.7f, 0.7f));
				}
			}
		}
	}
}

FReply UWEVORARenderDebugWidget::OnSwitchClicked(EWEVORARenderSwitch SwitchId)
{
	if (UWEVORARenderDebugSubsystem* Sub = GetDebugSubsystem())
	{
		Sub->ToggleSwitch(SwitchId);
		RefreshUI();
	}
	return FReply::Handled();
}

FReply UWEVORARenderDebugWidget::OnPresetClicked(EWEVORARenderQualityPreset Preset)
{
	if (UWEVORARenderDebugSubsystem* Sub = GetDebugSubsystem())
	{
		Sub->ApplyPreset(Preset);
		RefreshUI();
	}
	return FReply::Handled();
}

FReply UWEVORARenderDebugWidget::OnRestoreClicked()
{
	if (UWEVORARenderDebugSubsystem* Sub = GetDebugSubsystem())
	{
		Sub->RestoreAllDefaults();
		RefreshUI();
	}
	return FReply::Handled();
}

FReply UWEVORARenderDebugWidget::OnNiagaraQualityClicked(int32 QualityLevel)
{
	if (UWEVORARenderDebugSubsystem* Sub = GetDebugSubsystem())
	{
		Sub->SetNiagaraQualityLevel(QualityLevel);
		RefreshUI();
	}
	return FReply::Handled();
}

FReply UWEVORARenderDebugWidget::OnToggleCatalogClicked()
{
	bShowCatalog = !bShowCatalog;
	if (CatalogContainer.IsValid())
	{
		CatalogContainer->SetVisibility(bShowCatalog ? EVisibility::Visible : EVisibility::Collapsed);
	}
	return FReply::Handled();
}
