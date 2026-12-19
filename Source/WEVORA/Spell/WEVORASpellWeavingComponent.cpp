#include "WEVORASpellWeavingComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "WEVORA.h"

UWEVORASpellWeavingComponent::UWEVORASpellWeavingComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UWEVORASpellWeavingComponent::ClearGesture()
{
	const EWEVORASpellElement Element = Context.Element;
	Context = FWEVORASpellContext();
	Context.Element = Element;
	Recorder.Reset();
	Structure.Reset();
}

void UWEVORASpellWeavingComponent::SetState(EWEVORAWeavingState NewState)
{
	if (State == NewState) { return; }
	State = NewState;
	if (bLogEvents) { UE_LOG(LogWEVORA, Log, TEXT("Spell state: %s"), *UEnum::GetValueAsString(State)); }
	OnSpellPresentationChanged.Broadcast(State, Context);
}

void UWEVORASpellWeavingComponent::BeginWeave()
{
	if (!bCombatInputEnabled) { return; }
	if (State != EWEVORAWeavingState::Idle || GetCooldownRemaining() > 0.0f) { return; }
	ClearGesture();
	SetState(EWEVORAWeavingState::Weaving);
}

float UWEVORASpellWeavingComponent::GetCooldownRemaining() const
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	return float(FMath::Max(0.0, NextAttackTime - Now));
}

float UWEVORASpellWeavingComponent::GetChargeAlpha() const
{
	if (!bAttackHeld) { return 0.0f; }
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	return FMath::Clamp(float(Now - AttackStartTime) / FMath::Max(0.01f, MaxChargeTime), 0.0f, 1.0f);
}

void UWEVORASpellWeavingComponent::BeginAttack()
{
	if (!bEnableLegacyNormalAttack || !bCombatInputEnabled) { return; }
	if (State != EWEVORAWeavingState::Idle || GetCooldownRemaining() > 0.0f) { return; }
	AttackStartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	bAttackHeld = true;
	BeginWeave();
}

void UWEVORASpellWeavingComponent::ReleaseAttack()
{
	if (!bEnableLegacyNormalAttack || !bAttackHeld) { return; }
	if (State != EWEVORAWeavingState::Weaving) { CancelWeave(); return; }
	Context.Gesture = EWEVORAGesture::Thrust;
	Context.ChargeAlpha = GetChargeAlpha();
	Context.ChargeDuration = Context.ChargeAlpha * FMath::Max(0.01f, MaxChargeTime);
	SetState(EWEVORAWeavingState::ReadyToCast);
	ReleaseWeave();
}

void UWEVORASpellWeavingComponent::BeginQuickShape()
{
	if (!bCombatInputEnabled || GetCooldownRemaining() > 0.0f) { return; }
	// Pressing E again replaces a held composition, without firing the old one.
	if (State == EWEVORAWeavingState::ReadyToCast) { CancelWeave(); }
	if (State != EWEVORAWeavingState::Idle) { return; }
	bQuickShapeHeld = true;
	BeginWeave();
	if (!bStructureWeaving) { BeginShape(); }
}

void UWEVORASpellWeavingComponent::EndQuickShape()
{
	if (!bQuickShapeHeld) { return; }
	bQuickShapeHeld = false;
	if (bStructureWeaving) { EndStructureWeave(); return; }
	EndShape();
	// E release completes composition, never fires. Keep a recognized spell ready for aiming.
	if (State != EWEVORAWeavingState::ReadyToCast) { CancelWeave(); }
}

void UWEVORASpellWeavingComponent::FirePreparedSpell()
{
	if (bStructureWeaving)
	{
		// While E is held LMB weaves; once the structure is held LMB fires it. A click in between does nothing.
		if (bQuickShapeHeld && State == EWEVORAWeavingState::Weaving) { WeaveSelectedElement(); }
		else if (State == EWEVORAWeavingState::ReadyToCast) { FireStructure(); }
		return;
	}
	if (!bCombatInputEnabled || GetCooldownRemaining() > 0.0f) { return; }
	// Fast cast: LMB during E hold recognizes the current shape before casting.
	if (bQuickShapeHeld && State == EWEVORAWeavingState::Shaping)
	{
		EndShape();
		if (State != EWEVORAWeavingState::ReadyToCast)
		{
			// Ignore an incomplete click; E can continue recording a fresh gesture.
			BeginShape();
			return;
		}
	}
	// Empty clicks never produce an unprepared normal attack.
	if (State == EWEVORAWeavingState::ReadyToCast) { ReleaseWeave(); }
}

