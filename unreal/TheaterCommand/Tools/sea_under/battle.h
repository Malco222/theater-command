#pragma once
// A recorded battle gone under the water with, as ASeaBattle and FSeaUnder do it: PlanShots' trial and its windows (November's
// director first, then the attack's), and the show played on with what stirs the water kept, moment by moment. For
// Tools/sea_under/attack_test.cpp, which checks it, and look.cpp, which draws it. No engine.
#include "Battle/SeaFeed.h"
#include "Battle/SeaShow.h"
#include "Battle/SeaUnderCore.h"
#include "Battle/SeaUnderTale.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

struct UnderNight
{
	SeaFeed::Recording Rec;
	std::vector<SeaUnder::Window> Windows; // both directors', in order
	size_t Novembers = 0;                  // how many of them are the first director's
	double BeginT = 0.0, EndT = 0.0;
	int Mine = 0;
	bool bNight = false;
	double Daylight = 1.0, SunUp = 42.0, SunFrom = 235.0;

	bool Read(const std::string& Path, int InMine, std::string& Error)
	{
		std::ifstream File(Path);
		std::stringstream Text;
		Text << File.rdbuf();
		if (!SeaFeed::ReadRecording(Text.str(), Rec, Error) || Rec.Views.empty()) { return false; }
		BeginT = Rec.Views.front().Head.T;
		EndT = Rec.Views.back().Head.T;
		Mine = InMine >= 0 ? InMine : SeaFeed::SideOf(Rec.Views.front().Head.Me);
		return true;
	}

	/** PlanShots: the trial played through a tenth of a second a step, as the game does. */
	void Plan(bool bStaged)
	{
		SeaShow::Show Trial(Rec.Seed ? Rec.Seed : 239);
		Trial.SetField(Rec.Board);
		Trial.SetMine(Mine);
		const double Mid = Rec.Board.Size * 0.5;
		Trial.Eye = SeaShow::Vec(Mid, Mid - 3000.0, 900.0);
		const double ClearBy = SeaUnder::UnheldClearBy(SeaUnderFilm::SeeDay, SeaUnderFilm::SeeNight);
		SeaUnder::Director First;
		First.Begin(Rec.Board, ClearBy);
		SeaUnderFilm::Attacks Attacks;
		Attacks.Begin(ClearBy);
		size_t Given = 0;
		auto Next = [&]()
		{
			const SeaFeed::Frame& F = Rec.Views[Given++];
			Trial.Take(F.Head.T, F.Pieces, F.Events, F.bZones ? &F.Zones : nullptr, F.Head.Contact);
			First.Told(F.Head.T, F.Pieces, F.Events);
		};
		Next();
		const double Step = 0.1;
		for (int K = 0; BeginT + K * Step <= EndT + 1e-6; ++K)
		{
			const double T = BeginT + K * Step;
			while (Given < Rec.Views.size() && Rec.Views[Given - 1].Head.T <= T + 1e-9) { Next(); }
			Trial.Advance(T);
			First.Step(T, Trial);
			Attacks.Step(T, Trial);
			Trial.Effects.clear();
		}
		std::vector<SeaUnder::Director::Beat> Beats;
		if (bStaged)
		{
			for (const SeaFeed::Beat& B : Rec.Beats) { Beats.push_back({ B.From, B.To, B.Screen }); }
			if (Beats.empty()) { Beats.push_back({ BeginT, EndT, (EndT - BeginT) / std::clamp((EndT - BeginT) / 40.0, 1.0, 6.0) }); }
		}
		Windows = First.Finish({}, Beats, BeginT, EndT);
		Novembers = Windows.size();
		const std::vector<SeaUnder::Window> More = Attacks.Finish(Windows, Beats, BeginT, EndT);
		Windows.insert(Windows.end(), More.begin(), More.end());
		std::stable_sort(Windows.begin(), Windows.end(), [](const SeaUnder::Window& L, const SeaUnder::Window& R) { return L.From < R.From; });
	}

	// ---- The battle played on.
	SeaShow::Show Live{ 239 };
	SeaUnder::Water Sea;
	SeaUnderFilm::Tale Stirs;
	SeaUnder::Frame InWater;
	std::vector<SeaShow::Show::ChargeDown> Down;
	std::map<int, SeaUnder::BoatNow> Boats;
	std::vector<SeaUnder::Hull> Others;
	size_t Taken = 0;
	double Now = 0.0;

