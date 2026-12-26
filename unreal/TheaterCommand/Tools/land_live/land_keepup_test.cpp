// The general's view that keeps up with the battle (Battle/LandKeepUp, the row keepup), held by hand on made-up armies and
// flown over recorded battles with the view's own code (Battle/LandGeneralEye): how much of the time a fight of his is in
// the picture, beside a view left where the opening shot put it, how fast it moves and how often it goes over to another
// part of the line. Tools/land_live/keepup.sh runs it.

#include "Battle/LandJson.h"
#include "Battle/LandGeneralEye.h"
#include "Battle/LandKeepUp.h"
#include "Battle/ScreenRest.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

namespace
{
	int Failures = 0;

	void Check(bool bRight, const std::string& What)
	{
		std::printf("%s %s\n", bRight ? "ok  " : "FAIL", What.c_str());
		if (!bRight) ++Failures;
	}

	using LandKeepUp::Keeper;
	using LandKeepUp::Unit;

	Unit Mine(int Id, double X, double Y, int Against = -1)
	{
		Unit U;
		U.Id = Id;
		U.X = X;
		U.Y = Y;
		U.bFighting = Against >= 0;
		U.Against = Against;
		return U;
	}

	Unit Foe(int Id, double X, double Y)
	{
		Unit U = Mine(Id, X, Y);
		U.bMine = false;
		return U;
	}

	/** The keeper run on for so long over units that stand still, 30 frames a second, the clock at x1 (half a battle second a
	 * second); the fastest it went. */
	double Run(Keeper& K, const std::vector<Unit>& Units, double& Battle, double Seconds, bool bHandsOff, double AheadY = 60.0)
	{
		double Fastest = 0.0, WasX = 0.0, WasY = 0.0;
		bool bWas = K.Place(WasX, WasY);
		for (int F = 0; F < static_cast<int>(Seconds * 30.0); ++F)
		{
			K.Step(Units, 0.0, AheadY, Battle, 1.0 / 30.0, bHandsOff);
			Battle += 0.5 / 30.0;
			double X = 0.0, Y = 0.0;
			if (K.Place(X, Y))
			{
				if (bWas) Fastest = std::max(Fastest, std::hypot(X - WasX, Y - WasY) * 30.0);
				WasX = X;
				WasY = Y;
				bWas = true;
			}
		}
		return Fastest;
	}

	double Off(const Keeper& K, double X, double Y)
	{
		double Px = 1e9, Py = 1e9;
		return K.Place(Px, Py) ? std::hypot(Px - X, Py - Y) : 1e9;
	}

