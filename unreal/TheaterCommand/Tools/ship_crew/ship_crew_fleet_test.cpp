// The crews of a scene's ships without the engine (Battle/ShipCrewFleet; the row "deckcrew"): every ship laid in turn before an
// eye that comes from far off, looks away and comes back, while she rolls, is struck, trains her turrets, breaks in two and goes
// down. Holds that who is drawn is drawn where he stands and moves no faster than a man on a ship does, that the drawing keeps its
// limits, that a ship first seen long after she was lost shows the men of that hour, that a clock run back or leapt ahead does
// no harm, that men who go over the side reach the water and swim, and that men hunch under the water of a miss; and says what a frame costs.
//
// Usage: ship_crew_fleet_test Content/Models/Ships/Fine [NAME ...]
#include "Battle/LandJson.h"
#include "Battle/ShipCrewFleet.h"
#include "Battle/ShipFineCore.h"

#include <zlib.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace ShipCrew;

namespace
{
	constexpr double Pi = 3.14159265358979;
	int Wrong = 0, Asked = 0;
	std::map<std::string, int> Said;
	void Hold(bool bTrue, const std::string& Ship, const std::string& What)
	{
		++Asked;
		if (bTrue) return;
		++Wrong;
		if (Said[Ship + What.substr(0, 24)]++ < 2) std::printf("WRONG  %s: %s\n", Ship.c_str(), What.c_str());
	}
	std::string Text(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		return std::string((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
	}
	bool Mesh(const std::string& Path, ShipFineCore::Mesh& Out)
	{
		const std::string Packed = Text(Path);
		uint32_t Long = 0;
		const size_t Head = Packed.empty() ? 0 : ShipFineCore::PackedHead(reinterpret_cast<const uint8_t*>(Packed.data()), Packed.size(), Long);
		if (Head == 0) return false;
		std::vector<uint8_t> Raw(Long);
		uLongf Got = Long;
		return uncompress(Raw.data(), &Got, reinterpret_cast<const uint8_t*>(Packed.data()) + Head, Packed.size() - Head) == Z_OK && ShipFineCore::Read(Raw.data(), Raw.size(), Out);
	}
	double Apart(const Place& A, const Place& B) { return std::sqrt((A.X - B.X) * (A.X - B.X) + (A.Y - B.Y) * (A.Y - B.Y) + (A.Z - B.Z) * (A.Z - B.Z)); }

	/** A ship's frame from where she is, her heading (radians), her list and her trim (degrees; to starboard, by the bow). */
	Frame FrameOf(const Place& At, double Heading, double List, double Trim)
	{
		const double Ch = std::cos(Heading), Sh = std::sin(Heading), Cl = std::cos(List * Pi / 180.0), Sl = std::sin(List * Pi / 180.0), Ct = std::cos(Trim * Pi / 180.0), St = std::sin(Trim * Pi / 180.0);
		Frame F;
		F.At = At;
		F.Ahead = { Ct * Ch, Ct * Sh, -St };
		const Place Right { -Sh, Ch, 0.0 }, Top { St * Ch, St * Sh, Ct };
		F.Starboard = { Right.X * Cl - Top.X * Sl, Right.Y * Cl - Top.Y * Sl, Right.Z * Cl - Top.Z * Sl };
		F.Up = { Top.X * Cl + Right.X * Sl, Top.Y * Cl + Right.Y * Sl, Top.Z * Cl + Right.Z * Sl };
		return F;
	}
	Eye EyeOf(const Place& At, const Place& Onto, double PerMetre)
	{
		Eye E;
		E.At = At;
		const double L = std::max(1e-6, Apart(At, Onto));
		E.Ahead = { (Onto.X - At.X) / L, (Onto.Y - At.Y) / L, (Onto.Z - At.Z) / L };
		E.PerMetre = PerMetre;
		E.Wide = 0.6;
		return E;
	}
	size_t MenOf(const Picture& P)
	{
		size_t N = 0;
		for (const Picture::Row& R : P.Rows) N += R.Men.size();
		return N;
	}
	void Check(const std::string& Ship, const Picture& P, const Fleet& F, double Dt)
	{
		Hold(static_cast<int>(MenOf(P)) == P.Men && P.Men <= F.MenMost, Ship, "more men than there is room for");
		size_t Near = 0;
		for (const Picture::Row& R : P.Rows)
		{
			Hold(!R.Men.empty(), Ship, "a row of nobody");
			Hold(R.Of >= 0 && static_cast<size_t>(R.Of) < F.Kinds().size() && R.Look >= 0 && static_cast<size_t>(R.Look) < F.Kinds()[static_cast<size_t>(R.Of)].Looks.size(), Ship, "a look there is none of");
			Near += R.How == Size::Near ? R.Men.size() : 0;
			for (const Drawn& M : R.Men)
			{
				for (const Stance* S : { &M.Now, &M.Before })
				{
					Hold(std::isfinite(S->At.X + S->At.Y + S->At.Z + S->Ahead.X + S->Up.Z), Ship, "a man at no place");
					Hold(S->A >= 0 && S->B >= 0 && S->A < AllPoses() && S->B < AllPoses() && S->Share >= 0.f && S->Share <= 1.f, Ship, "a pose there is none of");
					const double La = Apart(S->Ahead, {}), Lu = Apart(S->Up, {}), D = S->Ahead.X * S->Up.X + S->Ahead.Y * S->Up.Y + S->Ahead.Z * S->Up.Z;
					Hold(std::fabs(La - 1.0) < 1e-5 && std::fabs(Lu - 1.0) < 1e-5 && std::fabs(D) < 1e-5, Ship, "a man out of true");
				}
				// (his ship's own way here is 12 m a second, and she rolls; one who falls comes to 25)
				Hold(Apart(M.Now.At, M.Before.At) < 28.0 * Dt + 0.05, Ship, "a leap of " + std::to_string(Apart(M.Now.At, M.Before.At)) + " m");
			}
		}
		Hold(static_cast<int>(Near) <= F.NearMost, Ship, "too many near");
		for (const std::vector<Rod>* Rods : { &P.Hoses, &P.Ropes, &P.Water })
		{
			for (const Rod& R : *Rods) Hold(std::isfinite(R.From.X + R.From.Y + R.From.Z + R.To.X + R.To.Y + R.To.Z + R.WasFrom.X + R.WasTo.X) && R.Thick > 0.0 && Apart(R.From, R.To) < 90.0, Ship, "a line of no length");
		}
	}


	/** A shell on the roof of a main turret, trained as she fires: whoever stands up there is down, and nobody a deck's length off is
	 * for it. Returns how many stood on it. */
	int OnTheRoof(const std::string& Name, const std::shared_ptr<const Plan>& P)
	{
		int Best = 0, House = -1;
		for (int H = 0; H < 8; ++H)
		{
			int Men = 0;
			for (const Post& M : P->Posts) Men += M.Group == 1 + 2 * H ? 1 : 0;
			if (Men > Best) { Best = Men; House = H; }
		}
		if (House < 0) return 0;
		Place Mean;
		for (const Post& M : P->Posts) if (M.Group == 1 + 2 * House) Mean = { Mean.X + M.At.X / Best, Mean.Y + M.At.Y / Best, Mean.Z + M.At.Z / Best };
		Fleet F;
		F.Lay(3, P, F.KindOf("USA", P->bCarrier, false), 21u);
		Lying L;
		L.Rest = L.Fore = FrameOf({}, 0.0, 0.0, 0.0);
		// (the men's own middle is off her pivot, so that a turret laid the other way round has them elsewhere)
		const Place Pivot { Mean.X - 3.0, Mean.Y, 0.0 };
		for (int H = 0; H <= House; ++H) L.Houses.push_back({ Pivot, 1.9 });
		const Place Hit { Pivot.X + 3.0 * std::cos(1.9), Pivot.Y + 3.0 * std::sin(1.9), Mean.Z };
		std::vector<std::vector<Foreseen>> Before, After;
		const Eye From = EyeOf({ 0.0, -0.5 * P->Long - 30.0, 15.0 }, {}, 1250.0);
		Picture Out;
		for (int K = 0; K < 90; ++K)
		{
			const double T = 100.0 + K / 30.0;
			if (K == 30)
			{
				Happening Blow;
				Blow.At = T;
				Blow.Hard = 3.0;
				Blow.Roof = House;
				Blow.Foot = Hit;
				F.Tell(3, Blow);
			}
			F.Begin(T, From);
			if (F.Sees(3, {})) F.Lies(3, L);
			F.End(Out);
			if (K == 29) F.Foresee(3, 0.5, 0, -1.0, Before);
			if (K == 89) F.Foresee(3, 0.5, 0, -1.0, After);
		}
		std::set<int> Alive;
		if (!After.empty()) for (const Foreseen& M : After[0]) Alive.insert(M.Whose);
		int Stood = 0, Fell = 0, Far = 0;
		if (!Before.empty())
		{
			for (const Foreseen& M : Before[0])
			{
				const double Off = std::hypot(Apart({ M.Feet.X, M.Feet.Y, 0.0 }, { Hit.X, Hit.Y, 0.0 }), 1.5 * (M.Feet.Z - Hit.Z));
				Stood += Off < 4.0 ? 1 : 0;
				Fell += Off < 4.0 && !Alive.count(M.Whose) ? 1 : 0;
				Far += Off > 20.0 && !Alive.count(M.Whose) ? 1 : 0;
			}
		}
		Hold(Stood * 2 >= Best, Name, "only " + std::to_string(Stood) + " of " + std::to_string(Best) + " men are found on the roof of a turret laid aside");
		Hold(Fell * 2 >= Stood && Fell > 0, Name, "a shell on a turret's roof, and only " + std::to_string(Fell) + " of the " + std::to_string(Stood) + " men up there fall");
		Hold(Far == 0, Name, std::to_string(Far) + " men fall 20 m from a shell on a turret's roof");
		return Best;
	}

	/** A film's cut to a gun: the scene lays it on its plane at once and her crew a second time with the clock unchanged. Her men are
	 * about her in that same picture, nobody has raced there, and whoever films them is told where they are. */
	void AtACut(const std::string& Name, const std::shared_ptr<const Plan>& P)
	{
		Fleet F;
		F.Lay(3, P, F.KindOf("USA", P->bCarrier, false), 11u);
		std::vector<GunHand> Hands;
		Hold(!F.AtGun(3, P->Turning[0].N, Hands) && !F.AtGun(4, P->Turning[0].N, Hands), Name, "she tells of men at a gun before she is seen");
		Lying L;
		L.Rest = L.Fore = FrameOf({}, 0.3, 0.0, 0.0);
		const Eye From = EyeOf({ 0.0, -0.5 * P->Long - 30.0, 15.0 }, {}, 1250.0);
		Picture Out;
		auto Shows = [&](double T, double Turn, bool bTold)
		{
			L.Guns.clear();
			for (const Turner& G : P->Turning)
			{
				if (bTold) L.Guns.push_back({ G.N, Turn, 20.0 });
			}
			F.Begin(T, From);
			if (F.Sees(3, {})) F.Lies(3, L);
			F.End(Out);
			Check(Name, Out, F, 1.0 / 30.0);
		};
		for (int K = 0; K <= 60; ++K) Shows(50.0 + K / 30.0, 0.0, false);
		for (const double Turn : { 150.0, -60.0 })
		{
			const double T = Turn > 0.0 ? 52.0 : 53.0;
			for (int K = 0; Turn < 0.0 && K <= 30; ++K) Shows(52.0 + K / 30.0, 150.0, true);
			Shows(T, Turn, true);
			for (const Turner& G : P->Turning)
			{
				Hold(F.AtGun(3, G.N, Hands) && static_cast<int>(Hands.size()) <= P->AtGuns[static_cast<size_t>(G.N)], Name, "more men at a gun than serve it");
				for (const Post& M : P->Posts)
				{
					// (those who ride her have gone round with her at once)
					if (M.Gun != G.N || !M.bOn) continue;
					const double C = std::cos(Turn * Pi / 180.0), S = std::sin(Turn * Pi / 180.0), X = M.At.X - G.X, Y = M.At.Y - G.Y;
					const Place To { G.X + X * C - Y * S, G.Y + X * S + Y * C, M.At.Z };
					Hold(std::any_of(Hands.begin(), Hands.end(), [&](const GunHand& H) { return Apart(H.Feet, To) < 0.05 && std::fabs(std::remainder(H.Facing - M.Facing - Turn * Pi / 180.0, 2.0 * Pi)) < 0.2 && H.Head > 0.9 && H.Head < 2.0; }), Name, "a man on a gun is not told of where it has taken him");
				}
			}
		}
		F.Tell(3, { Happening::Is::Lose, 53.0, 0.0, 1, 1.0, false, 0 });
		Hold(F.AtGun(3, P->Turning[0].N, Hands) && Hands.empty(), Name, "men at a gun as she is left");
	}

	// A shell that misses close beside her: the men its water comes down on hunch and nobody else, none is hurt, and once it is down
	// they are where they were. One far off nobody minds.
	void Splash(const std::string& Name, const std::shared_ptr<const Plan>& P)
	{
		Fleet F;
		F.bOwnWater = true;
		F.Lay(2, P, F.KindOf("USA", P->bCarrier, false), 41u);
		constexpr double Heading = 0.7, Speed = 9.0, High = 36.0;
		const double East = std::sin(Heading), North = std::cos(Heading);
		Picture Out;
		std::vector<std::vector<Foreseen>> Now;
		std::map<int, Place> Stood;
		int Ducked = 0, Down = 0;
		const auto Aboard = [&]() { return F.Foresee(2, 0.5, 0, -1.0, Now) && Now.size() == 1 ? static_cast<int>(Now[0].size()) : 0; };
		int Before = 0;
		for (int K = 0; K <= 420; ++K)
		{
			const double T = 20.0 + K / 30.0;
			Lying L;
			L.Rest = L.Fore = FrameOf({}, 0.0, 0.0, 0.0);
			if (K == 60)
			{
				// (over her middle's starboard side, 14 m off her; and one a hundred metres off, which is out of reach)
				Before = Aboard();
				for (const Foreseen& M : Now[0]) Stood[M.Whose] = M.Feet;
				const double Off = 0.5 * P->Beam + 14.0;
				F.Tell(2, Splashed(T, Off * North, -Off * East, Heading, Speed, High));
				F.Tell(2, Splashed(T, -(Off + 100.0) * North, (Off + 100.0) * East, Heading, Speed, High));
			}
			F.Begin(T, EyeOf({ 0.0, -0.5 * P->Long - 25.0, 18.0 }, {}, 1250.0));
			if (F.Sees(2, {})) F.Lies(2, L);
			F.End(Out);
			Check(Name, Out, F, 1.0 / 30.0);
			if (K < 60 || K % 15 != 0) continue;
			const int Here = Aboard();
			Down = 0;
			for (const Foreseen& M : Now[0])
			{
				if (!M.bDucks) continue;
				++Down;
				Hold(std::hypot(std::max(std::fabs(M.Feet.X) - 0.6 * Speed * 3.4 - 1.0, 0.0), M.Feet.Y - (0.5 * P->Beam + 14.0)) < 1.5 * High + 1.0, Name, "a man hunches far from any water");
			}
			Ducked = std::max(Ducked, Down);
			Hold(Here == Before, Name, std::to_string(Before) + " men aboard before a miss, " + std::to_string(Here) + " after it");
		}
		Hold(Down == 0, Name, std::to_string(Down) + " still hunch ten seconds later");
		int Near = 0, Away = 0;
		for (const Post& M : P->Posts) Near += std::hypot(M.At.X, M.At.Y - 0.5 * P->Beam - 14.0) < 0.35 * High ? 1 : 0;
		Hold(Ducked * 3 >= Near, Name, "only " + std::to_string(Ducked) + " of " + std::to_string(Near) + " near it hunch");
		for (const Foreseen& M : Now[0]) Away += M.bThere && Stood.count(M.Whose) && Apart(Stood[M.Whose], M.Feet) > 1.0 ? 1 : 0;
		Hold(Away <= 1 + static_cast<int>(P->Posts.size()) / 20, Name, std::to_string(Away) + " at their posts are not where they were before a miss");
	}

	/** She rolls over to starboard, watched from her port side: whoever goes over that rail then slides down her side, is drawn all the
	 * way (Slides says where), and is in the sea at the end of it: the scene's own men go on as the scene's, the others here.
	 * bAir: an air battle's ship, whose men all are this one's. Returns how many came down her side for the scene. */
	int RollsOver(const std::string& Name, const std::shared_ptr<const Plan>& P, bool bAir)
	{
		Fleet F;
		F.bOwnWater = bAir;
		F.Lay(3, P, F.KindOf("ITA", P->bCarrier, false), 77u);
		constexpr double Dt = 1.0 / 30.0;
		struct Gone { Place At; bool bIn = false, bOver = false; double Since = 0.0; };
		std::map<uint32_t, Gone> Mine;
		Picture Out;
		int Came = 0, InWater = 0;
		for (int K = 0; K * Dt < 48.0; ++K)
		{
			const double T = 200.0 + K * Dt, On = K * Dt, After = std::max(0.0, On - 14.0);
			Lying L;
			L.Goes = { 2.0, 0.0, -0.05 };
			L.Rest = L.Fore = FrameOf({ 2.0 * On, 0.0, -0.05 * After }, 0.0, std::min(80.0, 3.0 * After), 0.0);
			if (K == 60) F.Tell(3, { Happening::Is::Lose, T, 0.0, -1, 1.0, true, 0 });
			// (an air battle's ship is heading as this one is, and her port side is at -Y)
			F.Begin(T, EyeOf({ 2.0 * On, -0.5 * P->Beam - 70.0, 14.0 }, { 2.0 * On, 0.0, 4.0 }, 1250.0));
			if (F.Sees(3, L.Rest.At)) F.Lies(3, L);
			F.End(Out);
			Check(Name, Out, F, Dt);
			InWater = std::max(InWater, Out.InWater);
			// (nobody is shown by the clip that begins upright on the sea's face, however far he fell)
			for (const Picture::Row& R : Out.Rows)
			{
				for (const Drawn& M : R.Men) Hold(M.Now.A < FirstPose(Move::Plunge) || M.Now.A >= FirstPose(Move::Plunge) + PosesOf(Move::Plunge), Name, "a man stands on the sea before he sinks");
			}
			// (whoever is the scene's from here on is drawn until he is under, on his way down all the while. Until 26 December he
			// was gone the moment he touched the water, and the scene's man stood up on it in his place)
			for (auto& [Whose, His] : Mine)
			{
				// (and those near the picture's edge may be out of it)
				His.bOver = His.bOver || (His.bIn && std::fabs(His.At.X - 2.0 * On) > 45.0);
				if (!His.bIn || His.bOver) continue;
				// (further off than he sinks between two pictures, it is another man)
				double Least = His.At.Z < L.SeaZ - 0.01 ? 0.6 : 1.0;
				const auto In = [](int Pose, Move What) { return Pose >= FirstPose(What) && Pose < FirstPose(What) + PosesOf(What); };
				const Drawn* Him = nullptr;
				for (const Picture::Row& R : Out.Rows)
				{
					for (const Drawn& M : R.Men)
					{
						const double Off = Apart(M.Now.At, His.At);
						if (Off < Least && (In(M.Now.A, Move::Drop) || In(M.Now.A, Move::Slip))) { Least = Off; Him = &M; }
					}
				}
				Hold(Him || His.At.Z < L.SeaZ - 0.75, Name, "a man is gone " + std::to_string(L.SeaZ - His.At.Z) + " m under the sea's top");
				Hold(!Him || Him->Now.At.Z < His.At.Z - 0.5 * Dt, Name, "a man who slid into the sea stands on it");
				His.bOver = !Him || Him->Now.At.Z < L.SeaZ - 0.95;
				if (Him) His.At = Him->Now.At;
			}
			if (!bAir && On > 20.0 && K % 10 == 0)
			{
				Place At;
				uint32_t Whose = 0;
				bool bSlides = false;
				if (F.GoesOver(3, ((K / 10 * 37) % 80 - 40) * 0.01 * P->Long, -1, 0.3 * P->Long, At, Whose, bSlides) && bSlides) Mine[Whose] = { At, false, false, On };
			}
			for (auto& [Whose, His] : Mine)
			{
				if (His.bIn) continue;
				Place At;
				const Fleet::Slide Now = F.Slides(3, Whose, At);
				Hold(Now != Fleet::Slide::Nowhere, Name, "a man on her side is lost sight of");
				if (Now == Fleet::Slide::Nowhere) { His.bIn = true; continue; }
				Hold(Apart(At, His.At) < 16.0 * Dt + 0.12, Name, "a man on her side leaps " + std::to_string(Apart(At, His.At)) + " m");
				His.At = At;
				if (Now != Fleet::Slide::InSea) continue;
				His.bIn = true;
				++Came;
				Hold(std::fabs(At.Z - L.SeaZ) < 1.0, Name, "a man goes into the sea " + std::to_string(At.Z - L.SeaZ) + " m over it");
				Hold(On - His.Since < 14.0, Name, "a man is " + std::to_string(On - His.Since) + " s on her side");
			}
		}
		if (bAir) Hold(InWater >= 3, Name, "only " + std::to_string(InWater) + " in the water beside a ship that rolls over");
		return Came;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 2) return 2;
	const std::string Folder = Argv[1];
	std::vector<std::string> Names(Argv + 2, Argv + Argc);
	if (Names.empty())
	{
		for (const auto& E : std::filesystem::directory_iterator(Folder))
		{
			const std::string File = E.path().filename().string(), Ends = ".near.shp";
			if (File.size() > Ends.size() && File.compare(File.size() - Ends.size(), Ends.size(), Ends) == 0) Names.push_back(File.substr(0, File.size() - Ends.size()));
		}
		std::sort(Names.begin(), Names.end());
	}
	const char* Nations[] = { "USA", "UK", "JAP", "GER", "ITA", "FRA", "SOV" };
	std::vector<std::shared_ptr<const Plan>> Plans;
	double All = 0.0, Worst = 0.0, Catch = 0.0;
	long Frames = 0;
	int Roofs = 0;
	auto Timed = [](const std::function<void()>& Do)
	{
		const auto From = std::chrono::steady_clock::now();
		Do();
		return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count();
	};
	for (const std::string& Name : Names)
	{
		ShipFineCore::Mesh Her;
		const auto P = std::make_shared<Plan>();
		std::string Error;
		if (!Mesh(Folder + "/" + Name + ".mid.shp", Her) || !ReadPlan(Text(Folder + "/../Crew/" + Name + ".json"), ShipDecks::Of(Her.At.data(), Her.Points, Her.Index.data(), Her.Index.size()), *P, Error))
		{
			Hold(false, Name, "no ship: " + Error);
			continue;
		}
		Plans.push_back(P);
		std::vector<Place> Pivots;
		LandJson::Json Small;
		if (LandJson::Parse(Text(Folder + "/" + Name + ".json"), Small, Error))
		{
			for (const LandJson::Json& T : Small["turrets"].Items)
			{
				const std::vector<LandJson::Json>& At = T["pivot"].Items;
				Pivots.push_back(At.size() == 3 ? Place { At[0].Num(), At[1].Num(), At[2].Num() } : Place {});
			}
		}
		const bool bBoat = Name.rfind("Submarine", 0) == 0;
		const double Dt = 1.0 / 30.0;
		int Over = 0, Swam = 0, Splashed = 0, OneGun = 0;
		for (const Post& M : P->Posts) OneGun = OneGun == 0 ? M.Gun : OneGun;
		for (int Run = 0; Run < 2; ++Run)
		{
			// Run 0: hit, burning, leaning over and leaving her in good order. Run 1: she breaks in two and her two parts stand up.
			Fleet F;
			F.bOwnWater = true;
			const int Kind0 = F.KindOf(Nations[Plans.size() % 7], P->bCarrier, Run == 1);
			Hold(F.KindOf(Nations[Plans.size() % 7], P->bCarrier, Run == 1) == Kind0, Name, "a kind made twice");
			F.Lay(5, P, Kind0, 99u);
			Hold(F.Has(5) && !F.Lost(5) && !F.Has(6), Name, "not laid");
			Picture Out;
			const double LostAt = Run == 0 ? 40.0 : 12.0, Ends = Run == 0 ? 110.0 : 55.0;
			size_t Most = 0;
			int Broke = 0;
			for (int K = 0; K * Dt < Ends; ++K)
			{
				const double T = 100.0 + K * Dt, On = K * Dt, After = std::max(0.0, On - LostAt);
				Place Middle { 12.0 * On, 3.0 * On, -0.03 * After };
				Lying L;
				L.SeaZ = 0.0;
				L.Goes = { 12.0, 3.0, 0.0 };
				L.Rest = FrameOf(Middle, 0.24, 4.0 * std::sin(0.6 * On) + std::min(26.0, 0.5 * After), std::min(8.0, 0.1 * After));
				L.Fore = L.Rest;
				if (Run == 1 && After > 1.0)
				{
					L.bBroken = true;
					L.CutAt = 0.05 * P->Long;
					L.Rest = FrameOf(Middle, 0.24, 6.0, -std::min(75.0, 2.5 * After));
					L.Fore = FrameOf(Middle, 0.24, -4.0, std::min(75.0, 2.5 * After));
					// (hinged at the break, so that nobody by it is thrown)
					++Broke;
				}
				for (size_t H = 0; H < Pivots.size(); ++H) L.Houses.push_back({ Pivots[H], 0.8 * std::sin(0.3 * On + static_cast<double>(H)) });
				// (her light guns follow a plane round, but every fifth)
				for (size_t N = 0; N < P->Turning.size(); ++N)
				{
					if (N % 5 != 4) L.Guns.push_back({ P->Turning[N].N, 100.0 * std::sin(0.35 * On + static_cast<double>(N)), 30.0 + 30.0 * std::sin(0.5 * On) });
				}
				if (K == 150) F.Tell(5, { Happening::Is::Strike, T, 0.1, 1, 3.0, false, 0 });
				if (std::fabs(On - LostAt) < 0.5 * Dt)
				{
					if (Run == 1) F.Tell(5, { Happening::Is::BlowUp, T, 0.05, 0, 1.0, false, 0 });
					F.Tell(5, { Happening::Is::Lose, T, 0.0, Run == 0 ? -1 : 1, 1.0, Run == 1, 40 });
					Hold(F.Lost(5), Name, "told, and not lost");
					std::vector<double> Burnt;
					F.Burns(5, Burnt);
					Hold(Burnt.size() == 1 && std::fabs(Burnt[0] - 0.1 * P->Long) < 1e-9, Name, "she does not say where she was struck hard");
				}
				F.Fights(5, On > 5.0);
				if (Run == 0 && OneGun > 0)
				{
					// (one of her light guns fires for ten seconds: its crew is there until she is left)
					if (K == 10) Hold(F.Serves(5, OneGun) == P->AtGuns[static_cast<size_t>(OneGun)] && F.Serves(5, 0) == 0 && F.Serves(5, 511) == 0 && F.Serves(9, OneGun) == 0, Name, "a gun's crew miscounted");
					if (On > 6.0 && On < 16.0) F.GunFires(5, OneGun, 0.5);
					if (After > 25.0) Hold(F.Serves(5, OneGun) == 0, Name, "a gun still served as she is left");
					// (nobody stands at a rail before the word; half a minute after it they stand at the one they go over, along her)
					std::vector<double> High, Low;
					const bool bKnown = F.AtRail(5, -1, High) && F.AtRail(5, 1, Low);
					if (On > 6.0 && On < 16.0) Hold(bKnown && High.empty() && Low.empty(), Name, "men at the rail before she is lost");
					if (After > 30.0 && After < 31.0) Hold(bKnown && !High.empty() && Low.empty() && std::all_of(High.begin(), High.end(), [&](double X) { return std::fabs(X) < 0.5 * P->Long; }), Name, "nobody at the rail as she is left");
				}
				// (from 90 m, from 25, and for two seconds the other way)
				const double Off = 0.5 * P->Long + (K % 600 < 300 ? 90.0 : 25.0);
				Place At { Middle.X - 0.5 * Off, Middle.Y - Off, 18.0 }, Onto { Middle.X, Middle.Y, 6.0 };
				if (K % 600 >= 500 && K % 600 < 560) Onto = { At.X - 100.0, At.Y - 300.0, 18.0 };
				const double Took = Timed([&]()
				{
					F.Begin(T, EyeOf(At, Onto, 1250.0));
					if (F.Sees(5, Middle)) F.Lies(5, L);
					F.End(Out);
				});
				All += Took;
				Worst = std::max(Worst, Took);
				++Frames;
				// (where she breaks her two halves part from one frame to the next, here, and the men on them)
				if (Broke != 1) Check(Name, Out, F, Broke > 1 ? 4.0 * Dt : Dt);
				Most = std::max(Most, MenOf(Out));
				Over = std::max(Over, Run == 0 ? Out.InWater : 0);
				// (a man's splash: where the sea is, near enough to be seen, told once)
				for (const Place& In : Out.Splashes) Hold(std::fabs(In.Z - L.SeaZ) < 1e-6 && F.ShowsSplash(In), Name, "a splash that is not on the sea, or too far off to show");
				Hold(Out.Splashes.size() <= static_cast<size_t>(Out.InWater), Name, "more splashes than men in the water");
				Splashed += Run == 0 ? static_cast<int>(Out.Splashes.size()) : 0;
				Swam += Run == 0 && On > LostAt + 40.0 && Out.InWater > 0 ? 1 : 0;
				if (Run == 1 && After > 25.0) Hold(Out.Men <= Out.InWater + 4 || Out.Men < static_cast<int>(P->Posts.size() / 3), Name, "men stand on a deck that stands on end: " + std::to_string(Out.Men - Out.InWater));
			}
			Hold(Most > (bBoat ? 5u : 20u), Name, "only " + std::to_string(Most) + " men drawn");
		}
		if (!bBoat) Hold(Over >= 8 && Swam > 0, Name, "only " + std::to_string(Over) + " in the water");
		if (!bBoat) Hold(Splashed >= 4 && Splashed <= static_cast<int>(P->Posts.size()) + 60, Name, std::to_string(Splashed) + " splashes");

		if (!P->Turning.empty()) AtACut(Name, P);
		Roofs += OnTheRoof(Name, P) > 0 ? 1 : 0;
		Splash(Name, P);
		{
			size_t Ways = 0;
			for (const RailPlace& R : P->Rails[0]) Ways += R.Plates.empty() ? 0u : 1u;
			const int Came = RollsOver(Name, P, false);
			if (Ways >= 80) Hold(Came >= 2, Name, "only " + std::to_string(Came) + " of the scene's men came down her side as she rolled over");
			if (!bBoat) RollsOver(Name, P, true);
		}

		// First seen three minutes after she was lost, against one watched all the way: about as many still aboard.
		if (!bBoat)
		{
			int Aboard[2] = {};
			for (int Late = 0; Late < 2; ++Late)
			{
				Fleet F;
				F.bOwnWater = true;
				F.Lay(1, P, F.KindOf("UK", P->bCarrier, false), 7u);
				Lying L;
				L.Rest = L.Fore = FrameOf({}, 0.0, 6.0, 0.0);
				Picture Out;
				for (int K = 0; K <= 1500; ++K)
				{
					const double T = 0.1 * K;
					if (K == 100) F.Tell(1, { Happening::Is::Lose, T, 0.0, 1, 1.0, false, 0 });
					const bool bLook = Late == 0 || K == 1500;
					const double Off = bLook ? 0.5 * P->Long + 60.0 : 9000.0;
					F.Begin(T, EyeOf({ 0.0, -Off, 15.0 }, {}, 1250.0));
					const bool bSees = F.Sees(1, {});
					Hold(bSees == bLook, Name, "seen when far, or not when near");
					if (bSees) F.Lies(1, L);
					const double Took = Timed([&]() { F.End(Out); });
					if (Late == 1 && K == 1500) Catch = std::max(Catch, Took);
				}
				Aboard[Late] = Out.Men - Out.InWater;
				// The clock back to before it was told: all at their posts, none in the water; then told again.
				F.Begin(5.0, EyeOf({ 0.0, -0.5 * P->Long - 60.0, 15.0 }, {}, 1250.0));
				if (F.Sees(1, {})) F.Lies(1, L);
				F.End(Out);
				Hold(!F.Lost(1) && Out.InWater == 0 && Out.Men > static_cast<int>(P->Posts.size() / 3), Name, "the clock ran back and her men did not");
				// And leapt an hour ahead.
				F.Begin(3600.0, EyeOf({ 0.0, -0.5 * P->Long - 60.0, 15.0 }, {}, 1250.0));
				if (F.Sees(1, {})) F.Lies(1, L);
				F.End(Out);
				Hold(Out.Men > static_cast<int>(P->Posts.size() / 3), Name, "nobody aboard an hour later");
			}
			Hold(std::abs(Aboard[0] - Aboard[1]) <= 6 + static_cast<int>(P->Posts.size()) / 5, Name, "watched, " + std::to_string(Aboard[0]) + " are still aboard; seen late, " + std::to_string(Aboard[1]));
		}
	}

	// All of them at once, an eye among them.
	double Full = 0.0, FullWorst = 0.0;
	if (Plans.size() > 8)
	{
		Fleet F;
		for (size_t K = 0; K < Plans.size(); ++K) F.Lay(static_cast<int>(K), Plans[K], F.KindOf(Nations[K % 7], Plans[K]->bCarrier, false), static_cast<uint32_t>(K));
		Picture Out;
		int Most = 0, Ships = 0;
		for (int K = 0; K < 900; ++K)
		{
			const double T = K / 30.0;
			const double Took = Timed([&]()
			{
				F.Begin(T, EyeOf({ -30.0 + 0.2 * K, -40.0, 20.0 }, { 400.0, 200.0, 0.0 }, 2200.0));
				for (size_t S = 0; S < Plans.size(); ++S)
				{
					const Place Middle { static_cast<double>(S % 7) * 190.0, static_cast<double>(S / 7) * 60.0, 0.0 };
					if (!F.Sees(static_cast<int>(S), Middle)) continue;
					Lying L;
					L.Rest = L.Fore = FrameOf(Middle, 0.1, 3.0 * std::sin(T + static_cast<double>(S)), 0.0);
					F.Lies(static_cast<int>(S), L);
				}
				F.End(Out);
			});
			if (K > 0) Full += Took, FullWorst = std::max(FullWorst, Took);
			Check("all", Out, F, 1.0 / 30.0);
			Most = std::max(Most, Out.Men);
			Ships = std::max(Ships, Out.Ships);
			if (K % 90 == 45) F.Tell(static_cast<int>(static_cast<size_t>(K) % Plans.size()), { Happening::Is::Strike, T, 0.0, 1, 2.0, false, 0 });
		}
		Hold(Most > 200 && Ships > 3, "all", "only " + std::to_string(Most) + " men on " + std::to_string(Ships) + " ships");
		std::printf("all %zu ships before one eye: up to %d men on %d ships drawn; a frame %.3f ms, the longest %.2f ms\n", Plans.size(), Most, Ships, Full / 899.0, FullWorst);
	}
	std::printf("a frame of one ship near by: %.3f ms, the longest %.2f ms; one first seen 140 s after she was lost: %.2f ms at most\n", All / std::max(1L, Frames), Worst, Catch);
	std::printf("%d ships of these with men on a main turret's roof\n", Roofs);
	std::printf("%d of %d held\n", Asked - Wrong, Asked);
	return Wrong == 0 && Asked > 0 ? 0 : 1;
}
