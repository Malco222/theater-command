// The air battle's clouds painted once and drawn only where there are puffs (tc.Speed.AirSkyOnce and tc.Speed.AirSkyTrim,
// Battle/AirBattleSkyLean.cpp): the cloud test of what the two switches lean on, with the game's own AirSky and the text
// the graphics chip runs (Battle/AirSkyChip.inl, in C++ by Tools/air_show/air_sky_chip.h). No engine.
//
//  1. The mesh. Made in pieces it holds the same triangles in the same order as the one mesh LaySky makes; one face is
//     every other triangle of it, and the one left out each time is the same three points wound the other way.
//  2. Two coats and one. A dot painted twice running at strength s, in the half floats the picture is kept in, against
//     once at 1 - (1 - s)^2: through 1 to 400 puffs over each other (an eye inside an overcast), thin and thick.
//  3. The pieces left out. Flown through each recorded raid's sky as the game lays it (plain, with the real-looking
//     sheet, with the deck's hills, with a break over the target), eyes under, over and INSIDE its clouds, the table laid
//     again by one chip from eye to eye as a battle does: no slot past the puffs laid is drawn by the chip, whatever an
//     earlier, fuller lay left in the table, so a piece not drawn held nothing.
//  4. The lens. From those eyes, and from the edge of the table's slack, looking every way from straight down to
//     straight up through four lenses: AnySeen never says no to a picture a drawn puff stands in.
// Usage: air_sky_lean_test recording.json [...]

