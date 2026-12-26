// The worn steel's test and its scars' (rows "shipgrit" and "shipscars": Battle/ShipGritCore.h, Battle/ShipScarCore.h,
// Battle/ShipGritInk.inl): what each finer ship's points and hits hand the ink, and what the ink makes of them. No Unreal and no graphics chip; the ink is the shader's own text compiled as C++.
//
//   grit_test <Source/TheaterCommand> <Content/Models/Ships/Fine>
#include "chip.h"
#include "ship_file.h"

#include "Battle/ShipDecks.h"
#include "Battle/ShipScarCore.h"

#include <filesystem>
#include <limits>
#include <set>

using Chip::float3;
using ShipGritCore::Kind;

namespace
{
	int Passed = 0, Failed = 0;
	void Check(bool bGood, const std::string& What, const std::string& Said = std::string())
	{
		(bGood ? Passed : Failed) += 1;
		if (!bGood)
		{
			std::printf("  FAILED: %s%s%s\n", What.c_str(), Said.empty() ? "" : ": ", Said.c_str());
		}
	}

	/** A half float's nearest to a number, as the mesh keeps its first texture coordinate. */
	float Halved(float X)
	{
		if (X == 0.0f) return 0.0f;
		int Power = 0;
		const float Share = std::frexp(X, &Power); // 0.5 to 1
		return std::ldexp(std::nearbyint(Share * 2048.0f), Power - 11);
	}

	struct Laid
	{
		float3 Colour, Finish, Lean;
	};
	Laid Lay(float3 At, float3 Face, float3 Paint, Kind What, float Pixel, float Her, float Strong)
	{
		Chip::ShipGritFns Ink;
		Laid Out;
		Out.Colour = Ink.Steel(At, Face, Paint, static_cast<float>(What), Pixel, Her, Strong, Out.Finish, Out.Lean);
		return Out;
	}
	/** The same place as one or more scars leave it, over plain Paint. */
	Laid Hit(float3 At, float3 Face, float3 Paint, Kind What, float Pixel, const std::vector<ShipScarCore::Four>& Scars, float Piece = 0.0f, float3* OutMet = nullptr)
	{
		Chip::ShipGritFns Ink;
		float3 Met(0.0f, 0.0f, 1000.0f);
		for (const ShipScarCore::Four& Scar : Scars)
		{
			Met = Ink.Struck(At, Face, Piece, float3(Scar.X, Scar.Y, Scar.Z), Scar.W, Met);
		}
		if (OutMet)
		{
			*OutMet = Met;
		}
		Laid Out;
		Out.Colour = Ink.Scarred(At, Face, Paint, static_cast<float>(What), Pixel, Met, float3(0.55f, 0.4f, 0.0f), Out.Finish);
		return Out;
	}
	bool Same(float3 A, float3 B) { return A.x == B.x && A.y == B.y && A.z == B.z; }
	bool Within(float3 Of, float Least, float Most)
	{
		return Of.x >= Least && Of.x <= Most && Of.y >= Least && Of.y <= Most && Of.z >= Least && Of.z <= Most; // (false for a NaN)
	}
	float Dot(float3 A, float3 B) { return A.x * B.x + A.y * B.y + A.z * B.z; }
	/** How far a point is from a plate, by its three corners. */
	float Off(float3 P, float3 A, float3 B, float3 C)
	{
		const float3 AB = B - A, AC = C - A, AP = P - A;
		const float Baa = Dot(AB, AB), Bac = Dot(AB, AC), Bcc = Dot(AC, AC), Pa = Dot(AP, AB), Pc = Dot(AP, AC), Over = Baa * Bcc - Bac * Bac;
		if (Over > 1e-9f)
		{
			const float V = (Bcc * Pa - Bac * Pc) / Over, W = (Baa * Pc - Bac * Pa) / Over;
			if (V >= 0.0f && W >= 0.0f && V + W <= 1.0f)
			{
				return length(AP - AB * V - AC * W);
			}
		}
		auto Edge = [&P](float3 From, float3 To)
		{
			const float3 Way = To - From;
			return length(P - From - Way * std::clamp(Dot(P - From, Way) / std::max(Dot(Way, Way), 1e-9f), 0.0f, 1.0f));
		};
		return std::min({ Edge(A, B), Edge(B, C), Edge(C, A) });
	}
	float Light(float3 Of) { return 0.2126f * Of.x + 0.7152f * Of.y + 0.0722f * Of.z; }
	/** The K'th of a run of places spread over her side, her works or her deck. */
	float Spread(int K, float Step, float Wide) { const float X = static_cast<float>(K) * Step; return (X - std::floor(X)) * Wide; }