	void Begin()
	{
		Live = SeaShow::Show(Rec.Seed ? Rec.Seed : 239);
		Live.SetField(Rec.Board);
		Live.SetMine(Mine);
		Sea = SeaUnder::Water();
		Sea.Begin(Rec.Board, SeaUnderFilm::SeeDay, SeaUnderFilm::SeeNight);
		Stirs.Begin();
		Taken = 0;
		Now = BeginT;
		Take();
	}
	void Take()
	{
		const SeaFeed::Frame& V = Rec.Views[Taken++];
		Live.Take(V.Head.T, V.Pieces, V.Events, V.bZones ? &V.Zones : nullptr, V.Head.Contact);
	}
	/** One frame of the game: the show on to T, its effects handed over, then what the view remembers (FSeaUnder's order). */
	std::vector<SeaShow::Fx> Go(double T)
	{
		Now = T;
		while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) { Take(); }
		Live.Advance(T);
		const std::vector<SeaShow::Fx> Told = Live.Effects;
		for (const SeaShow::Fx& E : Told)
		{
			Stirs.Effect(T, E, Live);
			if (E.Kind == SeaShow::FxKind::ChargeBurst) { Sea.Burst(T, SeaUnder::P3(E.At.X, E.At.Y, E.At.Z), E.What); }
			if (E.Kind == SeaShow::FxKind::TorpedoHit) { Sea.Burst(T, SeaUnder::P3(E.At.X, E.At.Y, -SeaUnderFilm::RunsAt), "torpedo"); }
		}
		Live.Effects.clear();
		Live.ChargesDown(Down);
		Boats.clear();
		Others.clear();
		for (const SeaShow::ShipOut& Ship : Live.Ships())
		{
			if (Ship.Doing == SeaShow::Fate::Gone) { continue; }
			Others.push_back(SeaUnder::HullOf(Ship));
			if (Ship.Class == "ss") { Boats.emplace(Ship.Piece, SeaUnder::BoatNow{ SeaUnder::P3(Ship.At.X, Ship.At.Y, -Ship.Keel), ConvoyLook::AheadOf(Ship.Heading) * Ship.Speed }); }
		}
		Sea.Remember(T, Down, Boats);
		Stirs.Remember(T, Live);
		return Told;
	}
	bool Eye(const SeaUnder::Window& W, SeaUnder::EyePose& Out) const
	{
		if (W.What == SeaUnder::Kind::Fire || W.What == SeaUnder::Kind::Strike) { return SeaUnderFilm::EyeOfAttack(W, Live, Stirs, Others, SunFrom, Now, Out); }
		const SeaShow::ShipOut* Boat = Live.Ship(W.Boat);
		SeaUnder::BoatPose Her = Boat ? SeaUnder::PoseOf(*Boat) : SeaUnder::BoatPose();
		Her.bThere = Her.bThere && Boat != nullptr && !SeaUnder::CrewUp(*Boat, Now);
		return SeaUnder::EyeOf(W, Her, Others, Now, Out);
	}
	SeaUnderFilm::Water Day() const
	{
		SeaUnderFilm::Water Out;
		Out.Daylight = Daylight;
		Out.See = SeaUnderFilm::SeeNight + (SeaUnderFilm::SeeDay - SeaUnderFilm::SeeNight) * Daylight;
		Out.SunUp = SunUp;
		Out.SunFrom = SunFrom;
		Out.Ripples = SeaUnderFilm::Ripples;
		return Out;
	}
	void Lay(const SeaUnder::Window* In, const SeaUnder::P3& At, SeaUnderFilm::Stirred& Out)
	{
		const SeaShow::ShipOut* Boat = In ? Live.Ship(In->Boat) : nullptr;
		const SeaUnder::BoatPose Pose = Boat ? SeaUnder::PoseOf(*Boat) : SeaUnder::BoatPose();
		Sea.Lay(Now, At, Pose.bThere ? &Pose : nullptr, Daylight, SunUp, SunFrom, InWater);
		Stirs.Lay(Now, At, Day().See, Live, InWater.Drums, In, Out);
	}
};
