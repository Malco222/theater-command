#include "Battle/AirGrit.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace AirGrit
{
	namespace
	{
		double Clamp(double V, double Low, double High) { return V < Low ? Low : V > High ? High : V; }
		double Smooth(double T) { return T * T * (3.0 - 2.0 * T); }

		/** A lattice point's number, the same on every machine and compiler. */
		uint32_t Hash(int X, int Y, int Z, uint32_t Seed)
		{
			uint32_t H = Seed;
			for (const int V : { X, Y, Z })
			{
				H ^= static_cast<uint32_t>(V) * 0x9E3779B1u;
				H = (H << 13) | (H >> 19);
				H *= 0x85EBCA6Bu;
			}
			H ^= H >> 16;
			H *= 0x7FEB352Du;
			H ^= H >> 15;
			H *= 0x846CA68Bu;
			H ^= H >> 16;
			return H;
		}
		double Unit(uint32_t H) { return static_cast<double>(H >> 8) * (1.0 / 16777216.0); }

		/** Smooth noise from 0 to 1: a number at each whole place, eased between them. */
		double Noise(double X, double Y, double Z, uint32_t Seed)
		{
			const double FX = std::floor(X), FY = std::floor(Y), FZ = std::floor(Z);
			const int IX = static_cast<int>(FX), IY = static_cast<int>(FY), IZ = static_cast<int>(FZ);
			const double TX = Smooth(X - FX), TY = Smooth(Y - FY), TZ = Smooth(Z - FZ);
			double Sum = 0.0;
			for (int C = 0; C < 8; ++C)
			{
				const int DX = C & 1, DY = (C >> 1) & 1, DZ = (C >> 2) & 1;
				const double W = (DX ? TX : 1.0 - TX) * (DY ? TY : 1.0 - TY) * (DZ ? TZ : 1.0 - TZ);
				Sum += W * Unit(Hash(IX + DX, IY + DY, IZ + DZ, Seed));
			}
			return Sum;
		}

		/** A panel's number from 0 to 1: the same all over a panel, each row of panels set half a panel along from the
		 * next, as sheets are laid. */
		double Panel(double X, double Y, double Z, uint32_t Seed)
		{
			const int Row = static_cast<int>(std::floor(Y / PanelWide)), Tier = static_cast<int>(std::floor(Z / PanelWide));
			const double Along = X / PanelLong + ((Row + Tier) & 1 ? 0.5 : 0.0);
			return Unit(Hash(static_cast<int>(std::floor(Along)), Row, Tier, Seed));
		}

		/** What a share's streaks, patches, blots and panels are laid by, mixed into each pattern's own number: 0 for share
		 * 0, whose patterns are the type's as built. (Which numbers: of sixteen tried for each share on all 41 aircraft,
		 * one that leaves no aircraft with a side much cleaner than her other and her far shape as dark as her near one;
		 * the test holds both.) */
		constexpr uint32_t OwnSeeds[OwnMany] = { 0u, 0xA66C39FDu, 0xEFDDF12Du, 0xB8D06B03u, 0xBF9964DBu };
		/** The least and the most a share's stains, film or panel tone are evened by (Lay); past these a shape has too few
		 * points of coat to say what her dirt comes to. */
		constexpr double EvenLeast = 0.6, EvenMost = 1.6;

		/** A streak's strength from 0 to 1: long fore and aft, narrow across, clean between one streak and the next. */
		double Streaks(double X, double Y, double Z, double Long, double Wide, double FineLong, uint32_t Seed)
		{
			const double Broad = Noise(X / Long, Y / Wide, Z / Wide, Seed);
			const double Fine = Noise(X / (Long * FineLong), Y / (Wide * 0.45), Z / (Wide * 0.45), Seed ^ 0x9E3779B9u);
			return Smooth(Clamp((0.65 * Broad + 0.35 * Fine - StreakFrom) / (StreakTo - StreakFrom), 0.0, 1.0));
		}

		int64_t CellOf(int CX, int CY, int CZ)
		{
			return (static_cast<int64_t>(CX + 4096) << 26 | static_cast<int64_t>(CY + 4096) << 13) | static_cast<int64_t>(CZ + 4096);
		}
		int StepOf(double V, double Size) { return static_cast<int>(std::floor(V / Size)); }
		bool Before(const Spot& A, const Spot& B) { return A.Cell != B.Cell ? A.Cell < B.Cell : A.Point < B.Point; }

		/** The coat's points of a shape in cells Size across, in an order that is always the same. */
		template <typename RoleAtT>
		std::vector<Spot> CoatGrid(const Shape& S, const RoleAtT& RoleAt, double Size)
		{
			std::vector<Spot> Grid;
			for (size_t K = 0; K < S.Count; ++K)
			{
				if (RoleAt(K) != Role::Coat) continue;
				const double X = S.Points[K * 3], Y = S.Points[K * 3 + 1], Z = S.Points[K * 3 + 2];
				Grid.push_back({ CellOf(StepOf(X, Size), StepOf(Y, Size), StepOf(Z, Size)), static_cast<int>(K), X, Y, Z });
			}
			std::sort(Grid.begin(), Grid.end(), Before);
			return Grid;
		}

		/** The point of a grid nearest a place and within Reach of it (Reach no more than the grid's cells), the lower
		 * numbered of two as near; -1 if none. */
		int NearestIn(const std::vector<Spot>& Grid, double Size, double X, double Y, double Z, double Reach)
		{
			double Best = Reach * Reach;
			int Nearest = -1;
			const int CX = StepOf(X, Size), CY = StepOf(Y, Size), CZ = StepOf(Z, Size);
			for (int DX = -1; DX <= 1; ++DX)
			{
				for (int DY = -1; DY <= 1; ++DY)
				{
					for (int DZ = -1; DZ <= 1; ++DZ)
					{
						Spot From;
						From.Cell = CellOf(CX + DX, CY + DY, CZ + DZ);
						From.Point = -1;
						for (auto It = std::lower_bound(Grid.begin(), Grid.end(), From, Before); It != Grid.end() && It->Cell == From.Cell; ++It)
						{
							const double D = (It->X - X) * (It->X - X) + (It->Y - Y) * (It->Y - Y) + (It->Z - Z) * (It->Z - Z);
							if (D < Best || (D == Best && Nearest >= 0 && It->Point < Nearest))
							{
								Best = D;
								Nearest = It->Point;
							}
						}
					}
				}
			}
			return Nearest;
		}

		struct Named
		{
			const char* Name;
			Role Is;
		};
		const Named Names[] = {
			{ "upper", Role::Coat }, { "upper2", Role::Coat }, { "under", Role::Coat }, { "nose", Role::Coat }, { "boss", Role::Coat },
			{ "frame", Role::Coat }, { "band", Role::Coat }, { "band_under", Role::Coat }, { "glare", Role::Coat }, { "stain", Role::Coat },
			{ "line", Role::Seam }, { "seam", Role::Seam }, { "seam_under", Role::Seam },
			{ "rivet", Role::Rivet }, { "rivet_under", Role::Rivet },
			{ "steel", Role::Bit }, { "leg", Role::Bit }, { "bomb", Role::Bit }, { "torpedo", Role::Bit }, { "gunmetal", Role::Bit }, { "hub", Role::Bit },
			{ "glass", Role::Never }, { "tyre", Role::Never }, { "blade", Role::Never }, { "soot", Role::Never }, { "engine", Role::Never },
			{ "glint", Role::Never }, { "torn", Role::Never }, { "blur", Role::Never }, { "blur_tip", Role::Never }, { "inside", Role::Never },
			{ "leather", Role::Never }, { "skin", Role::Never }, { "suit", Role::Never }, { "vest", Role::Never }, { "goggles", Role::Never },
			{ "exhaust", Role::Never }, { "boot", Role::Never }, { "lamp_red", Role::Never }, { "lamp_green", Role::Never },
			{ "lamp_white", Role::Never }, { "patch", Role::Never }, { "lens", Role::Never }, { "blade_back", Role::Never },
			{ "blade_band", Role::Never }, { "blade_tip", Role::Never }, { "decal", Role::Never }, { "decal_rim", Role::Never },
			{ "head", Role::Never }, { "room", Role::Never },
		};
	}

	Role RoleOf(const char* PaintName)
	{
		if (!PaintName) return Role::Never;
		for (const Named& N : Names)
		{
			if (std::strcmp(N.Name, PaintName) == 0) return N.Is;
		}
		return Role::Never;
	}

	bool Placed(const char* PaintName)
	{
		if (!PaintName) return false;
		for (const Named& N : Names)
		{
			if (std::strcmp(N.Name, PaintName) == 0) return true;
		}
		return false;
	}

	bool OwnPaint(const std::string& ModelName)
	{
		const std::string Kind = ModelName.substr(0, ModelName.find(':'));
		const size_t Slash = Kind.rfind('/');
		const std::string File = Slash == std::string::npos ? Kind : Kind.substr(Slash + 1);
		return Kind.rfind("Hull/", 0) == 0 || File == "B17New";
	}

	const std::vector<std::string>& PlainNames()
	{
		static const std::vector<std::string> Plain = { "upper", "upper2", "under", "nose", "boss", "glass", "frame", "steel", "tyre",
			"blade", "line", "soot", "engine", "leg", "bomb", "stain", "glare", "glint" };
		return Plain;
	}

	bool ParseLaw(const std::string& Text, Law& Out, std::string& Why)
	{
		double* const Into[] = { &Out.Soot, &Out.Film, &Out.Lines, &Out.Tone, &Out.Marks };
		const char* const Called[] = { "soot", "film", "lines", "tone", "marks" };
		Law Read = Out;
		double* const ReadInto[] = { &Read.Soot, &Read.Film, &Read.Lines, &Read.Tone, &Read.Marks };
		size_t From = 0;
		for (size_t K = 0; K < 5 && From <= Text.size(); ++K)
		{
			const size_t Comma = Text.find(',', From);
			std::string One = Text.substr(From, Comma == std::string::npos ? std::string::npos : Comma - From);
			while (!One.empty() && (One.front() == ' ' || One.front() == '\t')) One.erase(One.begin());
			while (!One.empty() && (One.back() == ' ' || One.back() == '\t')) One.pop_back();
			if (!One.empty())
			{
				char* End = nullptr;
				const double V = std::strtod(One.c_str(), &End);
				if (End == One.c_str() || *End != '\0' || !(V >= 0.0) || V > LawMost)
				{
					Why = std::string(Called[K]) + " is not a number from 0 to 2: \"" + One + "\"";
					return false;
				}
				*ReadInto[K] = V;
			}
			if (Comma == std::string::npos) break;
			From = Comma + 1;
		}
		for (size_t K = 0; K < 5; ++K) *Into[K] = *ReadInto[K];
		return true;
	}

	int KeyOf(const Law& L)
	{
		// (each to a twentieth, 0 to 40: five two-digit places in base 41, and the share a sixth above them: under 6e8)
		int Key = OwnIn(L.Own);
		for (const double V : { L.Soot, L.Film, L.Lines, L.Tone, L.Marks })
		{
			Key = Key * 41 + static_cast<int>(std::lround(Clamp(V, 0.0, LawMost) * 20.0));
		}
		return Key;
	}

	int OwnOf(int PlaneKey, int Many)
	{
		// (a step that shares no factor with Many walks every share before it comes round: 0 2 4 1 3 of five)
		static constexpr int Steps[OwnMany + 1] = { 0, 0, 1, 2, 3, 2 };
		const int Of = Many > OwnMany ? OwnMany : Many;
		if (Of <= 1) return 0;
		const int Place = ((PlaneKey % Of) + Of) % Of;
		return (Place * Steps[Of]) % Of;
	}

	Law Shared(const Law& L)
	{
		Law Out = L;
		Out.Own = OwnIn(L.Own);
		const Share& By = Shares[Out.Own];
		Out.Soot *= By.Soot;
		Out.Film *= By.Film;
		Out.Lines *= By.Lines;
		Out.Tone *= By.Tone;
		return Out;
	}

	std::vector<Mark> Lay(const Shape& S, const std::vector<Role>& Roles, const Law& Asked)
	{
		std::vector<Mark> Out(S.Count);
		if (S.Count == 0 || !S.Points || !S.Paints) return Out;
		// (her own share of it: the strengths asked by her share's, and patterns of her own; share 0 changes neither)
		const Law L = Shared(Asked);
		const uint32_t Hers = OwnSeeds[L.Own];
		if (L.Soot <= 0.0 && L.Film <= 0.0 && L.Lines <= 0.0 && L.Tone <= 0.0) return Out;
		auto RoleAt = [&S, &Roles](size_t K) {
			const int P = S.Paints[K];
			return P >= 0 && static_cast<size_t>(P) < Roles.size() ? Roles[static_cast<size_t>(P)] : Role::Never;
		};
		auto X = [&S](size_t K) { return S.Points[K * 3]; };
		auto Y = [&S](size_t K) { return S.Points[K * 3 + 1]; };
		auto Z = [&S](size_t K) { return S.Points[K * 3 + 2]; };
		auto FileSoot = [&S](size_t K) { return S.Soot ? Clamp(static_cast<double>(S.Soot[K]), 0.0, 100.0) : 0.0; };

		// A share other than 0 is evened. Its streaks, patches and panels lie in places of their own, and by chance they
		// come out thicker or darker over the whole of her than share 0's do, by a twentieth of her coat's light and more:
		// as much as the shares are meant to differ by (Brian, 23 December 2026: "the bombers look to dirty and mismatched
		// now"). So her stains, her film and her panels' tone are brought to what share 0's come to over her coat, and
		// what is left between two aircraft of a squadron is their shares' strengths (Shares) and where each one's dirt lies.
		double StainEven = 1.0, FilmEven = 1.0, PanelEven = 1.0;
		if (Hers != 0u)
		{
			auto FilmOf = [&](size_t K, uint32_t Seeds) {
				const double Down = S.Facings ? Clamp((-S.Facings[K * 3 + 2] - 0.15) / 0.45, 0.0, 1.0) : 0.0;
				const double Up = S.Facings ? (S.Facings[K * 3 + 2] > 0.5 ? 1.0 : 0.0) : 0.0;
				const double Corner = S.Shade ? Clamp(1.0 - static_cast<double>(S.Shade[K]), 0.0, CornerDeep) : 0.0;
				const double Worn = S.Wear ? Clamp(static_cast<double>(S.Wear[K]), 0.0, 100.0) / 100.0 : 0.0;
				const double Streak = Streaks(X(K), Y(K), Z(K), StreakLong, StreakWide, StreakFine, 0x46494C52u ^ Seeds);
				const double Patch = Noise(X(K) / (PatchWide * PatchLong), Y(K) / PatchWide, Z(K) / PatchWide, 0x50415443u ^ Seeds);
				return (FilmBase + FilmUnder * Smooth(Down) + FilmCorner * Corner + FilmWalk * Worn * Up) * (FilmLow + FilmSpan * Streak) * (PatchLow + PatchSpan * Patch);
			};
			double StainHers = 0.0, StainFirst = 0.0, FilmHers = 0.0, FilmFirst = 0.0, PanelHers = 0.0, PanelFirst = 0.0;
			for (size_t K = 0; K < S.Count; ++K)
			{
				if (RoleAt(K) != Role::Coat) continue;
				FilmHers += FilmOf(K, Hers);
				FilmFirst += FilmOf(K, 0u);
				PanelHers += Panel(X(K), Y(K), Z(K), 0x50414E4Cu ^ Hers);
				PanelFirst += Panel(X(K), Y(K), Z(K), 0x50414E4Cu);
				const double Soot = FileSoot(K);
				if (Soot <= 0.0) continue;
				const double Most = StainMost * (1.0 - std::exp(-Soot / StainKnee));
				StainHers += Most * (StainLow + (1.0 - StainLow) * Streaks(X(K), Y(K), Z(K), StainLong, StainWide, StainFine, 0x5354414Eu ^ Hers));
				StainFirst += Most * (StainLow + (1.0 - StainLow) * Streaks(X(K), Y(K), Z(K), StainLong, StainWide, StainFine, 0x5354414Eu));
			}
			if (StainHers > 0.0) StainEven = Clamp(StainFirst / StainHers, EvenLeast, EvenMost);
			if (FilmHers > 0.0) FilmEven = Clamp(FilmFirst / FilmHers, EvenLeast, EvenMost);
			if (PanelHers > 0.0) PanelEven = Clamp(PanelFirst / PanelHers, EvenLeast, EvenMost);
		}

		// The stains: each point of the coat by its file's own soot, a faint one brought up most, in streaks fore and aft.
		std::vector<float> Stain(S.Count, 0.0f);
		for (size_t K = 0; K < S.Count; ++K)
		{
			if (RoleAt(K) != Role::Coat) continue;
			const double Soot = FileSoot(K);
			if (Soot <= 0.0) continue;
			const double Uneven = StainLow + (1.0 - StainLow) * Streaks(X(K), Y(K), Z(K), StainLong, StainWide, StainFine, 0x5354414Eu ^ Hers);
			Stain[K] = static_cast<float>(Clamp(StainMost * (1.0 - std::exp(-Soot / StainKnee)) * Uneven * StainEven, 0.0, 0.92)); // (StainEven, FilmEven and PanelEven are 1 for share 0: nothing of hers changes)
		}
		// Seams, rivets and fittings take the stain of the skin they lie on: the nearest point of the coat within reach.
		{
			const std::vector<Spot> Grid = CoatGrid(S, RoleAt, SkinReach);
			for (size_t K = 0; K < S.Count && !Grid.empty(); ++K)
			{
				const Role Is = RoleAt(K);
				if (Is != Role::Seam && Is != Role::Rivet && Is != Role::Bit) continue;
				const int Nearest = NearestIn(Grid, SkinReach, X(K), Y(K), Z(K), SkinReach);
				if (Nearest < 0) continue;
				// (the skin's whole stain: where its streak asks less than its file's own soot has laid, the file's own)
				const size_t Skin = static_cast<size_t>(Nearest);
				const double Whole = std::max(static_cast<double>(Stain[Skin]), FileSootMost * FileSoot(Skin) / 100.0);
				Stain[K] = static_cast<float>(Whole * (Is == Role::Bit ? BitShare : 1.0));
			}
		}
		for (size_t K = 0; K < S.Count; ++K)
		{
			const Role Is = RoleAt(K);
			if (Is == Role::Never) continue;
			Mark& M = Out[K];
			// (the stain over and above what the file's own soot has already done to the point's paint)
			const double Own = FileSootMost * FileSoot(K) / 100.0;
			const double Want = static_cast<double>(Stain[K]);
			if (Want > Own && Own < 1.0) M.Soot = static_cast<float>(Clamp(L.Soot * (Want - Own) / (1.0 - Own), 0.0, 0.95));
			// (the film: streaks fore and aft)
			const double Down = S.Facings ? Clamp((-S.Facings[K * 3 + 2] - 0.15) / 0.45, 0.0, 1.0) : 0.0;
			const double Up = S.Facings ? (S.Facings[K * 3 + 2] > 0.5 ? 1.0 : 0.0) : 0.0;
			const double Corner = S.Shade ? Clamp(1.0 - static_cast<double>(S.Shade[K]), 0.0, CornerDeep) : 0.0;
			const double Worn = S.Wear ? Clamp(static_cast<double>(S.Wear[K]), 0.0, 100.0) / 100.0 : 0.0;
			// (which streaks: of nine patterns tried, the one that leaves no side of the silver Mustang, the Zero, the Fw 190
			// or the Spitfire cleaner than the rest of her)
			const double Streak = Streaks(X(K), Y(K), Z(K), StreakLong, StreakWide, StreakFine, 0x46494C52u ^ Hers);
			const double Patch = Noise(X(K) / (PatchWide * PatchLong), Y(K) / PatchWide, Z(K) / PatchWide, 0x50415443u ^ Hers);
			double Film = (FilmBase + FilmUnder * Smooth(Down) + FilmCorner * Corner + FilmWalk * Worn * Up) * (FilmLow + FilmSpan * Streak) * (PatchLow + PatchSpan * Patch);
			if (Is == Role::Bit) Film *= BitFilm;
			double Dirt = L.Film * Film * FilmEven;
			if (Is == Role::Seam || Is == Role::Rivet)
			{
				const double Blot = Noise(X(K) / BlotWide, Y(K) / BlotWide, Z(K) / BlotWide, 0x424C4F54u ^ Hers);
				Dirt += L.Lines * (Is == Role::Seam ? SeamDirt : RivetDirt) * BlotMost * Smooth(Clamp((Blot - BlotFrom) / (BlotTo - BlotFrom), 0.0, 1.0));
			}
			M.Dirt = static_cast<float>(Clamp(Dirt, 0.0, DirtMost));
			if (Is != Role::Bit) M.Kept = static_cast<float>(Clamp(1.0 - L.Tone * (ToneDull + TonePanel * (Panel(X(K), Y(K), Z(K), 0x50414E4Cu ^ Hers) * PanelEven)), KeptLeast, 1.0));
			else M.Kept = static_cast<float>(Clamp(1.0 - L.Tone * ToneDull, KeptLeast, 1.0));
		}
		return Out;
	}

	Under::Under(const Shape& S, const std::vector<Role>& Roles, const std::vector<Mark>& Marks, const Law& L)
	{
		const double Share = Clamp(L.Marks, 0.0, 1.0);
		if (S.Count == 0 || !S.Points || !S.Paints || Marks.size() != S.Count || Share <= 0.0) return;
		auto RoleAt = [&S, &Roles](size_t K) {
			const int P = S.Paints[K];
			return P >= 0 && static_cast<size_t>(P) < Roles.size() ? Roles[static_cast<size_t>(P)] : Role::Never;
		};
		Spots = CoatGrid(S, RoleAt, UnderReach);
		Wide = CoatGrid(S, RoleAt, UnderWide);
		// (the coat's points in their own order: both grids name a point by its place in Whole)
		std::vector<int> PlaceOf(S.Count, -1);
		for (size_t K = 0; K < S.Count; ++K)
		{
			if (RoleAt(K) != Role::Coat) continue;
			Mark M = Marks[K];
			// (the whole stain: the file's own soot, which the skin's paint has had and a marking has not, with Lay's)
			const double Own = S.Soot ? FileSootMost * Clamp(static_cast<double>(S.Soot[K]), 0.0, 100.0) / 100.0 : 0.0;
			M.Soot = static_cast<float>(Clamp(Share * (Own + (1.0 - Own) * static_cast<double>(M.Soot)), 0.0, 0.95));
			M.Dirt = static_cast<float>(Share * static_cast<double>(M.Dirt));
			M.Kept = static_cast<float>(1.0 - Share * (1.0 - static_cast<double>(M.Kept)));
			PlaceOf[K] = static_cast<int>(Whole.size());
			Whole.push_back(M);
		}
		for (Spot& One : Spots) One.Point = PlaceOf[static_cast<size_t>(One.Point)];
		for (Spot& One : Wide) One.Point = PlaceOf[static_cast<size_t>(One.Point)];
	}

	Mark Under::At(double X, double Y, double Z) const
	{
		int Nearest = NearestIn(Spots, UnderReach, X, Y, Z, UnderReach);
		if (Nearest < 0) Nearest = NearestIn(Wide, UnderWide, X, Y, Z, UnderWide);
		return Nearest >= 0 ? Whole[static_cast<size_t>(Nearest)] : Mark();
	}

	void Paint(const Mark& M, const float Sooty[3], float Ink[3])
	{
		for (int C = 0; C < 3; ++C)
		{
			float V = Ink[C];
			V += (Sooty[C] - V) * M.Soot;
			V += (GrimeRgb[C] - V) * M.Dirt;
			Ink[C] = V * M.Kept;
		}
	}

	double ShineKept(const Mark& M, int FileSoot)
	{
		const double Own = FileSootMost * Clamp(static_cast<double>(FileSoot), 0.0, 100.0) / 100.0;
		const double Whole = Own + (1.0 - Own) * static_cast<double>(M.Soot);
		return Clamp(1.0 - ShineSoot * Whole - ShineDirt * static_cast<double>(M.Dirt), ShineLeast, 1.0);
	}

	void Dull(const Law& L, float Ink[3])
	{
		const float Toward = static_cast<float>(Clamp(L.Marks * MarkDirt, 0.0, 0.6));
		const float Kept = static_cast<float>(Clamp(1.0 - L.Marks * MarkDull, 0.5, 1.0));
		for (int C = 0; C < 3; ++C)
		{
			Ink[C] = (Ink[C] + (GrimeRgb[C] - Ink[C]) * Toward) * Kept;
		}
	}
}
