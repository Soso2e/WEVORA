#pragma once

#include "CoreMinimal.h"
#include "Spell/WEVORASpellTypes.h"
#include "WEVORAWeaveStructure.generated.h"

/**
 * Spell Weaving 01: a spell is a structure grown by applying element LAWS in the order they are woven.
 * There is no recipe table. Two principles only (experimental, not final):
 *   Fire = concentrate: the strand being woven (the cursor) gains heat.
 *   Wind = divide:      the cursor strand splits into left / centre / right. Flow and heat are SHARED
 *                       between the three, never copied. Weaving continues on the centre strand.
 * Order matters because every law acts on whatever the cursor strand is at that moment.
 */
UENUM(BlueprintType)
enum class EWEVORAWeaveResult : uint8 { Woven, UnsupportedElement, StepLimit };

/** What a strand does on arrival: a main nature and, if it is both hot and windborne, a second one. */
struct FWEVORAStrandNature
{
	EWEVORASpellElement Primary = EWEVORASpellElement::Wind;
	float PrimaryPower = 0.0f;
	float SecondaryPower = 0.0f; // Wind riding on a fire strand; 0 if none.
};

/** One line of mana inside the structure. */
USTRUCT(BlueprintType)
struct WEVORA_API FWEVORAWeaveStrand
{
	GENERATED_BODY()
	/** Horizontal angle from the aim direction (degrees, + is right). */
	UPROPERTY(BlueprintReadOnly, Category="Weave")
	float YawDegrees = 0.0f;
	/** Share of the original mana flow. All strands always sum to 1. */
	UPROPERTY(BlueprintReadOnly, Category="Weave")
	float Flow = 1.0f;
	/** Heat carried by this strand. Fire adds it, branching divides it. */
	UPROPERTY(BlueprintReadOnly, Category="Weave")
	float Heat = 0.0f;
	/** How many times this lineage has branched. > 0 means the strand is carried by wind. */
	UPROPERTY(BlueprintReadOnly, Category="Weave")
	int32 Depth = 0;
	/** Projectile speed multiplier. Lightning accelerates the strand; branching copies it (speed is not a shared quantity). */
	UPROPERTY(BlueprintReadOnly, Category="Weave")
	float Speed = 1.0f;

	bool IsWindborne() const { return Depth > 0; }
	bool IsCharged() const { return Speed > 1.0f; }
	/** Heat makes the strand fire, with power = its heat. Wind power = its share of flow. */
	FWEVORAStrandNature GetNature() const
	{
		FWEVORAStrandNature Nature;
		if (Heat > 0.0f)
		{
			Nature.Primary = EWEVORASpellElement::Fire;
			Nature.PrimaryPower = Heat;
			Nature.SecondaryPower = IsWindborne() ? Flow : 0.0f;
		}
		else if (IsCharged()) { Nature.Primary = EWEVORASpellElement::Lightning; Nature.PrimaryPower = Flow; }
		else { Nature.PrimaryPower = Flow; }
		return Nature;
	}
};

/** Tunable constants of the experimental laws. */
USTRUCT(BlueprintType)
struct WEVORA_API FWEVORAWeaveLaws
{
	GENERATED_BODY()
	/** Fire: heat added to the cursor strand per weave. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weave", meta=(ClampMin="0.01"))
	float HeatPerFire = 1.0f;
	/** Wind: yaw between the centre strand and its side strands on the first branch. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weave", meta=(ClampMin="1", ClampMax="60"))
	float BranchAngle = 24.0f;
	/** Each further branch of the same lineage narrows the angle, so 2 winds make an even 5-way fan. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weave", meta=(ClampMin="0.1", ClampMax="1"))
	float BranchAngleFalloff = 0.5f;
	/** Weaves allowed in one spell. 4 winds = 9 strands. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weave", meta=(ClampMin="1", ClampMax="5"))
	int32 MaxSteps = 4;
	/** Lightning law, opt-in so Weaving 01 stays Fire/Wind unless a mode (POP!) enables it: accelerate the cursor strand. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weave")
	bool bLightningLaw = false;
	/** Lightning: speed multiplier added to the cursor strand per weave (1 = twice as fast). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weave", meta=(ClampMin="0.1", ClampMax="4"))
	float SpeedPerLightning = 1.0f;
};

/** A woven spell: strands plus the cursor that marks where weaving continues. */
USTRUCT(BlueprintType)
struct WEVORA_API FWEVORAWeaveStructure
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly, Category="Weave")
	TArray<FWEVORAWeaveStrand> Strands;
	UPROPERTY(BlueprintReadOnly, Category="Weave")
	TArray<EWEVORASpellElement> Steps;
	/** Index into Strands of the part currently being woven. */
	UPROPERTY(BlueprintReadOnly, Category="Weave")
	int32 Cursor = 0;

	FWEVORAWeaveStructure() { Reset(); }
	/** Back to a single, attribute-less flow of mana. */
	void Reset();
	/** Applies one element's law to the cursor strand. Leaves the structure untouched on rejection. */
	EWEVORAWeaveResult Weave(EWEVORASpellElement Element, const FWEVORAWeaveLaws& Laws);
	static bool IsWeavable(EWEVORASpellElement Element);
	/** Same, but Lightning counts when the laws enable it. */
	static bool IsWeavable(EWEVORASpellElement Element, const FWEVORAWeaveLaws& Laws);
	/** A spell needs at least one weave; a bare flow of mana has no nature to cast. */
	bool IsCastable() const { return !Steps.IsEmpty(); }
	float TotalFlow() const;
	float TotalHeat() const;
};
