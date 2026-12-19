#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Spell/WEVORASpellTypes.h"
#include "WEVORAReticleWidget.generated.h"

class UWEVORASpellWeavingComponent;

/** Asset-free, non-interactive local-player reticle. */
UCLASS()
class WEVORA_API UWEVORAReticleWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Reticle", meta=(ClampMin="8"))
	float TravelRadius = 52;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Reticle", meta=(ClampMin="8"))
	float PrecisionRadius = 28;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Enemy Status")
	bool bShowEnemyStatus = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell Trail")
	bool bShowGestureTrail = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell Trail", meta=(ClampMin="1"))
	float TrailInputScale = 12.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell Trail", meta=(ClampMin="0.05"))
	float TrailLifetime = 0.45f;
protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry,
		const FSlateRect& CullingRect, FSlateWindowElementList& Elements,
		int32 LayerId, const FWidgetStyle& Style, bool bParentEnabled) const override;
private:
	int32 DrawEnemyStatus(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer) const;
	/** POP! mode: both balloons' durability, the clock and the result. Draws nothing outside a match. */
	int32 DrawPopHUD(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer) const;
	int32 DrawPlaygroundHUD(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer) const;
	/** Spell Weaving 01: the structure being woven, and what the selected element would turn it into. */
	int32 DrawWeaveStructure(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer,
		const UWEVORASpellWeavingComponent& Weaving) const;
	float SmoothedFPS = 60;
	int32 SeenResetCount = -1;
	struct FTrailPoint { FVector2D Position; float Time; };
	TArray<FTrailPoint> Trail;
	FVector2D TrailCursor = FVector2D::ZeroVector;
	float TrailTime = 0.0f;
	EWEVORAWeavingState PreviousState = EWEVORAWeavingState::Idle;
	EWEVORASpellElement TrailElement = EWEVORASpellElement::Fire;
	TWeakObjectPtr<class UWEVORASpellWeavingComponent> TrailSource;
	FDelegateHandle SampleHandle;
	void UpdateTrailSource();
	void UnbindTrailSource();
	void RecordTrailSample(FVector2D Delta);
	UFUNCTION()
	void UpdateTrailState(EWEVORAWeavingState State, const FWEVORASpellContext& Context);
};
