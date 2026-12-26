// The effects kit's filmed pieces cut to what their pictures show (Battle::SetTightFilm, Effects/TheaterFxTight.inl,
// tc.Speed.TightFilm): the picture stays what it was, and there is less of it to work out. The kit's own code, no engine.
//
// The made battles of Tools/fx_brisk (land, air, sea), with every film the kit has, are each told, call for call, to two
// kits, one with SetTightFilm and one without. Held, every frame:
//
//   - they lay as many pieces, and tell the materials the same pictures of them;
//   - a piece that is left whole is the other kit's to the last bit, and lies where FilmSpot says;
//   - a piece that is cut lies on the other kit's: each point stands where the whole piece has that place of the picture,
//     with a colour that stands between the whole one's; it is not turned over anywhere, and is no bigger;
//   - a piece that is folded away has nothing to see at all (told to the list below as well);
//   - switched off in the middle of a battle, the next frame is the other kit's to the last bit, and Spots is empty.
//
// What it cannot see for itself is whether the part cut off showed something. So it writes the cut pieces out, and
// Tools/film_cuts/check_cuts.py looks at the sheets under each one.
//
//     film_cuts_test <battle-fx.json> <folder of the overlays> <land, air or sea> <list to write>
#define main FxBriskMain // (its made battles and its checks are used here, its own main is not)
#include "../fx_brisk/fx_brisk_test.cpp"
#undef main

#include <set>

namespace
{
	/** One piece as a kit laid it: its middle, its inner ring and its rim, from the foot's left on round by the right. */
	struct Piece
	{
		const Vec* At;
		const uint8_t* Ink;
		int Sides;
	};

	/** Where a whole piece has this place of its picture: its corners are its rim's quarters. */
	Vec On(const Piece& P, double U, double V)
	{
		const Vec* Rim = P.At + 1 + P.Sides;
		const Vec FootL = Rim[0], FootR = Rim[P.Sides / 4], TopL = Rim[3 * P.Sides / 4];
		return TopL + (FootR - FootL) * U + (FootL - TopL) * V;
	}

	struct Count
	{
		long long Filmed = 0, Cut = 0, Folded = 0;
		long long Of[2][10] = {}; // (filmed and cut, by which film)
		double Whole = 0.0, Left = 0.0; // (the pictures' surface in dots on the screen, before and after)
		int BadWhole = 0, BadPlace = 0, BadColour = 0, BadShape = 0, BadFold = 0, BadLaid = 0;
		double Worst = 0.0; // (how far off its place a point stood at most, in parts of the piece's width)
	};

