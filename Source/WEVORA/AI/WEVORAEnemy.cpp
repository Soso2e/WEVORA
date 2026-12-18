#include "AI/WEVORAEnemy.h"
#include "Engine/StaticMesh.h"
#include "AI/WEVORAEnemyProjectile.h"
#include "AI/WEVORAHealthComponent.h"
#include "Spell/WEVORASpellReactionComponent.h"
#include "AIController.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "EngineUtils.h"

AWEVORAEnemy::AWEVORAEnemy()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	SetRootComponent(Collision);
	Collision->InitSphereRadius(45.0f);
	Collision->SetCollisionProfileName(TEXT("Pawn"));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Collision);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetRelativeScale3D(FVector(0.9f));
	Muzzle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Muzzle"));
	Muzzle->SetupAttachment(Collision);
	Muzzle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Muzzle->SetRelativeLocation(FVector(60.0f, 0.0f, 0.0f));
	Muzzle->SetRelativeScale3D(FVector(0.25f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (Sphere.Succeeded()) { Body->SetStaticMesh(Sphere.Object); Muzzle->SetStaticMesh(Sphere.Object); }
	Movement = CreateDefaultSubobject<UFloatingPawnMovement>(TEXT("Movement"));
	Movement->SetUpdatedComponent(Collision);
	Movement->MaxSpeed = MoveSpeed;
	Movement->Acceleration = 1600.0f;
	Movement->Deceleration = 2400.0f;
	HealthComponent = CreateDefaultSubobject<UWEVORAHealthComponent>(TEXT("HealthComponent"));
	HealthComponent->bDestroyOwnerOnDeath = true;
	SpellReactionComponent = CreateDefaultSubobject<UWEVORASpellReactionComponent>(TEXT("SpellReactionComponent"));
	BurningLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BurningLight"));
	BurningLight->SetupAttachment(Collision);
	BurningLight->SetLightColor(FLinearColor(1.0f, 0.2f, 0.02f));
	BurningLight->SetIntensity(1800.0f);
	BurningLight->SetAttenuationRadius(200.0f);
	BurningLight->SetCastShadows(false);
	BurningLight->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Glow(TEXT("/Game/LevelPrototyping/Interactable/JumpPad/Assets/Materials/M_SimpleGlow.M_SimpleGlow"));
	for (int32 Index = 0; Index < 6; ++Index)
	{
		UStaticMeshComponent* Flame = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("BurningFlame%d"), Index));
		Flame->SetupAttachment(Collision);
		Flame->SetAbsolute(false, true, false);
		Flame->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Flame->SetCastShadow(false);
		Flame->SetVisibility(false);
		if (Cone.Succeeded()) { Flame->SetStaticMesh(Cone.Object); }
		if (Glow.Succeeded()) { Flame->SetMaterial(0, Glow.Object); }
		BurningFlames.Add(Flame);
	}
	// Runtime-only gold markers: distinct from Fire/Wind and boss telegraphs.
	BindLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BindLight"));
	BindLight->SetupAttachment(Collision);
	BindLight->SetLightColor(FLinearColor(1.0f, 0.78f, 0.32f));
	BindLight->SetAttenuationRadius(240.0f);
	BindLight->SetCastShadows(false);
	BindLight->SetVisibility(false);
	for (int32 Index = 0; Index < 6; ++Index)
	{
		UStaticMeshComponent* Marker = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("BindMarker%d"), Index));
		Marker->SetupAttachment(Collision);
		Marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Marker->SetCastShadow(false);
		Marker->SetVisibility(false);
		const float Angle = Index * PI / 3.0f;
		Marker->SetRelativeLocation(FVector(FMath::Cos(Angle) * 70, FMath::Sin(Angle) * 70, 0));
		Marker->SetRelativeScale3D(FVector(0.13f));
		if (Sphere.Succeeded()) { Marker->SetStaticMesh(Sphere.Object); }
		if (Glow.Succeeded()) { Marker->SetMaterial(0, Glow.Object); }
		BindMarkers.Add(Marker);
	}
	ProjectileClass = AWEVORAEnemyProjectile::StaticClass();
}

