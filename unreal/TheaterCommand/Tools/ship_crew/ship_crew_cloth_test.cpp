// The ships' men near the eye in real cloth, without the engine (Battle/ShipCrewCloth; the row "deckcrew"): every navy's dressed
// sailor read and stood in every pose of the crews' bank beside the plain sailor he stands in for, and a deck's men chosen,
// posed and told to the card for two thousand frames as they come nearer, go off and change their looks. Holds that he fills
// the same place as the plain one, that each of his paints is a navy's or his file's own, that no level is given more men than
// its measure, that a man keeps his line and his face while he is there, and that a line holds the bones he stands in.
//
// Usage: ship_crew_cloth_test Content/Models/Soldiers
#include "Battle/SeaSailors.h"
#include "Battle/ShipCrewCloth.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace ShipCrew;

namespace
{
	int Wrong = 0, Asked = 0;
	std::map<std::string, int> Said;
	void Hold(bool bTrue, const std::string& Who, const std::string& What)
	{
		++Asked;
		if (bTrue) return;
		++Wrong;
		if (Said[Who + What.substr(0, 24)]++ < 2) std::printf("WRONG  %s: %s\n", Who.c_str(), What.c_str());
	}
	std::string Text(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		return std::string((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
	}
	struct Box
	{
		float Lo[3] = { 1e9f, 1e9f, 1e9f }, Hi[3] = { -1e9f, -1e9f, -1e9f };
		void Take(const float* P)
		{
			for (int A = 0; A < 3; ++A) Lo[A] = std::min(Lo[A], P[A]), Hi[A] = std::max(Hi[A], P[A]);
		}
	};
	/** A level's worn points as its ink bends them. */
	void Bent(const LandMen::ClothLevel& L, const LandMen::Xform* Bones, uint32_t Kit, Box& Out)
	{
		for (int I = 0; I < L.Points; ++I)
		{
			const size_t K = static_cast<size_t>(I);
			if (L.Kit[K] != LandMen::Cloth::EveryKit && !(Kit >> L.Kit[K] & 1u)) continue;
			const LandMen::Xform &A = Bones[L.Part[K]], &B = Bones[L.Part2[K]];
			float To[3];
			for (int R = 0; R < 3; ++R)
			{
				float Row[4];
				for (int C = 0; C < 3; ++C) Row[C] = A.R[R * 3 + C] + (B.R[R * 3 + C] - A.R[R * 3 + C]) * L.W2[K];
				Row[3] = A.T[R] + (B.T[R] - A.T[R]) * L.W2[K];
				To[R] = Row[0] * L.At[K * 3] + Row[1] * L.At[K * 3 + 1] + Row[2] * L.At[K * 3 + 2] + Row[3];
			}
			Out.Take(To);
		}
	}
	double Next(uint32_t& Dice)
	{
		Dice = Dice * 1664525u + 1013904223u;
		return (Dice >> 8) / 16777216.0;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 2) return 2;
	const std::string Folder = Argv[1];
	const std::string Helmets = Text(Folder + "/sailor_helmets.json");
	const char* Nations[] = { "USA", "UK", "JAP", "GER", "ITA", "FRA", "SOV" };
	Fleet Ships;
	for (const char* Nation : Nations)
	{
		Ships.KindOf(Nation, false, false);
		Ships.KindOf(Nation, true, true);
	}
	const std::vector<Kind>& Kinds = Ships.Kinds();
	std::map<std::string, std::unique_ptr<Clothed>> Files;
	std::vector<const Clothed*> Navies;
	for (const Kind& K : Kinds)
	{
		std::unique_ptr<Clothed>& Men = Files[K.File];
		if (Men)
		{
			Navies.push_back(Men.get());
			continue;
		}
		Men = std::make_unique<Clothed>();
		Navies.push_back(Men.get());
		LandMen::Soldier Plain;
		Body Today;
		std::string Error;
		const bool bRead = Plain.Load(Text(Folder + "/soldier_" + K.File + "_sailor.json"), Error) && Today.Make(Plain, Helmets, K.Helmet, Error)
			&& Men->Make(Plain, Text(Folder + "/Cloth/soldier_" + K.File + "_sailor.json"), Error);
		Hold(bRead, K.File, "does not read: " + Error);
		if (!bRead) continue;
		const LandMen::Cloth& File = Men->Of();
		Hold(Men->Faces(0) >= 6 && Men->Faces(1) == Men->Faces(0) && Men->Faces(2) == 0, K.File, "his faces");
		std::printf("%-4s %d bones, %d faces; near %d + %d points, close %d + %d, middle %d\n", K.File.c_str(), Men->Bones(), Men->Faces(0), File.Body[0].Points, File.Heads[0][0].Points,
			File.Body[1].Points, File.Heads[1][0].Points, File.Body[2].Points);
		for (int L = 0; L < Clothed::Levels; ++L) Hold(File.Picture[L].rfind("T_Cloth_" + K.File + "_sailor_", 0) == 0, K.File, "a level without its pictures");

		// Beside the plain man, bareheaded of what he holds, in every pose.
		const LookRow& Look = K.Looks.front();
		std::vector<uint32_t> Triangles, Held;
		std::vector<uint8_t> Rgb;
		Today.Dressed(Size::Near, Look, Triangles, Rgb);
		Today.HeldOnly(Size::Near, Held, Rgb);
		const std::set<uint32_t> Things(Held.begin(), Held.end());
		std::set<uint32_t> Him;
		for (const uint32_t P : Triangles)
			if (!Things.count(P)) Him.insert(P);
		Hold(Him.size() > 500, K.File, "no plain man to stand beside");
		const std::vector<float>& At = Today.At(Size::Near);
		const size_t Points = static_cast<size_t>(Today.Of(Size::Near).Points);
		float Most = 0.f;
		int Holding = 0;
		for (int P = 0; P < AllPoses(); ++P)
		{
			Stance Man;
			Man.A = Man.B = P;
			Holding += Men->Holds(Man) ? 1 : 0;
			LandMen::Xform Bones[LandMen::MaxBones];
			Men->Pose(Man, Bones);
			Box Plainly;
			for (const uint32_t I : Him) Plainly.Take(At.data() + (static_cast<size_t>(P) * Points + I) * 3);
			for (int L = 0; L < Clothed::Levels; ++L)
			{
				Box Dressed;
				Bent(File.Body[L], Bones, Men->KitOf(Look), Dressed);
				if (Men->Faces(L) > 0) Bent(File.Heads[L][static_cast<size_t>(P % Men->Faces(L))], Bones, Men->KitOf(Look), Dressed);
				for (int A = 0; A < 3; ++A)
				{
					const float Off = std::max(std::fabs(Dressed.Lo[A] - Plainly.Lo[A]), std::fabs(Dressed.Hi[A] - Plainly.Hi[A]));
					Most = std::max(Most, Off);
					Hold(Off < 0.20f, K.File, "pose " + std::to_string(P) + ", level " + std::to_string(L) + ": " + std::to_string(Off) + " m off the plain man's reach");
				}
			}
		}
		Hold(Holding > 20 && Holding < AllPoses(), K.File, std::to_string(Holding) + " poses in which he holds a thing");
		std::printf("     at most %.3f m past the plain man's reach in %d poses; %d with a thing in his hands\n", Most, AllPoses(), Holding);
	}
	// Every look of every kind: a colour for each paint, and a hat or a helmet, never both.
	for (size_t N = 0; N < Kinds.size(); ++N)
	{
		if (Navies[N]->Bones() == 0) continue;
		const LandMen::Cloth& File = Navies[N]->Of();
		std::set<int> Paints;
		for (int L = 0; L < Clothed::Levels; ++L)
		{
			Paints.insert(File.Body[L].Paint.begin(), File.Body[L].Paint.end());
			for (const LandMen::ClothLevel& H : File.Heads[L]) Paints.insert(H.Paint.begin(), H.Paint.end());
		}
		uint32_t Cap = 0, Helmet = 0;
		for (size_t K = 0; K < File.Kits.size(); ++K) (File.Kits[K] == "cap" ? Cap : File.Kits[K] == "helmet" ? Helmet : Cap) |= File.Kits[K] == "vest" ? 0u : 1u << K;
		for (const LookRow& Look : Kinds[N].Looks)
		{
			const uint32_t Kit = Navies[N]->KitOf(Look);
			Hold(((Kit & Cap) != 0) != ((Kit & Helmet) != 0), Kinds[N].Nation, "a hat and a helmet, or neither");
			for (const int P : Paints) Hold(File.Paints.count(P) || Look.Colours.bSet[P] || (P == 5 && Look.Helmet != 0) || !(Kit & Helmet), Kinds[N].Nation, "no colour for paint " + std::to_string(P));
		}
	}

	// A crowd of men who come and go.
	Wardrobe Clothes;
	struct Someone
	{
		uint32_t Seed;
		int Of, Look, Pose;
		double Tall, Grows;
		int Line, Face;
	};
	std::vector<Someone> Crowd;
	uint32_t Dice = 5;
	std::set<std::array<int, 4>> Made;
	std::vector<InCloth> Men, Again;
	std::vector<Wardrobe::Want> Wanted, WantedAgain;
	size_t MostMen = 0;
	int Kept = 0, Ran = 0;
	for (int Frame = 0; Frame < 2000 && Wrong == 0; ++Frame)
	{
		while (Crowd.size() < 140)
		{
			Someone S;
			S.Seed = static_cast<uint32_t>(Next(Dice) * 4e9);
			S.Of = static_cast<int>(Next(Dice) * 0.999 * static_cast<double>(Kinds.size()));
			S.Look = static_cast<int>(Next(Dice) * 0.999 * static_cast<double>(Kinds[static_cast<size_t>(S.Of)].Looks.size()));
			S.Pose = static_cast<int>(Next(Dice) * 0.999 * AllPoses());
			S.Tall = 30.0 + 900.0 * std::pow(Next(Dice), 3.0);
			S.Grows = 0.97 + 0.06 * Next(Dice);
			S.Line = S.Face = -1;
			Crowd.push_back(S);
		}
		Picture Shown;
		std::map<std::array<int, 2>, size_t> Rows;
		for (const Someone& S : Crowd)
		{
			const std::array<int, 2> Key { S.Of, S.Look };
			if (!Rows.count(Key))
			{
				Rows[Key] = Shown.Rows.size();
				Shown.Rows.push_back({ S.Of, S.Look, Size::Near, {} });
			}
			Drawn D;
			D.Seed = S.Seed;
			D.Points = static_cast<float>(S.Tall);
			D.Now.A = S.Pose;
			D.Now.B = (S.Pose + 1) % AllPoses();
			D.Now.Share = static_cast<float>(Next(Dice));
			D.Before = D.Now;
			Shown.Rows[Rows[Key]].Men.push_back(D);
		}
		const auto Can = [&Made](int Of, int Look, int Level, int Face) { return Made.count({ Of, Look, Level, Face }) != 0; };
		Clothes.Choose(Shown, Navies, Can, Men, Wanted);
		Clothes.Choose(Shown, Navies, Can, Again, WantedAgain);
		Hold(Men.size() == Again.size() && Wanted.size() == WantedAgain.size(), "crowd", "asked twice, and two answers");
		for (size_t K = 0; K < Men.size() && K < Again.size(); ++K) Hold(Men[K].Man == Again[K].Man && Men[K].Level == Again[K].Level && Men[K].Face == Again[K].Face, "crowd", "asked twice, and two answers");
		for (const Wardrobe::Want& W : Wanted) Hold(!Can(W.Of, W.Look, W.Level, W.Face), "crowd", "a want that is there");
		// (one made a frame, as the scene does)
		if (!Wanted.empty()) Made.insert({ Wanted[0].Of, Wanted[0].Look, Wanted[0].Level, Wanted[0].Face });
		std::fill(Clothes.Marked().begin(), Clothes.Marked().end(), static_cast<uint8_t>(0));
		Clothes.Dress(Navies, Kinds, Men);
		MostMen = std::max(MostMen, Men.size());
		Hold(static_cast<int>(Men.size()) <= Clothes.Most[0] + Clothes.Most[1] + Clothes.Most[2], "crowd", "too many men in cloth");
		std::set<int> Lines;
		std::set<uint32_t> Here;
		size_t Marked = 0;
		for (const uint8_t M : Clothes.Marked()) Marked += M;
		Hold(Marked == Men.size(), "crowd", std::to_string(Marked) + " lines to send for " + std::to_string(Men.size()) + " men");
		for (const InCloth& One : Men)
		{
			Hold(One.Man->bInCloth && Here.insert(One.Man->Seed).second, "crowd", "a man twice, or drawn plain as well");
			Hold(One.Line >= 0 && One.Line < Wardrobe::Lines && Lines.insert(One.Line).second, "crowd", "two men on a line");
			Hold(Can(One.Of, One.Look, One.Level, One.Face) || (!Wanted.empty() && Made.count({ One.Of, One.Look, One.Level, One.Face })), "crowd", "a man whose mesh is not made");
			Hold(static_cast<int>(One.Numbers[0]) / 2 == One.Line && One.Numbers[1] == 1.f, "crowd", "his line, or that he is not at his pose at once");
			Hold(One.Numbers[4] >= 0.f && One.Numbers[4] <= 1.f && One.Numbers[5] >= 0.f && One.Numbers[5] <= 0.5f && One.Numbers[6] < 16777216.f && One.Numbers[7] < 16777216.f, "crowd", "his own numbers");
			const Clothed& Navy = *Navies[static_cast<size_t>(One.Of)];
			LandMen::Xform Bones[LandMen::MaxBones];
			Navy.Pose(One.Man->Now, Bones);
			const float* Line = Clothes.Cells().data() + static_cast<size_t>(One.Line) * LandClothPack::Wide * 4 + (static_cast<int>(One.Numbers[0]) & 1 ? LandClothPack::BonesWide * 4 : 0);
			float Off = 0.f;
			for (int B = 0; B < Navy.Bones(); ++B)
				for (int R = 0; R < 3; ++R)
				{
					for (int C = 0; C < 3; ++C) Off = std::max(Off, std::fabs(Line[B * 12 + R * 4 + C] - Bones[B].R[R * 3 + C]));
					Off = std::max(Off, std::fabs(Line[B * 12 + R * 4 + 3] - Bones[B].T[R]));
				}
			Hold(Off < 1e-6f, "crowd", "a line that is not his bones");
		}
		int Plain = 0;
		for (const Picture::Row& R : Shown.Rows)
			for (const Drawn& D : R.Men) Plain += D.bInCloth ? 0 : 1;
		Hold(Plain + static_cast<int>(Men.size()) == static_cast<int>(Crowd.size()), "crowd", "a man lost or twice");
		std::map<uint32_t, const InCloth*> By;
		for (const InCloth& One : Men) By[One.Man->Seed] = &One;
		for (Someone& S : Crowd)
		{
			const auto Found = By.find(S.Seed);
			if (Found == By.end())
			{
				S.Line = -1;
				continue;
			}
			const InCloth& One = *Found->second;
			if (S.Line >= 0)
			{
				++Kept;
				Hold(S.Line == One.Line, "crowd", "a man moved to another line");
			}
			if (Navies[static_cast<size_t>(One.Of)]->Faces(One.Level) > 0)
			{
				Hold(S.Face < 0 || S.Face == One.Face, "crowd", "a man with another face");
				S.Face = One.Face;
			}
			S.Line = One.Line;
		}
		for (Someone& S : Crowd) S.Tall *= S.Grows;
		const size_t Had = Crowd.size();
		Crowd.erase(std::remove_if(Crowd.begin(), Crowd.end(), [](const Someone& S) { return S.Tall < 25.0 || S.Tall > 2500.0; }), Crowd.end());
		Ran += static_cast<int>(Had - Crowd.size());
		if (Frame % 700 == 699)
		{
			Clothes.Clear();
			for (Someone& S : Crowd) S.Line = -1;
		}
	}
	Hold(MostMen >= 60 && Kept > 20000 && Ran > 500, "crowd", "too little happened: " + std::to_string(MostMen) + " men, " + std::to_string(Kept) + " kept, " + std::to_string(Ran) + " gone");
	std::printf("crowd: at most %zu of 140 men in cloth, %zu meshes asked for, %d men come and gone\n", MostMen, Made.size(), Ran);
	std::printf("%d of %d held\n", Asked - Wrong, Asked);
	return Wrong ? 1 : 0;
}
