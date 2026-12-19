#include "Pop/WEVORAPopMatch.h"
#include "AI/WEVORAEnemy.h"
#include "Spell/WEVORASpellWeavingComponent.h"
#include "WEVORACharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AWEVORAPopMatch::AWEVORAPopMatch()
{
	PrimaryActorTick.bCanEverTick = true;
	SetActorHiddenInGame(true);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

AWEVORAPopMatch* AWEVORAPopMatch::Find(const UWorld* World)
{
	if (!World) { return nullptr; }
	for (TActorIterator<AWEVORAPopMatch> It(World); It; ++It) { return *It; }
	return nullptr;
}

EWEVORAPopState AWEVORAPopMatch::Judge(bool bPlayerPopped, bool bOpponentPopped, float InTimeRemaining)
{
	// Both at once is a draw: neither player got there first.
	if (bPlayerPopped && bOpponentPopped) { return EWEVORAPopState::Draw; }
	if (bOpponentPopped) { return EWEVORAPopState::Won; }
	if (bPlayerPopped) { return EWEVORAPopState::Lost; }
	return InTimeRemaining <= 0.0f ? EWEVORAPopState::Draw : EWEVORAPopState::Running;
}

bool AWEVORAPopMatch::Begin(AWEVORACharacter* Player, EWEVORABalloonSize InSize)
{
	UWorld* World = GetWorld();
	if (!World || !Player || !Player->SpellWeavingComponent || State != EWEVORAPopState::Idle) { return false; }
	Pilot = Player;
	PlayerSize = InSize;
	UWEVORASpellWeavingComponent* Weaving = Player->SpellWeavingComponent;
	// POP! is the stage for Spell Weaving 01: structure weaving on, Lightning law on (restored by Restore()).
	Weaving->CancelWeave();
	bSavedStructure = Weaving->bStructureWeaving;
	bSavedLightningLaw = Weaving->WeaveLaws.bLightningLaw;
	bSavedCombatInput = Weaving->bCombatInputEnabled;
	Weaving->bStructureWeaving = true;
	Weaving->WeaveLaws.bLightningLaw = true;

	PlayerBalloon = NewObject<UWEVORABalloonComponent>(Player);
	PlayerBalloon->SetSize(InSize);
	Player->AddInstanceComponent(PlayerBalloon);
	PlayerBalloon->RegisterComponent();

	UClass* EnemyClass = LoadClass<AWEVORAEnemy>(nullptr, TEXT("/Game/WEVORA/AI/BP_WEVORAEnemy.BP_WEVORAEnemy_C"));
	if (!EnemyClass) { EnemyClass = AWEVORAEnemy::StaticClass(); }
	FRotator Facing(0.0f, Player->GetControlRotation().Yaw, 0.0f);
	const FVector Spot = Player->GetActorLocation() + Facing.Vector() * OpponentDistance + FVector(0, 0, OpponentHeight);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	Opponent = World->SpawnActor<AWEVORAEnemy>(EnemyClass, Spot, (-Facing.Vector()).Rotation(), Params);
	if (!Opponent) { Restore(); return false; }
	Opponent->AttackDamage = OpponentBoltDamage;
	Opponent->AttackInterval = OpponentAttackInterval;
	OpponentBalloon = NewObject<UWEVORABalloonComponent>(Opponent);
	OpponentBalloon->SetSize(EWEVORABalloonSize::Large);
	Opponent->AddInstanceComponent(OpponentBalloon);
	OpponentBalloon->RegisterComponent();

	TimeRemaining = MatchDuration;
	State = EWEVORAPopState::Running;
	return true;
}

void AWEVORAPopMatch::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (State != EWEVORAPopState::Running) { return; }
	TimeRemaining = FMath::Max(0.0f, TimeRemaining - DeltaSeconds);
	// A vanished opponent or pilot cannot keep the match alive.
	const bool bPlayerPopped = !IsValid(PlayerBalloon) || PlayerBalloon->IsPopped();
	const bool bOpponentPopped = !IsValid(OpponentBalloon) || OpponentBalloon->IsPopped();
	const EWEVORAPopState Result = Judge(bPlayerPopped, bOpponentPopped, TimeRemaining);
	if (Result != EWEVORAPopState::Running) { Finish(Result); }
}

void AWEVORAPopMatch::Finish(EWEVORAPopState Result)
{
	State = Result;
	// No more spells or bolts: the loser falls and the result stays readable. B leaves, V rematches.
	if (IsValid(Pilot) && Pilot->SpellWeavingComponent)
	{
		Pilot->SpellWeavingComponent->CancelWeave();
		Pilot->SpellWeavingComponent->bCombatInputEnabled = false;
	}
	if (IsValid(Opponent)) { Opponent->SetActorTickEnabled(false); }
}

void AWEVORAPopMatch::Restore()
{
	if (IsValid(Pilot) && Pilot->SpellWeavingComponent)
	{
		UWEVORASpellWeavingComponent* Weaving = Pilot->SpellWeavingComponent;
		Weaving->CancelWeave();
		Weaving->bStructureWeaving = bSavedStructure;
		Weaving->WeaveLaws.bLightningLaw = bSavedLightningLaw;
		Weaving->bCombatInputEnabled = bSavedCombatInput;
	}
	if (IsValid(PlayerBalloon)) { PlayerBalloon->DestroyComponent(); }
	if (IsValid(Opponent)) { Opponent->Destroy(); }
	PlayerBalloon = nullptr;
	OpponentBalloon = nullptr;
	Opponent = nullptr;
}

void AWEVORAPopMatch::End()
{
	Restore();
	State = EWEVORAPopState::Idle;
	Destroy();
}

void AWEVORAPopMatch::EndPlay(const EEndPlayReason::Type Reason)
{
	// Level change / PIE end while a match is on: leave nothing behind on the pilot.
	if (State != EWEVORAPopState::Idle) { Restore(); }
	Super::EndPlay(Reason);
}

void AWEVORAPopMatch::Toggle(AWEVORACharacter* Player)
{
	if (!Player || !Player->GetWorld()) { return; }
	if (AWEVORAPopMatch* Existing = Find(Player->GetWorld())) { Existing->End(); return; }
	if (AWEVORAPopMatch* Match = Player->GetWorld()->SpawnActor<AWEVORAPopMatch>())
	{
		if (!Match->Begin(Player, EWEVORABalloonSize::Large)) { Match->Destroy(); }
	}
}

void AWEVORAPopMatch::Rematch(AWEVORACharacter* Player)
{
	if (!Player || !Player->GetWorld()) { return; }
	EWEVORABalloonSize Next = EWEVORABalloonSize::Small;
	if (AWEVORAPopMatch* Existing = Find(Player->GetWorld()))
	{
		Next = Existing->PlayerSize == EWEVORABalloonSize::Small ? EWEVORABalloonSize::Large : EWEVORABalloonSize::Small;
		Existing->End();
	}
	if (AWEVORAPopMatch* Match = Player->GetWorld()->SpawnActor<AWEVORAPopMatch>())
	{
		if (!Match->Begin(Player, Next)) { Match->Destroy(); }
	}
}
