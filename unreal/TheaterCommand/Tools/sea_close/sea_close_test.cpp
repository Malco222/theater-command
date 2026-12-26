// The sea from close by, the cloud's test (run.sh): Battle/SeaClose.h with the game's own mix-sea-close.json, asked as the
// sea battle asks it. Prints each check that fails and a line of what was tried; with --takes, the takes the file names that
// Sounds/Real has not.

#include "Battle/SeaClose.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#include <sstream>

namespace
{
	using SeaClose::Cue;

	int Checks = 0, Failed = 0;

	void Check(bool bOk, const std::string& What)
	{
		++Checks;
		if (bOk) return;
		++Failed;
		std::printf("FAILED: %s\n", What.c_str());
	}

	std::string File(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream Out;
		Out << In.rdbuf();
		return Out.str();
	}

	LandJson::Json Mix;

	SeaClose::Ears Ears(uint64_t Seed = 5)
	{
		SeaClose::Ears Out;
		Out.Read(Mix["seaClose"]);
		Out.Dice.Seed(Seed);
		return Out;
	}

	bool Is(const Cue& C, const char* Kind) { return C.Take.rfind(Kind, 0) == 0; }

	int Many(const std::vector<Cue>& Cues, const char* Kind)
	{
		return static_cast<int>(std::count_if(Cues.begin(), Cues.end(), [Kind](const Cue& C) { return Is(C, Kind); }));
	}

	/** The ship list's row off, or its file gone. */
	void Off()
	{
		SeaClose::Ears None;
		std::vector<Cue> Out;
		None.Waves(1.0, { { {}, 1.0, 20.0 } }, Out);
		None.Column(1.0, 65.0, {}, 50.0, 1.0);
		None.Sinks(1.0, { { 1, 0.5, 50.0, {} } }, Out);
		None.Boots(1.0, { { {}, 10.0, false } }, { { 1, 1.0, 10.0, {} } }, Out);
		None.Due(99.0, Out);
		Check(!None.bOn && Out.empty() && None.Names().empty() && None.Line() == "nothing", "without the row nothing is heard");
	}

	void Waves()
	{
		SeaClose::Ears E = Ears();
		std::vector<Cue> Out;
		E.Waves(10.0, { { { 1, 2, 3 }, 0.2, 40.0 }, { { 7, 8, 9 }, 0.9, 60.0 } }, Out);
		Check(Out.size() == 1 && Is(Out[0], "hull_slam_heavy") && Out[0].At.X == 7.0 && Out[0].Family == "sea_wash", "of two waves in one picture the louder is heard, where it struck");
		Out.clear();
		E.Waves(10.4, { { {}, 1.0, 40.0 } }, Out);
		Check(Out.empty(), "no second blow right on the first");
		E.Waves(11.8, { { {}, 1.0, 40.0 } }, Out);
		Check(Out.size() == 1 && Is(Out[0], "hull_slam_light"), "a hard one too soon after a heavy blow is heard as a slap");
		Out.clear();
		E.Waves(20.0, { { {}, 1.0, 400.0 } }, Out);
		Check(Out.empty(), "none from 400 m off");
		E.Waves(20.0, {}, Out);
		Check(Out.empty(), "none where none strikes");

		// (how loud: the harder the louder, for both kinds)
		auto Db = [](double Strength)
		{
			SeaClose::Ears One = Ears();
			std::vector<Cue> Is;
			One.Waves(1.0, { { {}, Strength, 40.0 } }, Is);
			return Is.empty() ? -99.0 : Is[0].Db;
		};
		Check(Db(0.18) < Db(0.3) && Db(0.3) < Db(0.44) && Db(0.46) < Db(0.8) && Db(0.8) < Db(1.0), "a harder wave is louder");
		Check(Db(0.18) >= -12.0 && Db(1.0) <= 3.0, "neither lost nor out of bounds");

		// (a gale from every side for a minute: never more than its table allows, and no take twice running)
		SeaClose::Ears Gale = Ears(9);
		std::vector<std::pair<double, std::string>> All;
		for (int Fr = 0; Fr < 1800; ++Fr)
		{
			std::vector<Cue> Now;
			Gale.Waves(Fr / 30.0, { { {}, 0.18 + 0.82 * ((Fr * 37) % 100) / 100.0, 30.0 }, { {}, 0.5, 90.0 } }, Now);
			for (const Cue& C : Now) All.emplace_back(Fr / 30.0, C.Take);
		}
		int Worst = 0;
		bool bTwice = false;
		for (size_t K = 0; K < All.size(); ++K)
		{
			int In = 0;
			for (size_t J = K; J < All.size() && All[J].first < All[K].first + 5.0; ++J) ++In;
			Worst = std::max(Worst, In);
			bTwice = bTwice || (K > 0 && All[K].second == All[K - 1].second);
		}
		Check(Worst <= 6 && All.size() > 40, "a gale: at most six in five seconds, " + std::to_string(Worst) + " (" + std::to_string(All.size()) + " in a minute)");
		Check(!bTwice, "a gale: never the same recording twice running");
	}