void UWEVORASpellWeavingComponent::ToggleStructureWeaving()
{
	CancelWeave();
	bStructureWeaving = !bStructureWeaving;
	if (bStructureWeaving && !FWEVORAWeaveStructure::IsWeavable(Context.Element, WeaveLaws)) { CycleElement(); }
	if (bLogEvents) { UE_LOG(LogWEVORA, Log, TEXT("Structure weaving: %s"), bStructureWeaving ? TEXT("on") : TEXT("off")); }
	OnSpellPresentationChanged.Broadcast(State, Context);
}

EWEVORAWeaveResult UWEVORASpellWeavingComponent::WeaveSelectedElement()
{
	LastWeaveTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	// Not a weave attempt on a live structure (wrong mode/state, or element locked by the run): reject as unsupported.
	LastWeaveResult = EWEVORAWeaveResult::UnsupportedElement;
	if (!bStructureWeaving || !bCombatInputEnabled || State != EWEVORAWeavingState::Weaving) { return LastWeaveResult; }
	if (bRestrictElements && !AvailableElements.Contains(Context.Element)) { return LastWeaveResult; }
	LastWeaveResult = Structure.Weave(Context.Element, WeaveLaws);
	if (bLogEvents)
	{
		UE_LOG(LogWEVORA, Log, TEXT("Weave %s: %s (strands=%d)"), *UEnum::GetValueAsString(Context.Element),
			*UEnum::GetValueAsString(LastWeaveResult), Structure.Strands.Num());
	}
	OnSpellPresentationChanged.Broadcast(State, Context);
	return LastWeaveResult;
}

bool UWEVORASpellWeavingComponent::PreviewNextWeave(FWEVORAWeaveStructure& OutPreview) const
{
	OutPreview = Structure;
	if (bRestrictElements && !AvailableElements.Contains(Context.Element)) { return false; }
	return OutPreview.Weave(Context.Element, WeaveLaws) == EWEVORAWeaveResult::Woven;
}

void UWEVORASpellWeavingComponent::EndStructureWeave()
{
	// E release holds a non-empty structure for aiming. A bare flow of mana is not a spell.
	if (State == EWEVORAWeavingState::Weaving && Structure.IsCastable()) { SetState(EWEVORAWeavingState::ReadyToCast); }
	else { CancelWeave(); }
}

void UWEVORASpellWeavingComponent::FireStructure()
{
	if (!bCombatInputEnabled || State != EWEVORAWeavingState::ReadyToCast || !Structure.IsCastable()
		|| GetCooldownRemaining() > 0.0f) { return; }
	if (bRestrictElements)
	{
		for (const EWEVORASpellElement Step : Structure.Steps)
		{
			if (!AvailableElements.Contains(Step)) { CancelWeave(); return; }
		}
	}
	const FWEVORAWeaveStructure Cast = Structure;
	LastCastContext = FWEVORASpellContext();
	LastCastContext.Element = Cast.Steps.Last();
	LastCastContext.Gesture = EWEVORAGesture::Thrust;
	bHasLastCast = true;
	NextAttackTime = (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) + FMath::Max(0.0f, AttackCooldown);
	// Reset before broadcasting so listeners can safely begin a new weave.
	CancelWeave();
	if (bLogEvents) { UE_LOG(LogWEVORA, Log, TEXT("Cast structure: %d weaves, %d strands"), Cast.Steps.Num(), Cast.Strands.Num()); }
	OnStructureCast.Broadcast(Cast);
}

void UWEVORASpellWeavingComponent::CycleElement()
{
	if (!bCombatInputEnabled) { return; }
	if (AvailableElements.IsEmpty()) { return; }
	const int32 CurrentIndex = AvailableElements.IndexOfByKey(Context.Element);
	// Structure weaving offers only elements that have a law; the others would be rejected anyway.
	for (int32 Offset = 1; Offset <= AvailableElements.Num(); ++Offset)
	{
		const EWEVORASpellElement Next = AvailableElements[(CurrentIndex + Offset) % AvailableElements.Num()];
		if (bStructureWeaving && !FWEVORAWeaveStructure::IsWeavable(Next, WeaveLaws)) { continue; }
		Context.Element = Next;
		break;
	}
	if (bLogEvents) { UE_LOG(LogWEVORA, Log, TEXT("Spell element: %s"), *UEnum::GetValueAsString(Context.Element)); }
	OnSpellPresentationChanged.Broadcast(State, Context);
}

void UWEVORASpellWeavingComponent::BeginShape()
{
	if (State != EWEVORAWeavingState::Weaving && State != EWEVORAWeavingState::ReadyToCast) { return; }
	ClearGesture();
	ShapeStartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	SetState(EWEVORAWeavingState::Shaping);
}

