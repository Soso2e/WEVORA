#include "Spell/WEVORASpecialComponent.h"
#include "WEVORACharacter.h"
#include "AI/WEVORAEnemy.h"
#include "AI/WEVORAHealthComponent.h"
#include "AI/WEVORAEnemyProjectile.h"
#include "Spell/WEVORASpellDelivery.h"
#include "Spell/WEVORASpellWeavingComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

UWEVORASpecialComponent::UWEVORASpecialComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UWEVORASpecialComponent::BeginPlay()
{
	Super::BeginPlay();
	if (AWEVORACharacter* Pilot = Cast<AWEVORACharacter>(GetOwner()))
	{
		Pilot->HealthComponent->OnDeath.AddUniqueDynamic(this, &ThisClass::ResetSpecial);
		Pilot->HealthComponent->OnReset.AddUniqueDynamic(this, &ThisClass::ResetSpecial);
	}
}

void UWEVORASpecialComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ResetSpecial();
	if (AWEVORACharacter* Pilot = Cast<AWEVORACharacter>(GetOwner()))
	{
		Pilot->HealthComponent->OnDeath.RemoveDynamic(this, &ThisClass::ResetSpecial);
		Pilot->HealthComponent->OnReset.RemoveDynamic(this, &ThisClass::ResetSpecial);
	}
	Super::EndPlay(EndPlayReason);
}

bool UWEVORASpecialComponent::HasValidSettings() const
{
	return FMath::IsFinite(Duration) && Duration > 0.0f
		&& FMath::IsFinite(Cooldown) && Cooldown > 0.0f && Cooldown >= Duration
		&& FMath::IsFinite(MaxRange) && MaxRange > 0.0f
		&& FMath::IsFinite(TargetHalfAngle) && TargetHalfAngle > 0.0f && TargetHalfAngle < 90.0f;
}

bool UWEVORASpecialComponent::CanUseSpecial() const
{
	const AWEVORACharacter* Pilot = Cast<AWEVORACharacter>(GetOwner());
	return IsValid(Pilot) && GetWorld() && Pilot->GetNetMode() == NM_Standalone
		&& Pilot->HasAuthority() && Pilot->IsLocallyControlled()
		&& Cast<APlayerController>(Pilot->GetController())
		&& Pilot->HealthComponent && Pilot->HealthComponent->IsAlive()
		&& Pilot->SpellWeavingComponent && Pilot->SpellWeavingComponent->bCombatInputEnabled
		&& !Pilot->AreRunControlsSuspended() && HasValidSettings();
}

float UWEVORASpecialComponent::GetCooldownRemaining() const
{
	return GetWorld() ? static_cast<float>(FMath::Max(0.0, NextUseTime - GetWorld()->GetTimeSeconds())) : 0.0f;
}

float UWEVORASpecialComponent::GetCooldownProgress() const
{
	return LastUseDuration > 0.0 ? 1.0f - FMath::Clamp(GetCooldownRemaining() / static_cast<float>(LastUseDuration), 0.0f, 1.0f) : 1.0f;
}

FWEVORABindPreview UWEVORASpecialComponent::ResolveTarget(const FVector& ViewLocation, const FVector& ViewForward) const
{
	FWEVORABindPreview Preview;
	const AWEVORACharacter* Pilot = Cast<AWEVORACharacter>(GetOwner());
	UWorld* World = GetWorld();
	if (!Pilot || !World || !HasValidSettings() || ViewLocation.ContainsNaN() || ViewForward.ContainsNaN()
		|| ViewForward.IsNearlyZero()) { return Preview; }
	const FVector Origin = Pilot->GetPawnViewLocation();
	if (Origin.ContainsNaN()) { return Preview; }
	const FVector Forward = ViewForward.GetSafeNormal();
	const double MinimumDot = FMath::Cos(FMath::DegreesToRadians(static_cast<double>(TargetHalfAngle)));
	FCollisionQueryParams Query(SCENE_QUERY_STAT(SpecialBindSight), false, Pilot);
	for (TActorIterator<AWEVORASpellDelivery> It(World); It; ++It) { Query.AddIgnoredActor(*It); }
	for (TActorIterator<AWEVORAEnemyProjectile> It(World); It; ++It) { Query.AddIgnoredActor(*It); }

	bool bOutsideRange = false, bBlocked = false;
	double BestDot = -1.0, BestDistance = TNumericLimits<double>::Max();
	AWEVORAEnemy* Best = nullptr;
	for (TActorIterator<AWEVORAEnemy> It(World); It; ++It)
	{
		AWEVORAEnemy* Enemy = *It;
		if (!IsValid(Enemy) || Enemy->IsActorBeingDestroyed() || Enemy->IsHidden() || !Enemy->GetActorEnableCollision()
			|| !Enemy->HealthComponent || !Enemy->HealthComponent->IsAlive()) { continue; }
		const FVector Position = Enemy->GetActorLocation();
		const FVector Offset = Position - ViewLocation;
		if (Offset.IsNearlyZero() || Offset.ContainsNaN()) { continue; }
		const double Dot = FVector::DotProduct(Offset.GetSafeNormal(), Forward);
		// Must also be in front of the player, not just the trailing third-person camera.
		if (Dot < MinimumDot || FVector::DotProduct(Position - Origin, Forward) <= 0.0) { continue; }
		const double Distance = FVector::DistSquared(Origin, Position);
		if (Distance > FMath::Square(static_cast<double>(MaxRange))) { bOutsideRange = true; continue; }
		FHitResult Hit;
		// Visibility blocks only on solid geometry; overlap-only triggers/jump pads don't occlude.
		if ((World->LineTraceSingleByChannel(Hit, ViewLocation, Position, ECC_Visibility, Query) && Hit.GetActor() != Enemy)
			|| (World->LineTraceSingleByChannel(Hit, Origin, Position, ECC_Visibility, Query) && Hit.GetActor() != Enemy))
		{
			bBlocked = true;
			continue;
		}

		if (!Best || Dot > BestDot || (Dot == BestDot && (Distance < BestDistance
			|| (Distance == BestDistance && Enemy->GetUniqueID() < Best->GetUniqueID()))))
		{
			Best = Enemy;
			BestDot = Dot;
			BestDistance = Distance;
		}
	}
	Preview.Target = Best;
	// An immune target in front must be reported, not silently replaced by a different enemy.
	Preview.Result = Best ? (Best->bBindImmune ? EWEVORABindResult::Immune :
		Best->IsMovementBound() ? EWEVORABindResult::AlreadyBound : EWEVORABindResult::Ready)
		: bBlocked ? EWEVORABindResult::Blocked
		: bOutsideRange ? EWEVORABindResult::OutOfRange : EWEVORABindResult::NoTarget;
	return Preview;
}

