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
	}

	bool Names(const std::string& What)
	{
		const Asked A = AskedOf(What);
		return A.Side > -2 && (A.Kind == "mg" || A.Kind == "mortar" || A.Kind == "atgun" || A.Kind == "gun" || A.Kind == "lmg");
	}

	double FarFor(const std::string& What)
	{
		const std::string Kind = AskedOf(What).Kind;
		return Kind == "lmg" ? 2.8 : Kind == "mg" ? 3.6 : Kind == "mortar" ? 4.0 : 7.0;
	}

	std::vector<Post> AtWork(const LandFeed::Recording& Rec, const std::string& What, double T)
	{
		std::vector<Post> Out;
		std::map<std::pair<int, int>, size_t> By;
		const Asked Want = AskedOf(What);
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
		const std::vector<double> Turns = From.Turn < Stand::Own ? std::vector<double>{ From.Turn } : std::vector<double>{ 40.0, -40.0, 65.0, -65.0, 95.0, -95.0, 140.0, -140.0 };
		for (const Post& P : Posts)
		{
			const LandPlay::Vec Look(P.X, P.Y, GroundAt(P.X, P.Y) + 0.6);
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
				if (World.Open && !World.Open(Eye, Short)) continue;
				// (nor a tank, a tree's leaves or a man of another crew close before the lens)
				bool bShut = false;
				for (double On = 0.7; World.Solid && !bShut && On < From.Far - 1.8; On += 0.5)
				{
					const double K = On / From.Far;
					bShut = World.Solid(LandPlay::Vec(Eye.X + (Look.X - Eye.X) * K, Eye.Y + (Look.Y - Eye.Y) * K, Eye.Z + (Look.Z - Eye.Z) * K), P.Track) != 0;
				}
				if (bShut) continue;
				OutOn = P;
				OutEye = Eye;
				OutLook = Look;
				return true;
			}
		}
		return false;
	}
}