	void Misses()
	{
		SeaClose::Ears E = Ears();
		std::vector<Cue> Out;
		E.Column(10.0, 65.0, { 1, 2, 0 }, 100.0, 1.0);
		E.Column(10.0, 20.0, { 3, 4, 0 }, 100.0, 1.0);
		E.Due(10.5, Out);
		Check(Out.empty(), "the water has to come down first");
		E.Due(11.2, Out);
		Check(Out.size() == 1 && Is(Out[0], "water_falls_light") && Out[0].At.X == 3.0, "a small column is down first");
		Out.clear();
		E.Due(12.0, Out);
		Check(Out.size() == 1 && Is(Out[0], "water_falls_heavy") && Out[0].Family == "sea_falls", "a battleship's comes later and heavier");
		Out.clear();
		E.Due(60.0, Out);
		Check(Out.empty(), "each once");

		E.Column(100.0, 65.0, {}, 1200.0, 1.0);
		E.Due(104.0, Out);
		Check(Out.empty(), "from 1,200 m off the sound is still on its way");
		E.Due(105.6, Out);
		Check(Out.size() == 1, "and comes");
		Out.clear();
		E.Column(200.0, 65.0, {}, 3000.0, 1.0);
		E.Column(200.0, 0.0, {}, 30.0, 1.0);
		E.Due(260.0, Out);
		Check(Out.empty(), "none from 3 km off, and none from a splash with no water to speak of");

		E.Column(300.0, 65.0, {}, 50.0, 4.0);
		E.Due(300.6, Out);
		Check(Out.size() == 1, "with the battle four times as fast it falls four times as fast");
		Out.clear();
		E.Aboard(400.0, 2.0, { 5, 6, 7 }, 60.0, 1.0);
		E.Aboard(400.0, 2.1, { 5, 6, 7 }, 60.0, 1.0);
		E.Aboard(400.0, 2.0, {}, 300.0, 1.0);
		for (int Fr = 0; Fr < 120; ++Fr) E.Due(400.0 + Fr / 30.0, Out);
		Check(Out.size() == 1 && Is(Out[0], "water_aboard") && Out[0].At.Z == 7.0, "on her deck: one for the falls of one column, only from close by");
		Out.clear();
		for (int K = 0; K < 500; ++K) E.Column(500.0, 65.0, {}, 50.0, 1.0);
		for (int Fr = 0; Fr < 300; ++Fr) E.Due(500.0 + Fr / 30.0, Out);
		Check(Out.size() == 1, "a salvo of five hundred is one roar");
		Out.clear();
		E.Column(600.0, 65.0, {}, 50.0, 1.0);
		E.Drop();
		E.Due(610.0, Out);
		Check(Out.empty(), "a jump in time lets go of what was held");
		E.Ditched(700.0, { 1, 1, 0 }, 40.0, 1.0);
		E.Due(700.0, Out);
		Check(Out.size() == 1 && Is(Out[0], "plane_sea"), "an aircraft into the sea beside the camera is heard as it is seen");
	}

