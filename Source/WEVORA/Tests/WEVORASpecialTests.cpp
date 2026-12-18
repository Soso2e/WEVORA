#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "WEVORACharacter.h"
#include "Spell/WEVORASpecialComponent.h"
#include "Spell/WEVORASpellWeavingComponent.h"
#include "Spell/WEVORASpellCastComponent.h"
#include "Spell/WEVORASpellReactionComponent.h"
#include "Spell/WEVORALocalizedStatusComponent.h"
#include "Spell/WEVORASpellProjectile.h"
#include "AI/WEVORAEnemy.h"
#include "AI/WEVORAEnemyProjectile.h"
#include "AI/WEVORAHealthComponent.h"
#include "Movement/WEVORAManaComponent.h"
#include "Playground/WEVORAPlaygroundTarget.h"
#include "Solo/WEVORAArenaEnemy.h"
#include "Solo/WEVORARunDirector.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include <limits>

namespace
{
/** Real actors, collision and world ticks. Invokes the same C++ callback as F; no simulated keyboard/PIE. */
struct FBindWorld
{
	TGuardValue<uint64> FrameGuard{GFrameCounter, GFrameCounter};
	UWorld* World = nullptr;
	AWEVORACharacter* Pilot = nullptr;
	APlayerController* PC = nullptr;
	UWEVORASpecialComponent* Special = nullptr;
	FBindWorld()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		World->SetGameInstance(NewObject<UGameInstance>(GEngine));
		FURL URL;
		URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
		World->SetGameMode(URL);
		World->InitializeActorsForPlay(URL);
		World->BeginPlay();
	}
	~FBindWorld()
	{
		World->EndPlay(EEndPlayReason::Quit);
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	}
	bool CreatePilot()
	{
		UClass* Class = LoadClass<AWEVORACharacter>(nullptr, TEXT("/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter.BP_ThirdPersonCharacter_C"));
		if (!Class) { return false; }
		Pilot = World->SpawnActor<AWEVORACharacter>(Class, FVector(0, 0, 500), FRotator::ZeroRotator);
		if (!Pilot) { return false; }
		Special = Pilot->SpecialComponent;
		Pilot->SpellWeavingComponent->bShowDebug = false;
		Pilot->SpellWeavingComponent->bLogEvents = false;
		Pilot->SpellCastComponent->bLogEvents = false;
		Pilot->HealthComponent->bShowDamageFeedback = false;
		PC = World->SpawnActor<APlayerController>();
		if (!PC) { return false; }
		PC->SetAsLocalPlayerController();
		PC->Possess(Pilot);
		PC->SetActorTickEnabled(false);
		if (!PC->PlayerCameraManager) { return false; }
		PC->PlayerCameraManager->bUseClientSideCameraUpdates = false;
		PC->SetControlRotation(FRotator::ZeroRotator);
		Pilot->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		Pilot->DoBrakeStart();
		Step(0.05f);
		UpdateView();
		return Special != nullptr;
	}
	void Frame(float Seconds)
	{
		++GFrameCounter;
		World->Tick(LEVELTICK_All, Seconds);
	}
	void Step(float Seconds, float FrameTime = 1.0f / 60.0f)
	{
		for (float Left = Seconds; Left > KINDA_SMALL_NUMBER; Left -= FrameTime)
		{
			Frame(FMath::Min(Left, FrameTime));
		}
	}
	void UpdateView()
	{
		PC->SetViewTarget(Pilot);
		PC->PlayerCameraManager->UpdateCamera(0.016f);
	}
	AWEVORAEnemy* Enemy(FVector Position)
	{
		AWEVORAEnemy* Result = World->SpawnActor<AWEVORAEnemy>(Position, FRotator::ZeroRotator);
		if (Result) { Result->DetectionRange = 0; }
		return Result;
	}
	void AimAt(AWEVORAEnemy* Target, float Distance = 1250)
	{
		UpdateView();
		FVector View;
		FRotator Rotation;
		PC->GetPlayerViewPoint(View, Rotation);
		Target->SetActorLocation(View + Rotation.Vector() * Distance);
	}
	AActor* Wall(FVector Position, FVector Extents)
	{
		AActor* Actor = World->SpawnActor<AActor>();
		UBoxComponent* Box = NewObject<UBoxComponent>(Actor);
		Actor->AddInstanceComponent(Box);
		Actor->SetRootComponent(Box);
		Box->SetBoxExtent(Extents);
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->RegisterComponent();
		Actor->SetActorLocation(Position);
		return Actor;
	}
};
}

