#include "Pop/WEVORABalloonComponent.h"
#include "Spell/WEVORASpellReactionComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RotationMatrix.h"

UWEVORABalloonComponent::UWEVORABalloonComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetSize(EWEVORABalloonSize::Large);
}

void UWEVORABalloonComponent::SetSize(EWEVORABalloonSize NewSize)
{
	Size = NewSize;
	const bool bLarge = NewSize == EWEVORABalloonSize::Large;
	Radius = bLarge ? 85.0f : 55.0f;
	Buoyancy = bLarge ? 0.45f : 0.25f;
	MaxDurability = Durability = 100.0f;
	if (Collider)
	{
		Collider->SetSphereRadius(Radius);
		Collider->SetCollisionEnabled(ECollisionEnabled::QueryOnly); // Re-inflated after a pop.
	}
}

float UWEVORABalloonComponent::LiftAcceleration(float GravityAcceleration, float InBuoyancy)
{
	return FMath::Max(0.0f, GravityAcceleration) * FMath::Clamp(InBuoyancy, 0.0f, 0.95f);
}

float UWEVORABalloonComponent::DamageFor(EWEVORASpellElement Element, float Power) const
{
	if (!FMath::IsFinite(Power) || Power <= 0.0f) { return 0.0f; }
	switch (Element)
	{
	case EWEVORASpellElement::Fire: return FireDamage * Power;
	case EWEVORASpellElement::Lightning: return FireDamage * LightningInsulation * Power;
	default: return 0.0f; // Wind never pops a balloon directly.
	}
}

bool UWEVORABalloonComponent::IsBalloonHit(const FHitResult& Hit) const
{
	return Collider && Hit.GetComponent() == Collider;
}

float UWEVORABalloonComponent::ApplyBalloonDamage(float Amount)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || IsPopped() || !FMath::IsFinite(Amount) || Amount <= 0.0f) { return 0.0f; }
	const float Lost = FMath::Min(Durability, Amount);
	Durability -= Lost;
	if (IsPopped())
	{
		// A popped balloon must not keep swallowing shots meant for the body.
		if (Collider) { Collider->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
		OnPopped.Broadcast();
	}
	UpdateVisual();
	return Lost;
}

bool UWEVORABalloonComponent::ReceiveSpell(const FWEVORASpellData& Spell)
{
	if (IsPopped() || !FMath::IsFinite(Spell.Power) || Spell.Power <= 0.0f || Spell.Direction.ContainsNaN()) { return false; }
	if (Spell.Element == EWEVORASpellElement::Wind)
	{
		// Wind sways the balloon; the body is shoved by the owner's own Wind rule.
		const FVector Local = GetOwner()->GetActorTransform().InverseTransformVectorNoScale(Spell.Direction.GetSafeNormal());
		Sway = (Sway + Local * WindSway * Spell.Power).GetClampedToMaxSize(Radius * 1.5f);
		return true;
	}
	return ApplyBalloonDamage(DamageFor(Spell.Element, Spell.Power)) > 0.0f;
}

void UWEVORABalloonComponent::ConfigureBodyReactions()
{
	UWEVORASpellReactionComponent* Reaction = GetOwner() ? GetOwner()->FindComponentByClass<UWEVORASpellReactionComponent>() : nullptr;
	if (!Reaction) { return; }
	// Only the balloon decides a match: body hits stagger instead of hurting. Wind keeps its shove + lift.
	for (FWEVORASpellReactionRule& Rule : Reaction->ReactionRules)
	{
		bool bStripped = false;
		for (int32 Index = Rule.Effects.Num() - 1; Index >= 0; --Index)
		{
			const EWEVORASpellReaction Kind = Rule.Effects[Index].Reaction;
			if (Kind == EWEVORASpellReaction::Damage || Kind == EWEVORASpellReaction::Burning)
			{
				Rule.Effects.RemoveAt(Index);
				bStripped = true;
			}
		}
		if (bStripped)
		{
			FWEVORASpellReactionEffect Stagger;
			Stagger.Reaction = EWEVORASpellReaction::Knockback;
			Stagger.Magnitude = BodyStagger;
			Rule.Effects.Add(Stagger);
		}
	}
}