	void ByHand()
	{
		{
			// Three on the march before the lens, one far off to the right: it goes with those, looking ahead of them.
			std::vector<Unit> Army = { Mine(1, 300, 200), Mine(2, 380, 210), Mine(3, 340, 170), Mine(4, 1100, 200) };
			Keeper K;
			double Battle = 1.0;
			Check(Off(K, 0, 0) > 1e8, "off, it names no place");
			K.Begin(340.0, 250.0);
			const double Fastest = Run(K, Army, Battle, 12.0, true);
			Check(K.With() >= 1 && K.With() <= 3 && Off(K, 340, 255) < 25.0, "it goes with the company before the lens, looking ahead of it");
			Check(Fastest < 30.0, "and does not run off as the battle begins");
			// The one far off comes into a fight; his hand is on the mouse: it stays. He sits back: it goes over.
			Army.push_back(Foe(20, 1100, 330));
			Army[3] = Mine(4, 1100, 200, 20);
			Run(K, Army, Battle, 40.0, false);
			Check(K.With() != 4, "another's fight does not take his view while his hand is on the mouse");
			const double Over = Run(K, Army, Battle, 14.0, true);
			Check(K.With() == 4 && Off(K, 1100, 260) < 4.0, "his hands off, it goes over to the fight");
			Check(Over > 100.0 && Over <= 130.5, "fast enough to be there soon, no faster than the eye can follow (" + std::to_string(static_cast<int>(Over)) + " m/s)");
			Check(K.Changes() == 1, "that is one change");
			// Now the first company fights as hard: it does not run back and forth.
			Army.push_back(Foe(21, 340, 320));
			Army[0] = Mine(1, 300, 200, 21);
			Run(K, Army, Battle, 50.0, true);
			Check(K.With() == 4 && K.Changes() == 1, "a fight as good elsewhere does not take it away");
			// All three of them: more to see there.
			Army[1] = Mine(2, 380, 210, 21);
			Army[2] = Mine(3, 340, 170, 21);
			Run(K, Army, Battle, 5.0, true);
			Check(K.With() == 4, "three seconds of a bigger fight are not enough yet");
			Run(K, Army, Battle, 20.0, true);
			Check(K.With() != 4 && K.Changes() == 2, "a fight three times as big is worth going over for");
			// He asks for the one far off (N, Tab): it goes there at once, quicker, and stays a while.
			K.Take(4);
			Run(K, Army, Battle, 5.0, false);
			Check(K.With() == 4 && Off(K, 1100, 260) < 12.0, "asked for a unit it is there within five seconds, his hand on the mouse or not");
			Run(K, Army, Battle, 20.0, true);
			Check(K.With() == 4, "and stays with it a while");
			// An enemy asked for: the one of his that is nearest to it.
			K.Take(21);
			Run(K, Army, Battle, 6.0, false);
			Check(K.With() >= 1 && K.With() <= 3, "asked for an enemy it goes to the company that faces it");
			K.LetGo();
			Check(!K.IsOn() && Off(K, 0, 0) > 1e8, "let go, it names no place");
			const int Before = K.Number();
			K.Begin(0, 0);
			Check(K.Number() == Before + 1, "begun again it is a new place to follow");
		}
		{
			// Three fights far apart, as big as one another: each is filmed a while, none left out, no running to and fro.
			const std::vector<Unit> Army = { Mine(1, 300, 200, 21), Mine(2, 900, 200, 22), Mine(3, 1500, 200, 23), Foe(21, 300, 320), Foe(22, 900, 320), Foe(23, 1500, 320) };
			Keeper K;
			double Battle = 1.0;
			bool bSeen[4] = {};
			K.Begin(300.0, 260.0);
			for (int F = 0; F < 160; ++F)
			{
				Run(K, Army, Battle, 2.0, true);
				bSeen[std::clamp(K.With(), 0, 3)] = true;
			}
			Check(bSeen[1] && bSeen[2] && bSeen[3] && K.Changes() == 3, "a long battle's three fights are each filmed a while (" + std::to_string(K.Changes()) + " changes in 160 battle seconds)");
		}
		{
			// The one it goes with runs: it stands where it is until his hands are off, then finds another.
			std::vector<Unit> Army = { Mine(1, 300, 200), Mine(2, 900, 200) };
			Keeper K;
			double Battle = 1.0;
			K.Begin(300.0, 260.0);
			Run(K, Army, Battle, 6.0, true);
			Army.erase(Army.begin());
			Run(K, Army, Battle, 5.0, false);
			Check(Off(K, 300, 260) < 6.0, "its company gone and his hand on the mouse: it stands still");
			Run(K, Army, Battle, 12.0, true);
			Check(K.With() == 2 && Off(K, 900, 260) < 6.0, "his hands off: another company");
			Army.clear();
			Run(K, Army, Battle, 5.0, true);
			Check(Off(K, 900, 260) < 6.0, "nobody left: it stands still");
		}
		{
			// The clock held: it comes to rest.
			std::vector<Unit> Army = { Mine(1, 300, 200) };
			Keeper K;
			double Battle = 1.0;
			K.Begin(300.0, 260.0);
			for (int F = 0; F < 600; ++F)
			{
				Army[0].Y += 4.0 / 30.0;
				K.Step(Army, 0.0, 60.0, Battle += 0.5 / 30.0, 1.0 / 30.0, true);
			}
			Check(Off(K, 300, Army[0].Y + 60.0) < 12.0, "a company on the march stays before the lens");
			Run(K, Army, Battle, 6.0, true);
			Check(Off(K, 300, Army[0].Y + 60.0) < 1.0, "and is in the middle once it halts");
		}
		{
			// The screen's own clock (ScreenRest): away after seven seconds, back at a touch.
			ScreenRest::Rest R;
			auto Sit = [&R](double Seconds, bool bMayGo = true) { for (int F = 0; F < static_cast<int>(Seconds * 60.0 + 0.5); ++F) R.Step(1.0 / 60.0, false, bMayGo); };
			Sit(6.9);
			Check(R.Away() == 0.0, "the screen stands for seven seconds with nothing touched");
			Sit(1.0);
			Check(R.Away() > 0.1 && R.Away() < 0.9, "then it goes, not at a blow");
			Sit(1.0);
			Check(R.Away() == 1.0, "and is gone");
			Sit(1.0);
			Check(R.Telling() > 0.9, "the first time a line says how to have it back");
			R.Step(1.0 / 60.0, true, true);
			Check(R.Away() < 1.0 && R.HandsOff() == 0.0, "a touch");
			Sit(0.2);
			Check(R.Away() == 0.0, "and a fifth of a second later all of it is there");
			Sit(10.0);
			Check(R.Away() == 1.0 && R.Telling() == 0.0, "the second time nothing is said");
			Sit(0.2, false);
			Check(R.Away() == 0.0 && R.HandsOff() > 9.0, "a question brings it back though he touched nothing");
			Sit(20.0, false);
			Check(R.Away() == 0.0, "and it stays while the question stands");
			R.Step(30.0, false, true);
			Check(R.Away() == 0.0, "a frame that hung for half a minute is no sign that he sat still");
		}
	}