	void Ends()
	{
		SeaClose::Ears E = Ears();
		std::vector<Cue> Out;
		std::vector<double> Fills;
		double Closed = -1.0;
		for (int Fr = 0; Fr <= 70 * 30; ++Fr)
		{
			const double T = Fr / 30.0;
			Out.clear();
			E.Sinks(T, { { 3, T / 70.0, 120.0, { 1, 2, 0 } }, { 4, T / 70.0, 400.0, {} } }, Out);
			for (const Cue& C : Out)
			{
				Check(C.Family == "sea_sinking" && (Is(C, "ship_fills") ? C.At.X == 1.0 : Is(C, "sea_closes")), "a sinking ship: her own sounds, the nearest ship's water");
				if (Is(C, "ship_fills")) Fills.push_back(T);
				else if (Closed < 0.0) Closed = T;
			}
		}
		Check(Fills.size() >= 5 && Fills.size() <= 7 && Fills.front() > 6.0, "the sea pours into her until she is under: " + std::to_string(Fills.size()) + " times");
		Check(Closed > 62.0 && Closed < 64.0 && Fills.back() < Closed, "then it closes over her");
		Out.clear();
		E.Sinks(100.0, { { 3, 1.0, 120.0, {} }, { 4, 1.0, 120.0, {} }, { 9, 1.0, 120.0, {} } }, Out);
		Check(Out.empty(), "one that is gone is heard no more, nor one first seen when gone");
	}

	void Feet()
	{
		// (the boots' takes are laid in by hand here: the kinds are tested whether or not the file has them)
		LandJson::Json Block;
		std::string Error;
		Check(LandJson::Parse(R"({"bootsMany":{"takes":["many_01","many_02"],"family":"deck_feet"},"bootsFew":{"takes":["few_01","few_02"],"family":"deck_feet"},"ladder":{"takes":["ladder_01"],"family":"deck_feet"},"hatch":{"takes":["hatch_01","hatch_02"],"family":"deck_feet"}})", Block, Error), "the test's own block reads");
		SeaClose::Ears E;
		E.Read(Block);
		E.Dice.Seed(3);
		std::vector<Cue> Out;
		std::vector<SeaClose::Runner> Men;
		for (int K = 0; K < 6; ++K) Men.push_back({ { 10.0 * K, 0, 8 }, 10.0 + 10.0 * K, false });
		E.Boots(1.0, Men, {}, Out);
		Check(Out.size() == 1 && Is(Out[0], "many") && Out[0].At.X < 25.0, "many men: a crowd's boots, heard from the nearest of them");
		Out.clear();
		E.Boots(1.5, { Men[0] }, {}, Out);
		Check(Out.empty(), "one step after another, not all at once");
		E.Boots(4.0, { Men[0] }, {}, Out);
		Check(Out.size() == 1 && Is(Out[0], "few"), "one man: one man's boots");
		Out.clear();
		E.Boots(9.0, { { {}, 200.0, false }, { {}, 200.0, true } }, {}, Out);
		Check(Out.empty(), "none from 200 m off");
		E.Boots(12.0, { { { 1, 1, 1 }, 12.0, true } }, {}, Out);
		Check(Out.size() == 1 && Is(Out[0], "ladder"), "a man on a ladder");
		Out.clear();
		int Slams = 0;
		for (int Fr = 0; Fr < 300; ++Fr)
		{
			const double T = 20.0 + Fr / 30.0, Open = T < 21.0 ? 0.0 : T < 26.0 ? std::min(1.0, 2.2 * (T - 21.0)) : std::max(0.0, 1.0 - 1.4 * (T - 26.0));
			E.Boots(T, {}, { { 7, Open, 20.0, {} } }, Out);
		}
		Slams = Many(Out, "hatch");
		Check(Slams == 2, "a steel door: flung open once, shut once (" + std::to_string(Slams) + ")");
		// (a kind the file has switched off)
		Check(LandJson::Parse(R"({"bootsFew":{"on":false,"takes":["few_01","few_02"],"family":"deck_feet"},"hatch":{"on":true,"takes":["hatch_01","hatch_02"],"family":"deck_feet"}})", Block, Error), "a block with a kind switched off reads");
		E.Read(Block);
		Out.clear();
		E.Boots(1.0, { Men[0] }, {}, Out);
		Check(Out.empty() && E.Names().size() == 2 && E.HearsFeet(), "a kind that is off is silent, asks for no take and leaves the others be");
	}