void UWEVORABalloonComponent::BeginPlay()
{
	Super::BeginPlay();
	AActor* Owner = GetOwner();
	USceneComponent* Root = Owner ? Owner->GetRootComponent() : nullptr;
	if (!Root) { return; }
	float BodyRadius = 0.0f, BodyHalfHeight = 0.0f;
	Owner->GetSimpleCollisionCylinder(BodyRadius, BodyHalfHeight);
	// Held in the left hand: the right hand and the shoulder camera stay clear of it.
	BaseOffset = FVector(0.0f, -(BodyRadius + 15.0f), BodyHalfHeight + Radius * 0.8f);
	Collider = NewObject<USphereComponent>(Owner); // Unnamed: a rematch must not collide with a destroyed-but-not-collected predecessor.
	Collider->SetupAttachment(Root);
	Collider->InitSphereRadius(Radius);
	Collider->SetRelativeLocation(BaseOffset);
	// Hit only by spells and bolts (WorldDynamic); never blocks movement, sight or the camera.
	Collider->SetCollisionObjectType(ECC_WorldDynamic);
	Collider->SetCollisionEnabled(IsPopped() ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
	Collider->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collider->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Collider->SetGenerateOverlapEvents(false);
	Collider->RegisterComponent();
	Owner->AddInstanceComponent(Collider);
	ConfigureBodyReactions();
	if (Owner->GetNetMode() != NM_DedicatedServer) { BuildVisual(); }
	UpdateVisual();
}

void UWEVORABalloonComponent::BuildVisual()
{
	AActor* Owner = GetOwner();
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	// Reuse the existing spell glow material (tinted through SpellColor, like the arena enemies).
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/WEVORA/Effects/M_AttackEffect.M_AttackEffect"));
	auto Make = [&](UStaticMesh* Mesh, USceneComponent* Parent)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(false);
		Part->RegisterComponent();
		Owner->AddInstanceComponent(Part);
		return Part;
	};
	Visual = Make(Sphere, Collider);
	StringMesh = Make(Cylinder, Owner->GetRootComponent());
	StringMesh->SetAbsolute(true, true, true);
	if (Material)
	{
		Tint = UMaterialInstanceDynamic::Create(Material, this);
		Visual->SetMaterial(0, Tint);
		UMaterialInstanceDynamic* Thread = UMaterialInstanceDynamic::Create(Material, this);
		Thread->SetVectorParameterValue(TEXT("SpellColor"), FLinearColor(0.8f, 0.8f, 0.8f));
		StringMesh->SetMaterial(0, Thread);
	}
}

void UWEVORABalloonComponent::UpdateVisual()
{
	if (!Collider) { return; }
	const float Ratio = GetDurabilityRatio();
	Collider->SetRelativeLocation(BaseOffset + Sway + FVector(0, 0, 4.0f * FMath::Sin(Time * 2.0f)));
	if (!Visual) { return; }
	const bool bPopped = IsPopped();
	Visual->SetVisibility(!bPopped);
	StringMesh->SetVisibility(!bPopped);
	if (bPopped) { return; }
	// Damage reads three ways: colour pink -> orange, the balloon sags smaller, and it trembles when nearly gone.
	const float Shrink = FMath::Lerp(0.75f, 1.0f, Ratio);
	const float Tremble = Ratio < 0.35f ? 1.0f + 0.05f * FMath::Sin(Time * 45.0f) : 1.0f;
	const float Scale = Radius / 50.0f * Shrink * Tremble;
	Visual->SetRelativeScale3D(FVector(Scale, Scale, Scale * 1.15f));
	if (Tint) { Tint->SetVectorParameterValue(TEXT("SpellColor"), FMath::Lerp(FLinearColor(3.0f, 0.55f, 0.02f), FLinearColor(1.8f, 0.35f, 0.9f), Ratio)); }
	// Thread from the hand to the knot of the balloon.
	const USceneComponent* Root = GetOwner()->GetRootComponent();
	const FVector Hand = Root->GetComponentTransform().TransformPosition(FVector(0, BaseOffset.Y * 0.75f, BaseOffset.Z * 0.15f));
	const FVector Knot = Collider->GetComponentLocation() - FVector(0, 0, Radius * 0.9f * Shrink);
	const FVector Line = Knot - Hand;
	StringMesh->SetWorldLocation((Hand + Knot) * 0.5f);
	StringMesh->SetWorldRotation(FRotationMatrix::MakeFromZ(Line.GetSafeNormal()).Rotator());
	StringMesh->SetWorldScale3D(FVector(0.015f, 0.015f, Line.Size() / 100.0f));
}

void UWEVORABalloonComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AActor* Owner = GetOwner();
	if (!Owner || DeltaTime <= 0.0f) { return; }
	Time += DeltaTime;
	// Sway is a damped spring back to the hand.
	SwayVelocity += (-Sway * 24.0f - SwayVelocity * 4.0f) * DeltaTime;
	Sway += SwayVelocity * DeltaTime;
	if (Owner->HasAuthority())
	{
		ACharacter* Pilot = Cast<ACharacter>(Owner);
		UCharacterMovementComponent* Movement = Pilot ? Pilot->GetCharacterMovement() : nullptr;
		if (!IsPopped() && Movement && Movement->IsFalling())
		{
			// Gravity after the flight code's own scale; hovering (scale 0) gets no extra lift.
			const float Gravity = -Movement->GetGravityZ() * Movement->GravityScale;
			Movement->Velocity.Z += LiftAcceleration(Gravity, Buoyancy) * DeltaTime;
		}
		else if (IsPopped() && !Pilot)
		{
			// A floating opponent has no gravity of its own: once the balloon is gone it drops.
			FHitResult Blocked;
			FallSpeed += 980.0f * DeltaTime;
			Owner->AddActorWorldOffset(FVector(0, 0, -FallSpeed * DeltaTime), true, &Blocked);
			if (Blocked.bBlockingHit) { FallSpeed = 0.0f; }
		}
	}
	UpdateVisual();
}

void UWEVORABalloonComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(StringMesh)) { StringMesh->DestroyComponent(); }
	if (IsValid(Visual)) { Visual->DestroyComponent(); }
	if (IsValid(Collider)) { Collider->DestroyComponent(); }
	Super::EndPlay(EndPlayReason);
}