	struct Watched
	{
		/** Of the battle seconds with a fight of his going on, the share with one in the picture, and near enough to see men
		 * (300 m); and of all, those with a unit of his in it that near. */
		double Fight = 0.0, Close = 0.0, Mine = 0.0;
		double Fastest = 0.0, Hardest = 0.0;
		int Changes = 0;
	};

	/** How far off a place stands in the picture of a pose (metres from the eye), -1 where it is not in it. */
	double InPicture(const LandEye::Pose& P, double X, double Y, double Z)
	{
		const double Fx = P.Look.X - P.Eye.X, Fy = P.Look.Y - P.Eye.Y, Fz = P.Look.Z - P.Eye.Z, Fl = std::sqrt(Fx * Fx + Fy * Fy + Fz * Fz);
		const double Ax = Fx / Fl, Ay = Fy / Fl, Az = Fz / Fl, Rl = std::hypot(Ax, Ay), Rx = Ay / Rl, Ry = -Ax / Rl;
		const double Ux = Ry * Az, Uy = -Rx * Az, Uz = Rx * Ay - Ry * Ax, Sign = Uz < 0.0 ? -1.0 : 1.0;
		const double Dx = X - P.Eye.X, Dy = Y - P.Eye.Y, Dz = Z - P.Eye.Z;
		const double On = Dx * Ax + Dy * Ay + Dz * Az, Right = Dx * Rx + Dy * Ry, Up = Sign * (Dx * Ux + Dy * Uy + Dz * Uz);
		// (his window, 1393 by 863; the top bar and the cards' row off its height)
		const double High = std::tan(0.5 * P.Fov * 3.14159265358979 / 180.0), Wide = High * 1393.0 / 863.0;
		if (On < 1.0 || std::abs(Right / On) > 0.95 * Wide || Up / On > 0.85 * High || Up / On < -0.75 * High) return -1.0;
		return std::sqrt(Dx * Dx + Dy * Dy + Dz * Dz);
	}

	bool Load(const std::string& Folder, std::string& Header, std::vector<std::string>& Lines)
	{
		if (!LandJson::ReadFile(Folder + "/header.json", Header)) return false;
		std::ifstream In(Folder + "/deltas.jsonl");
		for (std::string Line; std::getline(In, Line);) if (!Line.empty()) Lines.push_back(Line);
		return !Lines.empty();
	}