	/** The file itself: every take named in a family that is there, each level within bounds, no kind left without a take. */
	void TheFile(const std::string& Root, bool bTakes)
	{
		const LandJson::Json& Block = Mix["seaClose"];
		std::set<std::string> Named;
		int Kinds = 0;
		for (size_t K = 0; K < Block.Keys.size(); ++K)
		{
			if (Block.Keys[K].empty() || Block.Keys[K][0] == '_') continue;
			++Kinds;
			const DeepSound::Choice One = DeepSound::ReadChoice(Block.Values[K]);
			Check(One.Takes.size() >= 2, Block.Keys[K] + ": two takes or more, so that none comes twice running");
			Check(Mix["distance"][One.Family.c_str()].IsObject(), Block.Keys[K] + ": its family " + One.Family + " is in the table of distances");
			Check(One.Db >= -6.0 && One.Db <= 4.0, Block.Keys[K] + ": its level");
			const double Within = Block.Values[K]["within"].Num(0.0), Silent = Mix["distance"][One.Family.c_str()]["silent"].Num(0.0);
			Check(Within > 0.0 && Within <= Silent, Block.Keys[K] + ": not begun where it could not be heard");
			if (Block.Values[K]["on"].Truth(true)) Named.insert(One.Takes.begin(), One.Takes.end());
		}
		const std::vector<std::string> Asked = Ears().Names();
		Check(Kinds >= 9 && std::set<std::string>(Asked.begin(), Asked.end()) == Named, "the game asks for every take of the kinds that are on and no other");
		// (laid over the game's mix it must take nothing from it: its families are its own)
		LandJson::Json Base;
		std::string Error, Both;
		const std::string Under = File(Root + "/Content/Data/Sound/mix.json"), Over = File(Root + "/Content/Data/Sound/mix-sea-close.json");
		Check(LandJson::Parse(Under, Base, Error), "mix.json reads: " + Error);
		for (const char* Laid : { "mix-deep.json", "mix-arms.json", "mix-alarm.json" })
		{
			LandJson::Json One;
			Check(LandJson::Parse(File(Root + "/Content/Data/Sound/" + Laid), One, Error), std::string(Laid) + " reads: " + Error);
			for (const std::string& Family : Mix["distance"].Keys)
			{
				Check(!One["distance"][Family.c_str()].IsObject() && !Base["distance"][Family.c_str()].IsObject(), Family + " is in no other mix");
			}
		}
		LandJson::Json Joined;
		Check(DeepSound::LayOver(Under, Over, Both, Error) && LandJson::Parse(Both, Joined, Error) && Joined["seaClose"]["hullHeavy"].IsObject() && Joined["distance"]["sea_wash"].IsObject() && Joined["distance"]["explosions"].IsObject(),
			"laid over mix.json, both are there: " + Error);
		if (bTakes)
		{
			int Missing = 0;
			for (const std::string& Name : Named)
			{
				if (!std::ifstream(Root + "/Sounds/Real/" + Name + ".wav").good())
				{
					std::printf("not in Sounds/Real: %s\n", Name.c_str());
					++Missing;
				}
			}
			std::printf("%d of %d takes are missing\n", Missing, static_cast<int>(Named.size()));
		}
	}
}

int main(int Argc, char** Argv)
{
	const std::string Root = Argc > 1 ? Argv[1] : ".";
	std::string Error;
	Check(LandJson::Parse(File(Root + "/Content/Data/Sound/mix-sea-close.json"), Mix, Error), "mix-sea-close.json reads: " + Error);
	Off();
	Waves();
	Misses();
	Ends();
	Feet();
	TheFile(Root, Argc > 2 && std::strcmp(Argv[2], "--takes") == 0);
	std::printf("the sea from close by: %d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
