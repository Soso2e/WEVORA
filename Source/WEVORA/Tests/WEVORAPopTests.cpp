#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Pop/WEVORAPopMatch.h"
#include "Pop/WEVORABalloonComponent.h"
#include "AI/WEVORAEnemy.h"
#include "AI/WEVORAHealthComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Spell/WEVORASpellReactionComponent.h"
#include "Spell/WEVORASpellWeavingComponent.h"
#include "Spell/WEVORAWeaveStructure.h"
#include "WEVORACharacter.h"

// POP! tests. The world is a real one (saved player / enemy Blueprints) but nothing is ticked except what a test steps by hand.
namespace
{
struct FPopWorld
{
	TGuardValue<uint64> FrameGuard{GFrameCounter, GFrameCounter};
	UWorld* World = nullptr;
	AWEVORACharacter* Player = nullptr;
	AWEVORAPopMatch* Match = nullptr;
	bool bStarted = false;
	FPopWorld(EWEVORABalloonSize Size = EWEVORABalloonSize::Large)
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		World->SetGameInstance(NewObject<UGameInstance>(GEngine));
		FURL URL; URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
		World->SetGameMode(URL); World->InitializeActorsForPlay(URL); World->BeginPlay();
		UClass* Class = LoadClass<AWEVORACharacter>(nullptr, TEXT("/Game/WEVORA/Playground/BP_PlaygroundPlayer.BP_PlaygroundPlayer_C"));
		if (!Class) { return; }
		Player = World->SpawnActor<AWEVORACharacter>(Class, FVector(0, 0, 500), FRotator::ZeroRotator);
		APlayerController* PC = World->SpawnActor<APlayerController>();
		PC->Possess(Player);
		Match = World->SpawnActor<AWEVORAPopMatch>();
		bStarted = Match->Begin(Player, Size);
	}
	~FPopWorld()
	{
		World->EndPlay(EEndPlayReason::Quit);
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	}
	/** A spell arriving at the opponent: on the balloon, or (Body = true) on its body. */
	bool Hit(EWEVORASpellElement Element, float Power, bool bBody = false) const
	{
		FWEVORASpellData Spell;
		Spell.Element = Element;
		Spell.Power = Power;
		Spell.Direction = FVector::ForwardVector;
		FHitResult Result;
		Result.Component = bBody ? Cast<UPrimitiveComponent>(Match->Opponent->Collision) : Cast<UPrimitiveComponent>(Match->OpponentBalloon->Collider);
		Result.ImpactPoint = Match->Opponent->GetActorLocation();
		return Match->Opponent->SpellReactionComponent->ReceiveSpell(Spell, Result, nullptr, nullptr);
	}
	void Step(float Seconds = 0.1f) { ++GFrameCounter; Match->Tick(Seconds); }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPopElementTableTest, "WEVORA.Pop.FireBreaksLightningInsulatedWindSways",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPopElementTableTest::RunTest(const FString& Parameters)
{
	FPopWorld W;
	if (!TestTrue(TEXT("Match starts with the saved Blueprints"), W.bStarted)) { return false; }
	UWEVORABalloonComponent* Balloon = W.Match->OpponentBalloon;
	const float Full = Balloon->MaxDurability;

	// Lightning: lands (it is fast and easy to hit) but is insulated away.
	TestTrue(TEXT("Lightning on the balloon is handled by the balloon"), W.Hit(EWEVORASpellElement::Lightning, 1.0f));
	const float LightningLoss = Full - Balloon->Durability;
	TestTrue(TEXT("Lightning barely scratches the balloon (< 10% of Fire)"), LightningLoss > 0.0f && LightningLoss < 0.1f * Balloon->FireDamage);
	Balloon->Durability = Full;

	// Fire: the direct way to pop.
	TestTrue(TEXT("Fire on the balloon applies"), W.Hit(EWEVORASpellElement::Fire, 1.0f));
	TestEqual(TEXT("Fire takes its full damage"), Full - Balloon->Durability, Balloon->FireDamage);
	TestTrue(TEXT("Fire damage dwarfs Lightning"), Balloon->FireDamage > 10.0f * LightningLoss);
	Balloon->Durability = Full;

	// Wind: never pops, but shoves the body and sways the balloon.
	for (int32 Index = 0; Index < 10; ++Index) { W.Hit(EWEVORASpellElement::Wind, 1.0f); }
	TestEqual(TEXT("Wind never damages the balloon"), Balloon->Durability, Full);
	TestTrue(TEXT("Wind shoved the opponent's body"), W.Match->Opponent->SpellReactionComponent->IsDisplaced());

	// Bodies are staggered, not hurt: neither Fire nor Lightning on the body touches HP or the balloon.
	const UWEVORAHealthComponent* Health = W.Match->Opponent->HealthComponent;
	W.Hit(EWEVORASpellElement::Fire, 5.0f, true);
	W.Hit(EWEVORASpellElement::Lightning, 5.0f, true);
	TestEqual(TEXT("Body hits leave body HP alone"), Health->Health, Health->MaxHealth);
	TestEqual(TEXT("Body hits leave the balloon alone"), Balloon->Durability, Full);
	TestFalse(TEXT("Body burning is not started"), W.Match->Opponent->SpellReactionComponent->HasState(EWEVORASpellTargetState::Burning));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPopJudgeTest, "WEVORA.Pop.PoppedBalloonDecidesMatch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPopJudgeTest::RunTest(const FString& Parameters)
{
	// The rule itself.
	TestEqual(TEXT("Nothing popped, time left: keeps running"), AWEVORAPopMatch::Judge(false, false, 10.0f), EWEVORAPopState::Running);
	TestEqual(TEXT("Rival popped: win"), AWEVORAPopMatch::Judge(false, true, 10.0f), EWEVORAPopState::Won);
	TestEqual(TEXT("Mine popped: lose"), AWEVORAPopMatch::Judge(true, false, 10.0f), EWEVORAPopState::Lost);
	TestEqual(TEXT("Both at once: draw"), AWEVORAPopMatch::Judge(true, true, 10.0f), EWEVORAPopState::Draw);
	TestEqual(TEXT("Time up: draw"), AWEVORAPopMatch::Judge(false, false, 0.0f), EWEVORAPopState::Draw);
	TestEqual(TEXT("A pop beats the clock"), AWEVORAPopMatch::Judge(true, false, 0.0f), EWEVORAPopState::Lost);

	// Through a real match: only the balloon ends it, never body HP.
	{
		FPopWorld W;
		if (!TestTrue(TEXT("Match starts"), W.bStarted)) { return false; }
		UGameplayStatics::ApplyDamage(W.Player, 50.0f, nullptr, nullptr, UDamageType::StaticClass());
		W.Step();
		TestEqual(TEXT("Body damage alone does not end the match"), W.Match->State, EWEVORAPopState::Running);
		W.Match->PlayerBalloon->ApplyBalloonDamage(1000.0f);
		TestTrue(TEXT("Balloon reports popped"), W.Match->PlayerBalloon->IsPopped());
		W.Step();
		TestEqual(TEXT("Popped own balloon is a defeat"), W.Match->State, EWEVORAPopState::Lost);
		TestEqual(TEXT("Popped balloon no longer blocks shots"), W.Match->PlayerBalloon->Collider->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
	}
	{
		FPopWorld W;
		if (!TestTrue(TEXT("Second match starts"), W.bStarted)) { return false; }
		for (int32 Index = 0; Index < 4; ++Index) { W.Hit(EWEVORASpellElement::Fire, 1.0f); }
		TestTrue(TEXT("Four Fire hits pop the rival's balloon"), W.Match->OpponentBalloon->IsPopped());
		W.Step();
		TestEqual(TEXT("Popping the rival's balloon wins"), W.Match->State, EWEVORAPopState::Won);
		W.Step();
		TestEqual(TEXT("The result is final"), W.Match->State, EWEVORAPopState::Won);
	}
	{
		FPopWorld W;
		if (!TestTrue(TEXT("Third match starts"), W.bStarted)) { return false; }
		W.Step(W.Match->MatchDuration + 1.0f);
		TestEqual(TEXT("Time up with both balloons intact is a draw"), W.Match->State, EWEVORAPopState::Draw);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPopBuoyancyTest, "WEVORA.Pop.BuoyancyWeakensGravity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPopBuoyancyTest::RunTest(const FString& Parameters)
{
	const float G = 980.0f * 1.2f;
	TestTrue(TEXT("Lift cancels the buoyancy share of gravity"), FMath::IsNearlyEqual(UWEVORABalloonComponent::LiftAcceleration(G, 0.45f), 0.45f * G, 0.01f));
	TestEqual(TEXT("No gravity (hover), no lift"), UWEVORABalloonComponent::LiftAcceleration(0.0f, 0.45f), 0.0f);
	TestTrue(TEXT("Buoyancy can never exceed gravity"), UWEVORABalloonComponent::LiftAcceleration(G, 5.0f) < G);

	FPopWorld W;
	if (!TestTrue(TEXT("Match starts"), W.bStarted)) { return false; }
	UCharacterMovementComponent* Movement = W.Player->GetCharacterMovement();
	Movement->SetMovementMode(MOVE_Falling);
	auto LiftAfterOneSecond = [&](UWEVORABalloonComponent* Balloon) -> float
	{
		Movement->SetMovementMode(MOVE_Falling);
		Movement->Velocity = FVector::ZeroVector;
		Balloon->TickComponent(1.0f, LEVELTICK_All, nullptr); // Only the balloon runs: its lift is all that moves Z.
		return static_cast<float>(Movement->Velocity.Z);
	};
	const float Gravity = -Movement->GetGravityZ() * Movement->GravityScale;
	const float Large = LiftAfterOneSecond(W.Match->PlayerBalloon);
	TestTrue(TEXT("An intact balloon lifts the pilot (gravity is effectively weaker)"), Large > 0.0f && Large < Gravity);
	TestTrue(TEXT("Effective gravity is the intact share: Large"), FMath::IsNearlyEqual(Large, W.Match->PlayerBalloon->Buoyancy * Gravity, 1.0f));

	W.Match->PlayerBalloon->SetSize(EWEVORABalloonSize::Small);
	const float Small = LiftAfterOneSecond(W.Match->PlayerBalloon);
	TestTrue(TEXT("A smaller balloon lifts less"), Small > 0.0f && Small < Large);
	TestTrue(TEXT("...and is a smaller target"), W.Match->PlayerBalloon->Collider->GetScaledSphereRadius() < 80.0f);

	W.Match->PlayerBalloon->ApplyBalloonDamage(1000.0f);
	TestEqual(TEXT("A popped balloon gives no lift: full gravity again"), LiftAfterOneSecond(W.Match->PlayerBalloon), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPopWeaveTest, "WEVORA.Pop.WeaveLightningLaw",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPopWeaveTest::RunTest(const FString& Parameters)
{
	FWEVORAWeaveLaws Off;
	FWEVORAWeaveStructure S;
	TestEqual(TEXT("Lightning stays unweavable unless a mode opts in"), S.Weave(EWEVORASpellElement::Lightning, Off), EWEVORAWeaveResult::UnsupportedElement);

	FWEVORAWeaveLaws Laws;
	Laws.bLightningLaw = true;
	auto Woven = [&](const TCHAR* Order)
	{
		FWEVORAWeaveStructure Result;
		for (const TCHAR* Char = Order; *Char; ++Char)
		{
			Result.Weave(*Char == TEXT('F') ? EWEVORASpellElement::Fire : *Char == TEXT('L') ? EWEVORASpellElement::Lightning : EWEVORASpellElement::Wind, Laws);
		}
		return Result;
	};
	// Lightning -> Fire: one fast fire.
	const FWEVORAWeaveStructure LF = Woven(TEXT("LF"));
	TestEqual(TEXT("L->F is a single strand"), LF.Strands.Num(), 1);
	TestEqual(TEXT("L->F is fire"), LF.Strands[0].GetNature().Primary, EWEVORASpellElement::Fire);
	TestTrue(TEXT("L->F is faster than plain fire"), LF.Strands[0].Speed > Woven(TEXT("F")).Strands[0].Speed);
	// Lightning alone: a lightning bolt.
	TestEqual(TEXT("L alone is lightning"), Woven(TEXT("L")).Strands[0].GetNature().Primary, EWEVORASpellElement::Lightning);
	// Order still matters with wind: L->W makes a fast fan, W->L only a fast centre.
	int32 FastLW = 0, FastWL = 0;
	for (const FWEVORAWeaveStrand& Strand : Woven(TEXT("LW")).Strands) { FastLW += Strand.IsCharged(); }
	for (const FWEVORAWeaveStrand& Strand : Woven(TEXT("WL")).Strands) { FastWL += Strand.IsCharged(); }
	TestEqual(TEXT("L->W: every strand is fast"), FastLW, 3);
	TestEqual(TEXT("W->L: only the centre is fast"), FastWL, 1);
	// The two spread / focus laws of Weaving 01 are untouched: F->W spreads fire, W->F focuses it.
	TestEqual(TEXT("F->W still spreads fire over 3 strands"), Woven(TEXT("FW")).Strands.Num(), 3);
	TestTrue(TEXT("W->F still focuses heat on the centre"), Woven(TEXT("WF")).Strands[1].Heat > Woven(TEXT("FW")).Strands[1].Heat * 2.0f);
	TestTrue(TEXT("Speed is not shared: L->W strands all keep full speed"), Woven(TEXT("LW")).Strands[0].Speed == Woven(TEXT("L")).Strands[0].Speed);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPopLeaveTest, "WEVORA.Pop.LeavingRestoresPilot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPopLeaveTest::RunTest(const FString& Parameters)
{
	FPopWorld W;
	if (!TestTrue(TEXT("Match starts"), W.bStarted)) { return false; }
	UWEVORASpellWeavingComponent* Weaving = W.Player->SpellWeavingComponent;
	TestTrue(TEXT("POP! turns structure weaving on"), Weaving->bStructureWeaving);
	TestTrue(TEXT("POP! turns the Lightning law on"), Weaving->WeaveLaws.bLightningLaw);
	TestNotNull(TEXT("Player holds a balloon"), W.Player->FindComponentByClass<UWEVORABalloonComponent>());
	W.Match->End();
	TestFalse(TEXT("Structure weaving restored (was off)"), Weaving->bStructureWeaving);
	TestFalse(TEXT("Lightning law restored (was off)"), Weaving->WeaveLaws.bLightningLaw);
	TestTrue(TEXT("Combat input restored"), Weaving->bCombatInputEnabled);
	TestTrue(TEXT("Balloon is gone"), !IsValid(W.Player->FindComponentByClass<UWEVORABalloonComponent>())
		|| W.Player->FindComponentByClass<UWEVORABalloonComponent>()->IsBeingDestroyed());
	return true;
}
#endif
