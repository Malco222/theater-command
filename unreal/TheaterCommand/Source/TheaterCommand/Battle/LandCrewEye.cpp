#include "Battle/LandCrewEye.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace LandCrewEye
{
	namespace
	{
		constexpr double Near = 5.0;         // a crewman this near her is up beside her, metres
		constexpr double Lately = 10.0;      // she fired this lately, seconds
		constexpr double Moving = 1.0;       // on the move at this pace and more, metres a second,
		constexpr double Driven = 8.0;       // and no faster: a vehicle past it is out of the picture in a second or two,
		constexpr double Run = 4.5;          // and a man past it sits in a lorry
		constexpr double Degree = 3.14159265358979323846 / 180.0;

		bool IsUp(const LandFeed::Track& T, double At)
		{
			if (T.Fell >= 0.0 && At >= T.Fell) return false;
			return T.Out < 0.0 || At < T.Out;
		}

		/** "mg", or one side's: "mg-att" the attacker's, "mg-def" the defender's (Side as a block's; -1 either, -2 no such word). */
		struct Asked
		{
			std::string Kind;
			int Side = -1;
		};

		Asked AskedOf(const std::string& What)
		{
			const size_t Dash = What.find('-');
			Asked A;
			A.Kind = What.substr(0, Dash);
			if (Dash != std::string::npos)
			{
				const std::string Whose = What.substr(Dash + 1);
				A.Side = Whose == "att" ? 0 : Whose == "def" ? 1 : -2;
			}
			return A;
		}

		/** Vehicles or men on the move, not a weapon at work. */
		bool Moves(const std::string& Kind) { return Kind == "drive" || Kind == "march"; }

		std::vector<Post> OnTheMove(const LandFeed::Recording& Rec, const Asked& Want, double T)
		{
			std::vector<Post> Out;
			for (size_t I = 0; I < Rec.Tracks.size(); ++I)
			{
				const LandFeed::Track& Tr = Rec.Tracks[I];
				const bool bOne = Want.Kind == "drive" ? Tr.Role == "tank" || Tr.Role == "lorry" : Tr.Role == "leader" && Tr.J == 0;
				if (!bOne || Tr.bTwin || !IsUp(Tr, T)) continue;
				const LandFeed::Block* Block = Rec.BlockOf(Tr.Block);
				if (Want.Side >= 0 && (!Block || Block->Side != Want.Side)) continue;
				const LandFeed::Spot At = LandFeed::SpotAt(Tr, T);
				if (At.V < Moving || At.V > (Want.Kind == "drive" ? Driven : Run)) continue;
				const LandFeed::Change* Now = LandFeed::ChangeAt(Tr, T);
				Post P;
				P.Track = static_cast<int>(I);
				P.X = At.X;
				P.Y = At.Y;
				// (the way she goes, which a man's facing need not be)
				P.Facing = At.Way;
				P.Pace = At.V;
				P.bInCorn = Now && Now->Cover == "field";
				Out.push_back(P);
			}
			std::stable_sort(Out.begin(), Out.end(), [](const Post& A, const Post& B) { return !A.bInCorn && B.bInCorn; });
			return Out;
		}
	}

	double SlopeUnder(const LandEye::World& World, const Post& P)
	{
		constexpr double Half = 6.0;
		if (!World.Height) return 0.0;
		const double Sx = Half * std::sin(P.Facing), Sy = Half * std::cos(P.Facing);
		return (World.Height(P.X + Sx, P.Y + Sy) - World.Height(P.X - Sx, P.Y - Sy)) / (2.0 * Half);
	}

	bool Names(const std::string& What)
	{
		const Asked A = AskedOf(What);
		return A.Side > -2 && (A.Kind == "mg" || A.Kind == "mortar" || A.Kind == "atgun" || A.Kind == "gun" || A.Kind == "lmg" || Moves(A.Kind));
	}

	double FarFor(const std::string& What)
	{
		const std::string Kind = AskedOf(What).Kind;
		return Kind == "lmg" ? 2.8 : Kind == "mg" ? 3.6 : Kind == "mortar" ? 4.0 : Kind == "drive" ? 13.0 : 7.0;
	}

	std::vector<Post> AtWork(const LandFeed::Recording& Rec, const std::string& What, double T)
	{
		std::vector<Post> Out;
		std::map<std::pair<int, int>, size_t> By;
		const Asked Want = AskedOf(What);
		if (Moves(Want.Kind)) return OnTheMove(Rec, Want, T);
		const std::string Role = Want.Kind == "lmg" ? "mg" : Want.Kind == "mg" ? "hmg" : Want.Kind == "mortar" ? "mortar" : "gun";
		for (size_t I = 0; I < Rec.Tracks.size(); ++I)
		{
			const LandFeed::Track& Tr = Rec.Tracks[I];
			if (Tr.Role != Role || Tr.J != 0 || Tr.bTwin || !IsUp(Tr, T)) continue;
			const LandFeed::Block* Block = Rec.BlockOf(Tr.Block);
			if (Role == "gun" && (Block && Block->Team == "atg") != (Want.Kind == "atgun")) continue;
			if (Want.Side >= 0 && (!Block || Block->Side != Want.Side)) continue;
			const LandFeed::Change* Now = LandFeed::ChangeAt(Tr, T);
			if (!Now || !Now->bAim || (Now->Pose != "deployed" && Now->Pose != "fire" && Now->Pose != "lmg_burst")) continue;
			if (Role == "mg" && Now->Pose != "lmg_burst") continue;
			const LandFeed::Spot At = LandFeed::SpotAt(Tr, T);
			Post P;
			P.Track = static_cast<int>(I);
			P.X = At.X;
			P.Y = At.Y;
			P.Facing = At.F;
			P.bInCorn = Now->Cover == "field";
			P.bFired = Now->Pose != "deployed" || std::any_of(Tr.Shots.begin(), Tr.Shots.end(), [T](double S) { return S <= T && S > T - Lately; });
			By[{ Tr.Block, Tr.K }] = Out.size();
			Out.push_back(P);
		}
		for (const LandFeed::Track& Tr : Rec.Tracks)
		{
			if (Tr.J == 0 || Out.empty() || !IsUp(Tr, T)) continue;
			const auto On = By.find({ Tr.Block, Tr.K });
			if (On == By.end()) continue;
			const LandFeed::Spot At = LandFeed::SpotAt(Tr, T);
			Post& P = Out[On->second];
			if (std::hypot(At.X - P.X, At.Y - P.Y) < Near) ++P.Crew;
		}
		// (a section's gunner serves his gun alone: whoever lies near him says nothing of him)
		const bool bAlone = Role == "mg";
		std::stable_sort(Out.begin(), Out.end(), [bAlone](const Post& A, const Post& B)
		{
			if (!bAlone && (A.Crew > 0) != (B.Crew > 0)) return A.Crew > 0;
			if (A.bInCorn != B.bInCorn) return B.bInCorn;
			if (!bAlone && A.Crew != B.Crew) return A.Crew > B.Crew;
			return A.bFired && !B.bFired;
		});
		return Out;
	}

	bool Beside(const LandEye::World& World, const std::vector<Post>& Posts, const Stand& From, Post& OutOn, LandPlay::Vec& OutEye, LandPlay::Vec& OutLook)
	{
		const auto GroundAt = [&World](double X, double Y) { return World.Height ? World.Height(X, Y) : 0.0; };
		std::vector<Post> Ours = Posts;
		const bool bMoves = !Ours.empty() && Ours.front().Pace > 0.0;
		if (bMoves)
		{
			std::vector<std::pair<double, Post>> By;
			for (const Post& P : Ours)
			{
				const double Slope = std::fabs(SlopeUnder(World, P));
				if (Slope >= Steep && Slope <= Bank) By.push_back({ P.bInCorn ? 0.0 : Slope, P });
			}
			std::stable_sort(By.begin(), By.end(), [](const auto& A, const auto& B) { return A.first > B.first; });
			Ours.clear();
			for (const auto& One : By) Ours.push_back(One.second);
		}
		const std::vector<double> Turns = From.Turn < Stand::Own ? std::vector<double>{ From.Turn }
			: bMoves ? std::vector<double>{ 85.0, -85.0, 65.0, -65.0, 110.0, -110.0 } : std::vector<double>{ 40.0, -40.0, 65.0, -65.0, 95.0, -95.0, 140.0, -140.0 };
		for (const Post& Now : Ours)
		{
			// (one on the move: the eye stands off the place she is coming to, and must see her there and where she is)
			Post P = Now;
			P.X += Ahead * P.Pace * std::sin(P.Facing);
			P.Y += Ahead * P.Pace * std::cos(P.Facing);
			const LandPlay::Vec Look(P.X, P.Y, GroundAt(P.X, P.Y) + 0.6), Here(Now.X, Now.Y, GroundAt(Now.X, Now.Y) + 0.8);
			for (const double Turn : Turns)
			{
				const double Way = P.Facing + Turn * Degree;
				const double X = P.X + From.Far * std::sin(Way), Y = P.Y + From.Far * std::cos(Way);
				const LandPlay::Vec Eye(X, Y, GroundAt(X, Y) + From.Up);
				if (World.Free && !World.Free(Eye)) continue;
				if (World.Solid && World.Solid(Eye, -1) != 0) continue;
				// (over standing corn, not among its stalks)
				if (World.Crop && World.Crop(X, Y) > From.Up - 0.1) continue;
				// (to a point short of her: she and her men are what stands at the end of it)
				const double S = 1.0 - 1.2 / std::max(1.3, From.Far);
				const LandPlay::Vec Short(Eye.X + (Look.X - Eye.X) * S, Eye.Y + (Look.Y - Eye.Y) * S, Eye.Z + (Look.Z - Eye.Z) * S);
				if (World.Open && (!World.Open(Eye, Short) || (bMoves && !World.Open(Eye, Here)))) continue;
				// (nor a tank, a tree's leaves or a man of another crew close before the lens)
				bool bShut = false;
				for (double On = 0.7; World.Solid && !bShut && On < From.Far - 1.8; On += 0.5)
				{
					const double K = On / From.Far;
					bShut = World.Solid(LandPlay::Vec(Eye.X + (Look.X - Eye.X) * K, Eye.Y + (Look.Y - Eye.Y) * K, Eye.Z + (Look.Z - Eye.Z) * K), P.Track) != 0;
				}
				if (bShut) continue;
				OutOn = Now;
				OutEye = Eye;
				OutLook = bMoves ? Here : Look;
				return true;
			}
		}
		return false;
	}
}