// 1. Rank legal, visible candidates; reject back, angle, range, hidden targets.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindTargetSelection, "WEVORA.Special.TargetSelection", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBindTargetSelection::RunTest(const FString& Parameters)
{
	FBindWorld S;
	if (!TestTrue(TEXT("Player fixture"), S.CreatePilot())) { return false; }
	const FVector Origin = S.Pilot->GetPawnViewLocation();
	AWEVORAEnemy* Best = S.Enemy(Origin + FVector(1100, -10, 0));
	AWEVORAEnemy* Edge = S.Enemy(Origin + FVector(1700, 95, 0));
	AWEVORAEnemy* Wide = S.Enemy(Origin + FVector(1100, 200, 0));
	AWEVORAEnemy* Back = S.Enemy(Origin + FVector(-1100, 0, 0));
	AWEVORAEnemy* Far = S.Enemy(Origin + FVector(2700, 0, 0));
	if (!Best || !Edge || !Wide || !Back || !Far) { AddError(TEXT("Target spawn failed")); return false; }
	auto Preview = [&] { return S.Special->ResolveTarget(Origin, FVector::ForwardVector); };
	TestEqual(TEXT("Closest angle is selected"), Preview().Target.Get(), Best);
	Best->SetActorHiddenInGame(true); Best->SetActorEnableCollision(false);
	TestEqual(TEXT("Second legal target selected"), Preview().Target.Get(), Edge);
	Edge->SetActorHiddenInGame(true); Edge->SetActorEnableCollision(false);
	TestTrue(TEXT("Far centered candidate rejected"), Preview().Result == EWEVORABindResult::OutOfRange);
	Far->Destroy();
	TestTrue(TEXT("Wide and behind excluded"), Preview().Result == EWEVORABindResult::NoTarget);
	return true;
}

// 2. The trailing camera may see around a wall that still blocks the caster.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindOcclusion, "WEVORA.Special.Occlusion", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBindOcclusion::RunTest(const FString& Parameters)
{
	FBindWorld S;
	if (!TestTrue(TEXT("Player fixture"), S.CreatePilot())) { return false; }
	const FVector Origin = S.Pilot->GetPawnViewLocation();
	const FVector View = Origin + FVector(0, 400, 0);
	const FVector Position = Origin + FVector(1200, 0, 0);
	AWEVORAEnemy* Target = S.Enemy(Position);
	if (!TestNotNull(TEXT("Target"), Target)) { return false; }
	auto Preview = [&] { return S.Special->ResolveTarget(View, (Position - View).GetSafeNormal()); };
	TestEqual(TEXT("Clear dual origin"), Preview().Target.Get(), Target);
	AActor* CameraWall = S.Wall((View + Position) * 0.5, FVector(30, 40, 100));
	TestTrue(TEXT("Camera path blocked"), Preview().Result == EWEVORABindResult::Blocked);
	CameraWall->Destroy();
	AActor* PlayerWall = S.Wall((Origin + Position) * 0.5, FVector(30, 40, 100));
	TestTrue(TEXT("Player path blocked independently"), Preview().Result == EWEVORABindResult::Blocked);
	PlayerWall->Destroy();
	TestEqual(TEXT("Clear again"), Preview().Target.Get(), Target);
	return true;
}