	/** Holds the cut kit's frame to the whole kit's. */
	void Hold(const Battle& Old, const Battle& New, int Laid, const Battle::View& Eye, Count& C, std::set<std::string>& List)
	{
		const int Per = Old.PerPuff(), Sides = (Per - 1) / 2;
		const std::vector<float>& Spots = New.Spots();
		const std::vector<float>& Films = Old.Films();
		if (Spots.size() != 2 * New.Points().size() || !SameBits(Films.data(), New.Films().data(), Films.size() * sizeof(float)) || Films.size() != New.Films().size())
		{
			++C.BadLaid;
			return;
		}
		std::vector<float> Usual;
		for (int I = 0; I < Per; ++I)
		{
			double U = 0.0, V = 0.0;
			Old.FilmSpot(I, U, V);
			Usual.push_back(static_cast<float>(U));
			Usual.push_back(static_cast<float>(V));
		}
		for (int Slot = 0; Slot < Laid; ++Slot)
		{
			const size_t First = static_cast<size_t>(Slot) * static_cast<size_t>(Per), Told = static_cast<size_t>(Slot) * Battle::FilmTold;
			const Piece Was{ &Old.Points()[First], &Old.Colours()[4 * First], Sides }, Is{ &New.Points()[First], &New.Colours()[4 * First], Sides };
			const float* Spot = &Spots[2 * First];
			const bool bFilm = Told + Battle::FilmTold <= Films.size() && Films[Told] > 0.5f;
			const size_t Film = bFilm ? static_cast<size_t>(Films[Told] + 0.5f) : 0;
			C.Filmed += bFilm ? 1 : 0;
			C.Of[0][std::min<size_t>(Film, 9)] += 1;
			const size_t Many = static_cast<size_t>(Per);
			const bool bUsual = SameBits(Spot, Usual.data(), 2 * Many * sizeof(float)), bSame = SameBits(Was.At, Is.At, Many * sizeof(Vec)) && SameBits(Was.Ink, Is.Ink, 4 * Many);
			if (bUsual && bSame)
			{
				continue; // (left whole)
			}
			if (!bFilm)
			{
				++C.BadWhole;
				continue;
			}
			char Line[400];
			int Wrote = std::snprintf(Line, sizeof(Line), "%d %.4f %.4f", static_cast<int>(Films[Told] + 0.5f), static_cast<double>(Films[Told + 1]), static_cast<double>(Films[Told + 4]));
			if (bUsual)
			{
				// (folded: all of its points on one spot, and no ink)
				bool bGone = true;
				for (int I = 0; I < Per; ++I)
				{
					bGone = bGone && SameBits(&Is.At[I], &Is.At[0], sizeof(Vec)) && Is.Ink[4 * I + 3] == 0;
				}
				C.BadFold += bGone ? 0 : 1;
				++C.Folded;
				List.insert(Line);
				continue;
			}
			++C.Cut;
			C.Of[1][std::min<size_t>(Film, 9)] += 1;
			const Vec Across = Was.At[1 + Sides + Sides / 4] - Was.At[1 + Sides], Tall = Was.At[1 + Sides + 3 * Sides / 4] - Was.At[1 + Sides];
			const double Size = std::max(Across.Length(), Tall.Length()), Away = (Was.At[0] - Eye.Eye).Length();
			for (int I = 0; I < Per; ++I)
			{
				const double Off = (Is.At[I] - On(Was, static_cast<double>(Spot[2 * I]), static_cast<double>(Spot[2 * I + 1]))).Length() / Size;
				C.Worst = std::max(C.Worst, Off);
				C.BadPlace += Off < 2.0e-4 ? 0 : 1;
				for (int Part = 0; Part < 4; ++Part)
				{
					int Least = 255, Most = 0;
					for (int K = 0; K < Per; ++K)
					{
						Least = std::min(Least, static_cast<int>(Was.Ink[4 * K + Part]));
						Most = std::max(Most, static_cast<int>(Was.Ink[4 * K + Part]));
					}
					C.BadColour += Is.Ink[4 * I + Part] >= Least && Is.Ink[4 * I + Part] <= Most ? 0 : 1;
				}
			}
			// (its three-cornered pieces, in the picture: none turned over, together no more than the picture)
			auto Turned = [Spot](int A, int B, int D)
			{
				const double Ux = static_cast<double>(Spot[2 * B] - Spot[2 * A]), Uy = static_cast<double>(Spot[2 * B + 1] - Spot[2 * A + 1]);
				const double Wx = static_cast<double>(Spot[2 * D] - Spot[2 * A]), Wy = static_cast<double>(Spot[2 * D + 1] - Spot[2 * A + 1]);
				return -0.5 * (Ux * Wy - Uy * Wx);
			};
			double Surface = 0.0;
			bool bTurned = false;
			for (int K = 0; K < Sides; ++K)
			{
				const int Next = (K + 1) % Sides;
				const double Parts[3] = { Turned(0, 1 + K, 1 + Next), Turned(1 + K, 1 + Sides + K, 1 + Sides + Next), Turned(1 + K, 1 + Sides + Next, 1 + Next) };
				for (const double Part : Parts)
				{
					bTurned = bTurned || Part < -2.0e-4; // (a hair no wider than the corners' rounding, 1 of 2048, may be)
					Surface += Part;
				}
				Wrote += std::snprintf(Line + Wrote, sizeof(Line) - static_cast<size_t>(Wrote), " %.5f %.5f", static_cast<double>(Spot[2 * (1 + Sides + K)]), static_cast<double>(Spot[2 * (1 + Sides + K) + 1]));
			}
			C.BadShape += !bTurned && Surface <= 1.0 + 1.0e-6 ? 0 : 1;
			const double Dots = Across.Cross(Tall).Length() * Eye.PixelsPerRadian * Eye.PixelsPerRadian / std::max(Away * Away, 1.0);
			C.Whole += Dots;
			C.Left += Dots * Surface;
			List.insert(Line);
		}
	}

	/** The brisk test's battle with every film on, as the game has them once their sheets are there. */
	Scene Filmed(Scene S)
	{
		const std::function<void(Battle&, const JsonRecipe&)> Usual = S.Begin;
		const bool bSea = std::string(S.Name) == "sea", bLand = std::string(S.Name) == "land";
		S.Begin = [Usual, bSea, bLand](Battle& Kit, const JsonRecipe& Fx)
		{
			Usual(Kit, Fx);
			Kit.SetFilmWater(!bLand);
			Kit.SetFilmFling(bSea);
			Kit.SetFilmWreck(bSea);
			Kit.SetFilmBursts(bLand);
		};
		return S;
	}

	std::string Told(const char* Form, double A, double B = 0.0, double D = 0.0)
	{
		char Got[200];
		std::snprintf(Got, sizeof(Got), Form, A, B, D);
		return Got;
	}