	const Kind All[] = { Kind::Hull, Kind::Upper, Kind::Deck, Kind::Planks, Kind::Boot, Kind::Antifoul, Kind::Steel, Kind::Flight };
	const float3 Paints[] = { float3(0.093f, 0.112f, 0.133f), float3(0.150f, 0.178f, 0.202f), float3(0.065f, 0.074f, 0.082f), float3(0.271f, 0.216f, 0.141f), float3(0.013f, 0.014f, 0.017f), float3(0.147f, 0.028f, 0.019f), float3(0.027f, 0.031f, 0.034f), float3(0.076f, 0.089f, 0.100f) };
	const float3 Side(0.0f, 1.0f, 0.0f), Skyward(0.0f, 0.0f, 1.0f);
}

int main(int Count, char** Given)
{
	if (Count < 3)
	{
		std::fprintf(stderr, "grit_test <Source/TheaterCommand> <Content/Models/Ships/Fine>\n");
		return 2;
	}
	const std::string Source = Given[1], Folder = Given[2];

	std::printf("What a point hands the ink\n");
	{
		bool bBack = true;
		for (int Piece = 0; Piece <= ShipGritCore::Pieces; ++Piece)
		{
			for (int What = 0; What <= 8; ++What)
			{
				// (the shader's own way of taking it apart, off a half float, and a hair out as a triangle's middle may be)
				for (const float Off : { -0.02f, 0.0f, 0.02f })
				{
					const float U = Halved(ShipGritCore::MarkOf(static_cast<Kind>(What), Piece, 0.0).U) + Off;
					const float Whose = std::floor((U + 0.5f) / 16.0f);
					bBack = bBack && Whose == static_cast<float>(Piece) && std::fabs(U - 16.0f * Whose - static_cast<float>(What)) < 0.1f;
				}
			}
		}
		Check(bBack, "each kind on each piece comes back as it was given");
		Check(ShipGritCore::MarkOf(Kind::Hull, 9000, 0.0).U < 2048.0f && ShipGritCore::MarkOf(Kind::Hull, -1, 0.0).U == 1.0f, "a piece past the last, or none, is held");
		Check(std::fabs(Halved(ShipGritCore::MarkOf(Kind::Hull, 1, 12.345).V) - 12.345f) < 0.005f, "a pivot's height to half a centimetre");
		std::set<float> Chances;
		float Least = 1.0f, Most = 0.0f;
		bool bHeld = true;
		for (int Id = -3; Id < 120; ++Id)
		{
			const ShipGritCore::Worn Worn = ShipGritCore::WornOf(Id);
			Chances.insert(Worn.Her);
			Least = std::min(Least, Worn.Strong);
			Most = std::max(Most, Worn.Strong);
			bHeld = bHeld && Worn.Her >= 0.0f && Worn.Her < 8.0f && Worn.Strong >= 0.7f && Worn.Strong <= 1.0f;
		}
		Check(bHeld && Chances.size() > 100 && Least < 0.75f && Most > 0.95f, "no two ships alike, some worn less than others", std::to_string(Chances.size()) + " chances of 123");
	}

	std::printf("Every finer ship\n");
	{
		// (left as painted: men, their things, boats, ropes, glass, flags, aircraft, crates)
		const std::set<std::string> Left = { "canvas", "boat", "glass", "torn", "rope", "brass", "line", "red", "white", "cork", "bag", "suit", "shirt", "vest", "helmet", "skin", "flash", "ammo", "float",
			"flag_r", "flag_y", "flag_b", "flag_w", "lamp", "plane", "tarp", "crate", "khaki", "pack", "face", "wood", "green", "dodger", "recess" };
		int Ships = 0;
		for (const std::filesystem::directory_entry& Each : std::filesystem::directory_iterator(Folder))
		{
			if (Each.path().extension() != ".json") continue;
			const std::string Name = Each.path().stem().string();
			++Ships;
			for (const ShipFineCore::Form Which : { ShipFineCore::Form::Near, ShipFineCore::Form::Mid, ShipFineCore::Form::Far })
			{
				ShipFile Ship;
				const std::string Said = Name + "." + ShipFineCore::NameOf(Which);
				if (!Ship.Read(Folder, Name, Which))
				{
					Check(false, "reads", Said);
					continue;
				}
				std::string Unknown;
				for (size_t K = 0; K < Ship.Names.size(); ++K)
				{
					Unknown += Ship.Kinds[K] == Kind::None && !Left.count(Ship.Names[K]) ? " " + Ship.Names[K] : "";
				}
				Check(Unknown.empty(), "each of her paints is one the ink knows, or is left as painted", Said + ":" + Unknown);
				size_t Mixed = 0, Worn = 0;
				const std::vector<uint32_t>& Index = Ship.Mesh.Index;
				for (size_t K = 0; K + 2 < Index.size(); K += 3)
				{
					Mixed += Ship.KindAt(Index[K]) != Ship.KindAt(Index[K + 1]) || Ship.KindAt(Index[K]) != Ship.KindAt(Index[K + 2]) ? 1 : 0;
				}
				for (size_t K = 0; K < Ship.Mesh.Points; ++K)
				{
					Worn += Ship.KindAt(K) != Kind::None ? 1 : 0;
				}
				Check(Mixed == 0, "no plate of hers is of two kinds (between them the ink would read a third)", Said + ", " + std::to_string(Mixed));
				Check(Worn * 4 > Ship.Mesh.Points, "her steel and her decks are worn (a carrier's aircraft and a battleship's men are many of her points)", Said);
				Check(static_cast<int>(Ship.Mesh.Groups.size()) <= ShipGritCore::Pieces, "each of her pieces has a number of its own", Said);
			}
		}
		std::printf("  %d ships\n", Ships);
		Check(Ships >= 39, "all of them are there", std::to_string(Ships));
	}

	std::printf("What the ink makes of them\n");
	for (size_t K = 0; K < 8; ++K)
	{
		const Kind What = All[K];
		const float3 Paint = Paints[K];
		const std::string Name = "kind " + std::to_string(static_cast<int>(What));
		const bool bLying = What == Kind::Deck || What == Kind::Planks || What == Kind::Flight;
		const Laid None = Lay(float3(12.3f, 4.5f, 6.7f), bLying ? Skyward : Side, Paint, What, 0.03f, 1.5f, 0.0f);
		Check(None.Colour.x == Paint.x && None.Colour.y == Paint.y && None.Colour.z == Paint.z && None.Finish.x == 0.55f && None.Finish.y == 0.4f && None.Lean.x == 0.0f && None.Lean.z == 0.0f,
			"not worn at all, she is as she was drawn before", Name);
		bool bHeld = true, bWarm = true;
		double Sum = 0.0, Lightest = 0.0, Darkest = 10.0;
		constexpr int Points = 60000;
		for (int P = 0; P < Points; ++P)
		{
			const float3 At(Spread(P, 0.6180340f, 240.0f) - 120.0f, Spread(P, 0.7548777f, 30.0f) - 15.0f, What == Kind::Boot || What == Kind::Antifoul ? Spread(P, 0.5698403f, 9.0f) - 8.5f : Spread(P, 0.5698403f, 30.0f) - 0.5f);
			const float3 Face = bLying ? Skyward : (P % 7 == 0 ? float3(1.0f, 0.0f, 0.0f) : P % 11 == 0 ? float3(0.0f, 0.8f, 0.6f) : Side);
			const float Pixel = P % 3 == 0 ? 0.02f : P % 3 == 1 ? 0.2f : 2.0f;
			const Laid Of = Lay(At, Face, Paint, What, Pixel, 0.7f, 1.0f);
			bHeld = bHeld && Within(Of.Colour, 0.0f, 0.75f) && Of.Finish.x >= 0.1f && Of.Finish.x <= 0.9f && Of.Finish.y >= 0.0f && Of.Finish.y <= 0.8f && Within(Of.Lean, -0.2f, 0.2f);
			// (rust is told by being dark and warm: above the salt's reach no point has more of any colour than its paint, bar the
			// tone of its plate)
			if ((What == Kind::Hull || What == Kind::Upper) && At.z > 10.0f)
			{
				bWarm = bWarm && Of.Colour.x <= Paint.x * 1.30f + 0.002f && Of.Colour.y <= Paint.y * 1.30f + 0.002f && Of.Colour.z <= Paint.z * 1.30f + 0.002f;
			}
			const double Share = Light(Of.Colour) / Light(Paint);
			Sum += Share;
			Lightest = std::max(Lightest, Share);
			Darkest = std::min(Darkest, Share);
		}
		const double Mean = Sum / Points;
		std::printf("  %s: %.2f of its paint's light in the mean, %.2f to %.2f\n", Name.c_str(), Mean, Darkest, Lightest);
		Check(bHeld, "every number holds within what steel can be", Name);
		Check(bWarm, "rust never lights her up", Name);
		if (What != Kind::Boot && What != Kind::Antifoul)
		{
			Check(Mean > 0.66 && Mean < 0.99, "worn and darker, not black", Name + ", " + std::to_string(Mean));
		}
	}

	std::printf("From afar\n");
	for (const Kind What : { Kind::Hull, Kind::Upper, Kind::Deck, Kind::Planks, Kind::Flight })
	{
		// (what is finer than a point of the picture is drawn as its mean: a point's colour moves little as the ship slides by a
		// part of one, or the picture would crawl with sparks)
		const float3 Paint = Paints[static_cast<size_t>(What) - 1];
		const float3 Face = What == Kind::Deck || What == Kind::Planks || What == Kind::Flight ? Skyward : Side;
		std::string Said;
		bool bCalm = true;
		for (const float Pixel : { 0.05f, 0.3f, 1.0f, 3.0f })
		{
			double Moves = 0.0;
			constexpr int Points = 20000;
			for (int P = 0; P < Points; ++P)
			{
				const float3 At(Spread(P, 0.6180340f, 200.0f) - 100.0f, Spread(P, 0.7548777f, 24.0f) - 12.0f, Spread(P, 0.5698403f, 12.0f) + 0.5f);
				const float A = Light(Lay(At, Face, Paint, What, Pixel, 2.1f, 1.0f).Colour), B = Light(Lay(At + float3(0.5f * Pixel, 0.0f, 0.0f), Face, Paint, What, Pixel, 2.1f, 1.0f).Colour);
				Moves += std::fabs(A - B) / Light(Paint);
			}
			Moves /= Points;
			bCalm = bCalm && Moves < 0.06;
			Said += " " + std::to_string(Moves).substr(0, 5);
		}
		std::printf("  kind %d: half a point aside moves its light by%s of its paint's (points of 0.05, 0.3, 1 and 3 m)\n", static_cast<int>(What), Said.c_str());
		Check(bCalm, "half a point aside changes little", Said);
	}

	std::printf("What a hit leaves on her\n");
	{
		using namespace ShipScarCore;
		// (Packed's number, taken apart as the ink takes it)
		bool bBack = true;
		for (int Piece = 0; Piece <= Pieces; Piece += 7)
		{
			for (float Hole = 0.0f; Hole <= HoleMost; Hole += 0.4f)
			{
				for (float Soot = 0.0f; Soot <= SootMost; Soot += 1.7f)
				{
					const float W = Packed(Piece, Hole, Soot), Whose = std::floor(W / 64.0f), Sizes = W - 64.0f * Whose;
					bBack = bBack && Whose == static_cast<float>(Piece) && std::fabs(HoleStep * std::floor(Sizes) - Hole) <= 0.5f * HoleStep + 1e-4f && std::fabs(32.0f * (Sizes - std::floor(Sizes)) - Soot) < 0.04f;
				}
			}
		}
		Check(bBack, "a scar's piece, hole and soot come back out of its one number");
		Check(Packed(0, BurntOut, 12.0f) == 63.375f && Packed(0, 99.0f, 12.0f) == 62.375f, "a mark of a ship burnt out is no hole, and no hole however big is taken for one");
		Check(Packed(9000, 99.0f, 99.0f) < 64.0f * (Pieces + 1) && Packed(-3, -1.0f, -1.0f) == 0.0f && Four().W < 0.0f, "sizes past the last are held, and no scar is under nought");

		const Size Bomb = BurstOf("bomb500", false, 0.5), Heavy = BurstOf("how150", false, 0.5), Light = BurstOf("how105", false, 0.5), Held = BurstOf("bomb500", true, 0.5);
		Check(Bomb.Hole > Heavy.Hole && Heavy.Hole > Light.Hole && Bomb.Soot > Heavy.Soot && Heavy.Soot > Light.Soot && BurstOf("light", false, 0.5).Hole == 0.0f, "a bigger burst tears a bigger hole, sparks none");
		Check(Held.Hole == 0.0f && Held.Soot > 1.0f, "armour that held is blackened, not opened");
		Check(EntryOf(Heavy).Hole < Heavy.Hole && TorpedoOf(0.0).Hole > Bomb.Hole && FireOf(6.0).Hole == 0.0f && FireOf(6.0).Soot > FireOf(3.0).Soot && RoundOf(Bomb).Hole == 0.0f, "a shell's way in, a torpedo's hole, a fire's soot");
		bool bHigh = true;
		for (double Deck = 1.0; Deck < 20.0; Deck += 0.5)
		{
			for (double Chance = 0.0; Chance <= 1.0; Chance += 0.25)
			{
				bHigh = bHigh && EntryHigh(Deck, Chance) >= 1.4 && EntryHigh(Deck, Chance) <= std::max(1.4, Deck - 1.2) + 1e-9;
			}
		}
		Check(bHigh, "a shell goes in over the water and under her deck");

		Scars Hers;
		Check(!Hers.Stir(0.0) && Hers.Num() == 0 && Hers.Of(0).W < 0.0f, "a ship not hit yet has none, and nothing to hand on");
		Hers.Take(10.0f, 2.0f, 8.0f, 0, Heavy, 1.0);
		Check(Hers.Stir(1.0) && !Hers.Stir(1.0) && !Hers.Stir(500.0) && Hers.Num() == 1 && Hers.Of(0).X == 10.0f && Hers.Of(0).W == Packed(0, Heavy.Hole, Heavy.Soot), "a hit is handed on once");
		Hers.Take(10.4f, 2.0f, 8.0f, 0, Heavy, 2.0);
		const float Two = Hers.Stir(2.0) ? HoleStep * std::floor(Hers.Of(0).W) : 0.0f;
		Check(Hers.Num() == 1 && Two > Heavy.Hole + 0.2f && Two < 2.0f * Heavy.Hole, "one on top of another makes one bigger hole", std::to_string(Two));
		Hers.Take(10.4f, 2.0f, 8.0f, 1, Heavy, 3.0);
		Check(Hers.Num() == 2, "but not with one on another piece of her");
		const float Never = std::numeric_limits<float>::quiet_NaN();
		Hers.Take(Never, 0.0f, 0.0f, 0, Heavy, 3.0);
		Hers.Take(0.0f, 0.0f, 0.0f, 0, Size(), 3.0);
		Check(Hers.Num() == 2, "a place that is none, or a mark of no size, is not taken");

		Scars Fire;
		Fire.Take(0.0f, 0.0f, 9.0f, 0, FireOf(6.0), 100.0, FireSpreads);
		auto Reach = [&Fire](double Now) { Fire.Stir(Now); const float W = Fire.Of(0).W; return 32.0f * (W - std::floor(W)); };
		const float At0 = Reach(100.0), At1 = Reach(120.0), At2 = Reach(145.0), At3 = Reach(1000.0);
		Check(At0 < 0.1f && At1 > 2.0f && At2 > At1 + 1.0f && At3 > At2 + 1.0f && std::fabs(At3 - FireOf(6.0).Soot) < 0.05f, "a fire blackens her as it burns", std::to_string(At1) + " " + std::to_string(At2) + " " + std::to_string(At3));
		int Handed = 0;
		Scars Burns;
		Burns.Take(0.0f, 0.0f, 9.0f, 0, FireOf(8.0), 0.0, FireSpreads);
		for (int Frame = 0; Frame < 60 * 600; ++Frame)
		{
			Handed += Burns.Stir(Frame / 60.0) ? 1 : 0;
		}
		Check(Handed > 20 && Handed < 140, "and hands its new reach on now and then, not every frame", std::to_string(Handed) + " times in ten minutes");
		Fire.Take(0.0f, 0.0f, 9.0f, 0, FireOf(3.0), 1000.0, FireSpreads);
		Check(Reach(1000.0) >= At3 - 0.05f && Reach(5000.0) > At3, "a second fire on the same place never wipes the first's soot");

		Scars Many;
		for (int K = 0; K < 40; ++K)
		{
			Many.Take(static_cast<float>(12 * K), 0.0f, 8.0f, 0, K == 3 ? TorpedoOf(1.0) : K < 20 ? Light : Heavy, K);
		}
		Many.Stir(40.0);
		bool bTorpedo = false, bLight = false;
		for (int K = 0; K < Many.Num(); ++K)
		{
			bTorpedo = bTorpedo || Many.Of(K).X == 36.0f;
			bLight = bLight || HoleStep * std::floor(Many.Of(K).W) < 0.9f;
		}
		Check(Many.Num() == Most && Many.Of(Most).W < 0.0f && bTorpedo && !bLight, "with no room left the biggest stay");

		Scars Whole;
		Whole.Take(0.0f, 0.0f, 9.0f, 0, Heavy, 0.0);
		Whole.Take(0.0f, 0.0f, 9.0f, 0, BurntOf(20.0), 0.0);
		Whole.Take(1.0f, 0.0f, 9.0f, 0, BurntOf(20.0), 0.0);
		Whole.Stir(0.0);
		Check(Whole.Num() == 2 && Whole.Of(0).W == Packed(0, Heavy.Hole, Heavy.Soot) && std::floor(Whole.Of(1).W) == 63.0f, "a hole stays a hole in what is burnt out about it, and what is burnt out stays so");

		const float Low[3] = { -5.0f, -4.0f, 9.0f }, High[3] = { 9.0f, 4.0f, 12.0f };
		Check(OnHouse(0.0f, 0.0f, 12.1f, Low, High) && !OnHouse(0.0f, 0.0f, 13.0f, Low, High) && !OnHouse(0.0f, 6.0f, 11.0f, Low, High) && HouseOf(0) == 1 && HouseOf(3) == 7, "one on a turret's roof is the turret's");
	}

	std::printf("What the ink makes of that\n");
	{
		using namespace ShipScarCore;
		const Four Hole{ 0.0f, 10.0f, 6.0f, Packed(0, 1.5f, 6.0f) }, Burn{ 40.0f, 0.0f, 9.0f, Packed(0, 0.0f, 9.0f) };
		for (size_t K = 0; K < 8; ++K)
		{
			const Kind What = All[K];
			const std::string Name = "kind " + std::to_string(static_cast<int>(What));
			const bool bLying = What == Kind::Deck || What == Kind::Planks || What == Kind::Flight;
			const float3 Paint = Paints[K], Face = bLying ? Skyward : Side;
			bool bPlain = true, bHeld = true, bDark = true, bOther = true;
			double In = 0.0, Round = 0.0, Away = 0.0;
			int Ins = 0, Rounds = 0, Aways = 0;
			for (int P = 0; P < 20000; ++P)
			{
				const float A = Spread(P, 0.6180340f, 40.0f) - 20.0f, B = Spread(P, 0.7548777f, 40.0f) - 20.0f, Pixel = P % 3 == 0 ? 0.02f : P % 3 == 1 ? 0.2f : 2.0f;
				const float3 Off = bLying ? float3(A, B, 0.0f) : float3(A, 0.0f, B);
				const float3 At = float3(Hole.X, Hole.Y, Hole.Z) + Off;
				bPlain = bPlain && Same(Hit(At, Face, Paint, What, Pixel, {}).Colour, Paint) && Same(Hit(At, Face, Paint, What, Pixel, { Four() }).Finish, float3(0.55f, 0.4f, 0.0f));
				bOther = bOther && Same(Hit(At, Face, Paint, What, Pixel, { Hole }, 1.0f).Colour, Paint);
				float3 Met;
				const Laid Of = Hit(At, Face, Paint, What, Pixel, { Hole }, 0.0f, &Met);
				bHeld = bHeld && Within(Of.Colour, 0.0f, 0.75f) && Of.Finish.x >= 0.3f && Of.Finish.x <= 0.95f && Of.Finish.y >= 0.0f && Of.Finish.y <= 0.45f && Met.x >= 0.0f && Met.x <= 1.0f && Met.y >= 0.0f && Met.y <= 1.0f;
				const double Share = Light(Of.Colour) / Light(Paint);
				const float Far = length(Off);
				if (Far < 0.8f) { In += Share; ++Ins; bDark = bDark && (Pixel > 1.0f || Light(Of.Colour) < 0.03f); }
				else if (Far > 2.3f && Far < 4.0f) { Round += Share; ++Rounds; }
				else if (Far > 15.0f) { Away += Share; ++Aways; }
			}
			Check(bPlain, "with no scar her paint is as it was", Name);
			Check(bOther, "nor is it changed by another piece's", Name);
			Check(bHeld, "every number holds within what burnt steel can be", Name);
			Check(bDark && In / Ins < 0.45, "the hole is dark", Name + ", " + std::to_string(In / Ins));
			Check(Round / Rounds < (What == Kind::Boot ? 1.6 : 0.8) && Round / Rounds > In / Ins * 0.5, "what is round it is sooted", Name + ", " + std::to_string(Round / Rounds));
			Check(std::fabs(Away / Aways - 1.0) < 0.002, "and what is far from it is not", Name + ", " + std::to_string(Away / Aways));
			// (a point of the picture's own size aside changes little: no sparks crawl on a hit ship from afar)
			std::string Said;
			bool bCalm = true;
			for (const float Pixel : { 0.05f, 0.3f, 1.0f, 3.0f })
			{
				double Moves = 0.0;
				for (int P = 0; P < 8000; ++P)
				{
					const float A = Spread(P, 0.6180340f, 24.0f) - 12.0f, B = Spread(P, 0.7548777f, 24.0f) - 12.0f;
					const float3 At = float3(Burn.X, Burn.Y, Burn.Z) + (bLying ? float3(A, B, 0.0f) : float3(A, 0.0f, B));
					const std::vector<Four> Both = { Burn, Four{ 40.0f, 0.0f, 9.0f, Packed(0, 1.5f, 6.0f) } };
					Moves += std::fabs(Light(Hit(At, Face, Paint, What, Pixel, Both).Colour) - Light(Hit(At + float3(0.5f * std::min(Pixel, 1.0f), 0.0f, 0.0f), Face, Paint, What, Pixel, Both).Colour)) / Light(Paint);
				}
				Moves /= 8000.0;
				bCalm = bCalm && Moves < 0.10;
				Said += " " + std::to_string(Moves).substr(0, 5);
			}
			std::printf("  %s: %.2f of its paint's light in the hole, %.2f round it; half a point aside moves it by%s\n", Name.c_str(), In / Ins, Round / Rounds, Said.c_str());
			Check(bCalm, "half a point aside changes little", Name + "," + Said);
		}
	}

	std::printf("A flight deck burnt out\n");
	{
		// (a carrier lost to fire, as the air battle marks her: nine marks along 185 m of a deck 31 m wide. Lighter ones left her
		// spotted)
		using namespace ShipScarCore;
		std::vector<Four> Marks, Lighter;
		for (int K = 0; K < 9; ++K)
		{
			const float X = -120.0f + 185.0f * (static_cast<float>(K) + 0.5f) / 9.0f, Y = K % 2 ? 4.7f : -4.7f;
			Marks.push_back({ X, Y, 20.0f, Packed(0, BurntOut, 29.7f) });
			Lighter.push_back({ X, Y, 20.0f, Packed(0, 0.0f, 29.7f) });
		}
		size_t Which = 0;
		while (All[Which] != Kind::Flight) ++Which;
		const float3 Paint = Paints[Which];
		int Pale = 0, PaleWas = 0, Beyond = 0;
		const int Points = 40000;
		for (int P = 0; P < Points; ++P)
		{
			const float X = Spread(P, 0.6180340f, 175.0f) - 115.0f, Y = Spread(P, 0.7548777f, 26.0f) - 13.0f;
			Pale += Light(Hit(float3(X, Y, 20.0f), Skyward, Paint, Kind::Flight, 0.3f, Marks).Colour) > 0.2f * Light(Paint) ? 1 : 0;
			PaleWas += Light(Hit(float3(X, Y, 20.0f), Skyward, Paint, Kind::Flight, 0.3f, Lighter).Colour) > 0.2f * Light(Paint) ? 1 : 0;
			Beyond += Same(Hit(float3(X + 230.0f, Y, 20.0f), Skyward, Paint, Kind::Flight, 0.3f, Marks).Colour, Paint) ? 1 : 0;
		}
		const std::string Said = std::to_string(100.0 * Pale / Points) + "% of it, " + std::to_string(100.0 * PaleWas / Points) + "% with soot alone";
		std::printf("  paint still seen on %s\n", Said.c_str());
		Check(Pale < Points / 12 && PaleWas > 3 * Pale, "hardly any of its paint is left to be seen", Said);
		Check(Beyond == Points, "her deck beyond the fire is as it was");
	}

	std::printf("On every ship's own plating\n");
	{
		// (a hole is where a ball about its middle meets her plating: at her side it has to, wherever along her a shell goes in)
		int Ships = 0, Asked = 0, Open = 0;
		std::string Shut;
		for (const std::filesystem::directory_entry& Each : std::filesystem::directory_iterator(Folder))
		{
			if (Each.path().extension() != ".json") continue;
			ShipFile Ship;
			const std::string Name = Each.path().stem().string();
			// (a boat's plating ends under the height asked here)
			if (Name.rfind("Submarine", 0) == 0 || !Ship.Read(Folder, Name, ShipFineCore::Form::Mid)) continue;
			++Ships;
			const ShipFineCore::Mesh& Mesh = Ship.Mesh;
			const ShipDecks::Grid Decks = ShipDecks::Of(Mesh.At.data(), Mesh.Points, Mesh.Index.data(), Mesh.Index.size());
			const double Long = Mesh.Most[0] - Mesh.Least[0];
			const float Ball = ShipScarCore::HoleStep * std::floor(ShipScarCore::EntryOf(ShipScarCore::BurstOf("how150", false, 0.0)).Hole / ShipScarCore::HoleStep);
			int Bad = 0;
			for (const double Share : { -0.40, -0.25, -0.1, 0.0, 0.1, 0.25, 0.40 })
			{
				for (const double Hand : { -1.0, 1.0 })
				{
					ShipDecks::Place Found;
					if (!ShipDecks::Plating(Decks, Share * Long, 2.5, Hand, Found)) continue;
					const float3 Middle(static_cast<float>(Found.X), static_cast<float>(Found.Y - ShipScarCore::SideIn * Hand), static_cast<float>(Found.Z));
					float Near = 100.0f;
					for (size_t K = 0; K + 2 < Mesh.Index.size() && Near > 0.5f * Ball; K += 3)
					{
						const float* A = &Mesh.At[Mesh.Index[K] * 3];
						const float* B = &Mesh.At[Mesh.Index[K + 1] * 3];
						const float* C = &Mesh.At[Mesh.Index[K + 2] * 3];
						if (std::min({ A[0], B[0], C[0] }) > Middle.x + 1.0f || std::max({ A[0], B[0], C[0] }) < Middle.x - 1.0f || std::min({ A[2], B[2], C[2] }) > Middle.z + 1.0f || std::max({ A[2], B[2], C[2] }) < Middle.z - 1.0f) continue;
						Near = std::min(Near, Off(Middle, float3(A[0], A[1], A[2]), float3(B[0], B[1], B[2]), float3(C[0], C[1], C[2])));
					}
					++Asked;
					Open += Near < 0.8f * Ball ? 1 : 0;
					Bad += Near < 0.8f * Ball ? 0 : 1;
				}
			}
			Shut += Bad > 0 ? " " + Name + " " + std::to_string(Bad) : "";
		}
		std::printf("  %d ships, %d of %d places at their sides open under a 6-inch shell%s%s\n", Ships, Open, Asked, Shut.empty() ? "" : "; not:", Shut.c_str());
		Check(Ships >= 36 && Asked > 400 && Open == Asked, "a shell opens her side wherever it goes in", Shut);
	}

	std::printf("The game's own lines\n");
	{
		const std::string Sea = ShipFile::Text(Source + "/Battle/SeaBattle.cpp"), Stage = ShipFile::Text(Source + "/Battle/AirStage.cpp"), Mesh = ShipFile::Text(Source + "/Battle/ShipFineMesh.cpp"),
			Rows = ShipFile::Text(Source + "/Release2Ship.cpp"), Air = ShipFile::Text(Source + "/Battle/AirBattle.cpp"), Switches = ShipFile::Text(Source + "/Battle/SeaLookSwitches.h");
		auto Has = [](const std::string& In, const char* What) { return In.find(What) != std::string::npos; };
		Check(Has(Sea, "bShipGrit = SeaLookSwitches::TakeOnOffWhere(SeaLook, \"TheaterSeaShipGrit=\", bFineShips, &bRefused);") && Has(Switches, "{ \"TheaterSeaShipGrit=\", \"0\", \"with FineShips\","),
			"the sea battle takes its switch only with the finer ships");
		Check(Has(Sea, "Stage->SetFineShips(true, NearMost, !ShotFolder.IsEmpty() && !bMonthScene, bShipGrit, bShipScars, bShipPlates);") && Has(Air, "Stage->SetFineShips(true, 2, !ShotFolder.IsEmpty(), false, true, bPlates);"), "and hands it to its stage; the air scene has the scars but never the wear");
		Check(Has(Stage, "if (bOn && (bWorn || bScarred || bPlated || bSeaLitSteel))") && Has(Stage, "/Game/Campaign/Materials/M_ShipSteel.M_ShipSteel") && Has(Stage, "\tif (!WornInk)\n\t{\n\t\treturn SteelInk;\n\t}"), "without its material the ships keep their plain steel");
		Check(Has(Stage, "FineShips = MakeShared<FShipFineStore>(UnitsPerMetre, ShipPaint, Frost, WornInk != nullptr, SeaLitSteel());") && Has(Mesh, "bMarks ? ShipFineParts::MarkOf(Mesh, *Head, K, Group, Pivots[Group].Z) : ShipGritCore::Mark()"),
			"and their points carry nothing");
		Check(Has(Rows, "TEXT(\"shipgrit\"), EKind::Launch,") && Has(Rows, "TEXT(\"-TheaterSeaShipGrit=1\"),"), "its row is on the release 2 list");
		const std::string Looks = ShipFile::Text(Source + "/Battle/ShipLooks.cpp"), LooksHead = ShipFile::Text(Source + "/Battle/ShipLooks.h");
		Check(Has(Sea, "bShipScars = SeaLookSwitches::TakeOnOffWhere(SeaLook, \"TheaterSeaShipScars=\", bFineShips, &bRefused);") && Has(Switches, "{ \"TheaterSeaShipScars=\", \"0\", \"with FineShips\",")
			&& Has(Rows, "TEXT(\"shipscars\"), EKind::Launch,") && Has(Rows, "TEXT(\"-TheaterSeaShipScars=1\"),"), "the scars have a switch and a row of their own");
		Check(Has(LooksHead, "bool bMarks = false;") && Has(Looks, "if (!bMarks || !Lie.Decks)\n\t{\n\t\treturn;\n\t}") && Has(Stage, "Looks.KeepMarks(ScarredSteel());") && Has(Stage, "if (ScarredSteel() || bGunsOut)\n\t{\n\t\tLayScars(Now);\n\t}") && Has(Stage, "if (!ScarredSteel())"),
			"without them no mark is kept and none is laid (the guns that are out go through the same queue)");
		Check(Has(Stage, "!bWornSteel ? 0.0f :"), "and a ship that is scarred and not worn keeps her clean paint");
	}

	std::printf("%d checks passed, %d failed\n", Passed, Failed);
	return Failed == 0 ? 0 : 1;
}