// 2b. Overlap-only WorldDynamic volumes (triggers, jump pads) must not occlude.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindOverlapVolume, "WEVORA.Special.OverlapVolumeDoesNotBlock", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBindOverlapVolume::RunTest(const FString& Parameters)
{
	FBindWorld S;
	if (!TestTrue(TEXT("Player fixture"), S.CreatePilot())) { return false; }
	const FVector Origin = S.Pilot->GetPawnViewLocation();
	const FVector Position = Origin + FVector(1200, 0, 0);
	AWEVORAEnemy* Target = S.Enemy(Position);
	if (!TestNotNull(TEXT("Target"), Target)) { return false; }
	AActor* Trigger = S.Wall((Origin + Position) * 0.5, FVector(30, 40, 100));
	Cast<UBoxComponent>(Trigger->GetRootComponent())->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	TestEqual(TEXT("Overlap-only volume ignored"), S.Special->ResolveTarget(Origin, FVector::ForwardVector).Target.Get(), Target);
	return true;
}

// 3. Exercise the actual component callback with a camera; successful uses only.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindCooldown, "WEVORA.Special.ActivationAndCooldown", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBindCooldown::RunTest(const FString& Parameters)
{
	FBindWorld S;
	if (!TestTrue(TEXT("Player fixture"), S.CreatePilot())) { return false; }
	S.Special->ActivateBind();
	TestEqual(TEXT("Empty press costs no cooldown"), S.Special->GetCooldownRemaining(), 0.0f);
	AWEVORAEnemy* Enemy = S.Enemy(FVector(1500, 0, 500));
	if (!TestNotNull(TEXT("Target"), Enemy)) { return false; }
	S.AimAt(Enemy);
	const float HP = Enemy->HealthComponent->Health;
	const float Mana = S.Pilot->ManaComponent->Mana;
	S.Special->ActivateBind();
	TestTrue(TEXT("Immediate bind"), Enemy->IsMovementBound());
	TestEqual(TEXT("No damage"), Enemy->HealthComponent->Health, HP);
	TestEqual(TEXT("No mana use"), S.Pilot->ManaComponent->Mana, Mana);
	TestTrue(TEXT("Eight-second cooldown"), FMath::IsNearlyEqual(S.Special->GetCooldownRemaining(), 8.0f, 0.01f));
	const float Bound = Enemy->GetBindRemaining();
	S.Special->ActivateBind();
	TestTrue(TEXT("Repeat does not extend"), FMath::IsNearlyEqual(Enemy->GetBindRemaining(), Bound, 0.001f));
	TestTrue(TEXT("Repeat denied"), S.Special->GetRecentResult() == EWEVORABindResult::Cooldown);
	S.Step(2.1f);
	TestFalse(TEXT("Bind expires before cooldown"), Enemy->IsMovementBound());
	TestTrue(TEXT("Cooldown still active"), S.Special->GetCooldownRemaining() > 5.0f);
	S.Step(6.0f);
	TestEqual(TEXT("Cooldown expires"), S.Special->GetCooldownRemaining(), 0.0f);
	TestFalse(TEXT("No queued activation"), Enemy->IsMovementBound());
	S.AimAt(Enemy); S.Special->ActivateBind();
	TestTrue(TEXT("Explicit next press can activate"), Enemy->IsMovementBound());
	return true;
}

// 4. Actual AI translation stops but resumes without restoring stale velocity.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindEnemyMotion, "WEVORA.Special.EnemyMovement", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBindEnemyMotion::RunTest(const FString& Parameters)
{
	FBindWorld S;
	if (!TestTrue(TEXT("Player fixture"), S.CreatePilot())) { return false; }
	AWEVORAEnemy* Enemy = S.Enemy(S.Pilot->GetActorLocation() + FVector(1300, 0, 0));
	if (!TestNotNull(TEXT("Target"), Enemy)) { return false; }
	Enemy->DetectionRange = 5000; Enemy->AttackRange = 100;
	const FVector Start = Enemy->GetActorLocation();
	S.Step(0.4f);
	TestTrue(TEXT("AI moves before bind"), FVector::Dist(Start, Enemy->GetActorLocation()) > 10);
	TestTrue(TEXT("Bind accepted"), Enemy->TryBindMovement(S.Pilot, 2.0f));
	const FVector BoundAt = Enemy->GetActorLocation();
	TestTrue(TEXT("Velocity stopped immediately"), Enemy->Movement->Velocity.IsNearlyZero());
	S.Step(1.8f);
	TestTrue(TEXT("No AI translation"), Enemy->GetActorLocation().Equals(BoundAt, 0.5));
	S.Step(0.6f);
	TestFalse(TEXT("Expired"), Enemy->IsMovementBound());
	TestTrue(TEXT("AI resumes translation"), FVector::Dist(BoundAt, Enemy->GetActorLocation()) > 10);
	return true;
}