#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"
#include "air_sky_chip.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using AirSky::Vec;

	int Failed = 0, Checked = 0;
	void Check(bool bOk, const std::string& What)
	{
		++Checked;
		if (!bOk)
		{
			++Failed;
			std::printf("  WRONG  %s\n", What.c_str());
		}
	}

	/** One point as the chip works it out, read from the table by the point's own texture coordinates, as M_CloudTurned's
	 * glue reads it (Tools/air_show/air_sky_chip_test.cpp's reader). */
	struct ChipReader
	{
		const AirSky::Chip& Ch;
		std::vector<float> Ring, Slot;
		explicit ChipReader(const AirSky::Chip& In) : Ch(In) { Ch.PointPlaces(Ring, Slot); }
		AirSkyChipCpp::FSkyChipOut At(int SlotIndex, int Point, const Vec& Seen) const
		{
			using AirSkyChipCpp::float3;
			using AirSkyChipCpp::float4;
			const std::vector<float>& T = Ch.Table();
			const size_t P = static_cast<size_t>(SlotIndex) * Ch.PerPuff() + static_cast<size_t>(Point);
			const int Col = static_cast<int>(std::floor(Slot[P * 2] + 0.5f)), Row = static_cast<int>(std::floor(Slot[P * 2 + 1] + 0.5f));
			const int K = static_cast<int>(std::floor(Ring[P * 2] + 0.5f)), RingIndex = static_cast<int>(std::floor(Ring[P * 2 + 1] + 0.5f));
			auto Texel = [&T](int R, int C)
			{
				const float* A = &T[(static_cast<size_t>(R) * AirSky::Chip::Wide + static_cast<size_t>(C)) * 4];
				return float4(A[0], A[1], A[2], A[3]);
			};
			AirSkyChipCpp::FSkyChip Chip;
			Chip.Pad = 0.0f;
			return Chip.Vertex(Texel(0, 0), Texel(0, 1), Texel(0, 2), Texel(0, 3), Texel(0, 4), Texel(Row, Col), Texel(Row, Col + 1), Texel(Row, Col + 2), Texel(Row, Col + 3),
				Texel(Row, Col + 4), Texel(Row, Col + 5), Texel(Row, Col + 6), Texel(Row, Col + 7),
				float3(static_cast<float>(Seen.X), static_cast<float>(Seen.Y), static_cast<float>(Seen.Z)), Col / AirSky::Chip::TexelsPerPuff + (Row - 1) * AirSky::Chip::PuffsPerRow, K,
				RingIndex);
		}
		/** Whether the chip draws a slot's puff at all (a puff left out is every point at its middle, no place on the sheet). */
		bool Drawn(int SlotIndex, const Vec& Seen) const
		{
			const AirSkyChipCpp::FSkyChipOut O = At(SlotIndex, 0, Seen);
			return O.Sheet.x != 0.0f || O.Sheet.y != 0.0f;
		}
	};

	// ---- 1. the mesh --------------------------------------------------------------------------------------------------
	void TheMesh()
	{
		const AirSky::Chip Ch;
		const std::vector<int> Whole = Ch.Triangles();
		const int Per = Ch.PerPuff();
		std::vector<int> Pieced, PiecedOne;
		int Slots = 0;
		for (int Piece = 0; Piece < Ch.Pieces(); ++Piece)
		{
			const int First = Slots * Per;
			for (const int Index : Ch.PieceTriangles(Piece, false)) Pieced.push_back(First + Index);
			for (const int Index : Ch.PieceTriangles(Piece, true)) PiecedOne.push_back(First + Index);
			Slots += Ch.SlotsIn(Piece);
		}
		const std::vector<int> One = AirSky::Painter(Ch.Sides()).Triangles(Ch.Room(), true);
		Check(Slots == Ch.Room(), "the pieces' slots add up to the room");
		Check(Pieced == Whole, "the mesh in pieces holds the whole mesh's triangles, in its order");
		Check(PiecedOne == One, "one face in pieces is one face whole, in its order");
		Check(One.size() * 2 == Whole.size(), "one face is half the triangles");
		bool bEveryOther = Whole.size() % 6 == 0, bTurned = bEveryOther;
		for (size_t T = 0; bEveryOther && T + 5 < Whole.size(); T += 6)
		{
			// (a pair: the face kept, then the same three points wound the other way)
			bEveryOther = bEveryOther && Whole[T] == One[T / 2] && Whole[T + 1] == One[T / 2 + 1] && Whole[T + 2] == One[T / 2 + 2];
			bTurned = bTurned && Whole[T + 3] == Whole[T] && Whole[T + 4] == Whole[T + 2] && Whole[T + 5] == Whole[T + 1];
		}
		Check(bEveryOther, "one face is the first triangle of every pair of the whole mesh");
		Check(bTurned, "the triangle left out of each pair is the kept one's three points, wound the other way");
		std::printf("1. the mesh: %d puffs' room, %zu triangles whole, %zu one face; %d pieces of %d slots\n", Ch.Room(), Whole.size() / 3, One.size() / 3, Ch.Pieces(), AirSky::Chip::PieceSlots);
	}

	// ---- 2. two coats and one -----------------------------------------------------------------------------------------
	/** A float as the picture keeps it: rounded to the nearest half float (ties to even), and back. */
	float Half(float V)
	{
		if (!(V > 0.0f)) return 0.0f;
		if (V >= 65504.0f) return 65504.0f;
		int Exp = 0;
		const float Mant = std::frexp(V, &Exp); // (V = Mant 2^Exp, Mant in [0.5, 1))
		// (a half float has 11 bits of mantissa counting the leading one, down to 2^-24 in all)
		const int Bits = std::max(std::min(11, Exp + 24), 0);
		if (Bits <= 0) return 0.0f;
		const double Scaled = std::ldexp(static_cast<double>(Mant), Bits);
		return static_cast<float>(std::ldexp(std::nearbyint(Scaled), Exp - Bits));
	}

	void TheCoats()
	{
		std::mt19937 Dice(3);
		std::uniform_real_distribution<float> Roll(0.0f, 1.0f);
		// (as the picture is shown: the engine's tone curve is close to v / (1 + v) under a 2.2 gamma for this purpose)
		auto Shown = [](float V) { return 255.0 * std::pow(std::clamp(static_cast<double>(V) / (1.0 + V), 0.0, 1.0), 1.0 / 2.2); };
		const int Stacks[5] = { 1, 10, 40, 150, 400 };
		const char* const Kinds[3] = { "thin and thick mixed", "thin haze (s under 0.1)", "thick heart (s over 0.8)" };
		double Worst = 0.0;
		for (int Kind = 0; Kind < 3; ++Kind)
		{
			std::string Line;
			for (const int Layers : Stacks)
			{
				double Most = 0.0;
				for (int Dot = 0; Dot < 60000; ++Dot)
				{
					float Twice = Half(2.0f * Roll(Dice)), Once = Twice;
					for (int K = 0; K < Layers; ++K)
					{
						const float R = Roll(Dice);
						const float S = Kind == 0 ? R * R : Kind == 1 ? 0.1f * R : 0.8f + 0.2f * R, C = 2.0f * Roll(Dice);
						for (int Coat = 0; Coat < 2; ++Coat) Twice = Half(C * S + Twice * (1.0f - S));
						const float O = S * (1.0f + (1.0f - S)); // (as M_CloudTurned works it out with "Twice" 0: coat (1 + (1 - coat)))
						Once = Half(C * O + Once * (1.0f - O));
					}
					Most = std::max(Most, std::fabs(Shown(Twice) - Shown(Once)));
				}
				char Text[64];
				std::snprintf(Text, sizeof(Text), " %d: %.3f", Layers, Most);
				Line += Text;
				Worst = std::max(Worst, Most);
			}
			std::printf("2. two coats against one, worst difference of 255 as shown, by puffs over each other, %s:%s\n", Kinds[Kind], Line.c_str());
		}
		Check(Worst < 0.5, "two coats and one differ by less than half a step of 255 as shown, through 1 to 400 puffs");
	}

	// ---- 3 and 4. the skies -------------------------------------------------------------------------------------------
	struct Sky
	{
		std::string Name;
		AirSky::Field F;
		Vec Sun, Drift;
		double TX = 0.0, TY = 0.0;
	};

	struct Tally
	{
		int Eyes = 0, Lays = 0, LeastLaid = 1 << 30, MostLaid = 0, LeastPieces = 1 << 30, MostPieces = 0, Inside = 0;
		long PastLaid = 0, PastDrawn = 0, Views = 0, No = 0, Wrong = 0;
	};

	/** Looking every way through four lenses: a view AnySeen says no to must have every drawn puff wholly past one side of the
	 * picture, or behind the lens (air_sky_chip_test's LookRound, with steeper looks and the air battle's lenses). */
	void LookRound(const AirSky::Chip& Ch, const Vec& Eye, const Vec& Drift, Tally& Out)
	{
		const ChipReader Read(Ch);
		const Vec Seen = Eye - Drift;
		std::vector<std::vector<Vec>> Puffs;
		for (int S = 0; S < Ch.Laid(); ++S)
		{
			if (!Read.Drawn(S, Seen)) continue;
			std::vector<Vec> Points;
			for (int P = 0; P < Ch.PerPuff(); ++P)
			{
				const AirSkyChipCpp::FSkyChipOut O = Read.At(S, P, Seen);
				Points.push_back(Vec(O.At.x, O.At.y, O.At.z) - Seen);
			}
			Puffs.push_back(Points);
		}
		// (half the picture up and across, as tangents: the overview's wide lens on a 16:10 screen, a 16:9 one, the close
		// view's, and a long lens)
		const double Lenses[4][2] = { { 0.625, 1.0 }, { 0.461, 0.82 }, { 0.268, 0.44 }, { 0.055, 0.0875 } };
		for (const auto& One : Lenses)
		{
			for (int Tilt = -85; Tilt <= 85; Tilt += 10)
			{
				for (int Way = 0; Way < 8; ++Way)
				{
					const double T = Tilt * 0.0174532925, A = Way * 0.785398163 + 0.1;
					const Vec Ahead(std::cos(T) * std::cos(A), std::cos(T) * std::sin(A), std::sin(T)), Across(-std::sin(A), std::cos(A), 0.0);
					const Vec Up(-std::sin(T) * std::cos(A), -std::sin(T) * std::sin(A), std::cos(T));
					++Out.Views;
					if (Ch.AnySeen(Eye, Drift, Ahead, Across, Up, One[1], One[0])) continue;
					++Out.No;
					bool bAny = false;
					for (size_t I = 0; I < Puffs.size() && !bAny; ++I)
					{
						bool bBehind = true, bLeft = true, bRight = true, bOver = true, bUnder = true;
						for (const Vec& P : Puffs[I])
						{
							const double X = P.Dot(Ahead), Y = P.Dot(Across), Z = P.Dot(Up);
							bBehind = bBehind && X <= 0.0;
							bRight = bRight && Y > One[1] * X;
							bLeft = bLeft && -Y > One[1] * X;
							bOver = bOver && Z > One[0] * X;
							bUnder = bUnder && -Z > One[0] * X;
						}
						bAny = !(bBehind || bLeft || bRight || bOver || bUnder);
					}
					Out.Wrong += bAny ? 1 : 0;
				}
			}
		}
	}

	Tally Fly(const Sky& C)
	{
		Tally Out;
		const AirSky::Rgb Light(1.0f, 1.0f, 1.0f);
		// The eyes: the raid's opening one; a climb from the ground through the clouds to well over them beside the
		// target; and the middles of puffs all through the field, a third of a radius off, so inside them.
		std::vector<Vec> Eyes = { Vec(C.TX, C.TY - 6000.0, 5000.0) };
		for (double Z = 150.0; Z <= 9000.0; Z += Z < C.F.Top + 400.0 ? 350.0 : 1500.0) Eyes.push_back(Vec(C.TX + 2500.0 + 0.4 * Z, C.TY - 1800.0, Z));
		const size_t Step = std::max<size_t>(1, C.F.Puffs.size() / 14);
		const size_t FirstInside = Eyes.size();
		for (size_t I = Step / 2; I < C.F.Puffs.size(); I += Step)
		{
			const AirSky::Puff& P = C.F.Puffs[I];
			Eyes.push_back(P.At + Vec(0.3, -0.2, 0.1) * P.R + C.Drift);
		}
		// (and far out over open country, where few puffs are in reach: a fuller lay's rows stay in the table behind it)
		Eyes.push_back(Vec(C.TX + 60000.0, C.TY + 45000.0, 300.0));
		Eyes.push_back(Vec(C.TX, C.TY, 2500.0));
		AirSky::Chip Ch; // (one chip from eye to eye, as a battle's: what an earlier lay left in the table stays there)
		for (size_t E = 0; E < Eyes.size(); ++E)
		{
			const Vec& Eye = Eyes[E];
			Ch.Lay(C.F, Eye, C.Drift, C.Sun, Light);
			++Out.Eyes;
			++Out.Lays;
			Out.Inside += E >= FirstInside && E < FirstInside + (C.F.Puffs.size() + Step - 1 - Step / 2) / Step ? 1 : 0;
			Out.LeastLaid = std::min(Out.LeastLaid, Ch.Laid());
			Out.MostLaid = std::max(Out.MostLaid, Ch.Laid());
			Out.LeastPieces = std::min(Out.LeastPieces, Ch.PiecesLaid());
			Out.MostPieces = std::max(Out.MostPieces, Ch.PiecesLaid());
			Check(Ch.PiecesLaid() * AirSky::Chip::PieceSlots >= Ch.Laid() && (Ch.PiecesLaid() - 1) * AirSky::Chip::PieceSlots < std::max(1, Ch.Laid()) && Ch.PiecesLaid() <= Ch.Pieces(),
				C.Name + ": the pieces laid are just those the puffs laid reach into");
			// (every slot past the puffs laid, to the room's end, from where it was laid and from the table's margin's edge)
			const ChipReader Read(Ch);
			const Vec Moved = Eye + Vec(0.6, -0.7, 0.2).Unit() * (0.95 * AirSky::Chip::Margin);
			for (int S = Ch.Laid(); S < Ch.Room(); ++S)
			{
				++Out.PastLaid;
				Out.PastDrawn += Read.Drawn(S, Eye - C.Drift) || Read.Drawn(S, Moved - C.Drift) ? 1 : 0;
			}
			LookRound(Ch, Eye, C.Drift, Out);
			LookRound(Ch, Eye + Vec(0.6, -0.7, 0.2).Unit() * (0.95 * Ch.Slack()), C.Drift, Out);
		}
		Check(Out.PastDrawn == 0, C.Name + ": no slot past the puffs laid is drawn by the chip");
		Check(Out.Wrong == 0, C.Name + ": the lens never says no to a picture a drawn puff stands in");
		return Out;
	}
}

