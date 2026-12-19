#include "Spell/WEVORAWeaveStructure.h"

void FWEVORAWeaveStructure::Reset()
{
	Strands.Reset();
	Strands.Add(FWEVORAWeaveStrand());
	Steps.Reset();
	Cursor = 0;
}

bool FWEVORAWeaveStructure::IsWeavable(EWEVORASpellElement Element)
{
	return Element == EWEVORASpellElement::Fire || Element == EWEVORASpellElement::Wind;
}

bool FWEVORAWeaveStructure::IsWeavable(EWEVORASpellElement Element, const FWEVORAWeaveLaws& Laws)
{
	return IsWeavable(Element) || (Element == EWEVORASpellElement::Lightning && Laws.bLightningLaw);
}

EWEVORAWeaveResult FWEVORAWeaveStructure::Weave(EWEVORASpellElement Element, const FWEVORAWeaveLaws& Laws)
{
	if (!IsWeavable(Element, Laws)) { return EWEVORAWeaveResult::UnsupportedElement; }
	if (Steps.Num() >= FMath::Max(1, Laws.MaxSteps) || !Strands.IsValidIndex(Cursor)) { return EWEVORAWeaveResult::StepLimit; }
	if (Element == EWEVORASpellElement::Fire)
	{
		Strands[Cursor].Heat += Laws.HeatPerFire;
	}
	else if (Element == EWEVORASpellElement::Lightning)
	{
		Strands[Cursor].Speed += Laws.SpeedPerLightning;
	}
	else
	{
		// Copy by value first: Insert may reallocate and the original slot is replaced by its three parts.
		const FWEVORAWeaveStrand Parent = Strands[Cursor];
		const float Angle = Laws.BranchAngle * FMath::Pow(Laws.BranchAngleFalloff, float(Parent.Depth));
		FWEVORAWeaveStrand Part = Parent;
		Part.Flow = Parent.Flow / 3.0f;
		Part.Heat = Parent.Heat / 3.0f;
		Part.Depth = Parent.Depth + 1;
		FWEVORAWeaveStrand Left = Part, Right = Part;
		Left.YawDegrees = Parent.YawDegrees - Angle;
		Right.YawDegrees = Parent.YawDegrees + Angle;
		Strands[Cursor] = Left;
		Strands.Insert(Part, Cursor + 1);
		Strands.Insert(Right, Cursor + 2);
		++Cursor; // Weaving continues on the centre strand.
	}
	Steps.Add(Element);
	return EWEVORAWeaveResult::Woven;
}

float FWEVORAWeaveStructure::TotalFlow() const
{
	float Sum = 0.0f;
	for (const FWEVORAWeaveStrand& Strand : Strands) { Sum += Strand.Flow; }
	return Sum;
}

float FWEVORAWeaveStructure::TotalHeat() const
{
	float Sum = 0.0f;
	for (const FWEVORAWeaveStrand& Strand : Strands) { Sum += Strand.Heat; }
	return Sum;
}
