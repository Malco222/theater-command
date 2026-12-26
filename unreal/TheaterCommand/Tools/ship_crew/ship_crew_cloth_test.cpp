// The ships' men near the eye in real cloth, without the engine (Battle/ShipCrewCloth; the row "deckcrew"): every navy's dressed
// sailor read and stood in every pose of the crews' bank beside the plain sailor he stands in for, and a deck's men chosen,
// posed and told to the card for two thousand frames as they come nearer, go off and change their looks. Holds that he fills
// the same place as the plain one, that each of his paints is a navy's or his file's own, that no level is given more men than
// its measure, that a man keeps his line and his face while he is there, and that a line holds the bones he stands in; and that
// whoever is on a ladder, or on his way off its head, always has a hand on it and a foot under him, and that nobody who climbs over
// a gun tub's wall has a limb in the steel. And that men who jump over the side fall each in his own way (SeaSailors).
//
// Usage: ship_crew_cloth_test Content/Models/Soldiers
#include "Battle/LandHands.h"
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
	/** His fists and his ankles at share U of a move on a ladder, from its head: x ahead of the rungs' line, z over where he steps off. */
	struct Limbs
	{
		LandMen::Vec3 Fists[2], Ankles[2];
	};
	Limbs OnLadder(const LandMen::Soldier& S, Move What, int Pose)
	{
		const double U = static_cast<double>(Pose) / (PosesOf(What) - (What == Move::Rungs ? 0 : 1));
		const double Rise = What == Move::Crest ? CrestRise : BoardRise, Down = What == Move::Rungs ? CrestRise + 2.0 * RungRise * (1.0 - U) : Rise - HighAt(What, U, Rise, What == Move::Crest ? 0.0 : 1.0);
		const double Ahead = What == Move::Crest ? CrestRun * AcrossAt(What, U) - RungOff : -RungOff;
		LandMen::Xform Bones[LandMen::MaxBones];
		BonesOf(S, FirstPose(What) + Pose, Bones);
		Limbs Out;
		for (const int Side : { 0, 1 })
		{
			const int Foot = S.BoneIndex(Side ? "foot_r" : "foot_l");
			Out.Fists[Side] = LandHands::FistOf(S, Bones, Side);
			Out.Ankles[Side] = Bones[Foot].Point(S.Bones[static_cast<size_t>(Foot)].Head);
			for (LandMen::Vec3* P : { &Out.Fists[Side], &Out.Ankles[Side] })
			{
				P->X += static_cast<float>(Ahead);
				P->Z -= static_cast<float>(Down);
			}
		}
		return Out;
	}
	float Apart(const LandMen::Vec3& A, const LandMen::Vec3& B) { return std::hypot(A.X - B.X, A.Z - B.Z); }
	void Ladders(const LandMen::Soldier& S, const std::string& Who)
	{
		for (const Move What : { Move::Rungs, Move::Crest, Move::Board })
		{
			const int Poses = PosesOf(What);
			// (as long as he has hold of it; from there on he stands on the deck, or in the tub)
			const int Holds = What == Move::Rungs ? Poses : static_cast<int>((What == Move::Crest ? 0.78 : 0.36) * (Poses - 1));
			Limbs Was;
			for (int K = 0; K < Holds; ++K)
			{
				const Limbs Now = OnLadder(S, What, K);
				const std::string Where = std::string(" (") + NameOf(What) + ", pose " + std::to_string(K) + ")";
				const LandMen::Vec3 &L = Now.Fists[0], &R = Now.Fists[1];
				Hold(std::min(std::fabs(L.X), std::fabs(R.X)) < 0.02f, Who, "both hands off the ladder" + Where);
				for (const LandMen::Vec3* Fist : { &L, &R })
				{
					const float Out = std::fabs(Fist->Y);
					Hold(std::fabs(Fist->X) < 0.09f && Out > 0.12f && Out < 0.27f && Fist->Z < 0.95f, Who, "a hand where there is no bar" + Where);
					// (over the head there are only the grab bars, and those only at a deck's; the rungs' last round below a deck's
					// already takes hold of them, and all of it that he climbs below a rim stays under it)
					const bool bRim = What == Move::Board || (What == Move::Rungs && CrestRise + 2.0 * RungRise * (1.0 - static_cast<double>(K) / Poses) >= BoardRise);
					Hold(!bRim || Fist->Z < 0.06f, Who, "a hand over the head of the ladder" + Where);
				}
				if (K > 0)
				{
					Hold(std::min(Apart(L, Was.Fists[0]), Apart(R, Was.Fists[1])) < 0.02f, Who, "both hands slide" + Where);
					Hold(std::min(Apart(Now.Ankles[0], Was.Ankles[0]), Apart(Now.Ankles[1], Was.Ankles[1])) < 0.04f, Who, "no foot stands" + Where);
				}
				Was = Now;
			}
		}
		// (the one movement runs into the other)
		for (const Move What : { Move::Crest, Move::Board })
		{
			const double At = RungsAt(What == Move::Crest ? CrestRise : BoardRise) / LongOf(Move::Rungs) * PosesOf(Move::Rungs);
			const int A = static_cast<int>(At) % PosesOf(Move::Rungs);
			const Limbs Before = OnLadder(S, Move::Rungs, A), After = OnLadder(S, Move::Rungs, (A + 1) % PosesOf(Move::Rungs)), Then = OnLadder(S, What, 0);
			const float W = static_cast<float>(At - std::floor(At)), Rung = static_cast<float>(2.0 * RungRise);
			const auto Meets = [W, Rung](const LandMen::Vec3& Was, const LandMen::Vec3& Next, const LandMen::Vec3& Has)
			{
				// (a round of it lower or higher is the same place)
				const float Z = Was.Z + (Next.Z - Was.Z) * W - Has.Z;
				return std::fabs(Was.X + (Next.X - Was.X) * W - Has.X) < 0.05f && std::fabs(Z - Rung * std::round(Z / Rung)) < 0.05f;
			};
			for (const int Side : { 0, 1 }) Hold(Meets(Before.Fists[Side], After.Fists[Side], Then.Fists[Side]) && Meets(Before.Ankles[Side], After.Ankles[Side], Then.Ankles[Side]), Who, std::string("he jumps as he goes over into ") + NameOf(What));
		}
	}
	/** Over a wall as high as Rise, so much deeper behind it: with his hands on it, and nothing of him in it. */
	void Walls(const LandMen::Soldier& S, const std::string& Who)
	{
		// (the wall's own height and depth, how far he steps from deck to deck and how much of that lies before it: as the ships have them)
		struct Kind { double Rise, Fall, Far, Edge; };
		constexpr Kind Kinds[] = { { 1.05, 1.05, 0.6, 0.5 }, { 1.0, 1.0, 0.6, 0.5 }, { 1.3, 1.3, 0.8, 0.5 }, { 1.1, 0.7, 0.8, 0.4 }, { 1.1, 1.3, 1.0, 0.6 }, { 1.05, 1.05, 1.0, 0.35 } };
		constexpr Move What = Move::Vault;
		const int Poses = PosesOf(What);
		for (const Kind& Wall : Kinds)
		{
			bool bLeg[2] = {};      // over, first the right one
			float Held = 0.f, Astride = 0.f;
			for (int K = 0; K < Poses; ++K)
			{
				const double U = static_cast<double>(K) / (Poses - 1);
				LandMen::Xform Bones[LandMen::MaxBones];
				BonesOf(S, FirstPose(What) + K, Bones);
				const float Ahead = static_cast<float>(Wall.Far * AcrossAt(What, U, Wall.Far, Wall.Edge * Wall.Far) - Wall.Edge * Wall.Far), Over = static_cast<float>(HighAt(What, U, Wall.Rise, Wall.Fall) - Wall.Rise);
				const auto At = [&](const char* Name)
				{
					const int B = S.BoneIndex(Name);
					const LandMen::Vec3 P = Bones[B].Point(S.Bones[static_cast<size_t>(B)].Head);
					return LandMen::Vec3 { P.X + Ahead, P.Y, P.Z + Over };
				};
				const std::string Where = " (" + std::to_string(Wall.Rise).substr(0, 4) + " m, pose " + std::to_string(K) + ")";
				// (each limb from joint to joint: where it crosses the wall's line, over its rim)
				static constexpr const char* Joints[][2] = { { "pelvis", "thigh_l" }, { "pelvis", "thigh_r" }, { "thigh_l", "calf_l" }, { "thigh_r", "calf_r" }, { "calf_l", "foot_l" }, { "calf_r", "foot_r" }, { "foot_l", "ball_l" }, { "foot_r", "ball_r" }, { "pelvis", "chest" }, { "upperarm_l", "lowerarm_l" }, { "upperarm_r", "lowerarm_r" } };
				for (const auto& Limb : Joints)
				{
					const LandMen::Vec3 A = At(Limb[0]), B = At(Limb[1]);
					if ((A.X < 0.f) == (B.X < 0.f)) continue;
					const float Z = A.Z + (B.Z - A.Z) * A.X / (A.X - B.X);
					Hold(Z > 0.04f, Who, std::string("his ") + Limb[1] + " goes through the wall" + Where);
				}
				const LandMen::Vec3 Left = At("foot_l"), Right = At("foot_r"), Seat = At("pelvis");
				Hold(!bLeg[0] || Right.X > 0.f, Who, "his first leg comes back out" + Where);
				bLeg[0] = Right.X > 0.f;
				bLeg[1] = Left.X > 0.f;
				Hold(bLeg[0] || !bLeg[1], Who, "his left leg goes first" + Where);
				// (from the first leg over to the second one in he sits no lower than the rim)
				if (bLeg[0] && !bLeg[1]) Hold(Seat.Z > 0.12f && Seat.Z < 0.35f, Who, "his seat is not on the rim" + Where);
				Astride += bLeg[0] && !bLeg[1] ? static_cast<float>(LongOf(What)) / static_cast<float>(Poses - 1) : 0.f;
				bool bOn = false;
				for (const int Side : { 0, 1 })
				{
					const LandMen::Vec3 Fist = LandHands::FistOf(S, Bones, Side);
					bOn = bOn || (std::fabs(Fist.X + Ahead) < 0.07f && Fist.Z + Over > 0.f && Fist.Z + Over < 0.10f);
				}
				Held += bOn ? static_cast<float>(LongOf(What)) / static_cast<float>(Poses - 1) : 0.f;
				// (and off his hands only with a foot on the deck, or on his way down)
				if (U > 0.28 && U < 0.70) Hold(bOn, Who, "nothing holds him" + Where);
				const float Floor = Left.X < 0.f && Right.X < 0.f ? static_cast<float>(-Wall.Rise) : static_cast<float>(-Wall.Fall);
				if (bLeg[0] == bLeg[1]) Hold(std::min(Left.Z, Right.Z) - Floor > -0.06f, Who, "his feet are in the deck" + Where);
			}
			Hold(bLeg[0] && bLeg[1], Who, "he does not come over");
			Hold(Held > 0.55f && Astride > 0.30f, Who, "he flies over it: " + std::to_string(Held) + " s on his hands, " + std::to_string(Astride) + " s astride");
		}
	}
	double Next(uint32_t& Dice)
	{
		Dice = Dice * 1664525u + 1013904223u;
		return (Dice >> 8) / 16777216.0;
	}

	/** Men over a ship's side (SeaSailors::Crew::Place): each starts upright with his feet at the rail, is in the sea when his
	 * fall says so, leans no more than a man falling feet first does, and forty of them side by side are no row of dolls. */
	void Falls(const SeaSailors::Crew& Crew, int File, const std::string& Who)
	{
		for (const double High : { 0.3, 1.0, 4.0, 9.0, 30.0 })
		{
			const double Lasts = SeaSailors::JumpLasts(High);
			Hold(std::fabs(SeaSailors::JumpHeight(High, 0.0) - High) < 1e-9 && std::fabs(SeaSailors::JumpHeight(High, Lasts)) < 1e-6, Who, "a fall from " + std::to_string(High) + " m that does not end at the sea");
			std::set<std::array<int, 4>> Poses;
			int Running = 0;
			for (int N = 0; N < 40; ++N)
			{
				SeaShow::ManOut Man;
				Man.Key = N + 1;
				Man.Doing = SeaShow::Swim::Jump;
				Man.Drop = High;
				Man.Look = static_cast<uint32_t>(N + 1) * 2246822519u;
				for (const double Share : { 0.0, 0.3, 0.6, 1.0 })
				{
					Man.Since = Lasts * Share;
					Man.At.Z = SeaSailors::JumpHeight(High, Man.Since);
					const SeaSailors::Placed At = Crew.Place(File, Man, SeaSailors::Aboard(), 100.0, -1.0);
					Hold(At.What == SeaSailors::Act::Fall || At.What == SeaSailors::Act::Run, Who, "falls in no pose of a man falling");
					Hold(std::fabs(At.Z - Man.At.Z) < 1e-9, Who, "his feet are not where he has fallen to");
					Hold(std::fabs(At.Lean) < 0.32 && std::fabs(At.Tilt) < 0.32 && (Share > 0.0 || (At.Lean == 0.0 && At.Tilt == 0.0)), Who, "falls on his side, or leans before he has left the rail");
					if (Share != 0.6) continue;
					Running += At.What == SeaSailors::Act::Run ? 1 : 0;
					Poses.insert({ static_cast<int>(At.What), Crew.PoseOf(File, At.What, At.Time), static_cast<int>(std::lround(At.Lean * 20.0)), static_cast<int>(std::lround(At.Heading * 5.0)) });
				}
			}
			// (from low down most are in before their stride is done)
			Hold(Poses.size() >= 20 && Running > 4 && (Running < 30 || High < 1.0), Who, std::to_string(Poses.size()) + " ways to fall among forty men, " + std::to_string(Running) + " with their legs going");
		}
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
		SeaSailors::Crew Afloat;
		const int Read = Afloat.AddFile(K.File, Text(Folder + "/soldier_" + K.File + "_sailor.json"), Error) ? Afloat.FileFor(K.File) : -1;
		Hold(Read >= 0, K.File, "does not read for the men in the water: " + Error);
		if (Read >= 0) Falls(Afloat, Read, K.File);
		Ladders(Plain, K.File);
		Walls(Plain, K.File);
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
