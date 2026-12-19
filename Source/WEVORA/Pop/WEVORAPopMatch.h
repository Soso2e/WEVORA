#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Pop/WEVORABalloonComponent.h"
#include "WEVORAPopMatch.generated.h"

class AWEVORACharacter;
class AWEVORAEnemy;

UENUM(BlueprintType)
enum class EWEVORAPopState : uint8 { Idle, Running, Won, Lost, Draw };

/**
 * POP! mode: one 1v1 match inside any existing map (Playground / Solo arena). It only exists while the mode is on.
 * Whoever's balloon pops first loses; time-up is a draw. Body HP never decides anything.
 * Tick-driven like the Solo RunDirector: no timers, so nothing is left behind when it is destroyed.
 */
UCLASS()
class WEVORA_API AWEVORAPopMatch : public AActor
{
	GENERATED_BODY()
public:
	AWEVORAPopMatch();
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="POP", meta=(ClampMin="5", Units="s"))
	float MatchDuration = 75.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="POP", meta=(ClampMin="300", Units="cm"))
	float OpponentDistance = 1500.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="POP", meta=(Units="cm"))
	float OpponentHeight = 250.0f;
	/** Balloon durability lost per opponent bolt (player balloon is 100). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="POP", meta=(ClampMin="1"))
	float OpponentBoltDamage = 12.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="POP", meta=(ClampMin="0.1", Units="s"))
	float OpponentAttackInterval = 1.6f;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="POP")
	EWEVORAPopState State = EWEVORAPopState::Idle;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="POP")
	float TimeRemaining = 0.0f;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="POP")
	EWEVORABalloonSize PlayerSize = EWEVORABalloonSize::Large;
	UPROPERTY(Transient, BlueprintReadOnly, Category="POP")
	TObjectPtr<AWEVORACharacter> Pilot;
	UPROPERTY(Transient, BlueprintReadOnly, Category="POP")
	TObjectPtr<AWEVORAEnemy> Opponent;
	UPROPERTY(Transient, BlueprintReadOnly, Category="POP")
	TObjectPtr<UWEVORABalloonComponent> PlayerBalloon;
	UPROPERTY(Transient, BlueprintReadOnly, Category="POP")
	TObjectPtr<UWEVORABalloonComponent> OpponentBalloon;

	/** Gives the pilot a balloon, hooks up Spell Weaving (structure mode + Lightning law) and spawns the opponent. */
	UFUNCTION(BlueprintCallable, Category="POP")
	bool Begin(AWEVORACharacter* Player, EWEVORABalloonSize InSize);
	/** Takes the balloons away, restores the pilot's weaving settings and removes the opponent and this match. */
	UFUNCTION(BlueprintCallable, Category="POP")
	void End();
	/** The deciding rule, separated from Tick so it can be tested without a running match. */
	static EWEVORAPopState Judge(bool bPlayerPopped, bool bOpponentPopped, float InTimeRemaining);
	/** B: start the mode, or leave it. */
	static void Toggle(AWEVORACharacter* Player);
	/** V: (re)start with the other balloon size. */
	static void Rematch(AWEVORACharacter* Player);
	static AWEVORAPopMatch* Find(const UWorld* World);
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	bool bSavedStructure = false;
	bool bSavedLightningLaw = false;
	bool bSavedCombatInput = true;
	void Finish(EWEVORAPopState Result);
	void Restore();
};
