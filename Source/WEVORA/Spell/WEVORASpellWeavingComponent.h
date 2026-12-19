#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WEVORAGestureRecognizer.h"
#include "WEVORAWeaveStructure.h"
#include "WEVORASpellWeavingComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FWEVORAOnStructureCast, const FWEVORAWeaveStructure&, Structure);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FWEVORAOnSpellCast, const FWEVORASpellContext&, Context);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FWEVORAOnSpellPresentationChanged, EWEVORAWeavingState, State, const FWEVORASpellContext&, Context);
DECLARE_MULTICAST_DELEGATE_OneParam(FWEVORAOnGestureSample, FVector2D);

UCLASS(ClassGroup=(WEVORA), meta=(BlueprintSpawnableComponent))
class WEVORA_API UWEVORASpellWeavingComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UPROPERTY(Transient, BlueprintReadOnly, Category="Solo") bool bCombatInputEnabled = true;
	UPROPERTY(Transient, BlueprintReadOnly, Category="Solo") bool bRestrictElements = false;
	UWEVORASpellWeavingComponent();
	/** Presentation receives the same finite, positive-up input as recognition. */
	FWEVORAOnGestureSample OnGestureSample;
	UPROPERTY(BlueprintAssignable, Category="Spell")
	FWEVORAOnSpellCast OnSpellCast;
	/** Selection/state snapshot for presentation; independent of casting gameplay. */
	UPROPERTY(BlueprintAssignable, Category="Spell")
	FWEVORAOnSpellPresentationChanged OnSpellPresentationChanged;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell|Recognition")
	FWEVORAGestureThresholds Thresholds;
	/** Template mouse Look commonly negates MouseY. Set false for positive-up mappings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell|Recognition")
	bool bInvertLookY = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell")
	TArray<EWEVORASpellElement> AvailableElements = { EWEVORASpellElement::Fire, EWEVORASpellElement::Wind, EWEVORASpellElement::Lightning };
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell|Debug")
	bool bShowDebug = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell|Debug")
	bool bLogEvents = true;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Spell")
	EWEVORAWeavingState State = EWEVORAWeavingState::Idle;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Spell")
	FWEVORASpellContext Context;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Spell")
	FWEVORASpellContext LastCastContext;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell|Attack", meta=(ClampMin="0"))
	float AttackCooldown = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell|Attack", meta=(ClampMin="0.01"))
	float MaxChargeTime = 2.0f;
	/** Compatibility only: opt in explicitly to old LMB hold/release normal attacks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell|Legacy")
	bool bEnableLegacyNormalAttack = false;
	/**
	 * Spell Weaving 01. When true: E starts a structure, LMB while holding E weaves the selected element
	 * into it, releasing E holds it, LMB then fires it. Gesture drawing is not used in this mode.
	 * Default false keeps the existing gesture flow intact.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell|Structure")
	bool bStructureWeaving = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Spell|Structure")
	FWEVORAWeaveLaws WeaveLaws;
	/** The structure being woven or held. For presentation; weave through WeaveSelectedElement. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Spell|Structure")
	FWEVORAWeaveStructure Structure;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Spell|Structure")
	EWEVORAWeaveResult LastWeaveResult = EWEVORAWeaveResult::Woven;
	/** World time of the last weave attempt, so the HUD can flash a rejection. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Spell|Structure")
	double LastWeaveTime = -100.0;
	UPROPERTY(BlueprintAssignable, Category="Spell|Structure")
	FWEVORAOnStructureCast OnStructureCast;
	/** Switches between gesture and structure weaving. Cancels whatever is being woven. */
	UFUNCTION(BlueprintCallable, Category="Spell|Structure")
	void ToggleStructureWeaving();
	/** Weaves the selected element into the current structure. Only valid while E is held. */
	UFUNCTION(BlueprintCallable, Category="Spell|Structure")
	EWEVORAWeaveResult WeaveSelectedElement();
	/** The structure after weaving the selected element next. False if that weave would be rejected. */
	bool PreviewNextWeave(FWEVORAWeaveStructure& OutPreview) const;
	UFUNCTION(BlueprintCallable, Category="Spell|Attack")
	void BeginAttack();
	UFUNCTION(BlueprintCallable, Category="Spell|Attack")
	void ReleaseAttack();
	UFUNCTION(BlueprintCallable, Category="Spell|Attack")
	void BeginQuickShape();
	UFUNCTION(BlueprintCallable, Category="Spell|Attack")
	void EndQuickShape();
	/** Cast the ready spell on LMB press. If E is still held, finish recognition first. */
	UFUNCTION(BlueprintCallable, Category="Spell|Attack")
	void FirePreparedSpell();
	UFUNCTION(BlueprintPure, Category="Spell|Attack")
	float GetChargeAlpha() const;
	UFUNCTION(BlueprintPure, Category="Spell|Attack")
	float GetCooldownRemaining() const;
	UFUNCTION(BlueprintCallable, Category="Spell")
	void BeginWeave();
	UFUNCTION(BlueprintCallable, Category="Spell")
	void ReleaseWeave();
	UFUNCTION(BlueprintCallable, Category="Spell")
	void CycleElement();
	UFUNCTION(BlueprintCallable, Category="Spell")
	void BeginShape();
	UFUNCTION(BlueprintCallable, Category="Spell")
	void EndShape();
	UFUNCTION(BlueprintCallable, Category="Spell")
	void RecordLook(FVector2D LookDelta);
	UFUNCTION(BlueprintCallable, Category="Spell")
	void CancelWeave();
	UFUNCTION(BlueprintCallable, Category="Spell")
	void ResetCombat();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
	FWEVORAGestureRecognizer Recorder;
	double ShapeStartTime = 0.0;
	double AttackStartTime = 0.0;
	double NextAttackTime = 0.0;
	bool bAttackHeld = false;
	bool bQuickShapeHeld = false;
	bool bHasLastCast = false;
	void SetState(EWEVORAWeavingState NewState);
	void ClearGesture();
	void EndStructureWeave();
	void FireStructure();
	uint64 DebugKey() const;
};
