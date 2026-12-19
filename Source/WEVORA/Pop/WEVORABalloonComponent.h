#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Spell/WEVORASpellTypes.h"
#include "WEVORABalloonComponent.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UENUM(BlueprintType)
enum class EWEVORABalloonSize : uint8 { Small, Large };

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FWEVORABalloonPopped);

/**
 * POP! mode: the balloon a small mage holds in one hand. It is the only thing that decides a match.
 *  - Buoyancy: weakens gravity while the balloon is intact (bigger = stronger lift, but a bigger target).
 *  - Durability: Fire pops it, Wind only sways it (and shoves the body), Lightning is insulated.
 * Body hits are routed here from UWEVORASpellReactionComponent / AWEVORAEnemyProjectile; the body itself never loses HP.
 */
UCLASS(ClassGroup=(WEVORA), meta=(BlueprintSpawnableComponent))
class WEVORA_API UWEVORABalloonComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UWEVORABalloonComponent();
	UPROPERTY(BlueprintAssignable, Category="Balloon")
	FWEVORABalloonPopped OnPopped;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Balloon")
	EWEVORABalloonSize Size = EWEVORABalloonSize::Large;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Balloon")
	float Durability = 100.0f;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Balloon")
	float MaxDurability = 100.0f;
	/** Share of gravity cancelled while intact (0.45 = effective gravity is 55%). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Balloon")
	float Buoyancy = 0.45f;
	/** Hit radius and visual radius, cm. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Balloon")
	float Radius = 80.0f;
	/** Durability lost per 1.0 Fire power. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Balloon|Reaction", meta=(ClampMin="0"))
	float FireDamage = 25.0f;
	/** Fraction of the Fire damage that Lightning deals to the balloon (insulation). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Balloon|Reaction", meta=(ClampMin="0", ClampMax="1"))
	float LightningInsulation = 0.05f;
	/** cm of sway added per Wind power. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Balloon|Reaction", meta=(ClampMin="0"))
	float WindSway = 90.0f;
	/** Body knockback (cm/s) that replaces HP damage while a balloon is held. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Balloon|Reaction", meta=(ClampMin="0"))
	float BodyStagger = 350.0f;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Balloon")
	TObjectPtr<USphereComponent> Collider;

	/** Size presets: Small = low lift, small target. Large = strong lift, big target. Durability is equal on purpose. */
	UFUNCTION(BlueprintCallable, Category="Balloon")
	void SetSize(EWEVORABalloonSize NewSize);
	UFUNCTION(BlueprintPure, Category="Balloon")
	bool IsPopped() const { return Durability <= 0.0f; }
	UFUNCTION(BlueprintPure, Category="Balloon")
	float GetDurabilityRatio() const { return FMath::Clamp(Durability / FMath::Max(1.0f, MaxDurability), 0.0f, 1.0f); }
	/** True when the swept hit touched the balloon, not the body. */
	bool IsBalloonHit(const FHitResult& Hit) const;
	/** Applies a spell by the element table. Returns whether the balloon reacted. */
	bool ReceiveSpell(const FWEVORASpellData& Spell);
	/** Direct, element-less damage (enemy bolts). Returns the durability actually lost. */
	float ApplyBalloonDamage(float Amount);
	/** Durability a spell of this element/power takes from the balloon. Wind is 0: it never pops directly. */
	float DamageFor(EWEVORASpellElement Element, float Power) const;
	/** Upward acceleration (cm/s^2) that cancels a share of gravity. GravityAcceleration is the already-scaled downward value. */
	static float LiftAcceleration(float GravityAcceleration, float InBuoyancy);
	/** Visual and body-reaction setup; separate from BeginPlay so tests can drive it without a world tick. */
	void ConfigureBodyReactions();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Visual;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> StringMesh;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Tint;
	FVector Sway = FVector::ZeroVector;
	FVector SwayVelocity = FVector::ZeroVector;
	float FallSpeed = 0.0f;
	float Time = 0.0f;
	FVector BaseOffset = FVector::ZeroVector;
	void BuildVisual();
	void UpdateVisual();
};