FWEVORABindPreview UWEVORASpecialComponent::GetTargetPreview(bool bAllowFrameCache) const
{
	if (!CanUseSpecial()) { return {}; }
	if (GetCooldownRemaining() > 0.0f)
	{
		FWEVORABindPreview Preview;
		Preview.Result = EWEVORABindResult::Cooldown;
		return Preview;
	}
	const AWEVORACharacter* Pilot = CastChecked<AWEVORACharacter>(GetOwner());
	const APlayerController* PC = CastChecked<APlayerController>(Pilot->GetController());
	FVector ViewLocation;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const FVector ViewForward = ViewRotation.Vector();
	// Only the target scan is cached (HUD paints repeatedly per frame); cooldown/usability above are always live.
	if (bAllowFrameCache && CachedPreviewFrame == GFrameCounter
		&& CachedViewLocation.Equals(ViewLocation, 0.0) && CachedViewForward.Equals(ViewForward, 0.0))
	{
		return CachedPreview;
	}
	CachedPreview = ResolveTarget(ViewLocation, ViewForward);
	CachedPreviewFrame = GFrameCounter;
	CachedViewLocation = ViewLocation;
	CachedViewForward = ViewForward;
	return CachedPreview;
}

void UWEVORASpecialComponent::ActivateBind()
{
	const FWEVORABindPreview Preview = GetTargetPreview(false); // F press always re-resolves
	if (Preview.Result != EWEVORABindResult::Ready)
	{
		SetFeedback(Preview.Result);
		return;
	}
	AWEVORAEnemy* Target = Preview.Target.Get();
	if (!IsValid(Target) || !Target->TryBindMovement(GetOwner(), Duration))
	{
		SetFeedback(IsValid(Target) && Target->bBindImmune ? EWEVORABindResult::Immune : EWEVORABindResult::Unavailable);
		return;
	}
	ActiveTarget = Target;
	LastUseDuration = Cooldown;
	NextUseTime = GetWorld()->GetTimeSeconds() + static_cast<double>(Cooldown);
	SetFeedback(EWEVORABindResult::Success);
}

void UWEVORASpecialComponent::SetFeedback(EWEVORABindResult Result)
{
	LastResult = Result;
	FeedbackUntil = GetWorld() ? GetWorld()->GetTimeSeconds() + 0.75 : 0.0;
}

EWEVORABindResult UWEVORASpecialComponent::GetRecentResult() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < FeedbackUntil ? LastResult : EWEVORABindResult::Unavailable;
}

void UWEVORASpecialComponent::CancelActiveBind()
{
	if (AWEVORAEnemy* Enemy = ActiveTarget.Get()) { Enemy->ReleaseBindMovement(GetOwner()); }
	ActiveTarget.Reset();
	FeedbackUntil = 0.0;
	LastResult = EWEVORABindResult::Unavailable;
}

void UWEVORASpecialComponent::ResetSpecial()
{
	CancelActiveBind();
	NextUseTime = LastUseDuration = 0.0;
}

FString UWEVORASpecialComponent::Describe(EWEVORABindResult Result)
{
	switch (Result)
	{
	case EWEVORABindResult::Ready: return TEXT("READY");
	case EWEVORABindResult::Success: return TEXT("BOUND");
	case EWEVORABindResult::Cooldown: return TEXT("COOLDOWN");
	case EWEVORABindResult::NoTarget: return TEXT("NO TARGET");
	case EWEVORABindResult::OutOfRange: return TEXT("OUT OF RANGE");
	case EWEVORABindResult::Blocked: return TEXT("BLOCKED");
	case EWEVORABindResult::Immune: return TEXT("IMMUNE");
	case EWEVORABindResult::AlreadyBound: return TEXT("ALREADY BOUND");
	default: return TEXT("UNAVAILABLE");
	}
}
