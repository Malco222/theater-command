// The land battles' tracers as thin sparks, and a tank's solid shot seen on its way (release 2, the row landtracers:
// Content/Effects/battle-fx-land-tracers.json over the recipe, TheaterFxCore's LandTracer and SolidShot, LandPlay's
// FxKind::Solid). Run by run.sh. (How a tracer clears the ground's rises is Tools/land_tracers' own check.)
//
//   land_sparks_test <recipe flattened> <overlay flattened> <recording.json> [more recordings]
//
// The kit:
// - without the overlay nothing is new: rounds, a skip and a shot told whose they are draw the same picture, point for
//   point, as rounds told nothing, and a solid shot draws nothing;
// - with it a shot is two pieces from the muzzle to the strike, on its line, there when the rules say and gone after;
//   over a rise in the ground it clears it; near or far it is as thin as the recipe says, and longer than wide;
// - each army's burns in its own colour: the Americans' red over green, the Soviets' green over red, the Germans'
//   yellow between; an army the recipe does not know takes the default's.
// The replay, on each recording:
// - with bSolidShots off, no Solid; with it on, everything else is the same, in the same order;
// - a Solid for each round of a tank or an anti-tank gun fired at armour by a gun on the field, and for no other; each
//   ends, Hang later, where that round's own strike is drawn (a skip, a glance or the plate).