	void Cut(const Scene& S, std::set<std::string>& List)
	{
		const JsonRecipe Fx = With(S.Over);
		Battle Old, New;
		S.Begin(Old, Fx);
		S.Begin(New, Fx);
		New.SetTightFilm(true);
		Old.SetSrgbBytes(true);
		New.SetSrgbBytes(true);
		Old.SetBrisk(true); // (as the game has it: Tools/fx_brisk holds that it is the same)
		New.SetBrisk(true);
		const auto TellOld = S.Teller(), TellNew = S.Teller();
		Count C;
		int Frames = 0, OffFrames = 0, BadOff = 0;
		std::vector<double> MsOld, MsNew;
		for (int No = 1; No * S.Step < S.Seconds; ++No)
		{
			const double Now = No * S.Step;
			TellOld(Old, Now, S.Step);
			TellNew(New, Now, S.Step);
			const bool bOn = No % 80 < 60; // (three seconds with it, one without)
			if (bOn != New.TightFilm())
			{
				New.SetTightFilm(bOn);
			}
			const Battle::View Eye = S.Eye(Now);
			auto Timed = [Now, &Eye](Battle& Kit, int& Laid)
			{
				const auto From = std::chrono::steady_clock::now();
				Laid = Kit.Draw(Now, Eye);
				return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count();
			};
			int LaidOld = 0, LaidNew = 0;
			const double A = Timed(Old, LaidOld), B = Timed(New, LaidNew);
			++Frames;
			if (LaidOld != LaidNew)
			{
				++C.BadLaid;
				continue;
			}
			if (bOn)
			{
				MsOld.push_back(A);
				MsNew.push_back(B);
				Hold(Old, New, LaidOld, Eye, C, List);
			}
			else
			{
				++OffFrames;
				const size_t Points = static_cast<size_t>(LaidOld) * static_cast<size_t>(Old.PerPuff());
				BadOff += New.Spots().empty() && SameBits(Old.Points().data(), New.Points().data(), Points * sizeof(Vec)) && SameBits(Old.Colours().data(), New.Colours().data(), Points * 4) ? 0 : 1;
			}
		}
		const std::string Name = std::string(S.Name) + ": ";
		Check(C.BadLaid == 0 && C.Filmed > 2000, Name + "as many pieces, of the same pictures", Told("%.0f filmed pieces in %.0f frames", static_cast<double>(C.Filmed), Frames));
		Check(C.BadWhole == 0, Name + "what shows no film is left alone", Told("%.0f were not", C.BadWhole));
		Check(C.Cut > 1000 && C.BadPlace == 0, Name + "a cut piece lies on the whole one", Told("%.0f cut, a point at most %.1e of its width off", static_cast<double>(C.Cut), C.Worst));
		Check(C.BadColour == 0, Name + "with its colours", Told("%.0f were not", C.BadColour));
		Check(C.BadShape == 0, Name + "none is turned over or grew", Told("%.0f did", C.BadShape));
		Check(C.BadFold == 0, Name + "what is folded away is gone whole", Told("%.0f folded", static_cast<double>(C.Folded)));
		Check(OffFrames > 100 && BadOff == 0, Name + "off again: the same to the last bit", Told("%.0f frames", OffFrames));
		Check(C.Left < 0.93 * C.Whole, Name + "less of the screen to work out", Told("of the cut pieces' pictures %.0f %% is left", 100.0 * C.Left / std::max(C.Whole, 1.0)));
		std::printf("       by film, cut of all:");
		for (int Film = 1; Film < 10; ++Film)
		{
			if (C.Of[0][Film] > 0)
			{
				std::printf(" %d: %lld of %lld;", Film, C.Of[1][Film], C.Of[0][Film]);
			}
		}
		auto Middle = [](std::vector<double> V) { std::sort(V.begin(), V.end()); return V.empty() ? 0.0 : V[V.size() / 2]; };
		std::printf("\n       time: %.2f ms a frame without, %.2f with (the middle frame; told, not judged)\n", Middle(MsOld), Middle(MsNew));
	}
}

int main(int Count, char** Args)
{
	if (Count < 5)
	{
		std::printf("film_cuts_test <battle-fx.json> <folder of the overlays> <land, air or sea> <list to write>\n");
		return 2;
	}
	std::setvbuf(stdout, nullptr, _IOLBF, 0);
	Base = Args[1];
	Overlays = Args[2];
	std::set<std::string> List;
	for (const Scene& S : { LandScene(), AirScene(), SeaScene() })
	{
		if (std::string(S.Name) == Args[3])
		{
			Cut(Filmed(S), List);
		}
	}
	std::FILE* File = std::fopen(Args[4], "w");
	if (!File)
	{
		std::printf("cannot write %s\n", Args[4]);
		return 2;
	}
	for (const std::string& Line : List)
	{
		std::fprintf(File, "%s\n", Line.c_str());
	}
	std::fclose(File);
	Check(!List.empty(), std::string(Args[3]) + ": pieces told for check_cuts.py", std::to_string(List.size()));
	std::printf("film_cuts_test: %d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