void AWEVORAEnemy::BeginPlay()
{
	Super::BeginPlay();
	HealthComponent->OnDeath.AddUniqueDynamic(this, &ThisClass::ClearMovementBind);
	HealthComponent->OnReset.AddUniqueDynamic(this, &ThisClass::ClearMovementBind);
	if (GetNetMode() == NM_DedicatedServer) { return; }
	// Reuse the project's glow material; no new shader or Niagara assets are required.
	if (!BurningFlames.IsEmpty())
	{
		UMaterialInstanceDynamic* Glow = BurningFlames[0]->CreateDynamicMaterialInstance(0);
		if (Glow)
		{
			TArray<FMaterialParameterInfo> Parameters;
			TArray<FGuid> IDs;
			Glow->GetAllVectorParameterInfo(Parameters, IDs);
			for (const FMaterialParameterInfo& Parameter : Parameters)
			{
				Glow->SetVectorParameterValue(Parameter.Name, FLinearColor(3.0f, 0.35f, 0.01f));
			}
			for (UStaticMeshComponent* Flame : BurningFlames) { Flame->SetMaterial(0, Glow); }
		}
	}
	if (!BindMarkers.IsEmpty())
	{
		if (UMaterialInstanceDynamic* Material = BindMarkers[0]->CreateDynamicMaterialInstance(0))
		{
			TArray<FMaterialParameterInfo> Parameters;
			TArray<FGuid> IDs;
			Material->GetAllVectorParameterInfo(Parameters, IDs);
			for (const FMaterialParameterInfo& Parameter : Parameters)
			{
				Material->SetVectorParameterValue(Parameter.Name, FLinearColor(2.5f, 1.8f, 0.5f));
			}
			for (UStaticMeshComponent* Marker : BindMarkers) { Marker->SetMaterial(0, Material); }
		}
	}
	UpdateBurningVisual();
}

void AWEVORAEnemy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	HealthComponent->OnDeath.RemoveDynamic(this, &ThisClass::ClearMovementBind);
	HealthComponent->OnReset.RemoveDynamic(this, &ThisClass::ClearMovementBind);
	ClearMovementBind();
	Super::EndPlay(EndPlayReason);
}

float AWEVORAEnemy::GetBindRemaining() const
{
	return GetWorld() && BindSource.IsValid() && HealthComponent->IsAlive()
		? static_cast<float>(FMath::Max(0.0, BindUntil - GetWorld()->GetTimeSeconds())) : 0.0f;
}

bool AWEVORAEnemy::IsMovementBound() const
{
	return GetBindRemaining() > 0.0f;
}

float AWEVORAEnemy::GetUnboundMovementDelta(float DeltaSeconds) const
{
	if (IsMovementBound()) { return 0.0f; }
	return GetWorld() && BindUntil > 0.0 && BindSource.IsValid()
		? static_cast<float>(FMath::Clamp(GetWorld()->GetTimeSeconds() - BindUntil, 0.0, static_cast<double>(DeltaSeconds)))
		: DeltaSeconds;
}

bool AWEVORAEnemy::TryBindMovement(AActor* Source, float Seconds)
{
	if (!HasAuthority() || !GetWorld() || !IsValid(Source) || Source->GetWorld() != GetWorld()
		|| Source == this || bBindImmune || !HealthComponent->IsAlive() || IsHidden()
		|| !GetActorEnableCollision() || IsMovementBound() || !FMath::IsFinite(Seconds) || Seconds <= 0.0f) { return false; }
	BindSource = Source;
	BindStarted = GetWorld()->GetTimeSeconds();
	BindUntil = BindStarted + static_cast<double>(Seconds);
	Movement->MaxSpeed = 0.0f;
	StopSelfMovement();
	UpdateBindVisual();
	return true;
}

void AWEVORAEnemy::ReleaseBindMovement(const AActor* Source)
{
	if (BindSource.Get() == Source) { ClearMovementBind(); }
}

void AWEVORAEnemy::ClearMovementBind()
{
	if (BindUntil > 0.0) { Movement->MaxSpeed = FMath::Max(0.0f, MoveSpeed); }
	BindSource.Reset();
	BindUntil = BindStarted = 0.0;
	UpdateBindVisual();
}