	/** A battle watched at one pace with nobody touching anything: the opening shot, then the view left there or kept up. */
	Watched Watch(const std::string& Folder, bool bKeep, double Speed, bool bTell)
	{
		Watched Out;
		std::string Header, Error;
		std::vector<std::string> Lines;
		LandFeed::Recording Rec;
		if (!Load(Folder, Header, Lines) || !LandFeed::ReadRecording(Header, Rec, Error))
		{
			std::printf("FAIL %s: not read (%s)\n", Folder.c_str(), Error.c_str());
			++Failures;
			return Out;
		}
		LandFeed::Grown Grown;
		size_t Next = 0;
		LandCommand::General Clip;
		bool bBegun = false;
		LandGeneralEye::Settings Set;
		Set.bLowByHand = Set.bStopShort = Set.bUnitLead = true;
		LandGeneralEye::Eye Eye;
		LandEye::World World;
		World.Height = [&Rec](double X, double Y) { return Rec.Ground.HeightAt(X, Y); };
		Keeper K;
		const double Dt = 1.0 / 30.0;
		double Battle = 0.0, Asked = 0.0, WasVx = 0.0, WasVy = 0.0, WasX = 0.0, WasY = 0.0, Settled = 0.0;
		int Fights = 0, Seen = 0, Close = 0, Seconds = 0, Near = 0, Frame = 0, Told = 0;
		bool bOpened = false;
		while (true)
		{
			while (Next < Lines.size() && Rec.Fought < Battle + 3.0)
			{
				if (!LandFeed::AppendDelta(Lines[Next++], Rec, Grown, Error)) { std::printf("FAIL %s: %s\n", Folder.c_str(), Error.c_str()); ++Failures; return Out; }
			}
			if (Rec.bSetup && Next < Lines.size()) { Battle = 0.0; continue; }
			if ((Rec.bOver && Battle >= Rec.End - 1.0) || (Next >= Lines.size() && Battle >= Rec.Fought - 1.0)) break;
			if (!bBegun) { Clip.Begin(Rec); bBegun = true; }
			Clip.Update(Rec, Battle);
			LandGeneralEye::Input In;
			if (!bOpened)
			{
				std::vector<LandGeneralEye::OpenUnit> Mine;
				double X = 0.0, Y = 0.0;
				for (const LandCommand::Tag& T : Clip.Tags())
				{
					if (!T.bMine || T.Says == LandCommand::Chip::Gone) continue;
					Mine.push_back({ T.X, T.Y, LandGeneralEye::OpenWorth(T.Kind, std::max(T.Drawn, T.Figures)), T.W });
					X += T.X;
					Y += T.Y;
				}
				const double Heads = Clip.Side() == 1 ? 3.14159265358979 : 0.0;
				Eye.Begin(Rec, World, LandGeneralEye::Vec(X / static_cast<double>(Mine.size()), Y / static_cast<double>(Mine.size()), 0.0), Heads, 250.0, Set);
				const LandGeneralEye::OpenShot Shot = LandGeneralEye::FindOpening(Mine, Heads, Rec.Ground.W, Rec.Ground.H, World, Set);
				In.bOpen = Shot.bFound;
				In.OpenAt = Shot.LookAt;
				In.OpenHeading = Shot.Heading;
				In.OpenUp = Shot.Up;
				In.OpenTilt = Shot.Tilt;
				bOpened = true;
			}
			else if (bKeep && !K.IsOn() && Frame > 30 && !Eye.Opening())
			{
				K.Begin(Eye.LookAt().X, Eye.LookAt().Y);
				Settled = Battle;
			}
			const LandEye::Pose Was = Eye.Current();
			if (K.IsOn())
			{
				// (as the scene does: the look ahead is what the shot's own picture has it at, by how far off the eye stands)
				const double Back = std::hypot(Was.Look.X - Was.Eye.X, Was.Look.Y - Was.Eye.Y);
				const double Ahead = LandGeneralEye::AheadOf(Back);
				K.Step(LandKeepUp::Read(Rec, Clip.Tags(), Battle), std::sin(Eye.Heading()) * Ahead, std::cos(Eye.Heading()) * Ahead, Battle, Dt, true);
				In.bFollowAt = K.Place(In.FollowAt.X, In.FollowAt.Y);
				In.FollowAtId = K.Number();
			}
			const LandEye::Pose P = Eye.Update(In, Dt, Battle);
			const double Vx = (Eye.LookAt().X - WasX) / Dt, Vy = (Eye.LookAt().Y - WasY) / Dt;
			if (K.IsOn() && Battle > Settled + 2.0)
			{
				Out.Fastest = std::max(Out.Fastest, std::hypot(Vx, Vy));
				Out.Hardest = std::max(Out.Hardest, std::hypot(Vx - WasVx, Vy - WasVy) / Dt);
			}
			WasVx = Vx;
			WasVy = Vy;
			WasX = Eye.LookAt().X;
			WasY = Eye.LookAt().Y;
			if (Battle >= Asked && Battle > 10.0)
			{
				Asked = Battle + 1.0;
				const std::vector<Unit> Now = LandKeepUp::Read(Rec, Clip.Tags(), Battle);
				bool bFight = false, bIn = false, bNear = false, bMine = false;
				for (const Unit& U : Now)
				{
					if (!U.bMine) continue;
					const double Far = InPicture(P, U.X, U.Y, Rec.Ground.HeightAt(U.X, U.Y) + 1.0);
					bFight = bFight || U.bFighting;
					bIn = bIn || (U.bFighting && Far > 0.0 && Far < 600.0);
					bNear = bNear || (U.bFighting && Far > 0.0 && Far < 300.0);
					bMine = bMine || (Far > 0.0 && Far < 300.0);
				}
				Fights += bFight ? 1 : 0;
				Seen += bFight && bIn ? 1 : 0;
				Close += bFight && bNear ? 1 : 0;
				Near += bMine ? 1 : 0;
				++Seconds;
			}
			if (bTell && K.Changes() != Told)
			{
				Told = K.Changes();
				const LandFeed::Block* B = Rec.BlockOf(K.With());
				std::printf("     at %3.0f s over to %s\n", Battle, B ? B->Name.c_str() : "?");
			}
			++Frame;
			Battle += Dt * Speed / 2.0;
		}
		Out.Fight = Fights ? static_cast<double>(Seen) / Fights : 0.0;
		Out.Close = Fights ? static_cast<double>(Close) / Fights : 0.0;
		Out.Mine = Seconds ? static_cast<double>(Near) / Seconds : 0.0;
		Out.Changes = K.Changes();
		return Out;
	}
}

