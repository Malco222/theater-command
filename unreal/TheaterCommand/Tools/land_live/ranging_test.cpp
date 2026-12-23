// Sound ranging's cloud test (release 2; Brian, 28 November 2026; the rules' soundranging): a battle fought with the rule
// on, grown delta by delta as the 3D game grows it, read by the clipboard (LandCommand) and played by the replay
// (LandPlay) twice: with the game's own veil over the batteries he knows only by their circles, and without it. Checks:
//  - an enemy battery with a circle stands on his screen by the circle alone: its tag at the middle, never at the guns,
//    the guns always inside, the circle never wider than it was; a click anywhere in it is a click on the battery;
//  - its shots give no flash and no smoke, are heard from the circle, and beat it; what lands on it bursts at the
//    circle; nothing else in the battle is moved, added or lost;
//  - located, it stands where it is again; and a battery of his own keeps its place, its circle only what the enemy has.
// Usage: ranging_test <folder he attacks> <folder he defends>  (header.json, deltas.jsonl each: deltas.ts, ranging.sh)

#include "Battle/LandCommand.h"
#include "Battle/LandFeed.h"
#include "Battle/LandJson.h"
#include "Battle/LandPlay.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace
{
	int Failures = 0;

	void Check(bool bOk, const std::string& What)
	{
		if (bOk) return;
		++Failures;
		if (Failures <= 30) std::printf("FAIL: %s\n", What.c_str());
	}

	bool Grow(const std::string& Folder, LandFeed::Recording& Rec)
	{
		std::string Header, Error;
		if (!LandJson::ReadFile(Folder + "/header.json", Header) || !LandFeed::ReadRecording(Header, Rec, Error))
		{
			std::printf("%s/header.json: %s\n", Folder.c_str(), Error.c_str());
			return false;
		}
		std::ifstream In(Folder + "/deltas.jsonl");
		std::string Line;
		while (std::getline(In, Line))
		{
			LandFeed::Grown Grew;
			if (!Line.empty() && !LandFeed::AppendDelta(Line, Rec, Grew, Error))
			{
				std::printf("%s/deltas.jsonl: %s\n", Folder.c_str(), Error.c_str());
				return false;
			}
		}
		return !Rec.Views.empty();
	}

	bool Same(const LandPlay::Vec& A, const LandPlay::Vec& B, double Dx = 0.0, double Dy = 0.0)
	{
		return std::hypot(A.X + Dx - B.X, A.Y + Dy - B.Y) < 1e-6;
	}

	/** What one battle showed. */
	struct Tally
	{
		int Ringed = 0, Shots = 0, Moved = 0, Struck = 0, NoFlash = 0, Clicks = 0, Crossed = 0, Located = 0;
		double First = 0.0, Last = 0.0, NearestTold = 1e9;
	};

	Tally Watch(const std::string& Folder, bool bHeAttacks)
	{
		Tally Seen;
		LandFeed::Recording Rec;
		if (!Grow(Folder, Rec))
		{
			Check(false, Folder + " could not be read");
			return Seen;
		}
		LandCommand::General G;
		G.Begin(Rec);
		Check(G.Side() == (bHeAttacks ? 0 : 1), "the general commands the side the header says");

		LandPlay::World Plain, Veiled;
		Veiled.Veiled = [&G](int Block, double& OutDx, double& OutDy)
		{
			const LandCommand::Tag* T = G.TagOf(Block);
			if (!T || (T->VeilX == 0.0 && T->VeilY == 0.0)) return false;
			OutDx = T->VeilX;
			OutDy = T->VeilY;
			return true;
		};
		LandPlay::Replay As, By;
		As.Begin(Rec, Plain);
		By.Begin(Rec, Veiled);

		std::map<int, double> Was; // (each battery's circle a moment ago)
		std::vector<LandPlay::Effect> FxA, FxB;
		std::vector<LandPlay::Noise> NoA, NoB;
		std::vector<LandPlay::Loss> LoA, LoB;
		const double Step = 0.1;
		for (double T = 0.0; T < Rec.Fought; T += Step)
		{
			G.Update(Rec, T + Step);
			const LandFeed::View* V = Rec.ViewAt(T + Step);
			const size_t At = static_cast<size_t>(V - Rec.Views.data());
			const LandFeed::View* W = At + 1 < Rec.Views.size() ? &Rec.Views[At + 1] : nullptr;
			std::map<int, double> Is;
			for (const LandCommand::Tag& Tag : G.Tags())
			{
				const LandFeed::Unit* U = nullptr;
				const LandFeed::Unit* N = nullptr;
				for (const LandFeed::Unit& One : V->Units) if (One.Id == Tag.Block) U = &One;
				if (W) for (const LandFeed::Unit& One : W->Units) if (One.Id == Tag.Block) N = &One;
				if (!U) continue;
				if (Tag.RingR <= 0.0)
				{
					const bool bSoon = Tag.VeilX != 0.0 || Tag.VeilY != 0.0;
					Check(!Tag.bRanged && (!bSoon || (!Tag.bMine && Tag.bHidden)), "no circle, no veil, but on an enemy hidden still and about to have one");
					if (Was.count(Tag.Block)) ++Seen.Located;
					continue;
				}
				++Seen.Ringed;
				Is[Tag.Block] = Tag.RingR;
				if (Was.count(Tag.Block)) Check(Tag.RingR <= Was[Tag.Block] + 1e-6, "a circle never widens");
				if (Seen.First <= 0.0) Seen.First = Tag.RingR;
				Seen.Last = Tag.RingR;
				Check(Tag.bRanged == !Tag.bMine, "the enemy's stands by its circle, his own does not");
				// (where it truly is: the views' own line)
				const double K = N && W->T > V->T ? std::clamp((T + Step - V->T) / (W->T - V->T), 0.0, 1.0) : 0.0;
				const double X = N ? U->X + (N->X - U->X) * K : U->X, Y = N ? U->Y + (N->Y - U->Y) * K : U->Y;
				Check(std::hypot(Tag.RingX - X, Tag.RingY - Y) <= Tag.RingR + 1e-6, "the guns are inside their circle");
				if (Tag.bMine)
				{
					Check(std::hypot(Tag.X - X, Tag.Y - Y) < 1.0, "his own battery's tag stays on it");
					continue;
				}
				Check(Tag.X == Tag.RingX && Tag.Y == Tag.RingY, "the enemy's tag stands at the circle's middle");
				Check(std::hypot(Tag.X - Tag.VeilX - X, Tag.Y - Tag.VeilY - Y) < 1.0, "its veil is the way from its guns to the middle");
				Seen.NearestTold = std::min(Seen.NearestTold, std::hypot(Tag.VeilX, Tag.VeilY));
				// (a click anywhere in it: the battery, an enemy he can see nearer the pointer, or, where two batteries' circles
				// cross, the other one if the click is nearer its middle; its own middle is always its own)
				const auto Share = [](const LandCommand::Tag& Of, double X1, double Y1) { return std::hypot(X1 - Of.RingX, Y1 - Of.RingY) / Of.RingR; };
				const LandCommand::Tag* Mid = G.TagOf(G.EnemyAt(Tag.RingX, Tag.RingY, 5.0));
				Check(Mid && (Mid->Block == Tag.Block || (!Mid->bRanged && !Mid->bHidden)), "a click on the circle's middle is a click on the battery");
				for (int A = 0; A < 8; ++A)
				{
					const double Turn = A * 0.785398, Out = Tag.RingR * (A % 2 ? 0.9 : 0.5);
					const double Px = Tag.RingX + Out * std::sin(Turn), Py = Tag.RingY + Out * std::cos(Turn);
					const int Hit = G.EnemyAt(Px, Py, 5.0);
					const LandCommand::Tag* On = G.TagOf(Hit);
					const bool bOther = On && On->bRanged && Hit != Tag.Block && Share(*On, Px, Py) <= Share(Tag, Px, Py) + 1e-9;
					Check(Hit == Tag.Block || bOther || (On && !On->bRanged && !On->bHidden), "a click in the circle is a click on the battery");
					if (Hit == Tag.Block) ++Seen.Clicks;
					if (bOther) ++Seen.Crossed;
				}
			}
			Was = Is;

			FxA.clear(); FxB.clear(); NoA.clear(); NoB.clear(); LoA.clear(); LoB.clear();
			As.Step(T, T + Step, FxA, NoA, LoA);
			By.Step(T, T + Step, FxB, NoB, LoB);
			Check(LoA.size() == LoB.size(), "the same men fall");
			Check(NoA.size() == NoB.size(), "every sound is kept");
			for (size_t I = 0; I < std::min(NoA.size(), NoB.size()); ++I)
			{
				const LandPlay::Noise& A = NoA[I];
				const LandPlay::Noise& B = NoB[I];
				Check(A.Kind == B.Kind && A.T == B.T && A.Track == B.Track, "the same sounds, in the same order");
				Check(A.Veiled == -1, "without the veil no shot is veiled");
				// (every shot by a battery that is hidden still, or known by its circle alone: from the first)
				if (B.Kind == LandPlay::NoiseKind::Shot && B.Track >= 0)
				{
					const LandCommand::Tag* Who = G.TagOf(Rec.Tracks[static_cast<size_t>(B.Track)].Block);
					const bool bSecret = Who && !Who->bMine && (Who->bRanged || (Who->bHidden && Who->Kind == "art"));
					Check(!bSecret || B.Veiled == Who->Block, "no shot of a secret battery is seen or heard where it stands");
				}
				if (B.Veiled >= 0)
				{
					++Seen.Shots;
					const LandCommand::Tag* Tag = G.TagOf(B.Veiled);
					Check(Tag && (Tag->bRanged || Tag->bHidden) && B.Kind == LandPlay::NoiseKind::Shot, "a veiled shot is a ranged battery's");
					if (Tag) Check(Same(A.At, B.At, Tag->VeilX, Tag->VeilY) && Same(A.From, B.From, Tag->VeilX, Tag->VeilY), "it is heard from the circle, as far off its middle as the gun is off the battery's");
				}
				else if (!Same(A.At, B.At)) ++Seen.Moved;
			}
			// (the plain battle's effects in order: each is the veiled battle's next one, there or moved to the circle, or it is
			// a ranged battery's own flash or smoke)
			size_t J = 0;
			for (const LandPlay::Effect& A : FxA)
			{
				if (J < FxB.size() && FxB[J].Kind == A.Kind && FxB[J].Name == A.Name && FxB[J].T == A.T)
				{
					const LandPlay::Effect& B = FxB[J];
					if (Same(A.At, B.At)) { ++J; continue; }
					bool bOnOne = false;
					for (const LandCommand::Tag& Tag : G.Tags()) bOnOne = bOnOne || (Same(A.At, B.At, Tag.VeilX, Tag.VeilY));
					if (bOnOne) { ++Seen.Struck; ++J; continue; }
				}
				Check(A.Kind == LandPlay::FxKind::Muzzle || A.Kind == LandPlay::FxKind::Shots, "only a flash or its rounds are held back: " + A.Name);
				bool bNear = false;
				for (const LandCommand::Tag& Tag : G.Tags()) bNear = bNear || ((Tag.VeilX != 0.0 || Tag.VeilY != 0.0) && std::hypot(A.At.X - (Tag.bRanged ? Tag.X - Tag.VeilX : Tag.X), A.At.Y - (Tag.bRanged ? Tag.Y - Tag.VeilY : Tag.Y)) < 250.0);
				Check(bNear, "only a ranged battery's flash is held back");
				++Seen.NoFlash;
			}
			Check(J == FxB.size(), "nothing is added to the battle");
		}
		if (!bHeAttacks) Check(Seen.Shots == 0 && Seen.NoFlash == 0 && Seen.Struck == 0 && Seen.Moved == 0, "his own battery fires, sounds and is struck where it stands");
		return Seen;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::printf("usage: ranging_test <folder he attacks> <folder he defends>\n");
		return 2;
	}
	const Tally A = Watch(Argv[1], true), D = Watch(Argv[2], false);
	Check(A.Ringed > 100 && A.Located > 0, "the battle he attacks ranges a battery and locates it");
	Check(A.First > A.Last && A.Last < 100.0, "its circle closes");
	Check(A.Shots > 0 && A.NoFlash > 0, "a ranged battery fires unseen");
	Check(A.Struck > 0, "what lands on a ranged battery bursts at its circle");
	Check(A.Clicks > 0, "a click in a circle takes the battery");
	std::printf("%d clicks in a circle took its battery, %d the other one whose circle crosses it, its middle nearer\n", A.Clicks, A.Crossed);
	Check(D.Ringed > 100, "the battle he defends has a battery of his own ranged");
	std::printf("he attacks: a circle in %d tenths of a second, %.0f m closing to %.0f m, its middle never nearer the guns than %.0f m; %d shots heard from it, %d flashes held back, %d bursts and %d sounds moved to it, located %d times\n",
		A.Ringed, A.First, A.Last, A.NearestTold, A.Shots, A.NoFlash, A.Struck, A.Moved, A.Located);
	std::printf("he defends: his own battery ranged in %d tenths of a second, %.0f m closing to %.0f m, nothing of it moved\n", D.Ringed, D.First, D.Last);
	std::printf(Failures ? "FAIL (%d)\n" : "PASS\n", Failures);
	return Failures ? 1 : 0;
}
