// A filmed piece cut to what its picture shows (SetTightFilm). A film's picture is a ragged ball in a square: a quarter of it
// shows nothing, half and more once the smoke is eaten away from its edges in, and the graphics chip works out every spot of
// it, layer over layer: in a sea battle's close smoke eleven layers over the whole screen, seven of which showed nothing (the
// cloud's drawing, 25 December 2026). So after a frame is laid each near piece's points are drawn in round what is left to see
// of the picture it is at and of the next one: its rim runs through twelve corners, its inner ring half way to them, and each
// point is told its new place in the picture. Every spot that is still drawn shows what it showed: the points move over the
// piece's own face, and the picture, colour and cover go with them (Tools/film_cuts).
//
// Part of TheaterFxCore.cpp, which takes it in after Battle::Draw; not a file of its own to build. How far each picture
// reaches is TheaterFxCuts.inl's, made from the sheets by Tools/film_cuts/make_cuts.py.

	namespace
	{
		namespace FilmCuts
		{
#include "Effects/TheaterFxCuts.inl"

			constexpr int Ways = 12; // (no more than game.puff_sides, or no piece is cut)
			struct Film
			{
				const char* const* Rows = nullptr;
				const double* Eaten = nullptr;
				int Pictures = 0, Depths = 0;
			};
			template <size_t Many, size_t Deep>
			constexpr Film Of(const char* const (&Rows)[Many], const double (&Eaten)[Deep])
			{
				return Film{ Rows, Eaten, static_cast<int>(Many / Deep), static_cast<int>(Deep) };
			}
			// (by what a piece says it shows, Battle::Films' first number)
			constexpr Film Films[] = { Film(), Of(CutsSeaFlames, EatenSeaFlames), Of(CutsSmoke, EatenSmoke), Of(CutsLandFlames, EatenLandFlames), Of(CutsAirFlames, EatenAirFlames),
				Of(CutsWater, EatenWater), Of(CutsBursts, EatenBursts), Of(CutsDebris, EatenDebris), Of(CutsPieces, EatenPieces), Of(CutsFling, EatenFling) };
			constexpr int Kinds = static_cast<int>(sizeof(Films) / sizeof(Films[0]));
			constexpr int FootLeft = 3 * Ways / 8; // (the corner between this way and the next lies toward the foot's left)
			constexpr float Nothing = -9.0f; // (nothing is left to see of it)
			constexpr double LeastPx = 64.0; // (a piece narrower than this stays whole: the border's margin would be under a pixel and a half, and there is little to save)

			// The table's digits as numbers, one kind of film after another; Starts: where each begins.
			struct Table
			{
				std::vector<float> Reach;
				size_t Starts[Kinds] = {};
				double Cos[Ways] = {}, Sin[Ways] = {}, Over = 1.0;
				Table()
				{
					for (int K = 0; K < Ways; ++K)
					{
						const double Turn = 2.0 * 3.14159265358979323846 * K / Ways;
						Cos[K] = std::cos(Turn);
						Sin[K] = std::sin(Turn);
					}
					Over = 1.0 / Sin[1];
					for (int Kind = 0; Kind < Kinds; ++Kind)
					{
						const Film& From = Films[Kind];
						Starts[Kind] = Reach.size();
						for (int Row = 0; Row < From.Pictures * From.Depths; ++Row)
						{
							const char* Digit = From.Rows[Row];
							for (int K = 0; K < Ways; ++K)
							{
								int Told = 0;
								for (int Place = 0; Place < 3; ++Place, ++Digit)
								{
									Told = Told * 16 + (*Digit >= 'a' ? *Digit - 'a' + 10 : *Digit - '0');
								}
								Reach.push_back(Told > 0 ? static_cast<float>((Told - 1) * (1.5 / 4094.0) - 0.75) : Nothing);
							}
						}
					}
				}
			};
			const Table& All()
			{
				static const Table Kept;
				return Kept;
			}
		}
	}

	void Battle::SetTightFilm(bool bOn)
	{
		bTightFilm = bOn;
		OutSpot.clear(); // (told anew at the next Draw)
		SpotsMoved.clear();
		if (bOn)
		{
			FilmCuts::All();
		}
	}

	void Battle::Tighten(int Drawn, const View& Eye)
	{
		const size_t Each = static_cast<size_t>(PointsPerPuff), Room = AllOut.size() / Each;
		if (OutSpot.size() != 2 * AllOut.size())
		{
			OutSpot.resize(2 * AllOut.size());
			SpotsMoved.assign(Room, 1);
			for (size_t Slot = 0; Slot < Room; ++Slot)
			{
				SpotsBack(Slot);
			}
		}
		const size_t Filmed = std::min({ Room, static_cast<size_t>(std::max(Drawn, 0)), AllFilm.size() / static_cast<size_t>(FilmTold) });
		for (size_t Slot = 0; Slot < Room; ++Slot)
		{
			if (Slot < Filmed && AllFilm[Slot * FilmTold] > 0.5f && TightenOne(Slot, Eye))
			{
				SpotsMoved[Slot] = 1;
			}
			else if (SpotsMoved[Slot] != 0)
			{
				SpotsBack(Slot);
			}
		}
	}

	void Battle::SpotsBack(size_t Slot)
	{
		// (the picture whole on the piece again: FilmSpot)
		const size_t First = Slot * static_cast<size_t>(PointsPerPuff);
		for (int I = 0; I < PointsPerPuff; ++I)
		{
			double U = 0.5, V = 0.5;
			FilmSpot(I, U, V);
			OutSpot[2 * (First + static_cast<size_t>(I))] = static_cast<float>(U);
			OutSpot[2 * (First + static_cast<size_t>(I)) + 1] = static_cast<float>(V);
		}
		SpotsMoved[Slot] = 0;
	}

	bool Battle::TightenOne(size_t Slot, const View& Eye)
	{
		constexpr int MostSides = 64;
		if (Sides < FilmCuts::Ways || Sides > MostSides || Sides % 4 != 0)
		{
			return false; // (twelve corners need twelve points of rim)
		}
		const float* Told = &AllFilm[Slot * FilmTold];
		const int Kind = static_cast<int>(Told[0] + 0.5f);
		if (Kind < 1 || Kind >= FilmCuts::Kinds)
		{
			return false;
		}
		const size_t First = Slot * static_cast<size_t>(PointsPerPuff);
		Vec* At = &AllOut[First];
		uint8_t* Ink = &AllRgba[First * 4];
		// (its corners: the foot's left, the foot's right, the top's right, the top's left)
		const Vec* Rim = At + 1 + Sides;
		const int Quarter = Sides / 4;
		const Vec FootL = Rim[0], FootR = Rim[Quarter], TopR = Rim[2 * Quarter], TopL = Rim[3 * Quarter], Middle = At[0];
		// (how many pixels it is across the way it is narrowest, as the eye sees it)
		const Vec To = Middle - Eye.Eye;
		const double Away = To.Length();
		if (!(Away > 1e-6) || !std::isfinite(Away))
		{
			return false;
		}
		const Vec In = To * (1.0 / Away);
		auto Seen = [&In](const Vec& Way) { return Way - In * Way.Dot(In); };
		const Vec Wide = Seen((FootR - FootL + TopR - TopL) * 0.5), High = Seen((TopL - FootL + TopR - FootR) * 0.5);
		const double Longest = std::max(Wide.Length(), High.Length());
		if (!(Longest > 1e-9) || Wide.Cross(High).Length() / Longest * Eye.PixelsPerRadian < FilmCuts::LeastPx * Away)
		{
			return false;
		}
		// Which two pictures it shows, blended, as the materials choose them; and how far it is eaten away.
		const FilmCuts::Film& Film = FilmCuts::Films[Kind];
		const double Frame = Told[1] + 0.01;
		if (!(Frame >= 0.0) || !(Frame < 1.0e6))
		{
			return false;
		}
		int One = static_cast<int>(Frame), Two = One + 1;
		if (Kind == 7)
		{
			One = std::min(One, Film.Pictures - 1);
			Two = std::min(Two, Film.Pictures - 1);
		}
		else if (Kind == 8)
		{
			One = std::min(One, Film.Pictures - 1);
			Two = One / 32 * 32 + (One % 32 + 1) % 32;
		}
		else
		{
			One %= Film.Pictures;
			Two = (One + 1) % Film.Pictures;
		}
		int Depth = 0;
		while (Depth + 1 < Film.Depths && Film.Eaten[Depth + 1] <= Told[4])
		{
			++Depth;
		}
		const FilmCuts::Table& Table = FilmCuts::All();
		const float *Is = &Table.Reach[Table.Starts[Kind] + static_cast<size_t>(One * Film.Depths + Depth) * FilmCuts::Ways], *Next = &Table.Reach[Table.Starts[Kind] + static_cast<size_t>(Two * Film.Depths + Depth) * FilmCuts::Ways];
		double Reach[FilmCuts::Ways];
		for (int K = 0; K < FilmCuts::Ways; ++K)
		{
			Reach[K] = std::max(Is[K], Next[K]);
		}
		if (Reach[0] <= FilmCuts::Nothing)
		{
			// (nothing of it shows: folded away)
			for (int I = 0; I < PointsPerPuff; ++I)
			{
				At[I] = Middle;
				Ink[4 * I + 3] = 0;
			}
			return false;
		}
		// The corners, each where two neighbouring ways' ends meet, in the picture: across from its left, down from its top.
		// (told in steps the graphics chip's half-length numbers hold exactly, so that the picture never slides on the piece)
		auto Held = [](double Place) { return std::floor(Place * 2048.0 + 0.5) * (1.0 / 2048.0); };
		double U[MostSides], V[MostSides], MidU = 0.0, MidV = 0.0;
		for (int K = 0; K < Sides; ++K)
		{
			// (round the way the whole piece's rim goes, from the foot's left on by the right: turned over it would be a back,
			// which a material of one side does not draw. A rim of more points than corners has the last one over)
			const int A = (FilmCuts::FootLeft + FilmCuts::Ways - std::min(K, FilmCuts::Ways - 1)) % FilmCuts::Ways, B = (A + 1) % FilmCuts::Ways;
			U[K] = Held(std::clamp(0.5 + (Reach[A] * Table.Sin[B] - Reach[B] * Table.Sin[A]) * Table.Over, 0.0, 1.0));
			V[K] = Held(std::clamp(0.5 + (Reach[B] * Table.Cos[A] - Reach[A] * Table.Cos[B]) * Table.Over, 0.0, 1.0));
			MidU += U[K] / Sides;
			MidV += V[K] / Sides;
		}
		MidU = Held(MidU);
		MidV = Held(MidV);
		// (most pieces are flat and of one colour: their points need only be moved)
		const Vec Centre = (FootL + TopR) * 0.5;
		const double Slack = 1.0e-8 * (TopR - FootL).Dot(TopR - FootL);
		auto Same = [Slack](const Vec& A, const Vec& B) { const Vec Off = A - B; return Off.Dot(Off) <= Slack; };
		// (a point of each side, where FilmSpot has it: a third of the way along at twelve points of rim)
		const int Half = Quarter / 2;
		const double On = static_cast<double>(Half) / Quarter;
		auto Between = [On](const Vec& From, const Vec& End) { return From + (End - From) * On; };
		if (!(Same((FootR + TopL) * 0.5, Centre) && Same(Middle, Centre) && Same(Rim[Half], Between(FootL, FootR)) && Same(Rim[Quarter + Half], Between(FootR, TopR))
			&& Same(Rim[2 * Quarter + Half], Between(TopR, TopL)) && Same(Rim[3 * Quarter + Half], Between(TopL, FootL))))
		{
			return false; // (a bent one, a flame that leans: with its points elsewhere it would bend a little otherwise at every picture)
		}
		float* Spot = &OutSpot[2 * First];
		auto Tell = [&](int I, double AtU, double AtV)
		{
			Spot[2 * I] = static_cast<float>(AtU);
			Spot[2 * I + 1] = static_cast<float>(AtV);
		};
		bool bFlat = true;
		for (int I = 1; bFlat && I < PointsPerPuff; ++I)
		{
			bFlat = std::memcmp(Ink, Ink + 4 * I, 4) == 0;
		}
		if (bFlat)
		{
			const Vec Across = FootR - FootL, Down = FootL - TopL;
			auto Put = [&](int I, double AtU, double AtV)
			{
				At[I] = TopL + Across * AtU + Down * AtV;
				Tell(I, AtU, AtV);
			};
			Put(0, MidU, MidV);
			for (int K = 0; K < Sides; ++K)
			{
				Put(1 + K, Held(0.5 * (U[K] + MidU)), Held(0.5 * (V[K] + MidV)));
				Put(1 + Sides + K, U[K], V[K]);
			}
			return true;
		}
		// Any other: each point where the piece as it was laid has that place of the picture, with the colour it has there.
		Vec Was[1 + 2 * MostSides];
		uint8_t InkWas[4 * (1 + 2 * MostSides)];
		std::copy(At, At + PointsPerPuff, Was);
		std::copy(Ink, Ink + 4 * PointsPerPuff, InkWas);
		auto Put = [&](int I, double AtU, double AtV)
		{
			const double X = 2.0 * AtU - 1.0, Y = 2.0 * AtV - 1.0, Far = std::max(std::fabs(X), std::fabs(Y));
			Tell(I, AtU, AtV);
			// (where round the border it lies, as FilmSpot goes round it, and between which two rings)
			double Along = 0.0;
			if (Far > 1e-9)
			{
				const double Bx = 0.5 * (X / Far + 1.0), By = 0.5 * (Y / Far + 1.0);
				Along = Y >= Far ? Bx : X >= Far ? 2.0 - By : -Y >= Far ? 3.0 - Bx : 3.0 + By;
			}
			const double Step = std::clamp(Along * Quarter, 0.0, static_cast<double>(Sides));
			const int K0 = static_cast<int>(Step) % Sides, K1 = (K0 + 1) % Sides;
			const double Part = Step - std::floor(Step);
			const bool bHeart = Far <= 0.5;
			const double Rise = bHeart ? 2.0 * Far : std::min(2.0 * Far - 1.0, 1.0);
			const int High0 = (bHeart ? 1 : 1 + Sides) + K0, High1 = (bHeart ? 1 : 1 + Sides) + K1, Low0 = bHeart ? 0 : 1 + K0, Low1 = bHeart ? 0 : 1 + K1;
			const double Shares[4] = { (1.0 - Rise) * (1.0 - Part), (1.0 - Rise) * Part, Rise * (1.0 - Part), Rise * Part };
			const int From[4] = { Low0, Low1, High0, High1 };
			At[I] = Was[From[0]] * Shares[0] + Was[From[1]] * Shares[1] + Was[From[2]] * Shares[2] + Was[From[3]] * Shares[3];
			for (int C = 0; C < 4; ++C)
			{
				double Sum = 0.5;
				for (int Corner = 0; Corner < 4; ++Corner)
				{
					Sum += Shares[Corner] * static_cast<double>(InkWas[4 * From[Corner] + C]);
				}
				Ink[4 * I + C] = static_cast<uint8_t>(std::clamp(Sum, 0.0, 255.0));
			}
		};
		Put(0, MidU, MidV);
		for (int K = 0; K < Sides; ++K)
		{
			Put(1 + K, Held(0.5 * (U[K] + MidU)), Held(0.5 * (V[K] + MidV)));
			Put(1 + Sides + K, U[K], V[K]);
		}
		return true;
	}
