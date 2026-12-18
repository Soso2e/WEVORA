#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WEVORASpecialComponent.generated.h"

class AWEVORACharacter;
class AWEVORAEnemy;

enum class EWEVORABindResult : uint8
{
	Unavailable, Ready, Success, Cooldown, NoTarget, OutOfRange, Blocked, Immune, AlreadyBound
};

struct FWEVORABindPreview
{
	TWeakObjectPtr<AWEVORAEnemy> Target;
	EWEVORABindResult Result = EWEVORABindResult::Unavailable;
};

/** Solo-only, instant support action. Never changes the prepared spell or Mana. */
UCLASS(ClassGroup=(WEVORA), meta=(BlueprintSpawnableComponent))
class WEVORA_API UWEVORASpecialComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UWEVORASpecialComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Special|Bind", meta=(ClampMin="0.01", Units="s"))
	float Duration = 2.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Special|Bind", meta=(ClampMin="0.01", Units="s"))
	float Cooldown = 8.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Special|Bind", meta=(ClampMin="1", Units="cm"))
	float MaxRange = 2500.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Special|Bind", meta=(ClampMin="0.01", ClampMax="89", Units="deg"))
	float TargetHalfAngle = 4.0f;

	/** F press only. No queued/repeated activation or coupling to LMB. */
	void ActivateBind();
	/** HUD may reuse the scan within one frame/view; ActivateBind passes false. */
	FWEVORABindPreview GetTargetPreview(bool bAllowFrameCache = true) const;
	/** Shared query; the input path always obtains a fresh controller view. */
	FWEVORABindPreview ResolveTarget(const FVector& ViewLocation, const FVector& ViewForward) const;
	bool CanUseSpecial() const;
	float GetCooldownRemaining() const;
	float GetCooldownProgress() const;
	EWEVORABindResult GetRecentResult() const;
	static FString Describe(EWEVORABindResult Result);

	/** Clear active effect/feedback, preserving cooldown across wave transitions. */
	void CancelActiveBind();
	/** New life, retry, full practice reset, or unpossess. */
	UFUNCTION()
	void ResetSpecial();
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
	bool HasValidSettings() const;
	double NextUseTime = 0.0;
	double LastUseDuration = 0.0;
	double FeedbackUntil = 0.0;
	EWEVORABindResult LastResult = EWEVORABindResult::Unavailable;
	TWeakObjectPtr<AWEVORAEnemy> ActiveTarget;
	void SetFeedback(EWEVORABindResult Result);
	mutable FWEVORABindPreview CachedPreview;
	mutable uint64 CachedPreviewFrame = MAX_uint64;
	mutable FVector CachedViewLocation = FVector::ZeroVector;
	mutable FVector CachedViewForward = FVector::ZeroVector;
};