int main(int Argc, char** Argv)
{
	ByHand();
	double Left = 0.0, Kept = 0.0;
	for (int A = 1; A < Argc; ++A)
	{
		const std::string Folder = Argv[A];
		std::printf("%s\n", Folder.c_str());
		for (const double Speed : { 1.0, 4.0 })
		{
			const Watched Stood = Watch(Folder, false, Speed, false), Went = Watch(Folder, true, Speed, Speed == 1.0);
			std::printf("     x%.0f, a fight of his in the picture: left there %3.0f%%, kept up %3.0f%%; within 300 m: %3.0f%%, %3.0f%%; one of his units within 300 m: %3.0f%%, %3.0f%%; %d changes, at most %.0f m/s and %.0f m/s2\n", Speed,
				100.0 * Stood.Fight, 100.0 * Went.Fight, 100.0 * Stood.Close, 100.0 * Went.Close, 100.0 * Stood.Mine, 100.0 * Went.Mine, Went.Changes, Went.Fastest, Went.Hardest);
			if (Speed == 1.0)
			{
				Left += Stood.Close;
				Kept += Went.Close;
			}
			Check(Went.Fastest < 200.0 && Went.Hardest < 400.0, "the view glides, it does not jump");
			Check(Went.Changes <= 14, "and does not hop about");
		}
	}
	if (Argc > 1) Check(Kept >= Left && Kept / (Argc - 1) > 0.8, "kept up, a fight of his is near before the lens most of the time there is one");
	std::printf("%s\n", Failures ? "FAIL" : "PASS: the view keeps up with the battle");
	return Failures ? 1 : 0;
}