// 5. Both scripted movement axes pause their phase and do not snap back.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindPracticeMotion, "WEVORA.Special.PlaygroundMotion", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBindPracticeMotion::RunTest(const FString& Parameters)
{
	FBindWorld S;
	AActor* Source = S.World->SpawnActor<AActor>();
	for (const FVector Axis : {FVector::RightVector, FVector::UpVector})
	{
		AWEVORAPlaygroundTarget* Target = S.World->SpawnActor<AWEVORAPlaygroundTarget>(FVector(1500, 0, 500), FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("Practice target"), Target)) { return false; }
		Target->MotionAxis = Axis; Target->MotionSpeed = 300; Target->MotionAmplitude = 300;
		const FVector Start = Target->GetActorLocation();
		S.Step(0.4f);
		const FVector BoundAt = Target->GetActorLocation();
		TestTrue(TEXT("Path advancing"), FVector::Dist(Start, BoundAt) > 20);
		TestTrue(TEXT("Practice can bind"), Target->TryBindMovement(Source, 2));
		S.Step(1.95f);
		TestTrue(TEXT("No path movement while bound"), Target->GetActorLocation().Equals(BoundAt, 0.5));
		S.Step(0.10f);
		const double Moved = FVector::Dist(BoundAt, Target->GetActorLocation());
		TestTrue(TEXT("Resume from paused phase, no teleport"), Moved > 0.1 && Moved < 35);
		Target->ResetTarget();
		TestFalse(TEXT("Reset clears bind"), Target->IsMovementBound());
		TestTrue(TEXT("Reset restores initial transform"), Target->GetActorLocation().Equals(Start, 0.5));
		Target->Destroy();
	}
	return true;
}

// 6. Binding a winding enemy must not silence or cancel the attack.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindAttackContinuity, "WEVORA.Special.AttackContinuity", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBindAttackContinuity::RunTest(const FString& Parameters)
{
	FBindWorld S;
	if (!TestTrue(TEXT("Player fixture"), S.CreatePilot())) { return false; }
	AWEVORAEnemy* Enemy = S.Enemy(S.Pilot->GetActorLocation() + FVector(1100, 0, 0));
	if (!TestNotNull(TEXT("Target"), Enemy)) { return false; }
	Enemy->DetectionRange = 3000; Enemy->AttackRange = 2000; Enemy->WindupTime = 0.1f;
	Enemy->Tick(0.016f);
	TestTrue(TEXT("Enemy begins windup"), Enemy->bWindingUp);
	TestTrue(TEXT("Apply Bind during windup"), Enemy->TryBindMovement(S.Pilot, 2.0f));
	TestTrue(TEXT("Windup unchanged"), Enemy->bWindingUp);
	S.Step(0.2f);
	bool bFired = false;
	for (TActorIterator<AWEVORAEnemyProjectile> It(S.World); It; ++It) { bFired = true; break; }
	TestTrue(TEXT("Original projectile fired while bound"), bFired && Enemy->IsMovementBound());
	return true;
}