void UWEVORASpellWeavingComponent::RecordLook(FVector2D LookDelta)
{
	if (State != EWEVORAWeavingState::Shaping) { return; }
	if (!FMath::IsFinite(LookDelta.X) || !FMath::IsFinite(LookDelta.Y)) { return; }
	if (bInvertLookY) { LookDelta.Y *= -1.0f; }
	Recorder.Record(LookDelta, Thresholds.MinimumSampleDistance);
	OnGestureSample.Broadcast(LookDelta);
}

void UWEVORASpellWeavingComponent::EndShape()
{
	if (State != EWEVORAWeavingState::Shaping) { return; }
	const EWEVORASpellElement Element = Context.Element;
	const float Duration = GetWorld() ? float(GetWorld()->GetTimeSeconds() - ShapeStartTime) : 0.0f;
	Context = Recorder.Recognize(Thresholds, Duration);
	Context.Element = Element;
	if (bLogEvents) { UE_LOG(LogWEVORA, Log, TEXT("Shape: %s, magnitude=%.2f duration=%.3f"), *UEnum::GetValueAsString(Context.Gesture), Context.GestureMagnitude, Context.GestureDuration); }
	SetState(Context.Gesture == EWEVORAGesture::None ? EWEVORAWeavingState::Weaving : EWEVORAWeavingState::ReadyToCast);
}

void UWEVORASpellWeavingComponent::ReleaseWeave()
{
	if (!bCombatInputEnabled || (bRestrictElements && !AvailableElements.Contains(Context.Element))) { CancelWeave(); return; }
	if (State != EWEVORAWeavingState::ReadyToCast || Context.Gesture == EWEVORAGesture::None || GetCooldownRemaining() > 0.0f)
	{
		CancelWeave();
		return;
	}
	const FWEVORASpellContext CastContext = Context;
	LastCastContext = CastContext;
	bHasLastCast = true;
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	NextAttackTime = Now + FMath::Max(0.0f, AttackCooldown);
	// Reset before broadcasting so Blueprint callbacks can safely begin a new weave.
	CancelWeave();
	if (bLogEvents)
	{
		UE_LOG(LogWEVORA, Log, TEXT("Cast: %s + %s direction=(%.3f, %.3f) magnitude=%.2f duration=%.3f"),
			*UEnum::GetValueAsString(CastContext.Element), *UEnum::GetValueAsString(CastContext.Gesture),
			CastContext.GestureDirection.X, CastContext.GestureDirection.Y, CastContext.GestureMagnitude, CastContext.GestureDuration);
	}
	OnSpellCast.Broadcast(CastContext);
}

void UWEVORASpellWeavingComponent::CancelWeave()
{
	const bool bWasIdle = State == EWEVORAWeavingState::Idle;
	bAttackHeld = false;
	bQuickShapeHeld = false;
	ClearGesture();
	SetState(EWEVORAWeavingState::Idle);
	// Explicit cancellation also stops an idle selection preview.
	if (bWasIdle) { OnSpellPresentationChanged.Broadcast(State, Context); }
}

void UWEVORASpellWeavingComponent::ResetCombat()
{
	CancelWeave();
	NextAttackTime = AttackStartTime = ShapeStartTime = 0;
	bHasLastCast = false;
	Context.Element = AvailableElements.IsEmpty() ? EWEVORASpellElement::Fire : AvailableElements[0];
	LastCastContext = FWEVORASpellContext();
	OnSpellPresentationChanged.Broadcast(State, Context);
}

uint64 UWEVORASpellWeavingComponent::DebugKey() const
{
	return uint64(GetUniqueID()) | (uint64(1) << 32);
}

void UWEVORASpellWeavingComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!GEngine) { return; }
	if (!bShowDebug || !Pawn || !Pawn->IsLocallyControlled())
	{
		GEngine->RemoveOnScreenDebugMessage(DebugKey());
		return;
	}
	const FString Result = bHasLastCast
		? UEnum::GetValueAsString(LastCastContext.Element) + TEXT(" + ") + UEnum::GetValueAsString(LastCastContext.Gesture)
		: TEXT("None");
	GEngine->AddOnScreenDebugMessage(DebugKey(), 0.15f, FColor::Cyan,
		FString::Printf(TEXT("Spell: %s\nElement: %s\nGesture: %s\nLast Cast: %s"),
			*UEnum::GetValueAsString(State), *UEnum::GetValueAsString(Context.Element), *UEnum::GetValueAsString(Context.Gesture), *Result));
}

void UWEVORASpellWeavingComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GEngine) { GEngine->RemoveOnScreenDebugMessage(DebugKey()); }
	CancelWeave();
	Super::EndPlay(EndPlayReason);
}
