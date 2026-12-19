#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Spell/WEVORASpellTypes.h"
#include "Spell/WEVORAWeaveStructure.h"
#include "WEVORASpellCastComponent.generated.h"

class UWEVORASpellWeavingComponent;
class AWEVORASpellProjectile;
class AWEVORASpellDelivery;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FWEVORAImpactResolved, const FWEVORASpellImpact&, Impact);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FWEVORALaunchResolved, const FWEVORASpellLaunch&, Launch);

/** Shared camera/muzzle solution used by both the reticle and actual casting. */
struct FWEVORAAimSolution
{
	FVector Target = FVector::ZeroVector;
	FVector Start = FVector::ZeroVector;
	FVector Direction = FVector::ForwardVector;
	FVector Obstruction = FVector::ZeroVector;
	bool bTargetIsDamageable = false;
	bool bBlocked = false;
	bool bMuzzleBlocked = false;
	bool bAssisted = false;
};

/** Bridges completed composition to runtime behaviour without changing the input state machine. */
UCLASS(ClassGroup=(WEVORA), meta=(BlueprintSpawnableComponent))
class WEVORA_API UWEVORASpellCastComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UPROPERTY(Transient, BlueprintReadOnly, Category="Solo") float RunRadiusMultiplier = 1;
	UWEVORASpellCastComponent();
	UPROPERTY(BlueprintAssignable, Category="Spell|Presentation")
	FWEVORAImpactResolved OnImpactResolved;
	UPROPERTY(BlueprintAssignable, Category="Spell|Presentation")
	FWEVORALaunchResolved OnLaunchResolved;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Spell|Presentation")
	FWEVORASpellImpact LastImpact;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Spell|Presentation")
	float LastImpactTime = -100;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Spell|Presentation")
	int32 CastCount = 0;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Spell|Presentation")
	int32 HitCount = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell|Limits", meta=(ClampMin="1", ClampMax="128"))
	int32 MaxActiveDeliveries = 48;
	void RecordImpact(const FWEVORASpellImpact& Impact);
	void ResetFeedback();
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell")
	TSubclassOf<AWEVORASpellProjectile> ProjectileClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell")
	TMap<EWEVORASpellElement, FWEVORASpellProjectileParameters> ElementParameters;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell", meta=(ClampMin="1"))
	float AimDistance = 10000.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell", meta=(ClampMin="0"))
	float SpellPower = 1.0f;
	/** Full normal-attack charge scales Fire damage/burning and Wind impulse. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell|Attack", meta=(ClampMin="1"))
	float MaxChargePowerMultiplier = 2.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell")
	TMap<EWEVORAGesture, FWEVORASpellShapeProfile> ShapeProfiles;
	/** Non-projectile deliveries require an explicit implementation. No silent fallback. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell")
	TMap<EWEVORASpellDelivery, TSubclassOf<AWEVORASpellDelivery>> DeliveryClasses;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell", meta=(ClampMin="0"))
	float SpawnDistance = 80.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell|Movement", meta=(ClampMin="0", ClampMax="1"))
	float HorizontalVelocityInheritance = 0.0f;
	/** Opt-in legacy drift. Accurate TPS aim leaves this disabled, including old Blueprint defaults. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell|Movement")
	bool bInheritShooterVelocity = false;
	bool GetAimSolution(float Radius, FWEVORAAimSolution& OutAim) const;
	/** Planar recoil in cm/s; Thrust uses the stronger setting. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell|Movement", meta=(ClampMin="0"))
	float RecoilSpeed = 80.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell|Movement", meta=(ClampMin="0"))
	float ThrustRecoilSpeed = 120.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell|Debug")
	bool bLogEvents = true;
	/** Single small resolution seam for future energy/modifier/situation rules. */
	UFUNCTION(BlueprintCallable, Category="Spell")
	bool ResolveSpell(const FWEVORASpellContext& Context, FWEVORASpellLaunch& OutLaunch) const;
	/** Same post-Blueprint snapshot for preview and execution, including charge and trial tuning. */
	UFUNCTION(BlueprintCallable, Category="Spell")
	bool ResolveCastLaunch(const FWEVORASpellContext& Context, FWEVORASpellLaunch& OutLaunch) const;
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
	UPROPERTY(Transient)
	TObjectPtr<UWEVORASpellWeavingComponent> Weaving;
	UFUNCTION()
	void HandleCast(const FWEVORASpellContext& Context);
	/** One projectile per strand, sharing a single aim solution. Strand power comes from the structure. */
	UFUNCTION()
	void HandleStructureCast(const FWEVORAWeaveStructure& Structure);
};