void AWEVORAEnemy::StopSelfMovement()
{
	Movement->StopMovementImmediately();
	ConsumeMovementInputVector();
}

void AWEVORAEnemy::UpdateBindVisual()
{
	const bool bActive = GetNetMode() != NM_DedicatedServer && IsMovementBound();
	BindLight->SetVisibility(bActive);
	for (UStaticMeshComponent* Marker : BindMarkers) { Marker->SetVisibility(bActive); }
	if (bActive)
	{
		const float Flash = 1.0f - FMath::Clamp(static_cast<float>(GetWorld()->GetTimeSeconds() - BindStarted) / 0.18f, 0.0f, 1.0f);
		BindLight->SetIntensity(850.0f + 2000.0f * Flash);
	}
}

void AWEVORAEnemy::UpdateBurningVisual()
{
	const bool bBurning = GetNetMode() != NM_DedicatedServer && bShowBurningEffect
		&& HealthComponent->IsAlive() && SpellReactionComponent->HasState(EWEVORASpellTargetState::Burning);
	BurningLight->SetVisibility(bBurning);
	const float Time = GetWorld()->GetTimeSeconds();
	for (int32 Index = 0; Index < BurningFlames.Num(); ++Index)
	{
		UStaticMeshComponent* Flame = BurningFlames[Index];
		Flame->SetVisibility(bBurning);
		if (!bBurning) { continue; }
		const float Phase = FMath::Frac(Time * 1.3f + Index / 6.0f);
		const float Angle = Index * PI / 3.0f + Time * 0.3f;
		const float Pulse = 0.8f + 0.2f * FMath::Sin(Time * 17.0f + Index * 2.0f);
		Flame->SetWorldLocation(GetActorLocation() + FVector(FMath::Cos(Angle) * 32.0f, FMath::Sin(Angle) * 32.0f, -20.0f + Phase * 85.0f));
		Flame->SetRelativeScale3D(FVector(0.16f * (1.0f - Phase) * Pulse, 0.16f * (1.0f - Phase) * Pulse, 0.45f * Pulse));
	}
	if (bBurning) { BurningLight->SetIntensity(1800.0f + 400.0f * FMath::Sin(Time * 19.0f)); }
}

bool AWEVORAEnemy::IsValidTarget(const APawn* Candidate) const
{
	if (!IsValid(Candidate) || Candidate == this || !Candidate->IsPlayerControlled()) { return false; }
	const UWEVORAHealthComponent* Health = Candidate->FindComponentByClass<UWEVORAHealthComponent>();
	return (!Health || Health->IsAlive()) && FVector::DistSquared(GetActorLocation(), Candidate->GetActorLocation())
		<= FMath::Square(FMath::Max(0.0f, DetectionRange));
}

bool AWEVORAEnemy::CanSeeTarget() const
{
	if (!IsValidTarget(Target)) { return false; }
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(EnemySight), false, this);
	const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation(),
		Target->GetActorLocation(), ECC_Visibility, Query);
	return !bBlocked || Hit.GetActor() == Target;
}

void AWEVORAEnemy::SetWindupVisual(bool bActive)
{
	bWindingUp = bActive;
	Muzzle->SetRelativeScale3D(FVector(bActive ? 0.5f : 0.25f));
}

void AWEVORAEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateBurningVisual();
	UpdateBindVisual();
	if (!HasAuthority() || !HealthComponent->IsAlive()) { return; }
	// Yield steering and attacks to swept reaction displacement; resume normal AI afterward.
	if (SpellReactionComponent->IsDisplaced())
	{
		Movement->StopMovementImmediately();
		ConsumeMovementInputVector();
		SetWindupVisual(false);
		return;
	}
	const bool bBound = IsMovementBound();
	Movement->MaxSpeed = bBound ? 0.0f : FMath::Max(0.0f, MoveSpeed);
	if (bBound) { StopSelfMovement(); }
	if (GetRecoveryRemaining() > 0) { Movement->StopMovementImmediately(); ConsumeMovementInputVector(); return; }
	if (!IsValidTarget(Target) || !CanSeeTarget())
	{
		Target = nullptr;
		SetWindupVisual(false);
		float Nearest = TNumericLimits<float>::Max();
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			APawn* Candidate = It->Get() ? It->Get()->GetPawn() : nullptr;
			if (!IsValidTarget(Candidate)) { continue; }
			const float Distance = FVector::DistSquared(GetActorLocation(), Candidate->GetActorLocation());
			if (Distance >= Nearest) { continue; }
			APawn* PreviousTarget = Target;
			Target = Candidate;
			if (CanSeeTarget()) { Nearest = Distance; }
			else { Target = PreviousTarget; }
		}
	}
	if (!Target) { Movement->StopMovementImmediately(); return; }
	const FVector Offset = Target->GetActorLocation() - GetActorLocation();
	const float Distance = Offset.Size();
	SetActorRotation(Offset.Rotation());
	const float Now = GetWorld()->GetTimeSeconds();
	if (bWindingUp)
	{
		Movement->StopMovementImmediately();
		if (Distance > FMath::Max(0.0f, AttackRange)) { SetWindupVisual(false); }
		else if (Now >= FireTime) { Fire(); }
		return;
	}
	const float DesiredDistance = FMath::Min(FMath::Max(0.0f, PreferredDistance), FMath::Max(0.0f, AttackRange));
	if (!bBound && Distance > DesiredDistance + 50.0f) { AddMovementInput(Offset.GetSafeNormal()); }
	else { Movement->StopMovementImmediately(); }
	if (Distance <= FMath::Max(0.0f, AttackRange) && Now >= NextAttackTime && ProjectileClass)
	{
		SetWindupVisual(true);
		FireTime = Now + FMath::Max(0.0f, WindupTime);
		TelegraphTarget = Target->GetActorLocation();
		OnAttackStarted();
	}
}

void AWEVORAEnemy::Fire()
{
	SetWindupVisual(false);
	NextAttackTime = GetWorld()->GetTimeSeconds() + FMath::Max(0.1f, AttackInterval);
	RecoveryUntilTime = GetWorld()->GetTimeSeconds() + FMath::Max(0.0f, RecoveryTime);
	if (!IsValidTarget(Target) || !CanSeeTarget() || !ProjectileClass) { return; }
	int32 ActiveShots = 0;
	for (TActorIterator<AWEVORAEnemyProjectile> It(GetWorld()); It; ++It)
	{
		if (It->GetOwner() == this) { ++ActiveShots; }
	}
	if (ActiveShots >= FMath::Clamp(MaxActiveProjectiles,1,16)) { return; }
	// Start just outside the body. Check this short segment too, so a muzzle inside a wall cannot fire through it.
	const FVector Start = Muzzle->GetComponentLocation();
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(EnemyMuzzle), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation(), Start, ECC_Visibility, Query)) { return; }
	const FVector AimTarget = bLockWindupAim ? TelegraphTarget : Target->GetActorLocation();
	const FTransform ShotTransform((AimTarget - Start).Rotation(), Start);
	AWEVORAEnemyProjectile* Shot = GetWorld()->SpawnActorDeferred<AWEVORAEnemyProjectile>(
		ProjectileClass, ShotTransform, this, this, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
	if (Shot)
	{
		Shot->Damage = FMath::Max(0.0f, AttackDamage);
		Shot->CombatScope = GetOwner();
		Shot->Speed = FMath::Max(1.0f, ProjectileSpeed);
		UGameplayStatics::FinishSpawningActor(Shot, ShotTransform);
		OnAttackFired();
	}
}

void AWEVORAEnemy::ResetCombatState()
{
	ClearMovementBind();
	Target = nullptr;
	NextAttackTime = GetWorld()->GetTimeSeconds() + FMath::Max(0.1f, AttackInterval);
	FireTime = 0;
	RecoveryUntilTime = 0;
	SetWindupVisual(false);
	Movement->StopMovementImmediately();
	ConsumeMovementInputVector();
}

float AWEVORAEnemy::GetRecoveryRemaining() const
{
	return GetWorld() ? FMath::Max(0.0f, RecoveryUntilTime - GetWorld()->GetTimeSeconds()) : 0;
}