int main(int Argc, char** Argv)
{
	TheMesh();
	TheCoats();
	std::vector<Sky> Skies;
	for (int A = 1; A < Argc; ++A)
	{
		std::ifstream In(Argv[A], std::ios::binary);
		std::stringstream Buffer;
		Buffer << In.rdbuf();
		AirFeed::Recording Rec;
		std::string Error;
		if (!In || !AirFeed::ReadRecording(Buffer.str(), Rec, Error))
		{
			std::fprintf(stderr, "cannot read %s: %s\n", Argv[A], Error.c_str());
			return 2;
		}
		Sky C;
		C.Name = Argv[A];
		C.Name = C.Name.substr(C.Name.find_last_of('/') + 1);
		AirSky::Placing P = AirFeed::PlacingOf(Rec.Board, Rec.Views.front().Groups, Rec.Seed);
		// (the board's own land under a battle with no stage, as the cloud test lays it: the clouds lifted and eased over it)
		const std::shared_ptr<const AirGround::BoardLand> Land =
			Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
		if (Land && !Land->IsEmpty())
		{
			P.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
			P.GroundTop = AirGround::BoardLand::LandHigh;
		}
		C.TX = Rec.Board.TargetX;
		C.TY = Rec.Board.TargetY;
		C.Sun = P.Sun;
		const std::string Base = C.Name;
		const bool bBreakHere = AirFeed::BreakOver(Rec.Board, Rec.Views.front().Groups);
		// (the sky as each build lays it: the game's own shapes; the real-looking sheet, with the deck's hills by day, as
		// LaySky lays it where air-clouds-4x4.png is in the build; and with a break over the target where the raid has one)
		for (int Kind = 0; Kind < 3; ++Kind)
		{
			if (Kind == 2 && !bBreakHere) continue;
			P.bFilm = Kind >= 1;
			P.bHills = Kind >= 1 && !Rec.Board.bNight;
			P.bBreak = Kind == 2;
			C.Name = Base + (Kind == 0 ? ", the game's own shapes" : Kind == 1 ? ", the real-looking sheet" : ", the sheet and a break over the target");
			C.F = AirSky::Lay(Rec.Board.Cloud, P);
			C.Drift = C.F.DriftAt(600.0);
			if (!C.F.Puffs.empty()) Skies.push_back(C);
		}
	}
	for (const Sky& C : Skies)
	{
		const Tally T = Fly(C);
		std::printf("3, 4. %-58s %s %.0f to %.0f m, %zu puffs: %d eyes (%d inside a puff), %d to %d puffs laid, %d to %d of 15 pieces; %ld slots past the laid, %ld drawn; %ld views, %ld with no cloud, %ld wrongly\n",
			C.Name.c_str(), C.F.Sky.bDeck ? "a deck" : "cumulus", C.F.Base, C.F.Top, C.F.Puffs.size(), T.Eyes, T.Inside, T.LeastLaid, T.MostLaid, T.LeastPieces, T.MostPieces, T.PastLaid,
			T.PastDrawn, T.Views, T.No, T.Wrong);
	}
	Check(!Skies.empty() || Argc < 2, "a sky was laid for the recordings given");
	std::printf("%d checks, %d failed\n", Checked, Failed);
	return Failed == 0 ? 0 : 1;
}
