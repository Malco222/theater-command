// tc.Speed.QuickField's ground: Battle/LandField laid by many hands (Field::Share) against the same field laid by one,
// everything of it compared to the bit: each tile's meshes, the ring's, every thing's shapes and copies, the hedges, the
// water, the footings, and the heights and colours asked of it afterwards. The game's own files, no stand-ins.
//   ground_hands_test <Content> <trial words> [what=look,lat,lon,snow,month,terrain ...]
// Each field is laid by one hand, by four, and by four that take the pieces in a jumbled order.
#include "Battle/LandFeed.h"
#include "Battle/LandField.h"
#include "Battle/LandScape.h"
#include "Battle/LandSight.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace
{
	int Faults = 0;

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::ostringstream All;
		All << In.rdbuf();
		Out = All.str();
		return true;
	}

	/** The parts of a ground, each run together into bytes: what is compared, and named where it differs. */
	struct Bytes
	{
		std::vector<std::pair<std::string, std::string>> Parts;
		std::string& Next(const std::string& Name)
		{
			Parts.emplace_back(Name, std::string());
			return Parts.back().second;
		}
	};

	template <typename T> void Put(std::string& Out, const T& One) { Out.append(reinterpret_cast<const char*>(&One), sizeof(T)); }

	template <typename T> void PutAll(std::string& Out, const std::vector<T>& Them)
	{
		Put(Out, Them.size());
		if (!Them.empty()) Out.append(reinterpret_cast<const char*>(Them.data()), Them.size() * sizeof(T));
	}

	void PutMesh(std::string& Out, const LandField::Mesh& M)
	{
		PutAll(Out, M.Positions);
		PutAll(Out, M.Normals);
		PutAll(Out, M.Colours);
		PutAll(Out, M.Uvs);
		PutAll(Out, M.Marks);
		PutAll(Out, M.Triangles);
	}

	Bytes Whole(const LandField::Ground& G, const LandField::Field& F)
	{
		Bytes B;
		for (const std::vector<LandField::Tile>* List : { &G.Tiles(), &G.Ring() })
			for (size_t K = 0; K < List->size(); ++K)
			{
				const LandField::Tile& T = (*List)[K];
				std::string& Out = B.Next((List == &G.Tiles() ? "tile " : "ring ") + std::to_string(K));
				for (const double One : { T.X0, T.Y0, T.X1, T.Y1, T.Spacing }) Put(Out, One);
				Put(Out, T.ZMin);
				Put(Out, T.ZMax);
				for (const LandField::Mesh* M : { &T.Near, &T.Far, &T.Built, &T.BuiltFar }) PutMesh(Out, *M);
			}
		for (int K = 0; K < static_cast<int>(LandField::Base::Count); ++K)
		{
			const LandField::Base Kind = static_cast<LandField::Base>(K);
			const LandField::BaseMesh& M = G.BaseOf(Kind);
			std::string& Out = B.Next("thing " + std::to_string(K) + " " + M.Name);
			Out += M.Name;
			for (const LandField::Mesh* One : { &M.Near, &M.Mid, &M.Far, &M.Cards, &M.Sprigs, &M.FarCards, &M.Crown, &M.CrownCards }) PutMesh(Out, *One);
			for (const float One : { M.FarFrom, M.MidFrom, M.Height, M.Radius, M.SightMid, M.SightHalf, M.SightAcross, M.SightTrunk }) Put(Out, One);
			std::string& Copies = B.Next("copies " + std::to_string(K) + " " + M.Name);
			for (const LandField::Placed& P : G.Instances(Kind))
			{
				for (const float One : { P.X, P.Y, P.Z, P.Yaw, P.Scale, P.ScaleZ, P.LeanX, P.LeanY }) Put(Copies, One);
				Put(Copies, P.Tint);
			}
		}
		{
			std::string& Out = B.Next("hedges");
			for (const LandField::HedgeLine& H : G.Hedges())
			{
				Put(Out, H.Kind);
				PutAll(Out, H.Points);
			}
		}
		PutMesh(B.Next("water"), G.WaterSheet());
		{
			std::string& Out = B.Next("lanes");
			for (const auto& L : G.Lanes()) PutAll(Out, L);
		}
		// (what the battle asks of it later: the ground, its colour, the parcel, the crop, the grass and the corn laid round the eye)
		std::string& Asked = B.Next("asked");
		for (double Y = -140.0; Y < F.Depth() + 140.0; Y += 17.3)
			for (double X = -140.0; X < F.Width() + 140.0; X += 17.3)
			{
				LandField::Drawn What;
				Put(Asked, G.HeightAt(X, Y, &What));
				Put(Asked, What);
				Put(Asked, G.ColourAt(X, Y));
				Put(Asked, G.ParcelAt(X, Y));
				Put(Asked, G.WadeDepth(X, Y));
			}
		std::vector<LandField::Placed> Laid;
		for (int K = 0; K < 9; ++K) G.Clutter(F.Width() * (0.1 + 0.3 * (K % 3)), F.Depth() * (0.1 + 0.3 * (K / 3)), F.Width() * (0.1 + 0.3 * (K % 3)) + 40.0, F.Depth() * (0.1 + 0.3 * (K / 3)) + 40.0, Laid);
		std::string& Clutter = B.Next("clutter");
		for (const LandField::Placed& P : Laid)
		{
			for (const float One : { P.X, P.Y, P.Z, P.Yaw, P.Scale, P.ScaleZ, P.LeanX, P.LeanY }) Put(Clutter, One);
			Put(Clutter, P.Tint);
			Put(Clutter, P.Kind);
		}
		return B;
	}

	/** Pieces made by Hands threads, taken in order, or in a jumbled one (every seventh from the end on). */
	struct Crew
	{
		int Hands = 4;
		bool bJumbled = false;
		std::shared_ptr<int> Calls = std::make_shared<int>(0), Pieces = std::make_shared<int>(0);
		void operator()(int Count, const std::function<void(int)>& Make) const
		{
			++*Calls;
			*Pieces += Count;
			std::vector<int> Order(static_cast<size_t>(Count));
			for (int K = 0; K < Count; ++K) Order[static_cast<size_t>(K)] = K;
			if (bJumbled) std::stable_sort(Order.begin(), Order.end(), [](int A, int B) { return A % 7 != B % 7 ? A % 7 > B % 7 : A > B; });
			std::atomic<int> Next{ 0 };
			auto Work = [&] {
				for (int At = Next++; At < Count; At = Next++) Make(Order[static_cast<size_t>(At)]);
			};
			std::vector<std::thread> Others;
			for (int K = 1; K < Hands; ++K) Others.emplace_back(Work);
			Work();
			for (std::thread& T : Others) T.join();
		}
	};

	std::unique_ptr<LandField::Ground> Laid(const LandField::Field& F, double& OutMs)
	{
		const auto Began = std::chrono::steady_clock::now();
		std::unique_ptr<LandField::Ground> G = std::make_unique<LandField::Ground>(F);
		OutMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
		return G;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3) return 2;
	const std::string Content = Argv[1], Trial = Argv[2];
	for (int A = 3; A < Argc; ++A)
	{
		// (what=look,lat,lon,snow,month,terrain: "" leaves a word as the recording has it)
		const std::string Arg = Argv[A];
		std::vector<std::string> Words;
		std::stringstream Rest(Arg.find('=') == std::string::npos ? "" : Arg.substr(Arg.find('=') + 1));
		for (std::string W; std::getline(Rest, W, ',');) Words.push_back(W);
		Words.resize(7);
		std::string Text, Error;
		LandFeed::Recording Rec;
		if (!ReadText(Content + "/Data/LandBattles/" + Arg.substr(0, Arg.find('=')) + ".json", Text) || !LandFeed::ReadRecording(Text, Rec, Error))
		{
			std::printf("%s: not read: %s\n", Argv[A], Error.c_str());
			return 1;
		}
		LandField::Field F = LandSight::FieldOf(Rec);
		F.Trial = Trial;
		if (!Words[0].empty())
		{
			F.Look = Words[0];
			F.Steppe = LandField::SteppeLay();
		}
		if (!Words[1].empty()) F.Lat = std::atof(Words[1].c_str());
		if (!Words[2].empty()) F.Lon = std::atof(Words[2].c_str());
		if (!Words[3].empty()) F.Snow = std::atof(Words[3].c_str());
		if (!Words[4].empty()) F.Month = std::atoi(Words[4].c_str());
		if (!Words[5].empty()) F.Terrain = Words[5];
		if (!Words[6].empty()) F.Weather = Words[6];
		if (F.Steppe.bOn)
		{
			for (const char* Kit : { "Khata", "BurntChimney", "TelegraphPole", "WattleFence", "WellSweep", "Haystack", "Birch" }) ReadText(Content + "/Models/East/" + Kit + ".json", F.Steppe.Kit[Kit]);
		}
		else
		{
			std::string Folder;
			std::vector<std::string> Names;
			if (LandScape::KitWanted(F, Folder, Names))
				for (const std::string& Kit : Names) ReadText(Content + "/Models/" + Folder + "/" + Kit + ".json", F.Kit[Kit]);
		}
		double One = 0.0, Many = 0.0, Mixed = 0.0;
		const std::unique_ptr<LandField::Ground> Old = Laid(F, One);
		const Bytes Was = Whole(*Old, F);
		size_t Size = 0;
		uint64_t Print = 1469598103934665603ull; // (of all its bytes: to hold one version of the files against another)
		for (const auto& P : Was.Parts)
		{
			Size += P.second.size();
			for (const char C : P.second) Print = (Print ^ static_cast<unsigned char>(C)) * 1099511628211ull;
		}
		for (const bool bJumbled : { false, true })
		{
			Crew Hands;
			Hands.bJumbled = bJumbled;
			F.Share = Hands;
			const std::unique_ptr<LandField::Ground> New = Laid(F, bJumbled ? Mixed : Many);
			F.Share = nullptr;
			const Bytes Is = Whole(*New, F);
			int Off = Is.Parts.size() == Was.Parts.size() ? 0 : 1;
			for (size_t K = 0; K < Was.Parts.size() && K < Is.Parts.size(); ++K)
				if (Was.Parts[K] != Is.Parts[K])
				{
					if (++Off <= 5) std::printf("  FAULT  %s: %s differs%s\n", Argv[A], Was.Parts[K].first.c_str(), bJumbled ? " (jumbled)" : "");
				}
			if (*Hands.Calls < 6 || *Hands.Pieces < 1000)
			{
				++Off;
				std::printf("  FAULT  %s: only %d times shared out, %d pieces\n", Argv[A], *Hands.Calls, *Hands.Pieces);
			}
			Faults += Off;
		}
		std::printf("%-46s %-10s %5zu parts, %4zu MB, print %016llx; one hand %5.0f ms, four %5.0f, jumbled %5.0f\n", Argv[A], Old->LookWord(), Was.Parts.size(), Size >> 20, static_cast<unsigned long long>(Print), One, Many, Mixed);
	}
	std::printf("%s\n", Faults ? "NOT THE SAME GROUND" : "the same ground, by one hand or by four");
	return Faults ? 1 : 0;
}