#include "Battle/LandFeed.h"
#include "Battle/LandJson.h"
#include "Battle/LandPlay.h"
#include "Effects/TheaterFxCore.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace
{
	using TheaterFx::Battle;
	using TheaterFx::Vec;

	int Failed = 0, Checked = 0;
	void Check(bool bOk, const std::string& What)
	{
		++Checked;
		if (bOk) return;
		++Failed;
		std::printf("FAILED: %s\n", What.c_str());
	}

	/** The flattened recipe (tools/battle-fx/preview/flatten.py), an overlay read over it. */
	class Flat : public TheaterFx::Recipe
	{
	public:
		bool Read(const char* File)
		{
			std::ifstream In(File);
			std::string Line;
			while (std::getline(In, Line))
			{
				const size_t Tab = Line.find('\t');
				if (Tab == std::string::npos) continue;
				const std::string Path = Line.substr(0, Tab), Is = Line.substr(Tab + 1);
				if (!Is.empty() && Is[0] == '=') Words[Path] = Is.substr(1);
				else Numbers[Path] = std::atof(Is.c_str());
			}
			return !Numbers.empty();
		}
		bool Find(const char* Path, double& Out) const override
		{
			const auto It = Numbers.find(Path);
			if (It == Numbers.end()) return false;
			Out = It->second;
			return true;
		}
		bool FindWord(const char* Path, std::string& Out) const override
		{
			const auto It = Words.find(Path);
			if (It == Words.end()) return false;
			Out = It->second;
			return true;
		}

	private:
		std::map<std::string, double> Numbers;
		std::map<std::string, std::string> Words;
	};

	/** Level ground, or with a rise 4 m high half way along the shot. */
	bool bRise = false;
	double GroundAt(void*, double X, double)
	{
		return bRise ? 4.0 * std::exp(-(X - 300.0) * (X - 300.0) / (2.0 * 40.0 * 40.0)) : 0.0;
	}

	Battle::View EyeAt(const Vec& At, const Vec& To)
	{
		Battle::View V;
		V.Eye = At;
		V.Forward = (To - At).Unit();
		V.Right = V.Forward.Cross(Vec(0.0, 0.0, 1.0)).Unit();
		V.Up = V.Right.Cross(V.Forward).Unit();
		V.PixelsPerRadian = 1000.0;
		return V;
	}

	void Kit(const Flat& Plain, const Flat& Laid)
	{
		// (without the overlay)
		{
			Battle A, B;
			for (Battle* One : { &A, &B })
			{
				One->Setup(&Plain, &GroundAt, nullptr, 3u);
				One->SetLandGrade(true);
				One->SetTracersOver(true);
			}
			const Vec From(0.0, 0.0, 1.5), To(420.0, 30.0, 0.2);
			for (int K = 0; K < 6; ++K)
			{
				A.Shots(0.1 * K, K, From, To, K % 2 ? "mg" : "mg:star", 12, 15.0, "earth");
				B.Shots(0.1 * K, K, From, To, K % 2 ? "mg" : "mg:star", 12, 15.0, "earth", "usa");
				A.Skip(0.1 * K, To, Vec(1.0, 0.0, 0.0), "earth");
				B.Skip(0.1 * K, To, Vec(1.0, 0.0, 0.0), "earth", "sov");
				B.SolidShot(0.1 * K, From, To, 0.5, "ger");
			}
			const Battle::View Eye = EyeAt(Vec(200.0, -60.0, 3.0), Vec(200.0, 0.0, 1.0));
			int Most = 0;
			bool bSame = true;
			for (int F = 0; F < 120; ++F)
			{
				const int N = A.Draw(F / 60.0, Eye);
				Most = std::max(Most, N);
				bSame = bSame && N == B.Draw(F / 60.0, Eye) && A.Colours() == B.Colours() && A.Points().size() == B.Points().size()
					&& std::equal(A.Points().begin(), A.Points().end(), B.Points().begin(), [](const Vec& P, const Vec& Q) { return P.X == Q.X && P.Y == Q.Y && P.Z == Q.Z; });
			}
			Check(Most > 10, "the plain kit drew something to compare");
			Check(bSame, "without the overlay a round told whose it is draws as one told nothing, and a solid shot draws nothing");
		}
		// (with it: one shot alone, watched from the side near and far, and from behind the gun)
		double Body = 0.0, FarBody = 0.0, ShotWide = 0.0;
		Laid.Find("tracer.spark.body_px", Body);
		Laid.Find("tracer.spark.far_body_px", FarBody);
		Laid.Find("tracer.spark.shot.wide", ShotWide);
		for (const double Off : { 40.0, 300.0, 1200.0 })
		{
			Battle K;
			K.Setup(&Laid, &GroundAt, nullptr, 3u);
			K.SetLandGrade(true);
			const Vec From(0.0, 0.0, 2.0), To(600.0, 0.0, 1.0);
			const double Flight = 0.8;
			K.SolidShot(1.0, From, To, Flight, "usa");
			for (int F = 4; F < 48; ++F)
			{
				const double T = 1.0 + F / 60.0, Along = 600.0 * (T - 1.0) / Flight;
				const int N = K.Draw(T, EyeAt(Vec(Along, -Off, 2.0), Vec(Along, 0.0, 2.0)));
				Check(N == 2, "a shot on its way is two pieces");
				Vec Mid;
				double Low = 1e9, High = -1e9, Back = 1e9, Front = -1e9;
				const int Points = N * K.PerPuff();
				for (int P = 0; P < Points; ++P)
				{
					const Vec& At = K.Points()[static_cast<size_t>(P)];
					Mid = Mid + At * (1.0 / Points);
					Low = std::min(Low, At.Z);
					High = std::max(High, At.Z);
					Back = std::min(Back, At.X);
					Front = std::max(Front, At.X);
				}
				Check(std::fabs(Mid.X - Along) < 14.0 && std::fabs(Mid.Y) < 0.5, "it is where the rules' time puts it");
				Check(Mid.Z > 1.0 && Mid.Z < 4.0, "it flies flat, near its line");
				Check(Back > -0.5 && Front < 612.0, "nothing of it behind the muzzle nor far past the mark");
				// (a pixel more than its own, half fading out at each edge; and High - Low counts the slope of its length too: a
				// shot falls some 0.15 m over its own streak)
				const double Px = (High - Low) / Off * 1000.0, Limit = (Off > 900.0 ? FarBody : Body) * ShotWide + 1.05 + 0.15 / Off * 1000.0;
				Check(Px >= 1.0 && Px <= Limit, "it is as thin as the recipe says (" + std::to_string(Px) + " px at " + std::to_string(Off) + " m, limit " + std::to_string(Limit) + ")");
				if (F > 8 && F < 40) Check(Front - Back > 8.0 && Front - Back < 32.0, "it is as long as it flies while the shutter is open");
			}
			Check(K.Draw(1.0 + Flight + 0.05, EyeAt(Vec(300.0, -Off, 2.0), Vec(300.0, 0.0, 2.0))) == 0, "it is gone once it has struck");
		}
		// (over a rise)
		{
			bRise = true;
			Battle K;
			K.Setup(&Laid, &GroundAt, nullptr, 3u);
			K.SetTracersOver(true);
			K.SolidShot(0.0, Vec(0.0, 0.0, 2.0), Vec(600.0, 0.0, 1.0), 0.8, "ger");
			for (int F = 6; F < 44; ++F)
			{
				const int N = K.Draw(F / 60.0, EyeAt(Vec(300.0, -400.0, 40.0), Vec(300.0, 0.0, 2.0)));
				// (its middle: from 400 m off, the few pixels it is wide are over two metres)
				Vec Mid;
				for (int P = 0; P < N * K.PerPuff(); ++P) Mid = Mid + K.Points()[static_cast<size_t>(P)] * (1.0 / (N * K.PerPuff()));
				Check(N == 2 && Mid.Z > GroundAt(nullptr, Mid.X, Mid.Y) + 0.2, "a shot clears the rise between the gun and its mark");
			}
			bRise = false;
		}
		// (whose it is)
		const auto HueOf = [&Laid](const char* Army, bool bShot)
		{
			Battle K;
			K.Setup(&Laid, &GroundAt, nullptr, 3u);
			K.SetLandGrade(true);
			if (bShot) K.SolidShot(0.0, Vec(0.0, 0.0, 2.0), Vec(600.0, 0.0, 1.0), 0.8, Army);
			else K.Shots(0.0, 5, Vec(0.0, 0.0, 2.0), Vec(600.0, 0.0, 30.0), "mg", 30, 60.0, "earth", Army);
			const int N = K.Draw(0.42, EyeAt(Vec(300.0, -200.0, 2.0), Vec(300.0, 0.0, 6.0)));
			double R = 0.0, G = 0.0, B = 0.0;
			for (int P = 0; P < N * K.PerPuff(); ++P)
			{
				if (K.Points()[static_cast<size_t>(P)].X < 60.0) continue; // (the muzzle's own flash)
				const uint8_t* C = &K.Colours()[static_cast<size_t>(P) * 4];
				const double A = C[3] / 255.0;
				R += C[0] * A;
				G += C[1] * A;
				B += C[2] * A;
			}
			return Vec(R, G, B);
		};
		for (const bool bShot : { false, true })
		{
			const Vec Usa = HueOf("usa", bShot), Sov = HueOf("sov", bShot), Ger = HueOf("ger", bShot), Odd = HueOf("xyz", bShot), None = HueOf("", bShot);
			Check(Usa.X > 0.0 && Usa.X > 2.0 * Usa.Y && Usa.Y > Usa.Z, "an American tracer burns red");
			Check(bShot ? Sov.X > 2.0 * Sov.Y : Sov.Y > 1.5 * Sov.X, bShot ? "a Soviet shot burns red" : "a Soviet tracer burns green");
			Check(Ger.X > Ger.Y && Ger.X < 2.6 * Ger.Y && Ger.Y > 2.0 * Ger.Z, "a German one burns yellow");
			Check(Odd.X == Ger.X && Odd.Y == Ger.Y && None.X == Ger.X, "an army the recipe does not know takes the default");
		}
	}

	bool Same(const LandPlay::Effect& A, const LandPlay::Effect& B)
	{
		const auto Eq = [](const LandPlay::Vec& P, const LandPlay::Vec& Q) { return P.X == Q.X && P.Y == Q.Y && P.Z == Q.Z; };
		return A.T == B.T && A.Kind == B.Kind && Eq(A.At, B.At) && Eq(A.Way, B.Way) && Eq(A.To, B.To) && Eq(A.Normal, B.Normal) && A.Name == B.Name && A.Ground == B.Ground
			&& A.Army == B.Army && A.bArmour == B.bArmour && A.Gun == B.Gun && A.Rounds == B.Rounds && A.PerSecond == B.PerSecond && A.CalibreMm == B.CalibreMm && A.Round == B.Round && A.Hang == B.Hang;
	}

	void Recorded(const char* File)
	{
		std::string Text, Error;
		LandFeed::Recording Rec;
		if (!LandJson::ReadFile(File, Text) || !LandFeed::ReadRecording(Text, Rec, Error))
		{
			Check(false, std::string("the recording is read: ") + File + " " + Error);
			return;
		}
		const auto All = [&Rec](bool bOn, bool bLaunchers = false, bool bTubes = false)
		{
			LandPlay::World Here;
			Here.bSolidShots = bOn;
			Here.bLaunchers = bLaunchers;
			if (bTubes) Here.HoldsTube = [](int) { return true; };
			LandPlay::Replay Play;
			Play.Begin(Rec, Here);
			std::vector<LandPlay::Effect> Fx, Now;
			std::vector<LandPlay::Noise> Noise;
			std::vector<LandPlay::Loss> Loss;
			for (double T = 0.0; T < Rec.End + 10.0; T += 0.5)
			{
				Now.clear();
				Play.Step(T, T + 0.5, Now, Noise, Loss);
				Fx.insert(Fx.end(), Now.begin(), Now.end());
			}
			return Fx;
		};
		const std::vector<LandPlay::Effect> Off = All(false), On = All(true);
		std::vector<LandPlay::Effect> Rest, Solid;
		for (const LandPlay::Effect& E : On) (E.Kind == LandPlay::FxKind::Solid ? Solid : Rest).push_back(E);
		Check(std::none_of(Off.begin(), Off.end(), [](const LandPlay::Effect& E) { return E.Kind == LandPlay::FxKind::Solid; }), "off, no solid shot is sent on its way");
		Check(Rest.size() == Off.size() && std::equal(Rest.begin(), Rest.end(), Off.begin(), Same), "on, everything else is as it was");
		std::map<int, const LandPlay::Effect*> StrikeOf;
		int Fired = 0;
		for (const LandPlay::Effect& E : Off)
		{
			const bool bSkip = E.Kind == LandPlay::FxKind::Skip, bPlate = E.Kind == LandPlay::FxKind::Plate, bGlance = E.Kind == LandPlay::FxKind::Glance && E.CalibreMm > 9.0;
			if (bSkip || bPlate || bGlance) StrikeOf[E.Round] = &E;
		}
		double Longest = 0.0, Fastest = 0.0;
		for (const LandPlay::Effect& E : Solid)
		{
			++Fired;
			Check(E.Hang >= 0.0 && E.Hang < 5.0 && !E.Army.empty(), "a shot has its flight and its army");
			const double Way = (E.To - E.At).Length();
			Longest = std::max(Longest, Way);
			if (E.Hang > 0.15) Fastest = std::max(Fastest, Way / E.Hang);
			const auto It = StrikeOf.find(E.Round);
			// (a kill that a 'shell' event draws is a Shell there: Blast)
			if (It == StrikeOf.end()) continue;
			Check(std::fabs(It->second->T - (E.T + E.Hang)) < 1e-6, "it ends when its strike is drawn");
			Check((It->second->At - E.To).Length() < 6.0, "it ends where its strike is drawn");
			StrikeOf.erase(It);
		}
		Check(Fired > 0, "the recording has shots at armour");
		// (release 2, "launchers": only the flash of a man's own anti-tank weapon has another name, and goes along his aim)
		// (with a rifle in his hands, a grenade off it; with a launcher in them, his army's)
		int Hands = 0;
		for (const bool bTubes : { false, true })
		{
			const std::vector<LandPlay::Effect> Named = All(false, true, bTubes);
			Hands = 0;
			bool bElseSame = Named.size() == Off.size(), bKnown = true;
			for (size_t K = 0; bElseSame && K < Named.size(); ++K)
			{
				LandPlay::Effect E = Named[K];
				if (E.Kind == LandPlay::FxKind::Muzzle && E.Name.rfind("at_gun:", 0) == 0)
				{
					++Hands;
					const bool bTube = E.Name == "at_gun:rocket60" || E.Name == "at_gun:rocket88" || E.Name == "at_gun:spring" || E.Name == "at_gun:atrifle";
					bKnown = bKnown && E.GunMm == 0.0 && std::fabs(E.Way.Length() - 1.0) < 1e-6 && (bTubes ? bTube : E.Name == "at_gun:grenade");
					E.Name = "at_gun";
					E.Way = Off[K].Way;
				}
				bElseSame = Same(E, Off[K]);
			}
			Check(bElseSame, "with the launchers' names everything else is as it was");
			Check(bKnown, bTubes ? "each is an army's launcher, a man's" : "each is a grenade off a man's rifle");
		}
		std::printf("%s: %d shots of soldiers' own anti-tank weapons\n", Rec.Key.c_str(), Hands);
		std::printf("%s: %zu effects, %d solid shots on their way, the longest %.0f m, the fastest %.0f m a battle second; %zu strikes at armour whose gun is not seen\n",
			Rec.Key.c_str(), Off.size(), Fired, Longest, Fastest, StrikeOf.size());
	}
}

int main(int argc, char** argv)
{
	if (argc < 4)
	{
		std::printf("usage: land_sparks_test <recipe flattened> <overlay flattened> <recording.json> ...\n");
		return 2;
	}
	Flat Plain, Laid;
	if (!Plain.Read(argv[1]) || !Laid.Read(argv[1]) || !Laid.Read(argv[2]))
	{
		std::printf("cannot read the recipe\n");
		return 2;
	}
	Kit(Plain, Laid);
	for (int K = 3; K < argc; ++K) Recorded(argv[K]);
	std::printf("land sparks: %d checks, %d failed\n", Checked, Failed);
	return Failed ? 1 : 0;
}