// 7. Keep both legacy reaction damage/impulse and existing local zone pipeline.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindReactions, "WEVORA.Special.ReactionContinuity", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBindReactions::RunTest(const FString& Parameters)
{
	FBindWorld S;
	AActor* Source = S.World->SpawnActor<AActor>();
	AWEVORAEnemy* Enemy = S.Enemy(FVector(1500, 0, 500));
	if (!TestNotNull(TEXT("Target"), Enemy)) { return false; }
	Enemy->HealthComponent->SetMaxHealth(500); Enemy->HealthComponent->ResetHealth();
	TestTrue(TEXT("Bind accepted"), Enemy->TryBindMovement(Source, 2.0f));
	FWEVORASpellData Fire, Wind; Wind.Element = EWEVORASpellElement::Wind;
	const FHitResult Hit(Enemy, Enemy->Collision, Enemy->GetActorLocation(), FVector::UpVector);
	TestTrue(TEXT("Fire applied"), Enemy->SpellReactionComponent->ReceiveSpell(Fire, Hit, nullptr, Source));
	const float AfterHit = Enemy->HealthComponent->Health;
	S.Step(1.1f);
	TestTrue(TEXT("Burn continues during Bind"), Enemy->HealthComponent->Health < AfterHit && Enemy->IsMovementBound());
	const FVector BeforeWind = Enemy->GetActorLocation();
	TestTrue(TEXT("Wind applied"), Enemy->SpellReactionComponent->ReceiveSpell(Wind, Hit, nullptr, Source));
	S.Step(0.3f);
	TestTrue(TEXT("Wind moves bound enemy"), FVector::Dist(BeforeWind, Enemy->GetActorLocation()) > 5 && Enemy->IsMovementBound());
	AWEVORAArenaEnemy* Arena = S.World->SpawnActor<AWEVORAArenaEnemy>(FVector(1500, 2000, 500), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Arena target"), Arena)) { return false; }
	Arena->DetectionRange = 0;
	USphereComponent* Hand = nullptr;
	USphereComponent* Arm = nullptr;
	for (USphereComponent* Zone : Arena->ZoneColliders)
	{
		if (Zone->GetFName() == TEXT("Zone_RightHand")) { Hand = Zone; }
		if (Zone->GetFName() == TEXT("Zone_RightArm")) { Arm = Zone; }
	}
	if (!TestNotNull(TEXT("Hand"), Hand) || !TestNotNull(TEXT("Arm"), Arm)) { return false; }
	TestTrue(TEXT("Arena bind accepted"), Arena->TryBindMovement(Source, 2.0f));
	const FHitResult HandHit(Arena, Hand, Hand->GetComponentLocation(), FVector::UpVector);
	const FHitResult ArmHit(Arena, Arm, Arm->GetComponentLocation(), FVector::UpVector);
	Arena->SpellReactionComponent->ReceiveSpell(Fire, HandHit, nullptr, Source);
	Arena->LocalStatuses->CommitReactions();
	TestTrue(TEXT("Bound target hand ignites"), Arena->LocalStatuses->HasStatus(TEXT("RightHand"), TEXT("Burning")));
	Arena->SpellReactionComponent->ReceiveSpell(Wind, ArmHit, nullptr, Source);
	Arena->LocalStatuses->CommitReactions();
	TestTrue(TEXT("Bound target still spreads Fire by Wind"), Arena->LocalStatuses->HasStatus(TEXT("Torso"), TEXT("Burning")));
	return true;
}

// 8. Boss immunity comes from the actual run's wave flags, not a visual name.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindBoss, "WEVORA.Special.BossImmunity", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBindBoss::RunTest(const FString& Parameters)
{
	FBindWorld S;
	if (!TestTrue(TEXT("Player fixture"), S.CreatePilot())) { return false; }
	AWEVORARunDirector* Run = S.World->SpawnActor<AWEVORARunDirector>();
	if (!TestNotNull(TEXT("Run"), Run)) { return false; }
	Run->bAutoStart = false; Run->bPersistProgress = false;
	Run->Config->Waves.SetNum(1);
	auto& Wave = Run->Config->Waves[0];
	Wave.bBoss = true; Wave.Count = 1; Wave.AliveCap = 1; Wave.EnemyClass = AWEVORAArenaEnemy::StaticClass();
	Run->Config->PreparationSeconds = 0;
	Wave.SpawnInterval = 0.1f;
	if (!TestTrue(TEXT("Start one-wave boss trial"), Run->StartRun(S.Pilot))) { return false; }
	S.Step(0.25f);
	if (!TestEqual(TEXT("One boss spawned"), Run->Enemies.Num(), 1)) { return false; }
	AWEVORAEnemy* Boss = Run->Enemies[0];
	if (!TestNotNull(TEXT("Boss"), Boss)) { return false; }
	TestTrue(TEXT("Wave boss flag sets immunity"), Boss->bBindImmune);
	TestFalse(TEXT("Cannot directly bind boss"), Boss->TryBindMovement(S.Pilot, 2));
	S.AimAt(Boss);
	const bool WindingBefore = Boss->bWindingUp;
	const FVector Telegraph = Boss->TelegraphTarget;
	S.Special->ActivateBind();
	TestTrue(TEXT("Immune result"), S.Special->GetRecentResult() == EWEVORABindResult::Immune);
	TestEqual(TEXT("No cooldown"), S.Special->GetCooldownRemaining(), 0.0f);
	TestEqual(TEXT("Windup unchanged"), Boss->bWindingUp, WindingBefore);
	TestEqual(TEXT("Telegraph unchanged"), Boss->TelegraphTarget, Telegraph);
	return true;
}

// 9. Same prepared spell survives F and is then cast through the normal callback.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindWeave, "WEVORA.Special.WeaveCompatibility", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBindWeave::RunTest(const FString& Parameters)
{
	FBindWorld S;
	if (!TestTrue(TEXT("Player fixture"), S.CreatePilot())) { return false; }
	AWEVORAEnemy* Enemy = S.Enemy(FVector(1800, 0, 500));
	if (!TestNotNull(TEXT("Target"), Enemy)) { return false; }
	S.AimAt(Enemy);
	auto* Weave = S.Pilot->SpellWeavingComponent;
	Weave->BeginQuickShape();
	S.Pilot->DoLook(0, -15);
	TestEqual(TEXT("Shaping"), Weave->State, EWEVORAWeavingState::Shaping);
	S.Special->ActivateBind();
	TestTrue(TEXT("F usable during shaping"), Enemy->IsMovementBound());
	TestEqual(TEXT("F leaves shaping state"), Weave->State, EWEVORAWeavingState::Shaping);
	Weave->EndQuickShape();
	TestEqual(TEXT("E release holds"), Weave->State, EWEVORAWeavingState::ReadyToCast);
	const FWEVORASpellContext Prepared = Weave->Context;
	S.Special->ResetSpecial(); S.Special->ActivateBind();
	TestTrue(TEXT("F usable while holding"), Enemy->IsMovementBound());
	TestEqual(TEXT("Still held"), Weave->State, EWEVORAWeavingState::ReadyToCast);
	TestEqual(TEXT("Element unchanged"), Weave->Context.Element, Prepared.Element);
	TestEqual(TEXT("Gesture unchanged"), Weave->Context.Gesture, Prepared.Gesture);
	TestEqual(TEXT("Gesture magnitude unchanged"), Weave->Context.GestureMagnitude, Prepared.GestureMagnitude);
	TestEqual(TEXT("No ordinary cast"), S.Pilot->SpellCastComponent->CastCount, 0);
	Weave->FirePreparedSpell();
	TestEqual(TEXT("LMB launches once"), S.Pilot->SpellCastComponent->CastCount, 1);
	TestEqual(TEXT("Spell consumed"), Weave->State, EWEVORAWeavingState::Idle);
	S.Special->ResetSpecial(); S.Special->ActivateBind();
	TestTrue(TEXT("F usable during spell cooldown"), Enemy->IsMovementBound() && Weave->GetCooldownRemaining() > 0);
	TestEqual(TEXT("F does not launch second spell"), S.Pilot->SpellCastComponent->CastCount, 1);
	return true;
}

// 10. Health/reset, suspended controls, full retry and unpossess clear bindings.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindLifecycle, "WEVORA.Special.LifecycleAndRunControls", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBindLifecycle::RunTest(const FString& Parameters)
{
	FBindWorld S;
	if (!TestTrue(TEXT("Player fixture"), S.CreatePilot())) { return false; }
	AWEVORAPlaygroundTarget* Enemy = S.World->SpawnActor<AWEVORAPlaygroundTarget>(FVector(1500, 0, 500), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Practice target"), Enemy)) { return false; }
	S.AimAt(Enemy);
	S.Pilot->SpellWeavingComponent->bCombatInputEnabled = false;
	S.Special->ActivateBind();
	TestFalse(TEXT("Combat-disabled input refused"), Enemy->IsMovementBound());
	S.Pilot->SpellWeavingComponent->bCombatInputEnabled = true;
	S.Special->ActivateBind();
	TestTrue(TEXT("Initial bind"), Enemy->IsMovementBound());
	S.Pilot->SuspendRunControls(true);
	TestFalse(TEXT("Modal clears binding"), Enemy->IsMovementBound());
	TestTrue(TEXT("Modal does not reset cooldown"), S.Special->GetCooldownRemaining() > 0);
	S.Special->ActivateBind();
	TestFalse(TEXT("Suspended input refused"), Enemy->IsMovementBound());
	S.Pilot->SuspendRunControls(false);
	S.Pilot->ResetForPlayground(S.Pilot->GetActorTransform());
	TestEqual(TEXT("Full retry clears cooldown"), S.Special->GetCooldownRemaining(), 0.0f);
	S.AimAt(Enemy); S.Special->ActivateBind();
	TestTrue(TEXT("Bind before enemy death"), Enemy->IsMovementBound());
	UGameplayStatics::ApplyDamage(Enemy, 1000, nullptr, nullptr, UDamageType::StaticClass());
	TestFalse(TEXT("Health death clears bind immediately"), Enemy->IsMovementBound());
	Enemy->ResetTarget();
	TestFalse(TEXT("No stale bind after respawn"), Enemy->IsMovementBound());
	S.Special->ResetSpecial(); S.AimAt(Enemy); S.Special->ActivateBind();
	TestTrue(TEXT("Bind before player death"), Enemy->IsMovementBound());
	S.Pilot->HealthComponent->bDestroyOwnerOnDeath = false;
	UGameplayStatics::ApplyDamage(S.Pilot, 1000, nullptr, nullptr, UDamageType::StaticClass());
	TestFalse(TEXT("Player death clears target"), Enemy->IsMovementBound());
	S.Special->ActivateBind();
	TestFalse(TEXT("Dead player cannot bind"), Enemy->IsMovementBound());
	S.Pilot->ResetForPlayground(S.Pilot->GetActorTransform());
	S.AimAt(Enemy); S.Special->ActivateBind();
	TestTrue(TEXT("Bind before unpossess"), Enemy->IsMovementBound());
	S.PC->UnPossess();
	TestFalse(TEXT("Unpossess clears source effect"), Enemy->IsMovementBound());
	TestEqual(TEXT("Unpossess clears cooldown"), S.Special->GetCooldownRemaining(), 0.0f);
	return true;
}

// 11. Vary world-tick partitioning, including an expiry-crossing long frame.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindFrameTime, "WEVORA.Special.FrameTime", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBindFrameTime::RunTest(const FString& Parameters)
{
	FBindWorld S;
	AActor* Source = S.World->SpawnActor<AActor>();
	AWEVORAEnemy* Enemy = S.Enemy(FVector(1500, 0, 500));
	if (!TestNotNull(TEXT("Target"), Enemy)) { return false; }
	for (float FPS : {30.0f, 60.0f, 120.0f})
	{
		TestTrue(TEXT("Fresh bind"), Enemy->TryBindMovement(Source, 2));
		S.Step(1.95f, 1.0f / FPS);
		TestTrue(TEXT("Still bound just before expiry"), Enemy->IsMovementBound());
		S.Step(0.10f, 1.0f / FPS);
		TestFalse(TEXT("Expired at every tick partition"), Enemy->IsMovementBound());
	}
	const double ExpectedEnd = S.World->GetTimeSeconds() + 2.0;
	TestTrue(TEXT("Bind before hitch"), Enemy->TryBindMovement(Source, 2));
	S.Step(1.9f);
	S.Frame(0.25f);
	// World settings may clamp a hitch; assert against game time, not wall time.
	const float ExpectedRemaining = static_cast<float>(FMath::Max(0.0, ExpectedEnd - S.World->GetTimeSeconds()));
	TestTrue(TEXT("Hitch honors game time"), FMath::IsNearlyEqual(Enemy->GetBindRemaining(), ExpectedRemaining, 0.001f));
	S.Step(0.5f);
	TestFalse(TEXT("No lingering state after expiry"), Enemy->IsMovementBound());
	return true;
}

// 12. Invalid settings never activate or poison the cooldown.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindInvalidSettings, "WEVORA.Special.InvalidSettings", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBindInvalidSettings::RunTest(const FString& Parameters)
{
	FBindWorld S;
	if (!TestTrue(TEXT("Player fixture"), S.CreatePilot())) { return false; }
	AWEVORAEnemy* Enemy = S.Enemy(FVector(1500, 0, 500));
	if (!TestNotNull(TEXT("Target"), Enemy)) { return false; }
	S.AimAt(Enemy);
	S.Special->Duration = std::numeric_limits<float>::quiet_NaN();
	S.Special->ActivateBind();
	TestFalse(TEXT("NaN rejected"), Enemy->IsMovementBound());
	S.Special->Duration = 2;
	S.Special->Cooldown = -1;
	S.Special->ActivateBind();
	TestFalse(TEXT("Negative cooldown rejected"), Enemy->IsMovementBound());
	S.Special->Cooldown = 1;
	S.Special->ActivateBind();
	TestFalse(TEXT("Permanent chaining configuration rejected"), Enemy->IsMovementBound());
	S.Special->Cooldown = 8;
	TestEqual(TEXT("Invalid uses never cost cooldown"), S.Special->GetCooldownRemaining(), 0.0f);
	S.Special->ActivateBind();
	TestTrue(TEXT("Restored valid settings work"), Enemy->IsMovementBound());
	return true;
}

// 13. Real Solo modal, wave transitions and Retry preserve/reset the correct cooldown.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBindSoloFlow, "WEVORA.Special.SoloWaveAndRetry", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBindSoloFlow::RunTest(const FString& Parameters)
{
	FBindWorld S;
	if (!TestTrue(TEXT("Player fixture"), S.CreatePilot())) { return false; }
	AWEVORARunDirector* Run = S.World->SpawnActor<AWEVORARunDirector>();
	if (!TestNotNull(TEXT("Run"), Run)) { return false; }
	Run->bAutoStart = false;
	Run->bPersistProgress = false;
	Run->Config->PreparationSeconds = 0;
	Run->Config->Waves.SetNum(2);
	for (auto& Wave : Run->Config->Waves)
	{
		Wave.Count = 1; Wave.AliveCap = 1; Wave.SpawnInterval = 0.1f;
		Wave.EnemyClass = AWEVORAArenaEnemy::StaticClass();
	}
	Run->Config->Waves[0].bBoss = false;
	Run->Config->Waves[1].bBoss = true;
	if (!TestTrue(TEXT("Start trial"), Run->StartRun(S.Pilot))) { return false; }
	S.Special->ActivateBind();
	TestEqual(TEXT("Preparing cannot spend CT"), S.Special->GetCooldownRemaining(), 0.0f);
	S.Step(0.25f);
	if (!TestEqual(TEXT("One ordinary enemy"), Run->Enemies.Num(), 1)) { return false; }
	AWEVORAEnemy* Enemy = Run->Enemies[0];
	S.AimAt(Enemy);
	S.Special->ActivateBind();
	TestTrue(TEXT("Bind succeeds in active wave"), Enemy->IsMovementBound());
	UGameplayStatics::ApplyDamage(Enemy, 1000, S.PC, S.Pilot, UDamageType::StaticClass());
	S.Step(0.25f);
	TestEqual(TEXT("Upgrade modal"), Run->State, EWEVORARunState::UpgradeChoice);
	TestFalse(TEXT("Cannot use Special in choice"), S.Special->CanUseSpecial());
	TestTrue(TEXT("Choice preserves cooldown"), S.Special->GetCooldownRemaining() > 0);
	if (!TestTrue(TEXT("Choose card"), Run->SelectUpgrade(0))) { return false; }
	S.Step(0.25f);
	TestEqual(TEXT("Boss wave"), Run->State, EWEVORARunState::BossFight);
	TestTrue(TEXT("Next wave preserves cooldown"), S.Special->GetCooldownRemaining() > 0);
	Run->Retry();
	TestEqual(TEXT("Retry clears cooldown"), S.Special->GetCooldownRemaining(), 0.0f);
	TestEqual(TEXT("Returns to preparation"), Run->State, EWEVORARunState::Preparing);
	return true;
}
#endif
