#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Spell/WEVORAWeaveStructure.h"
#include "Spell/WEVORASpellWeavingComponent.h"

// Spell Weaving 01 tests. Pure logic: no world, no Blueprint, no saved assets.
namespace
{
	/** "FW" = weave Fire, then Wind. */
	FWEVORAWeaveStructure Woven(const TCHAR* Order, const FWEVORAWeaveLaws& Laws = FWEVORAWeaveLaws())
	{
		FWEVORAWeaveStructure Result;
		for (const TCHAR* Char = Order; *Char; ++Char)
		{
			Result.Weave(*Char == TEXT('F') ? EWEVORASpellElement::Fire : EWEVORASpellElement::Wind, Laws);
		}
		return Result;
	}

	TArray<float> Yaws(const FWEVORAWeaveStructure& Structure)
	{
		TArray<float> Result;
		for (const FWEVORAWeaveStrand& Strand : Structure.Strands) { Result.Add(Strand.YawDegrees); }
		return Result;
	}

	int32 HotStrands(const FWEVORAWeaveStructure& Structure)
	{
		int32 Count = 0;
		for (const FWEVORAWeaveStrand& Strand : Structure.Strands) { Count += Strand.Heat > 0.0f; }
		return Count;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWEVORAWeaveOrderTest, "WEVORA.Spell.Weave.OrderChangesResult",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWEVORAWeaveOrderTest::RunTest(const FString& Parameters)
{
	const FWEVORAWeaveLaws Laws;
	const float A = Laws.BranchAngle;

	const FWEVORAWeaveStructure Fire = Woven(TEXT("F"));
	TestEqual(TEXT("Fire: one strand"), Fire.Strands.Num(), 1);
	TestEqual(TEXT("Fire: it is hot"), Fire.Strands[0].Heat, Laws.HeatPerFire);

	const FWEVORAWeaveStructure Wind = Woven(TEXT("W"));
	TestEqual(TEXT("Wind: three strands"), Wind.Strands.Num(), 3);
	TestEqual(TEXT("Wind: no heat"), HotStrands(Wind), 0);

	const FWEVORAWeaveStructure FireFire = Woven(TEXT("FF"));
	TestEqual(TEXT("Fire->Fire: still one strand"), FireFire.Strands.Num(), 1);
	TestEqual(TEXT("Fire->Fire: heat concentrated"), FireFire.Strands[0].Heat, 2.0f * Laws.HeatPerFire);

	// Same two elements, opposite order, different structure.
	const FWEVORAWeaveStructure FireWind = Woven(TEXT("FW"));
	const FWEVORAWeaveStructure WindFire = Woven(TEXT("WF"));
	TestEqual(TEXT("Fire->Wind: three strands"), FireWind.Strands.Num(), 3);
	TestEqual(TEXT("Fire->Wind: every strand carries fire"), HotStrands(FireWind), 3);
	TestEqual(TEXT("Wind->Fire: three strands"), WindFire.Strands.Num(), 3);
	TestEqual(TEXT("Wind->Fire: only the centre carries fire"), HotStrands(WindFire), 1);
	TestTrue(TEXT("Wind->Fire: the hot strand is the centre one"), WindFire.Strands[1].Heat > 0.0f && FMath::IsNearlyZero(WindFire.Strands[1].YawDegrees));
	TestTrue(TEXT("Wind->Fire: centre heat is concentrated (more than a Fire->Wind strand)"),
		WindFire.Strands[1].Heat > FireWind.Strands[1].Heat * 2.0f);
	TestTrue(TEXT("Same directions, different content"), Yaws(FireWind) == Yaws(WindFire));

	const FWEVORAWeaveStructure WindWind = Woven(TEXT("WW"));
	TestEqual(TEXT("Wind->Wind: five strands"), WindWind.Strands.Num(), 5);
	const TArray<float> Fan = Yaws(WindWind);
	const float Expected[] = {-A, -A * Laws.BranchAngleFalloff, 0.0f, A * Laws.BranchAngleFalloff, A};
	for (int32 Index = 0; Index < 5; ++Index) { TestEqual(*FString::Printf(TEXT("Wind->Wind fan %d"), Index), Fan[Index], Expected[Index]); }

	// Weaving continues on the centre strand, so a later fire lands in the middle of the fan.
	const FWEVORAWeaveStructure Deep = Woven(TEXT("WWF"));
	TestEqual(TEXT("Wind->Wind->Fire: one hot strand"), HotStrands(Deep), 1);
	TestTrue(TEXT("...at the centre"), Deep.Strands[2].Heat > 0.0f);
	TestEqual(TEXT("Cursor tracks the centre"), Deep.Cursor, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWEVORAWeaveConservationTest, "WEVORA.Spell.Weave.BranchSharesPower",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWEVORAWeaveConservationTest::RunTest(const FString& Parameters)
{
	const FWEVORAWeaveLaws Laws;
	// Every order of up to MaxSteps weaves: branching must never create flow or heat.
	for (int32 Length = 1; Length <= Laws.MaxSteps; ++Length)
	{
		for (int32 Bits = 0; Bits < (1 << Length); ++Bits)
		{
			FString Order;
			int32 Fires = 0;
			for (int32 Step = 0; Step < Length; ++Step)
			{
				const bool bFire = (Bits >> Step) & 1;
				Fires += bFire;
				Order += bFire ? TEXT("F") : TEXT("W");
			}
			const FWEVORAWeaveStructure S = Woven(*Order, Laws);
			TestEqual(*FString::Printf(TEXT("%s: all steps accepted"), *Order), S.Steps.Num(), Length);
			TestTrue(*FString::Printf(TEXT("%s: total flow stays 1"), *Order), FMath::IsNearlyEqual(S.TotalFlow(), 1.0f, 1e-4f));
			TestTrue(*FString::Printf(TEXT("%s: heat comes only from fire weaves"), *Order),
				FMath::IsNearlyEqual(S.TotalHeat(), Fires * Laws.HeatPerFire, 1e-4f));
			float TotalPower = 0.0f;
			for (const FWEVORAWeaveStrand& Strand : S.Strands)
			{
				const FWEVORAStrandNature Nature = Strand.GetNature();
				TestTrue(*FString::Printf(TEXT("%s: strand has power"), *Order), Nature.PrimaryPower > 0.0f);
				// A strand's wind never exceeds its flow share.
				TestTrue(*FString::Printf(TEXT("%s: no free duplication"), *Order),
					(Nature.Primary == EWEVORASpellElement::Wind ? Nature.PrimaryPower : Nature.SecondaryPower) <= Strand.Flow + 1e-4f);
				TotalPower += Nature.Primary == EWEVORASpellElement::Wind ? Nature.PrimaryPower : Nature.SecondaryPower;
			}
			TestTrue(*FString::Printf(TEXT("%s: total wind power <= 1"), *Order), TotalPower <= 1.0f + 1e-4f);
		}
	}
	// More bolts is not stronger: the 5-way's single strand is weaker than the 3-way's.
	TestTrue(TEXT("5-way strands are thinner than 3-way strands"), Woven(TEXT("WW")).Strands[2].Flow < Woven(TEXT("W")).Strands[1].Flow);

	// How a strand will be delivered.
	const FWEVORAStrandNature Burning = Woven(TEXT("FW")).Strands[1].GetNature();
	TestEqual(TEXT("Fire->Wind strand: fire with wind riding on it"), Burning.Primary, EWEVORASpellElement::Fire);
	TestTrue(TEXT("Fire->Wind strand: second nature present"), Burning.SecondaryPower > 0.0f);
	const FWEVORAWeaveStructure WindFire = Woven(TEXT("WF"));
	TestEqual(TEXT("Wind->Fire side: pure wind"), WindFire.Strands[0].GetNature().Primary, EWEVORASpellElement::Wind);
	TestEqual(TEXT("Wind->Fire side: no second nature"), WindFire.Strands[0].GetNature().SecondaryPower, 0.0f);
	const FWEVORAStrandNature Lone = Woven(TEXT("F")).Strands[0].GetNature();
	TestEqual(TEXT("Lone fire keeps the existing power of 1"), Lone.PrimaryPower, 1.0f);
	TestEqual(TEXT("Lone fire has no wind"), Lone.SecondaryPower, 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWEVORAWeaveRejectTest, "WEVORA.Spell.Weave.RejectsInvalid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWEVORAWeaveRejectTest::RunTest(const FString& Parameters)
{
	FWEVORAWeaveLaws Laws;
	FWEVORAWeaveStructure S;
	TestFalse(TEXT("A bare flow of mana is not castable"), S.IsCastable());
	TestEqual(TEXT("Element without a law is rejected"), S.Weave(EWEVORASpellElement::Lightning, Laws), EWEVORAWeaveResult::UnsupportedElement);
	TestFalse(TEXT("Rejected weave changes nothing"), S.IsCastable());
	TestEqual(TEXT("Still one strand"), S.Strands.Num(), 1);

	Laws.MaxSteps = 2;
	S.Weave(EWEVORASpellElement::Wind, Laws);
	S.Weave(EWEVORASpellElement::Wind, Laws);
	const int32 Strands = S.Strands.Num();
	TestEqual(TEXT("Step limit rejects the third weave"), S.Weave(EWEVORASpellElement::Fire, Laws), EWEVORAWeaveResult::StepLimit);
	TestEqual(TEXT("Rejected weave keeps the structure"), S.Strands.Num(), Strands);
	TestEqual(TEXT("Rejected weave keeps the steps"), S.Steps.Num(), 2);
	TestEqual(TEXT("Rejected weave adds no heat"), S.TotalHeat(), 0.0f);

	// Component level: input that cannot make a spell must not leave a held spell.
	UWEVORASpellWeavingComponent* C = NewObject<UWEVORASpellWeavingComponent>();
	C->bLogEvents = false;
	C->AttackCooldown = 0.0f; // No world time in this test.
	C->bStructureWeaving = true;
	C->FirePreparedSpell();
	TestEqual(TEXT("LMB with nothing woven does nothing"), C->State, EWEVORAWeavingState::Idle);
	C->BeginQuickShape();
	TestEqual(TEXT("E starts weaving, not gesture drawing"), C->State, EWEVORAWeavingState::Weaving);
	C->EndQuickShape();
	TestEqual(TEXT("E released with no weave cancels"), C->State, EWEVORAWeavingState::Idle);

	C->BeginQuickShape();
	C->CycleElement();
	TestTrue(TEXT("Q offers only elements that have a law"), FWEVORAWeaveStructure::IsWeavable(C->Context.Element));
	C->Context.Element = EWEVORASpellElement::Lightning; // As if selected before structure mode.
	TestEqual(TEXT("Lightning cannot be woven"), C->WeaveSelectedElement(), EWEVORAWeaveResult::UnsupportedElement);
	C->EndQuickShape();
	TestEqual(TEXT("Rejected weave leaves nothing to hold"), C->State, EWEVORAWeavingState::Idle);

	C->Context.Element = EWEVORASpellElement::Fire;
	C->bRestrictElements = true;
	C->AvailableElements = { EWEVORASpellElement::Wind };
	C->BeginQuickShape();
	TestEqual(TEXT("Element locked by the run cannot be woven"), C->WeaveSelectedElement(), EWEVORAWeaveResult::UnsupportedElement);
	TestFalse(TEXT("...and nothing was woven"), C->Structure.IsCastable());
	C->CancelWeave();
	TestEqual(TEXT("Not weaving: WeaveSelectedElement is refused"), C->WeaveSelectedElement(), EWEVORAWeaveResult::UnsupportedElement);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWEVORAWeaveFlowTest, "WEVORA.Spell.Weave.InputFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FWEVORAWeaveFlowTest::RunTest(const FString& Parameters)
{
	UWEVORASpellWeavingComponent* C = NewObject<UWEVORASpellWeavingComponent>();
	C->bLogEvents = false;
	C->AttackCooldown = 0.0f;
	TestFalse(TEXT("Gesture flow stays the default"), C->bStructureWeaving);
	C->ToggleStructureWeaving();
	TestTrue(TEXT("Toggle enters structure weaving"), C->bStructureWeaving);

	// Fire (selected) -> Q -> Wind, with E held throughout.
	C->BeginQuickShape();
	C->FirePreparedSpell();
	C->CycleElement();
	TestEqual(TEXT("Q selected wind"), C->Context.Element, EWEVORASpellElement::Wind);
	C->FirePreparedSpell();
	TestEqual(TEXT("Two weaves recorded in order"), C->Structure.Steps.Num(), 2);
	TestEqual(TEXT("First was fire"), C->Structure.Steps[0], EWEVORASpellElement::Fire);
	TestEqual(TEXT("Second was wind"), C->Structure.Steps[1], EWEVORASpellElement::Wind);
	TestEqual(TEXT("Fire->Wind makes three burning strands"), HotStrands(C->Structure), 3);
	FWEVORAWeaveStructure Preview;
	C->PreviewNextWeave(Preview);
	TestEqual(TEXT("Preview shows five strands"), Preview.Strands.Num(), 5);
	TestEqual(TEXT("Preview does not change the real structure"), C->Structure.Strands.Num(), 3);
	C->EndQuickShape();
	TestEqual(TEXT("E release holds the structure"), C->State, EWEVORAWeavingState::ReadyToCast);
	TestEqual(TEXT("Held structure is kept"), C->Structure.Steps.Num(), 2);
	C->FirePreparedSpell();
	TestEqual(TEXT("LMB fires and returns to idle"), C->State, EWEVORAWeavingState::Idle);
	TestEqual(TEXT("Structure is consumed"), C->Structure.Steps.Num(), 0);
	TestEqual(TEXT("Cast recorded"), C->LastCastContext.Element, EWEVORASpellElement::Wind);

	// Cancel (dodge etc.) drops a held structure.
	C->BeginQuickShape();
	C->FirePreparedSpell();
	C->EndQuickShape();
	C->CancelWeave();
	TestEqual(TEXT("Cancel returns to idle"), C->State, EWEVORAWeavingState::Idle);
	TestEqual(TEXT("Cancel clears the structure"), C->Structure.Steps.Num(), 0);

	// E again replaces a held structure instead of adding to it.
	C->BeginQuickShape();
	C->FirePreparedSpell();
	C->EndQuickShape();
	C->BeginQuickShape();
	TestEqual(TEXT("Starting again begins from plain mana"), C->Structure.Steps.Num(), 0);
	C->CancelWeave();

	C->ToggleStructureWeaving();
	TestFalse(TEXT("Toggle returns to the gesture flow"), C->bStructureWeaving);
	return true;
}
#endif
