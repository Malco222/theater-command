// Staying with a ship (Battle/AirShipStay; AIR-SCENE.md item 158, release 2, 24 December 2026; the Battle rules card's row
// "flyLockOn"): a click on a ship and the camera goes to her and round her, as it does with an aircraft.
//
// - the click: the ship under a pixel, from any end of her, the nearer of two, none beside her;
// - what she is called, and only what has been seen of her fate;
// - the eye, flown as the scene flies it (AAirBattle::AimShip: Battle/FreeEye on AirShipStay's settings) to every ship of
//   every recorded fleet from the strategy camera's places round the fight: one movement and no cut, there within a few
//   seconds, her length filling the picture's middle, not end on, out of her smoke, no other ship before her;
// - his hand: turned all the way round her as near as the wheel goes, the eye never on her deck nor under the sea;
// - from one ship to another, the same;
// - with --source <Source/TheaterCommand>: the scene's hooks, read from its source (it cannot be built here).
//
// Usage: air_ship_stay_test <recording.json> ...
//        air_ship_stay_test --source <Source/TheaterCommand>
// Exit 1 on a failure.

#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShipStay.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"
#include "Battle/FreeEye.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	constexpr double Pi = 3.14159265358979323846, Aspect = 16.0 / 9.0;
	using Vec = AirShow::Vec;
	int Failed = 0;

	void Check(bool bOk, const std::string& What, const std::string& Detail = std::string())
	{
		std::printf("  %s: %s%s%s%s\n", bOk ? "pass" : "FAIL", What.c_str(), Detail.empty() ? "" : " (", Detail.c_str(), Detail.empty() ? "" : ")");
		Failed += bOk ? 0 : 1;
	}

	std::string Said(const char* How, double A, double B = 0.0, double C = 0.0)
	{
		char Line[240];
		std::snprintf(Line, sizeof Line, How, A, B, C);
		return Line;
	}

	/** The land under the eye, as the scene gives it (AirBattleCamera.cpp's FLockFloor). */
	struct Under : FreeEye::World
	{
		const AirShow::Show* Show = nullptr;
		double Floor(double X, double Y) const override { return Show && Show->Ground ? Show->Ground(X, Y) : 0.0; }
	};

	/** Where a point falls in the picture: -1 to 1 across and up inside it; false behind the eye. */
	bool InPicture(const FreeEye::Pose& P, const Vec& At, double& OutX, double& OutY)
	{
		const FreeEye::Vec F = (P.Look - P.Eye).Unit(), R = FreeEye::Vec{ F.Y, -F.X, 0.0 }.Unit();
		const FreeEye::Vec U{ R.Y * F.Z - R.Z * F.Y, R.Z * F.X - R.X * F.Z, R.X * F.Y - R.Y * F.X };
		const FreeEye::Vec D = FreeEye::Vec{ At.X, At.Y, At.Z } - P.Eye;
		const double Z = D.X * F.X + D.Y * F.Y + D.Z * F.Z, Half = std::tan(P.Fov * 0.5 * Pi / 180.0);
		if (Z <= 0.1) return false;
		OutX = (D.X * R.X + D.Y * R.Y + D.Z * R.Z) / (Z * Half * Aspect);
		OutY = (D.X * U.X + D.Y * U.Y + D.Z * U.Z) / (Z * Half);
		return true;
	}

	/** How far a point lies outside a ship's hull and what stands on it (0 or less: on her). */
	double OffHull(const AirShow::Ship& S, const FreeEye::Vec& P)
	{
		const double Dx = P.X - S.At.X, Dy = P.Y - S.At.Y, Sn = std::sin(S.Face), Cs = std::cos(S.Face);
		const double Along = std::fabs(Dx * Sn + Dy * Cs), Flat = std::max(Along - S.Long * 0.5, std::fabs(Dx * Cs - Dy * Sn) - S.Beam * 0.5);
		return std::max(Flat, P.Z - (Along < 0.3 * S.Long ? 0.2 : 0.1) * S.Long); // (masts and funnels amidships, the decks toward her ends)
	}

	/** The camera as the scene flies it: AAirBattle::LockOn and AimShip. */
	struct Camera
	{
		const AirShow::Show& Show;
		FreeEye::Eye Eye;
		FreeEye::Pose Pose;
		const AirShow::Ship* Her = nullptr;
		bool bBegun = false;
		Vec Sun{ 0.5, -0.6, 0.62 };

		explicit Camera(const AirShow::Show& InShow) : Show(InShow) {}

		void Want()
		{
			const AirShipStay::View V = AirShipStay::ViewOf(Show, *Her, Vec(Pose.Eye.X, Pose.Eye.Y, Pose.Eye.Z), Sun, AirSky::Wind);
			Eye.Want(V.Heading, V.Tilt, Eye.ZoomOf(AirShipStay::Arm(*Her)));
		}

		void On(const AirShow::Ship& Of)
		{
			Her = &Of;
			if (bBegun) Want();
		}

		void Step(double Dt, double Turn = 0.0, double Zoom = 0.0, double Tilt = 0.0)
		{
			const FreeEye::Vec At = AirShipStay::Middle(*Her);
			if (!bBegun)
			{
				Eye.Set = AirShipStay::Boom(Aspect);
				Eye.Begin(Pose.Eye, AirShipStay::LooksAt(*Her, Pose.Eye, Pose.Look - Pose.Eye), At);
				Want();
				bBegun = true;
			}
			FreeEye::Input In;
			In.bLock = true;
			In.AnchorId = In.FrameId = AirShipStay::KeyOf(Her->Id);
			In.Anchor = In.Frame = At;
			In.Turn = Turn;
			In.Tilt = Tilt;
			In.Zoom = Zoom;
			In.Aspect = Aspect;
			In.AnchorClear = AirShipStay::KeptOff(*Her, Eye);
			Under Sea;
			Sea.Show = &Show;
			Pose = Eye.Update(In, Dt, &Sea);
		}
	};

	double Between(const FreeEye::Vec& A, const FreeEye::Vec& B)
	{
		const FreeEye::Vec P = A.Unit(), Q = B.Unit();
		return std::acos(std::clamp(P.X * Q.X + P.Y * Q.Y + P.Z * Q.Z, -1.0, 1.0)) * 180.0 / Pi;
	}

	void TheClick()
	{
		std::printf("== the click\n");
		using AirShipStay::Hull;
		const std::vector<Hull> Two = { { 3, 100.0, 200.0, 300.0, 220.0, 12.0, 900.0 }, { 4, 320.0, 206.0, 420.0, 206.0, 3.0, 4000.0 }, { 5, 250.0, 215.0, 350.0, 215.0, 12.0, 700.0 } };
		Check(AirShipStay::ShipAt(Two, 104.0, 203.0) == 3 && AirShipStay::ShipAt(Two, 200.0, 216.0) == 3, "a click anywhere from her bow to her stern is on her");
		Check(AirShipStay::ShipAt(Two, 280.0, 216.0) == 5, "where two lie across each other, the nearer");
		Check(AirShipStay::ShipAt(Two, 400.0, 212.0) == 4 && AirShipStay::ShipAt(Two, 400.0, 217.0) == -1, "one far off is hit within 9 pixels, and the sea beside her is the sea");
		Check(AirShipStay::ShipAt({ { 6, 100.0, 100.0, 100.0, 100.0, 4.0, 500.0 } }, 103.0, 104.0) == 6, "one seen end on");
		Check(AirShipStay::ShipAt({}, 1.0, 1.0) == -1 && AirShipStay::ShipAt({ { 6, 1.0, 1.0, 2.0, 2.0, 4.0, -5.0 } }, 1.0, 1.0) == -1, "none, and none behind the eye");
		Check(AirShipStay::IdOf(AirShipStay::KeyOf(0)) == 0 && AirShipStay::IdOf(AirShipStay::KeyOf(17)) == 17 && AirShipStay::IdOf(412) == -1 && AirShipStay::IdOf(-1) == -1, "a ship's key is never an aircraft's");

		AirShow::Ship Her;
		Her.Class = "cv";
		Her.Name = "Akagi";
		const std::string Dot = " \xC2\xB7 ";
		Check(AirShipStay::Words(Her, 0, Dot) == "Akagi \xC2\xB7 aircraft carrier" && AirShipStay::Words(Her, 1, ", ") == "Akagi, aircraft carrier, hit" && AirShipStay::Words(Her, 2, ", ") == "Akagi, aircraft carrier, lost", "her name, her kind, and what has been seen of her fate");
		Her.Name.clear();
		Her.Class = "dd";
		Check(AirShipStay::Words(Her, 0, Dot) == "Destroyer", "a ship without a name");
		for (double K = 0.0; K < 6.28; K += 0.1)
		{
			Her.Long = 250.0;
			Her.Beam = 32.0;
			Her.Face = 1.0;
			const double Off = AirShipStay::Clear(Her, K, 0.0);
			if (Off < 0.5 * Her.Beam + AirShipStay::OffSide - 1e-6 || Off > 0.5 * Her.Long + AirShipStay::OffEnds + 1e-6) Check(false, "kept off her by her shape", Said("%.0f m at %.1f", Off, K));
		}
	}

	void TheFleet(const std::string& Path)
	{
		AirFeed::Recording Rec;
		std::string Text, Error;
		{
			std::ifstream In(Path, std::ios::binary);
			std::stringstream All;
			All << In.rdbuf();
			Text = All.str();
		}
		if (!AirFeed::ReadRecording(Text, Rec, Error))
		{
			Check(false, "reads " + Path, Error);
			return;
		}
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238u);
		AirFeed::Apply(Rec.Board, Show);
		if (Rec.Board.StageKey.empty() && !Rec.Board.Land.empty())
		{
			const auto Land = std::make_shared<const AirGround::BoardLand>(Rec.Board.Land);
			Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
		}
		AirDesk::Desk Desk;
		Desk.Begin(Rec.Board, Rec.Views.front().Head.Me);
		const AirFeed::Frame& First = Rec.Views.front();
		Show.Take(First.Head.T, First.Groups, First.Events, First.Ships, &First.Marks);
		Desk.Take(First);
		std::printf("== %s: %d ships\n", Path.substr(Path.find_last_of('/') + 1).c_str(), static_cast<int>(Show.Ships().size()));
		if (Show.Ships().empty())
		{
			return;
		}
		struct Worst
		{
			double Takes = 0.0, Turn = 0.0, Small = 1e9, Big = 0.0, Aside = 0.0, Hull = 1e9, Low = 1e9, Round = 1e9, RoundLow = 1e9, EndOn = 1e9, RoundTurn = 0.0;
			int Cuts = 0, Smoke = 0, Behind = 0, Blocked = 0, Flown = 0, Hops = 0, HopCuts = 0, EndOns = 0;
			double HopTakes = 0.0;
		} W;
		std::string Slow;
		for (const double Dt : { 1.0 / 60.0, 1.0 / 25.0 })
		{
			for (const AirShow::Ship& Her : Show.Ships())
			{
				for (int K = 0; K < 6; ++K)
				{
					// (the strategy camera: looking at the middle of the fight from 1.4 to 9 km off and 8 to 60 degrees up)
					const double Bearing = K * Pi / 3.0 + 0.3 * Her.Id, Far = 1400.0 * std::pow(1.45, (K * 5 + Her.Id) % 6), Up = (8.0 + 52.0 * ((K * 2 + Her.Id) % 5) / 4.0) * Pi / 180.0;
					const FreeEye::Vec Fight{ Rec.Board.TargetX, Rec.Board.TargetY, 900.0 };
					Camera C(Show);
					C.Pose.Eye = Fight + FreeEye::Vec{ std::sin(Bearing) * std::cos(Up), std::cos(Bearing) * std::cos(Up), std::sin(Up) } * Far;
					C.Pose.Look = Fight;
					const FreeEye::Vec Stood = C.Pose.Eye;
					C.On(Her);
					FreeEye::Vec LookWas = C.Pose.Look - C.Pose.Eye;
					std::vector<FreeEye::Pose> Way;
					for (double T = 0.0; T < 14.0; T += Dt)
					{
						C.Step(Dt);
						W.Cuts += C.Pose.bCut ? 1 : 0;
						if (Way.empty() && (C.Pose.Eye - Stood).Length() > 0.03 * (Stood - AirShipStay::Middle(Her)).Length()) ++W.Cuts; // (a jump that is not said)
						const FreeEye::Vec Look = C.Pose.Look - C.Pose.Eye;
						W.Turn = std::max(W.Turn, Between(Look, LookWas) / Dt);
						LookWas = Look;
						W.Hull = std::min(W.Hull, OffHull(Her, C.Pose.Eye));
						W.Low = std::min(W.Low, C.Pose.Eye.Z - (Show.Ground ? std::max(0.0, Show.Ground(C.Pose.Eye.X, C.Pose.Eye.Y)) : 0.0));
						Way.push_back(C.Pose);
					}
					// (there: the first frame after which the eye is never again more than a twentieth of the boom from where it ends)
					size_t There = Way.size();
					while (There > 0 && (Way[There - 1].Eye - C.Pose.Eye).Length() < 0.05 * AirShipStay::Arm(Her)) --There;
					if (There * Dt > W.Takes)
					{
						W.Takes = There * Dt;
						Slow = Said("ship %.0f from %.0f m", Her.Id, (Stood - AirShipStay::Middle(Her)).Length());
					}
					// The picture she is left in.
					const Vec Ahead(std::sin(Her.Face), std::cos(Her.Face), 0.0);
					double BX = 0.0, BY = 0.0, SX = 0.0, SY = 0.0, MX = 0.0, MY = 0.0;
					const bool bSeen = InPicture(C.Pose, Her.At + Ahead * (0.5 * Her.Long), BX, BY) && InPicture(C.Pose, Her.At - Ahead * (0.5 * Her.Long), SX, SY) && InPicture(C.Pose, Her.At, MX, MY);
					W.Behind += bSeen ? 0 : 1;
					W.Big = std::max(W.Big, 0.5 * std::fabs(BX - SX));
					W.Aside = std::max({ W.Aside, std::fabs(MX), std::fabs(MY) });
					const Vec From(C.Pose.Eye.X - Her.At.X, C.Pose.Eye.Y - Her.At.Y, 0.0);
					const double Flat = std::hypot(From.X, From.Y);
					const Vec Off = From * (1.0 / Flat);
					// (among ships moored side by side she may have to be looked at from past her end)
					const double Side = std::fabs(std::asin(std::clamp(Off.X * Ahead.Y - Off.Y * Ahead.X, -1.0, 1.0))) * 180.0 / Pi;
					W.EndOn = std::min(W.EndOn, Side);
					W.EndOns += Side < 30.0 ? 1 : 0;
					if (Side >= 30.0) W.Small = std::min(W.Small, 0.5 * std::fabs(BX - SX));
					const double Lee = (Off.X * AirSky::Wind.X + Off.Y * AirSky::Wind.Y) / std::hypot(AirSky::Wind.X, AirSky::Wind.Y);
					W.Smoke += Lee > std::cos(50.0 * Pi / 180.0) ? 1 : 0;
					W.Blocked += AirShipStay::Hidden(Show, Her, Off, Flat, C.Eye.Tilt()) > 0 ? 1 : 0;
					++W.Flown;
					// His hand: the wheel all the way in, and a drag right round her, looking down on her and up from the water.
					if (K < 2)
					{
						for (double T = 0.0; T < 14.0; T += Dt)
						{
							const FreeEye::Vec Before = C.Pose.Look - C.Pose.Eye;
							C.Step(Dt, T > 2.0 && T < 8.0 ? (K ? 90.0 : -90.0) * Dt : 0.0, T < 1.5 ? 12.0 * Dt : 0.0, T > 8.0 && T < 9.0 ? 80.0 * Dt : T > 10.0 ? -60.0 * Dt : 0.0);
							W.Round = std::min(W.Round, OffHull(Her, C.Pose.Eye));
							W.RoundLow = std::min(W.RoundLow, C.Pose.Eye.Z);
							W.RoundTurn = std::max(W.RoundTurn, Between(C.Pose.Look - C.Pose.Eye, Before) / Dt);
						}
					}
					else if (K == 2)
					{
						// Another ship clicked from here.
						const AirShow::Ship& Next = Show.Ships()[(static_cast<size_t>(&Her - Show.Ships().data()) + 1) % Show.Ships().size()];
						if (&Next != &Her)
						{
							C.On(Next);
							double Last = 0.0;
							++W.Hops;
							std::vector<FreeEye::Vec> Hop;
							for (double T = 0.0; T < 12.0; T += Dt)
							{
								C.Step(Dt);
								W.HopCuts += C.Pose.bCut ? 1 : 0;
								W.Hull = std::min({ W.Hull, OffHull(Her, C.Pose.Eye), OffHull(Next, C.Pose.Eye) });
								Hop.push_back(C.Pose.Eye);
							}
							for (size_t I = 0; I < Hop.size(); ++I)
							{
								if ((Hop[I] - C.Pose.Eye).Length() > 0.05 * AirShipStay::Arm(Next)) Last = I * Dt;
							}
							W.HopTakes = std::max(W.HopTakes, Last);
						}
					}
				}
			}
		}
		Check(W.Cuts == 0, "to every ship from every side in one movement, no cut", Said("%.0f flown", W.Flown));
		Check(W.Takes > 0.5 && W.Takes < 6.5, "there in a few seconds", Said("%.1f s at the longest, ", W.Takes) + Slow);
		Check(W.Turn < 95.0, "and no whip of the head on the way", Said("%.0f degrees a second at the most", W.Turn));
		Check(W.Behind == 0 && W.Aside < 0.25, "she is in the picture's middle", Said("%.2f of it off at the most", W.Aside));
		Check(W.Small > 0.3 && W.Big < 0.85, "and fills it", Said("%.2f to %.2f of its width", W.Small, W.Big));
		Check(W.EndOn > 14.0 && W.EndOns * 12 <= W.Flown, "not end on", Said("%.0f of %.0f less than 30 degrees off her bow or stern, the least %.0f", W.EndOns, W.Flown, W.EndOn));
		Check(W.Smoke == 0, "never down wind of her, in her smoke", Said("%.0f", W.Smoke));
		std::printf("  note: another ship or a hill before her in %d of %d\n", W.Blocked, W.Flown);
		Check(W.Hull > 5.0 && W.Low > 5.0, "clear of every hull and of the water on the way", Said("%.0f m off, %.0f m up at the least", W.Hull, W.Low));
		Check(W.Round > 5.0 && W.RoundLow > 5.0, "and turned all round her as near as the wheel goes", Said("%.0f m off her, %.0f m up at the least", W.Round, W.RoundLow));
		if (Show.Ships().size() > 1) Check(W.HopTakes < 7.5 && W.HopCuts <= W.Hops, "from one ship to the next in one movement, or one cut across the fleet", Said("%.1f s at the longest, %.0f cuts in %.0f", W.HopTakes, W.HopCuts, W.Hops));

		// What has been seen of them (AirDesk::Desk::ShipSeen): the same ships the counts at the top have.
		for (const AirFeed::Frame& View : Rec.Views) Desk.Take(View);
		Desk.Reach(Rec.Views.back().Head.T);
		int Hit = 0, Lost = 0;
		for (const AirShow::Ship& Her : Show.Ships())
		{
			Hit += Desk.ShipSeen(Her.Id) > 0 ? 1 : 0;
			Lost += Desk.ShipSeen(Her.Id) > 1 ? 1 : 0;
		}
		Check(Hit == Desk.ShipsHit() && Lost == Desk.ShipsSunk(), "her word is the count's at the top", Said("%.0f hit, %.0f of them lost", Hit, Lost));
	}

	std::string Read(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream All;
		All << In.rdbuf();
		return All.str();
	}

	void TheScene(const std::string& Root)
	{
		std::printf("== the scene's side\n");
		const std::string Camera = Read(Root + "/Battle/AirBattleCamera.cpp"), Screen = Read(Root + "/Battle/AirBattleScreen.cpp"), Hud = Read(Root + "/Battle/AirBattleHud.cpp");
		const auto Has = [](const std::string& In, const std::string& What) { return In.find(What) != std::string::npos; };
		const size_t Pick = Camera.find("bool AAirBattle::PickCamera");
		const std::string Picks = Pick == std::string::npos ? std::string() : Camera.substr(Pick, Camera.find("\n}\n", Pick) - Pick);
		const size_t Lock = Picks.find("S.bLockOn && !S.bClose"), Plane = Picks.find("PlaneUnder(Pixel)"), Ship = Picks.find("ShipUnder(Pixel)");
		Check(Lock != std::string::npos && Lock < Plane && Plane < Ship, "a click takes a ship only with the row flyLockOn on, and an aircraft before her");
		Check(Has(Camera, "AirShipStay::ViewOf(") && Has(Camera, "AirShipStay::Boom(") && Has(Camera, "AirShipStay::KeptOff("), "the eye is flown by the same settings as here");
		Check(Has(Camera, "TheaterAirNoShipStay"), "and has a switch of its own for a test run");
		Check(Has(Screen, "STAYING WITH") && Has(Screen, "ShipHint("), "the plate and the note under the pointer say so");
		Check(Has(Hud, "ShipFilm.Ship()"), "LOCK ON pressed while an attack is filmed stays with its ship");
	}
}

int main(int Count, char** Given)
{
	if (Count == 3 && std::string(Given[1]) == "--source")
	{
		TheScene(Given[2]);
	}
	else
	{
		TheClick();
		for (int K = 1; K < Count; ++K) TheFleet(Given[K]);
	}
	std::printf("%s\n", Failed ? "FAILED" : "all pass");
	return Failed ? 1 : 0;
}
