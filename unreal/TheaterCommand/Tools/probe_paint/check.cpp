// The reading of tc.Speed.ProbePaint (Source/TheaterCommand/Campaign/ProbePaint.h), proved without the engine.
// Built and run by run.sh beside it; it prints a line a check and ends with 1 where any fails.
#include "Campaign/ProbePaint.h"

#include <cstdio>

namespace
{
	int Failed = 0;

	void Check(bool bHolds, const char* What)
	{
		std::printf("  %s  %s\n", bHolds ? "ok  " : "FAIL", What);
		if (!bHolds) ++Failed;
	}

	bool Refused(const char* Said, const char* Because)
	{
		std::vector<ProbePaint::Ask> Asks{ ProbePaint::Ask{} };
		std::string Why;
		const bool bRead = ProbePaint::Read(Said, Asks, &Why);
		return !bRead && Asks.empty() && Why.find(Because) != std::string::npos;
	}
}

int main()
{
	std::vector<ProbePaint::Ask> Asks;
	std::string Why;

	Check(ProbePaint::Read("FieldHow.x:1", Asks, &Why) && Asks.size() == 1 && Asks[0].Name == "FieldHow" && Asks[0].Part == 0 && Asks[0].Value == 1.0f,
		"the snow row's own word, FieldHow.x:1, is one ask: the first part of FieldHow made 1");
	Check(ProbePaint::Read("FieldHow.x:1+FieldUnder.w:0.5+Field_2.b:-0.25", Asks) && Asks.size() == 3 && Asks[1].Name == "FieldUnder" && Asks[1].Part == 3 && Asks[1].Value == 0.5f
		&& Asks[2].Name == "Field_2" && Asks[2].Part == 2 && Asks[2].Value == -0.25f,
		"several are joined by plus signs, in the order said; r g b a name the same four parts as x y z w");
	Check(ProbePaint::Read("FieldHow.x:1+FieldHow.y:0", Asks) && Asks.size() == 2 && ProbePaint::Names(Asks).size() == 1,
		"two parts of one number are two asks of one name");

	Check(ProbePaint::Read("FieldHow.x:1@1.25", Asks) && Asks.size() == 1 && Asks[0].Value == 1.0f && Asks[0].bOnly && Asks[0].Was == 1.25f,
		"the snow row's own word says where: FieldHow.x:1@1.25, made 1 only where it is 1.25");
	Check(ProbePaint::Read("FieldHow.x:1", Asks) && !Asks[0].bOnly, "a word that does not say where is laid wherever the number was told");
	Check(Refused("FieldHow.x:1@", "no plain number") && Refused("FieldHow.x:1@snow", "no plain number") && Refused("FieldHow.x:@1.25", "no plain number") && Refused("FieldHow.x:1@1.25@2", "no plain number"),
		"a where that is no plain number is not read");

	Check(Refused("", "nothing is said"), "an empty word is not read");
	Check(Refused("FieldHow.x", "no value"), "a word with no value is not read");
	Check(Refused("FieldHow:1", "names no part"), "a number with no part is not read");
	Check(Refused("FieldHow.q:1", "names no part"), "a part that is none of the four is not read");
	Check(Refused("FieldHow.xy:1", "names no part"), "two parts in one ask are not read");
	Check(Refused(".x:1", "names no part"), "a part of no number is not read");
	Check(Refused("Field How.x:1", "no number's name"), "a name with a space in it is not read");
	Check(Refused("FieldHow.x:1e3", "no plain number") && Refused("FieldHow.x:", "no plain number") && Refused("FieldHow.x:1.2.3", "no plain number") && Refused("FieldHow.x:-", "no plain number"),
		"a value that is no plain number is not read (no exponent: a plus sign only ever joins)");
	Check(Refused("FieldHow.x:1+FieldHow.r:2", "asked twice"), "the same part asked twice, by either of its letters, is not read");
	Check(Refused("FieldHow.x:1+", "no value") && Refused("+FieldHow.x:1", "no value") && Refused("FieldHow.x:1+Other.y", "no value"),
		"one misspelt ask among good ones and nothing is read: a measurement that half acts prices nothing");

	ProbePaint::Read("FieldHow.x:1", Asks);
	float Mud[4] = { 1.25f, 0.6f, 2.2f, 0.16f };
	Check(ProbePaint::Lay(Asks, "FieldHow", Mud) && Mud[0] == 1.0f && Mud[1] == 0.6f && Mud[2] == 2.2f && Mud[3] == 0.16f,
		"snow in rags and mud (1.25) is made plain snow (1), and the number's other three parts stay");
	float Snow[4] = { 1.0f, 0.6f, 2.2f, 0.16f };
	Check(!ProbePaint::Lay(Asks, "FieldHow", Snow) && Snow[0] == 1.0f, "a paint that has it so already is not changed: the row is not laid there, and the reader is told");
	float Other[4] = { 1.25f, 0.0f, 0.0f, 0.0f };
	Check(!ProbePaint::Lay(Asks, "FieldUnder", Other) && Other[0] == 1.25f, "a number that is not asked for is left as it is");
	ProbePaint::Read("FieldHow.x:1@1.25", Asks);
	float Rags[4] = { 1.25f, 0.6f, 2.2f, 0.16f };
	Check(ProbePaint::Lay(Asks, "FieldHow", Rags) && Rags[0] == 1.0f, "said with where, snow in rags and mud (1.25) is made plain snow (1)");
	float Bare[4] = { 0.0f, 0.6f, 2.2f, 0.16f }, Sand[4] = { 2.0f, 0.8f, 2.2f, 0.9f }, Plain[4] = { 1.0f, 0.6f, 2.2f, 0.16f };
	Check(!ProbePaint::Lay(Asks, "FieldHow", Bare) && Bare[0] == 0.0f && !ProbePaint::Lay(Asks, "FieldHow", Sand) && Sand[0] == 2.0f && !ProbePaint::Lay(Asks, "FieldHow", Plain),
		"and bare ground (0), sand (2) and plain snow (1) are left: no snow is laid on a field that has none");
	ProbePaint::Read("FieldHow.x:1+FieldHow.w:0", Asks);
	float Both[4] = { 1.25f, 0.6f, 2.2f, 0.16f };
	Check(ProbePaint::Lay(Asks, "FieldHow", Both) && Both[0] == 1.0f && Both[3] == 0.0f && Both[1] == 0.6f, "two parts of one number are laid together");

	std::printf(Failed ? "%d checks FAILED\n" : "all checks passed\n", Failed);
	return Failed ? 1 : 0;
}
