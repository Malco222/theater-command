#pragma once

// The film maker's painter: a frame of the fight in one linear light. The field, the men and the vehicles share one
// depth and the sun's maps; each spot is lit by the field painter's own sums (LandFieldPicture's Shade, copied here so
// that rows can be shared out and the flashes' lamps and the near dark added); the effects kit's pieces and the hooks'
// cards are laid over it far to near, as tools/battle-fx/preview/fxpreview.cpp lays them, with the haze of their
// distance; then the game's tone, spot by spot, and the pixels averaged.
//
// Included by land_film.cpp after film_fight.h.

#include "film_cards.h"

namespace LandFilm
{
	/** A power of a number of 0 to 1, read from a list. */
	struct Curve
	{
		float Of[1026];
		explicit Curve(double P)
		{
			for (int K = 0; K < 1026; ++K) Of[K] = static_cast<float>(std::pow(K / 1024.0, P));
		}
		float operator()(float V) const
		{
			const float X = std::clamp(V, 0.0f, 1.0f) * 1024.0f;
			const int K = static_cast<int>(X);
			return Of[K] + (Of[K + 1] - Of[K]) * (X - static_cast<float>(K));
		}
	};

	inline float Ramp(float A, float C, float X)
	{
		const float U = std::clamp((X - A) / (C - A), 0.0f, 1.0f);
		return U * U * (3.0f - 2.0f * U);
	}

	/** A film's sheet of pictures. */
	struct FilmPic
	{
		const Pic* P = nullptr;
		int Across = 8, Down = 8;
		int First = 0, All = 64;    // (the film's own pictures on it: from First on, All of them)
		/** One picture at a place on it: the level as the chip takes it, Lv. */
		void Read(int Picture, float U, float V, int Lv, float Into[4]) const
		{
			const Pic::Level& L = P->L[static_cast<size_t>(Lv)];
			Picture += First;
			const float X = (static_cast<float>(Picture % Across) + std::clamp(U, 0.004f, 0.996f)) / static_cast<float>(Across), Y = (static_cast<float>(Picture / Across) + std::clamp(V, 0.004f, 0.996f)) / static_cast<float>(Down);
			Pic::One(L, X, Y, false, Into);
		}
		int LevelFor(double Dots) const
		{
			// (never a copy so small that a picture is fewer than four dots across: its neighbours would run into it)
			int Most = 0;
			while (Most + 1 < static_cast<int>(P->L.size()) && P->L[static_cast<size_t>(Most) + 1].W / Across >= 4 && P->L[static_cast<size_t>(Most) + 1].H / Down >= 4) ++Most;
			return std::clamp(static_cast<int>(std::lround(std::log2(std::max(Dots, 1.0)))), 0, Most);
		}
	};

	struct Look
	{
		int Wide = 1280, High = 544, S = 2; // (the picture; the spots across a pixel)
		bool bEffects = true, bCards = true, bNearDark = true, bSpread = true;
		bool bEach = false;                 // (the ground worked out at every spot, not once a pixel)
		double Grain = 0.25;                // (the game camera's film grain, 0 none)
		double EffectsLight = 0.55;         // (what a bare colour of the kit's is in the picture's linear light: the game's stop)
		double Dark = 0.85;                 // (how dark the near dark may go)
		double Clear = 6.0;                 // (no corn stalks of the lens's own within so far of it: their grains are flat plates close by)
		double Sway = 1.0;                  // (the wind in the growth: the game's -TheaterLandWind=)
		double Sunlit[2] = { -1.0, -1.0 };  // (the place that lies in the sun between the clouds' shadows; else as the game opens)
		double Room = 0.9;                  // (nor any other small growth within this of it)
	};

	struct Times
	{
		double Step = 0, Suns = 0, Field = 0, Units = 0, Dark = 0, Light = 0, Effects = 0, Tone = 0, All = 0;
		size_t FieldTris = 0, UnitTris = 0, Things = 0, Puffs = 0, Cards = 0;
	};

	class Painter
	{
	public:
		Fight& B;
		Look Is;
		Units Folk;
		SunMaps Suns;
		Times Took;

		Painter(Fight& In, const Look& InLook, const std::string& Tools) : B(In), Is(InLook)
		{
			Folk.Ground = B.Dirt;
			Folk.Weave = &PngOf(B.Content + "/Models/Soldiers/Cloth/T_Cloth_Weave.png");
			Folk.Steel = &PngOf(Tools + "/land_armour/T_ArmourSteel.png");
			Folk.MudPic = &PngOf(Tools + "/land_armour/T_ArmourMud.png");
			Sheets[0] = { &PngOf(Tools + "/battle_fire/T_LandFire.png"), 8, 8, 0, 64 };
			Sheets[1] = { &PngOf(Tools + "/sea_fire/T_SeaFire.png"), 16, 16, 128, 128 }; // (its lower half, square pictures of a column of smoke)
			Sheets[2] = { &PngOf(Tools + "/land_burst/T_LandBurst.png"), 16, 8, 0, 128 };
			Sheets[3] = { Sheets[1].P, 16, 8, 0, 64 }; // (its upper half, flames twice as high as wide)
			Sheets[4] = { &PngOf(Tools + "/land_muzzle/T_LandShot.png"), 8, 8, 0, 64 }; // (a gun's smoke: SetFilmShots)
			Sheets[5] = { &PngOf(Tools + "/land_plume/T_LandPlume.png"), 16, 4, 0, 64 }; // (a standing column on the skyline: Battle/LandVeil)
			Gain = static_cast<float>(B.Core.PictureGain());
			Wind.Begin(*B.G, B.Wind[0], B.Wind[1], Is.Sway);
			double C = 2000.0, M = 2.0;
			B.Book.Find("game.lamp_candela_at_full", C);
			B.Book.Find("game.max_lamps", M);
			Candela = C;
			MostLamps = std::clamp(static_cast<int>(M), 0, 4);
			std::printf("effects: picture gain %.2f, a lamp's candela %.0f, lamps %d, room for %d pieces\n", static_cast<double>(Gain), Candela, MostLamps, B.Core.Room());
		}

		View ViewOf(const Shot& S, double Jx = 0.0, double Jy = 0.0) const
		{
			View V;
			V.Eye = { S.Eye[0], S.Eye[1], S.Eye[2] };
			V.Fwd = Unit(V3{ S.Look[0], S.Look[1], S.Look[2] } - V.Eye);
			const V3 Rt = Unit(Cross(V.Fwd, { 0, 0, 1 })), Up = Cross(Rt, V.Fwd);
			const double R = S.Roll * Pi / 180.0;
			V.Right = Rt * std::cos(R) - Up * std::sin(R);
			V.Up = Up * std::cos(R) + Rt * std::sin(R);
			V.Tan = std::tan(0.5 * S.Fov * Pi / 180.0);
			V.W = Is.Wide * Is.S;
			V.H = Is.High * Is.S;
			if (Jx != 0.0 || Jy != 0.0)
			{
				// (looking a part of a pixel aside)
				const double Px = 2.0 * V.Tan / Is.Wide;
				V.Fwd = Unit(V.Fwd + V.Right * (Jx * Px) + V.Up * (Jy * Px));
				V.Right = Unit(V.Right - V.Fwd * Dot(V.Right, V.Fwd));
				V.Up = Cross(V.Right, V.Fwd);
			}
			return V;
		}

		/** The frame as bytes: Paint once, or a few times in turn (Part of Parts: moments of one open shutter, laid over
		 * each other), then Finish. The fight stands at the moment already (Fight::Step with this very view). */
		void Paint(const View& V, const V3& LookAt, int Frame, double Seconds, double HazeBy, int Part = 0, int Parts = 1)
		{
			const auto T0 = Clock::now();
			auto At = T0;
			const auto Lap = [&At]() {
				const double S = Since(At);
				At = Clock::now();
				return S;
			};
			if (Part == 0) Took = Times{};
			L = B.Lamp;
			Wind.Time = B.Now * Fight::Life;
			if (Is.Sunlit[0] >= 0.0)
			{
				// (the clouds' picture moved so that its clear disc lies over this place)
				const double Climb = (L.Base - B.G->HeightAt(Is.Sunlit[0], Is.Sunlit[1])) / std::max(L.Sun.Z, 0.15), Ux = (Is.Sunlit[0] + L.Sun.X * Climb) / 4000.0, Uy = (Is.Sunlit[1] + L.Sun.Y * Climb) / 4000.0;
				L.AnchorU = 0.5 - (Uy - std::floor(Uy));
				L.AnchorV = 0.5 - (Ux - std::floor(Ux));
			}
			if (std::getenv("LAND_PICTURE_FROM_ABOVE") && L.bGame)
			{
				// (the general's own lens over a hillside turned from the sun, as LandBattle's DayLook opens it)
				const double Taken = LandDay::SunTaken({ V.Eye.X, V.Eye.Y, V.Eye.Z }, { LookAt.X, LookAt.Y, LookAt.Z }, { L.Sun.X, L.Sun.Y, L.Sun.Z }, [this](double X, double Y) { return B.G->HeightAt(X, Y); });
				L.Lens *= std::pow(2.0, LandDay::SlopeOpens(Taken, L.Sun.Z, L.Open, L.Share, L.Snow));
			}
			const Moment Mo = MomentOf(V, Frame, Seconds);
			L.Beta *= HazeBy * (Is.bCards ? Haze(Mo) : 1.0);

			// ---- the sun's maps
			const double High = std::max(0.3, V.Eye.Z - B.G->HeightAt(V.Eye.X, V.Eye.Y));
			for (const std::array<double, 3>& H : B.NewHoles) Suns.Mend(*B.G, V.Eye, H[0], H[1], H[2] + 1.0);
			B.NewHoles.clear();
			// (the shadows stand for the whole of an open shutter)
			if (Part == 0)
			{
				Suns.Lay(*B.G, L, V.Eye, V.Fwd, High, std::max(B.F.Width(), B.F.Depth()));
				Suns.BlankMoving();
			}
			std::vector<LandField::Placed> Clutter = B.ClutterRound(V.Eye);
			// (and the box round what a long lens looks at, LandCarpet's LookHalf)
			if (const V3 Off = LookAt - V.Eye; std::hypot(Off.X, Off.Y) > LandCarpet::Squares::LookApart) AddLooked(LookAt, V.Eye, Clutter);
			std::erase_if(Clutter, [&](const LandField::Placed& P) { return std::hypot(P.X - V.Eye.X, P.Y - V.Eye.Y) < (P.Kind == LandField::Base::Stalks ? Is.Clear : Is.Room); });
			if (Part == 0) CornShades(Clutter, V);
			Folk.Begin();
			B.Give(Folk, V, 1.6 / Is.S);
			Folk.MakeAll();
			if (Part == 0)
				for (SunMap& M : Suns.Maps) Folk.Throw(M);
			Took.Suns += Lap();

			// ---- the field
			if (T.W != V.W || T.H != V.H) T.Init(V.W, V.H, false);
			else Wipe();
			Scene Sc;
			Gather(Sc, *B.G, V, V.Eye, 700.0, false, Clutter);
			for (int P = 0; P < B.Ruts.Patches(); ++P)
				for (const LandField::Mesh& M : B.Ruts.PatchAt(P).Sections)
				{
					if (M.Empty()) continue;
					Draw D;
					D.M = &M;
					D.Mat = MatGround;
					Sc.Draws.push_back(D);
				}
			for (int P = 0; P < B.Fires.Patches(); ++P)
			{
				if (B.Fires.Skin(P).Triangles.empty()) continue;
				Draw D;
				D.M = &B.Fires.Skin(P);
				// (on the fields' own paint with the share of each point that is its own, as the game's SendBurnt hands it on: black
				// ground and straw meet by the clod there and not as one smear)
				if (GroundSurface().bOn && !GroundSurface().Map.Paint.empty())
				{
					Unpainted& Thin = Charred[P];
					Thin.Burnt = { { 0u, static_cast<uint32_t>(D.M->Points()) } };
					B.G->UnpaintLaid(*D.M, ThrownOn(*B.G), Thin);
					D.Thin = &Thin;
				}
				D.Mat = D.Thin ? MatField : MatGround;
				Sc.Draws.push_back(D);
			}
			Took.FieldTris = Sc.Tris;
			LandFilm::Lay(T, V, Sc.Draws, true, &Wind);
			Took.Field += Lap();

			// ---- the men and the vehicles
			Folk.Draw(T, V);
			Took.UnitTris = Folk.TrisSeen;
			Took.Things = Folk.Count;
			Took.Units += Lap();

			if (Is.bNearDark) NearDark(V);
			Took.Dark += Lap();
			TheaterFx::Battle::Lamp Lit[4];
			const int Lamps = Is.bEffects ? B.Core.Lamps(B.Now * Fight::Life, Lit, MostLamps, 1.0) : 0;
			LightAll(V, Lit, Lamps);
			Took.Light += Lap();

			std::vector<Card> Own;
			if (Is.bCards) Cards(Mo, Own);
			Took.Cards = Own.size();
			Took.Puffs = static_cast<size_t>(std::max(0, B.Puffs));
			Covered.assign(static_cast<size_t>(Is.Wide) * static_cast<size_t>(Is.High), 0.0f);
			LayPieces(V, Own);
			Took.Effects += Lap();
			Tone(Part == 0, 1.0f / static_cast<float>(Parts));
			Took.Tone += Lap();
			Took.All += Since(T0);
		}

		void Finish(int Frame, std::vector<uint8_t>& Out)
		{
			Out.resize(Acc.size());
			Hands().For((Is.High + 7) / 8, [&](int R) {
				for (int Py = R * 8; Py < std::min(Is.High, R * 8 + 8); ++Py)
				{
					uint32_t Seed = (static_cast<uint32_t>(Py) * 0x9E3779B1u ^ static_cast<uint32_t>(Frame + 7) * 0x85EBCA6Bu) | 1u;
					Seed = (Seed ^ (Seed >> 15)) * 0xC2B2AE35u | 1u;
					const auto Die = [&Seed]() {
						Seed ^= Seed << 13;
						Seed ^= Seed >> 17;
						Seed ^= Seed << 5;
						return static_cast<float>(Seed >> 8) / 16777216.0f;
					};
					for (int Px = 0; Px < Is.Wide; ++Px)
					{
						const size_t At = (static_cast<size_t>(Py) * static_cast<size_t>(Is.Wide) + static_cast<size_t>(Px)) * 3;
						float C[3] = { Acc[At], Acc[At + 1], Acc[At + 2] };
						if (Is.Grain > 0.0)
						{
							// (the film's grain, most in the middle greys)
							const float Y = 0.3f * C[0] + 0.6f * C[1] + 0.1f * C[2], G = (Die() + Die() + Die() - 1.5f) * static_cast<float>(Is.Grain) * 0.055f * std::sqrt(std::clamp(4.0f * Y * (1.0f - Y), 0.0f, 1.0f));
							for (float& Ch : C) Ch += G;
						}
						for (size_t Ch = 0; Ch < 3; ++Ch) Out[At + Ch] = static_cast<uint8_t>(std::clamp(C[Ch] * 255.0f + Die(), 0.0f, 255.0f));
					}
				}
			});
		}

		static Fight*& Fighting()
		{
			static Fight* One = nullptr;
			return One;
		}

	private:
		Target T;
		Light L;
		std::vector<float> Acc;     // (the picture, 0 to 1 as the screen has it, laid up from the shutter's moments)
		std::vector<float> Lin;     // (three a spot, before the tone)
		std::vector<float> Open;    // (a pixel's near dark: 1 open)
		std::vector<float> Covered; // (how much of a pixel is the kit's own fire and light)
		FilmPic Sheets[6];
		std::map<int, Unpainted> Charred; // (the burnt fields' skins as M_LandFields takes them, by their patch)
		float Gain = 1.0f;
		double Candela = 2000.0;
		int MostLamps = 2;
		Breeze Wind;
		std::vector<LandField::Placed> Looked;
		double LoX = 1e9, LoY = 1e9;

		Moment MomentOf(const View& V, int Frame, double Seconds) const
		{
			Moment M;
			const auto Of = [](const V3& P) { return P3{ P.X, P.Y, P.Z }; };
			M.Frame = Frame;
			M.Seconds = Seconds;
			M.T = B.Now;
			M.Life = B.Now * Fight::Life;
			M.Eye = Of(V.Eye);
			M.Fwd = Of(V.Fwd);
			M.Right = Of(V.Right);
			M.Up = Of(V.Up);
			M.TanHalf = V.Tan;
			M.Wide = Is.Wide;
			M.High = Is.High;
			M.Sun = Of(L.Sun);
			M.Wind = { B.Wind[0], B.Wind[1], 0.0 };
			M.Haze = { L.HazeCol[0] / L.Exposure * 0.82, L.HazeCol[1] / L.Exposure * 0.82, L.HazeCol[2] / L.Exposure * 0.82 };
			M.Sight = 3.912 / std::max(1e-6, B.Lamp.Beta);
			M.Dark = std::clamp((0.12 - L.Sun.Z) / 0.30, 0.0, 1.0);
			M.FieldWide = B.F.Width();
			M.FieldDeep = B.F.Depth();
			M.Battle = B.Name;
			M.Fields = B.bFieldFires ? &B.Fires : nullptr;
			M.Pall = &B.Pall;
			Fighting() = &B;
			M.GroundAt = [](double X, double Y) { return Fighting()->G->HeightAt(X, Y); };
			return M;
		}

		void Wipe()
		{
			const int Rows = (T.H + Strip - 1) / Strip;
			Hands().For(Rows, [&](int R) {
				const size_t A = static_cast<size_t>(R) * Strip * static_cast<size_t>(T.W), Z = std::min(static_cast<size_t>(T.W) * static_cast<size_t>(T.H), A + static_cast<size_t>(Strip) * static_cast<size_t>(T.W));
				std::fill(T.Depth.begin() + static_cast<std::ptrdiff_t>(A), T.Depth.begin() + static_cast<std::ptrdiff_t>(Z), Empty);
				std::fill(T.Whole.begin() + static_cast<std::ptrdiff_t>(A), T.Whole.begin() + static_cast<std::ptrdiff_t>(Z), static_cast<uint8_t>(255));
				std::fill(T.Lit.begin() + static_cast<std::ptrdiff_t>(2 * A), T.Lit.begin() + static_cast<std::ptrdiff_t>(2 * Z), static_cast<uint8_t>(0));
				std::fill(T.Bough.begin() + static_cast<std::ptrdiff_t>(A), T.Bough.begin() + static_cast<std::ptrdiff_t>(Z), static_cast<uint8_t>(0));
			});
		}

		void AddLooked(const V3& At, const V3& Eye, std::vector<LandField::Placed>& Clutter)
		{
			const double Side = LandCarpet::Squares::Side, Half = LandCarpet::Squares::LookHalf;
			const double X0 = std::floor((At.X - Half) / Side) * Side, Y0 = std::floor((At.Y - Half) / Side) * Side;
			if (X0 != LoX || Y0 != LoY)
			{
				LoX = X0;
				LoY = Y0;
				Looked.clear();
				B.G->Clutter(X0, Y0, X0 + Side * std::ceil(2.0 * Half / Side + 1.0), Y0 + Side * std::ceil(2.0 * Half / Side + 1.0), Looked);
			}
			// (none twice: the eye's own box has those near it)
			const double Reach = B.G->BaseOf(LandField::Base::Wheat).bGrass ? LandGrass::LaidTo : LandCarpet::Squares::EyeHalf;
			const double Ex0 = std::floor((Eye.X - Reach) / Side) * Side, Ex1 = (std::floor((Eye.X + Reach) / Side) + 1.0) * Side, Ey0 = std::floor((Eye.Y - Reach) / Side) * Side, Ey1 = (std::floor((Eye.Y + Reach) / Side) + 1.0) * Side;
			for (const LandField::Placed& P : Looked)
				if (!(P.X >= Ex0 && P.X < Ex1 && P.Y >= Ey0 && P.Y < Ey1) && !B.Holes->Holes.Bare(P.X, P.Y) && !B.Ruts.Flat(P.X, P.Y) && !B.Fires.Bare(P.X, P.Y)) Clutter.push_back(P);
		}

		/** The corn within 25 m of the eye casts its shadow in the game: into the maps of what moves, as it goes with the eye. */
		void CornShades(const std::vector<LandField::Placed>& Clutter, const View& V)
		{
			std::vector<Draw> Draws;
			for (const LandField::Placed& P : Clutter)
			{
				if (P.Kind != LandField::Base::Wheat && P.Kind != LandField::Base::Stalks) continue;
				if (std::hypot(P.X - V.Eye.X, P.Y - V.Eye.Y) >= 25.0) continue;
				const LandField::BaseMesh& Bm = B.G->BaseOf(P.Kind);
				const LandField::Mesh& M = Bm.Near;
				Draw D;
				D.bPlaced = true;
				D.X = P.X;
				D.Y = P.Y;
				D.Z = P.Z;
				D.C = std::cos(P.Yaw);
				D.S = std::sin(P.Yaw);
				D.Scale = P.Scale;
				D.ScaleZ = P.ScaleZ;
				D.LeanX = P.LeanX;
				D.LeanY = P.LeanY;
				D.Mat = MatLeaves;
				if (Bm.bGrass && !Bm.Cards.Empty() && GrassPicture().Ok())
				{
					Draw C = D;
					C.M = &Bm.Cards;
					C.Cards = &GrassPicture();
					Draws.push_back(C);
				}
				if (M.Empty()) continue;
				D.M = &M;
				Draws.push_back(D);
			}
			if (Draws.empty()) return;
			for (int K = 0; K < 2; ++K)
			{
				SunMap& M = Suns.Maps[K];
				Target Into;
				Into.W = Into.H = Suns.Side;
				Into.bDepthOnly = true;
				Into.Depth.swap(M.Moving);
				LandFilm::Lay(Into, M.Still.V, Draws, false, &Wind);
				Into.Depth.swap(M.Moving);
			}
		}

		// ---- the near dark: what stands round a place hides the sky from it (the game camera's own, on the sky's light)

		void NearDark(const View& V)
		{
			const int W = Is.Wide, H = Is.High, S = Is.S;
			Open.assign(static_cast<size_t>(W) * static_cast<size_t>(H), 1.0f);
			std::vector<float> Raw(Open.size(), 1.0f), Dp(Open.size());
			const int Rows = (H + 7) / 8;
			Hands().For(Rows, [&](int R) {
				for (int Y = R * 8; Y < std::min(H, R * 8 + 8); ++Y)
					for (int X = 0; X < W; ++X) Dp[static_cast<size_t>(Y) * static_cast<size_t>(W) + static_cast<size_t>(X)] = T.Depth[static_cast<size_t>(Y * S + S / 2) * static_cast<size_t>(T.W) + static_cast<size_t>(X * S + S / 2)];
			});
			// (a place in the lens's own frame, from its pixel and its depth)
			const float Kx = static_cast<float>(2.0 * V.Tan / W);
			const auto Place = [&](int X, int Y, float Z) { return std::array<float, 3>{ (static_cast<float>(X) + 0.5f - 0.5f * static_cast<float>(W)) * Kx * Z, (0.5f * static_cast<float>(H) - static_cast<float>(Y) - 0.5f) * Kx * Z, Z }; };
			constexpr float Reach = 1.3f;
			constexpr int Looks = 12;
			Hands().For(Rows, [&](int R) {
				for (int Y = R * 8; Y < std::min(H, R * 8 + 8); ++Y)
					for (int X = 0; X < W; ++X)
					{
						const size_t K = static_cast<size_t>(Y) * static_cast<size_t>(W) + static_cast<size_t>(X);
						const float Z = Dp[K];
						if (!(Z < 400.0f)) continue;
						const float Px = Reach / (Kx * Z);
						if (Px < 1.5f) continue;
						const std::array<float, 3> P = Place(X, Y, Z);
						// (its facing, from the nearer of its neighbours each way)
						const auto Step = [&](int Dx, int Dy) {
							const int Xa = std::clamp(X - Dx, 0, W - 1), Xb = std::clamp(X + Dx, 0, W - 1), Ya = std::clamp(Y - Dy, 0, H - 1), Yb = std::clamp(Y + Dy, 0, H - 1);
							const float Za = Dp[static_cast<size_t>(Ya) * static_cast<size_t>(W) + static_cast<size_t>(Xa)], Zb = Dp[static_cast<size_t>(Yb) * static_cast<size_t>(W) + static_cast<size_t>(Xb)];
							const bool bA = std::fabs(Za - Z) < std::fabs(Zb - Z);
							const std::array<float, 3> Q = bA ? Place(Xa, Ya, Za) : Place(Xb, Yb, Zb);
							const float Sg = bA ? -1.0f : 1.0f;
							return std::array<float, 3>{ (Q[0] - P[0]) * Sg, (Q[1] - P[1]) * Sg, (Q[2] - P[2]) * Sg };
						};
						const std::array<float, 3> A = Step(1, 0), C = Step(0, 1);
						std::array<float, 3> N{ A[1] * C[2] - A[2] * C[1], A[2] * C[0] - A[0] * C[2], A[0] * C[1] - A[1] * C[0] };
						const float Ln = std::sqrt(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]);
						if (!(Ln > 1e-12f) || !std::isfinite(Ln)) continue;
						const float Turn = N[0] * P[0] + N[1] * P[1] + N[2] * P[2] > 0.0f ? -1.0f : 1.0f;
						for (float& Nc : N) Nc *= Turn / Ln;
						const float Noise = std::fmod(52.9829189f * std::fmod(0.06711056f * static_cast<float>(X) + 0.00583715f * static_cast<float>(Y), 1.0f), 1.0f);
						const float Most = std::min(Px, 90.0f);
						float Sum = 0.0f;
						for (int I = 0; I < Looks; ++I)
						{
							const float Far = std::sqrt((static_cast<float>(I) + 0.5f) / Looks) * Most, An = (static_cast<float>(I) * 2.39996f) + Noise * 6.2831853f;
							const int Qx = X + static_cast<int>(std::lround(std::cos(An) * Far)), Qy = Y + static_cast<int>(std::lround(std::sin(An) * Far));
							if (Qx < 0 || Qy < 0 || Qx >= W || Qy >= H) continue;
							const float Zq = Dp[static_cast<size_t>(Qy) * static_cast<size_t>(W) + static_cast<size_t>(Qx)];
							if (!(Zq < 1e8f)) continue;
							const std::array<float, 3> Q = Place(Qx, Qy, Zq);
							const float D0 = Q[0] - P[0], D1 = Q[1] - P[1], D2 = Q[2] - P[2], Ld = std::sqrt(D0 * D0 + D1 * D1 + D2 * D2) + 1e-5f;
							const float Up = (D0 * N[0] + D1 * N[1] + D2 * N[2]) / Ld - 0.12f;
							if (Up > 0.0f) Sum += Up * std::clamp(1.0f - (Ld * Ld) / (Reach * Reach * 2.2f), 0.0f, 1.0f);
						}
						Raw[K] = std::clamp(1.0f - 2.1f * Sum / Looks, 0.0f, 1.0f);
					}
			});
			// (smoothed over a few pixels of one face)
			Hands().For(Rows, [&](int R) {
				for (int Y = R * 8; Y < std::min(H, R * 8 + 8); ++Y)
					for (int X = 0; X < W; ++X)
					{
						const size_t K = static_cast<size_t>(Y) * static_cast<size_t>(W) + static_cast<size_t>(X);
						const float Z = Dp[K];
						if (!(Z < 400.0f)) continue;
						float Sum = 0.0f, Of = 0.0f;
						for (int Dy = -2; Dy <= 2; ++Dy)
							for (int Dx = -2; Dx <= 2; ++Dx)
							{
								const int Qx = X + Dx, Qy = Y + Dy;
								if (Qx < 0 || Qy < 0 || Qx >= W || Qy >= H) continue;
								const size_t Kq = static_cast<size_t>(Qy) * static_cast<size_t>(W) + static_cast<size_t>(Qx);
								const float We = 1.0f / (1.0f + 30.0f * std::fabs(Dp[Kq] - Z) / (0.02f * Z + 0.1f));
								if (!(We > 0.0f)) continue;
								Sum += Raw[Kq] * We;
								Of += We;
							}
						const float Got = Of > 0.0f ? Sum / Of : 1.0f, Fade = std::clamp((400.0f - Z) / 150.0f, 0.0f, 1.0f);
						Open[K] = 1.0f - (1.0f - Got) * static_cast<float>(Is.Dark) * Fade;
					}
			});
		}

		// ---- the light

		struct LampAt
		{
			V3 At;
			double Col[3] = {}, R = 30.0;
		};

		double Clouded(const V3& P) const
		{
			const Air& Ai = AirAsked();
			if (Ai.Dark < 0.0 || L.Cover < 0.05) return 1.0;
			const double Climb = (L.Base - P.Z) / std::max(L.Sun.Z, 0.15);
			const double QX = P.X + L.Sun.X * Climb, QY = P.Y + L.Sun.Y * Climb;
			const double CU = QY / 4000.0 + L.AnchorU, CV = QX / 4000.0 + L.AnchorV;
			const double Inside = (AirAt(CU, CV, 0) - 0.5) * 800.0;
			const double Kept = std::clamp((std::min(0.8 * L.Cover, 0.4) / 0.41 - AirAt(CU, CV, 2)) * 255.0, 0.0, 1.0);
			const double Ramp = std::clamp(Inside / 30.0 + 0.5, 0.0, 1.0);
			return 1.0 - Ramp * Ramp * (3.0 - 2.0 * Ramp) * Kept * (1.0 - Ai.Dark);
		}

		void LightAll(const View& V, const TheaterFx::Battle::Lamp* Lit, int Lamps)
		{
			const int W = T.W, H = T.H, S = Is.S;
			Lin.resize(static_cast<size_t>(W) * static_cast<size_t>(H) * 3);
			std::vector<LampAt> Near;
			for (int K = 0; K < Lamps; ++K)
			{
				if (Lit[K].Strength <= 0.0) continue;
				LampAt A;
				A.At = { Lit[K].At.X, Lit[K].At.Y, Lit[K].At.Z };
				A.R = Lit[K].Radius;
				const double By = 0.589 * Lit[K].Strength * Candela / Pi;
				A.Col[0] = Lit[K].Col.R * By;
				A.Col[1] = Lit[K].Col.G * By;
				A.Col[2] = Lit[K].Col.B * By;
				Near.push_back(A);
			}
			Hands().For((Is.High + 7) / 8, [&](int R) {
				for (int Py = R * 8; Py < std::min(Is.High, R * 8 + 8); ++Py)
					for (int Px = 0; Px < Is.Wide; ++Px)
					{
						const double Dim = Is.bNearDark ? Open[static_cast<size_t>(Py) * static_cast<size_t>(Is.Wide) + static_cast<size_t>(Px)] : 1.0;
						bool bSky = true;
						for (int A = 0; A < S && bSky; ++A)
							for (int C = 0; C < S && bSky; ++C) bSky = T.Depth[static_cast<size_t>(Py * S + A) * static_cast<size_t>(W) + static_cast<size_t>(Px * S + C)] == Empty;
						if (bSky)
						{
							double Sky[3];
							SkyOf(L, V.Eye, V.RayOf((Px + 0.5) * S, (Py + 0.5) * S), Sky);
							for (int A = 0; A < S; ++A)
								for (int C = 0; C < S; ++C)
									for (int Ch = 0; Ch < 3; ++Ch) Lin[(static_cast<size_t>(Py * S + A) * static_cast<size_t>(W) + static_cast<size_t>(Px * S + C)) * 3 + static_cast<size_t>(Ch)] = static_cast<float>(Sky[Ch]);
							continue;
						}
						if (S > 1 && !Is.bEach && OneFace(Px, Py))
						{
							// (all of one piece of ground: lit once, for the whole pixel)
							double Out[3];
							OneSpot(V, Px * S + S / 2, Py * S + S / 2, Dim, Near, Out, S * 0.8);
							for (int A = 0; A < S; ++A)
								for (int C = 0; C < S; ++C)
									for (int Ch = 0; Ch < 3; ++Ch) Lin[(static_cast<size_t>(Py * S + A) * static_cast<size_t>(W) + static_cast<size_t>(Px * S + C)) * 3 + static_cast<size_t>(Ch)] = static_cast<float>(Out[Ch]);
							continue;
						}
						for (int A = 0; A < S; ++A)
							for (int C = 0; C < S; ++C)
							{
								const int X = Px * S + C, Y = Py * S + A;
								double Out[3];
								OneSpot(V, X, Y, Dim, Near, Out);
								float* To = &Lin[(static_cast<size_t>(Y) * static_cast<size_t>(W) + static_cast<size_t>(X)) * 3];
								for (int Ch = 0; Ch < 3; ++Ch) To[Ch] = static_cast<float>(Out[Ch]);
							}
					}
			});
			(void)H;
		}

		/** Whether a pixel's spots are all of the field's own ground, one smooth piece of it. */
		bool OneFace(int Px, int Py) const
		{
			const int S = Is.S;
			const size_t K0 = static_cast<size_t>(Py * S) * static_cast<size_t>(T.W) + static_cast<size_t>(Px * S);
			const float Z = T.Depth[K0];
			float Lo = Z, Hi = Z;
			for (int A = 0; A < S; ++A)
				for (int C = 0; C < S; ++C)
				{
					const size_t K = K0 + static_cast<size_t>(A) * static_cast<size_t>(T.W) + static_cast<size_t>(C);
					if (T.Depth[K] == Empty || T.Mat[K] != MatField || Folk.Ids[K] != 0) return false;
					Lo = std::min(Lo, T.Depth[K]);
					Hi = std::max(Hi, T.Depth[K]);
					const float* A0 = &T.Normal[K0 * 3], *A1 = &T.Normal[K * 3];
					if (A0[0] * A1[0] + A0[1] * A1[1] + A0[2] * A1[2] < 0.985f * std::sqrt((A0[0] * A0[0] + A0[1] * A0[1] + A0[2] * A0[2]) * (A1[0] * A1[0] + A1[1] * A1[1] + A1[2] * A1[2]))) return false;
				}
			return Hi - Lo < 0.12f * Z;
		}

		/** A spot's light: LandFieldPicture's Shade for the field, the engine's plain lit surface for a man or a vehicle. */
		void OneSpot(const View& V, int X, int Y, double Dim, const std::vector<LampAt>& Near, double (&Out)[3], double Wide = 1.0) const
		{
			const size_t K = static_cast<size_t>(Y) * static_cast<size_t>(T.W) + static_cast<size_t>(X);
			if (T.Depth[K] == Empty)
			{
				SkyOf(L, V.Eye, V.RayOf(X + 0.5, Y + 0.5), Out);
				return;
			}
			const V3 P = V.FromSample(X + 0.5, Y + 0.5, T.Depth[K]);
			const V3 Ray = Unit(P - V.Eye);
			if (const uint32_t Id = Folk.Ids[K])
			{
				Stuff M = Folk.At(Id, X, Y, V, T.Depth[K]);
				if (Dot(M.N, Ray) > 0.15) M.N = Unit(M.N - Ray * (Dot(M.N, Ray)));
				const double Sun = Suns.Lit(P, M.N, 1.0, true) * Clouded(P);
				const double NL = std::max(0.0, Dot(M.N, L.Sun)), Hid = Dim * M.Shade;
				const Sheen G = SheenOf(M.N, Ray, L.Sun, M.Shine, M.Rough);
				const Sheen Gm = M.Metal > 0.01 ? SheenOf(M.N, Ray, L.Sun, 12.5, M.Rough) : Sheen{};
				for (int C = 0; C < 3; ++C)
				{
					const double A = M.Colour[C] * (1.0 - M.Metal);
					const double SkyIn = L.Sky[C] * (0.55 + 0.45 * M.N.Z) + L.Bounce[C] * (0.5 - 0.5 * M.N.Z);
					Out[C] = A * (L.SunCol[C] * NL * Sun + SkyIn * Hid) + (1.0 - M.Metal) * (G.Sky * (L.Sky[C] * G.Up + L.Bounce[C] * (1.0 - G.Up)) * Hid + G.Sun * L.SunCol[C] * Sun);
					if (M.Metal > 0.01) Out[C] += M.Metal * M.Colour[C] * (Gm.Sky * (L.Sky[C] * Gm.Up + L.Bounce[C] * (1.0 - Gm.Up)) * Hid + Gm.Sun * L.SunCol[C] * Sun);
				}
				Lamped(P, M.N, M.Colour, Near, Out);
				Hazed(P, Ray, V, Out);
				return;
			}
			V3 N = Unit({ T.Normal[K * 3], T.Normal[K * 3 + 1], T.Normal[K * 3 + 2] });
			const uint8_t Mat = T.Mat[K] == MatField ? static_cast<uint8_t>(MatGround) : T.Mat[K];
			float Paint[3] = { T.Albedo[K * 3], T.Albedo[K * 3 + 1], T.Albedo[K * 3 + 2] };
			V3 Face = N;
			if (T.Mat[K] == MatField && GroundSurface().bOn)
			{
				const double Away = T.Depth[K], Across = Away * V.Tan * 2.0 / T.W * Wide, Slant = 1.0 / std::max(0.05, std::fabs(Dot(N, Ray)));
				const double Flat = std::max(1e-6, std::hypot(Ray.X, Ray.Y));
				double Lean[3] = { N.X, N.Y, N.Z };
				const V3 Slide = Unit(Ray - N * Dot(N, Ray));
				const double Slid[3] = { Slide.X * Across * Slant, Slide.Y * Across * Slant, Slide.Z * Across * Slant };
				GroundSurface().Lay(P.X, P.Y, P.Z, Away, Across, Ray.X / Flat * Across * Slant, Ray.Y / Flat * Across * Slant, Slid, Paint, Lean, static_cast<float>(T.Whole[K]) / 255.0f, static_cast<float>(T.Lit[2 * K]) / 255.0f, static_cast<float>(T.Lit[2 * K + 1]) / 255.0f);
				Face = { Lean[0], Lean[1], Lean[2] };
			}
			const bool bBough = T.Bough[K] != 0;
			if (bBough ? (T.Bough[K] & (Target::FromBehind | Target::Leaning)) == Target::FromBehind : Mat != MatGround && Dot(N, Ray) > 0.0 && !(Mat == MatBlades && N.Z > 0.5)) N = N * -1.0;
			double Lit = Suns.Lit(P, N, Mat == MatLeaves ? 2.0 : 0.0, Mat == MatGround);
			Lit += (1.0 - Lit) * 0.25 * L.Soft;
			const double Cloud = Clouded(P);
			Lit *= Cloud;
			if (Cloud < 1.0 && (Mat == MatGround || Mat == MatBlades))
			{
				// (the game's cloud_tone: a pasture under a cloud a darker green, not blue)
				const double In = std::min(1.0, (1.0 - Cloud) / std::max(0.05, 1.0 - AirAsked().Dark)), To[3] = { 1.13, 1.08, 0.82 };
				for (int C = 0; C < 3; ++C) Paint[C] *= static_cast<float>(1.0 + (To[C] - 1.0) * In);
			}
			double Swept = 1.0;
			const double SheenAt = 0.06 * std::min(Wind.Gusty, 1.2);
			if (SheenAt > 0.0 && (Mat == MatGround || Mat == MatBlades))
			{
				const double SR = std::pow(std::max(0.0, static_cast<double>(T.Albedo[K * 3 + 0])), 1.0 / 2.2);
				const double SG = std::pow(std::max(0.0, static_cast<double>(T.Albedo[K * 3 + 1])), 1.0 / 2.2), SB = std::pow(std::max(0.0, static_cast<double>(T.Albedo[K * 3 + 2])), 1.0 / 2.2);
				const double Plant = std::clamp((SG - SB) / (SG + 0.02) * 5.0 - 1.5, 0.0, 1.0) * (Mat == MatGround ? std::clamp((N.Z - 0.55) * 4.0, 0.0, 1.0) : 1.0);
				const double Ripe = std::clamp((SR / (SG + 0.01) - 0.9) * 3.3, 0.0, 1.0);
				Swept = 1.0 + Plant * SheenAt * (1.0 + Ripe * 5.0 / 6.0) * 2.0 * (Wind.Gust(P.X, P.Y) - 0.5);
			}
			const double NL = Dot(T.Mat[K] == MatField ? Face : N, L.Sun);
			const double Diffuse = Mat == MatGround ? std::max(0.0, NL) : std::clamp((NL + 0.45) / 1.45, 0.0, 1.0) * (Mat == MatLeaves ? 0.9 : 0.95);
			const double SkyK = (Mat == MatGround ? 0.55 + 0.45 * N.Z : 0.7 + 0.3 * N.Z) * Dim;
			const double BounceK = (0.5 - 0.5 * N.Z) * Dim;
			const double Toward = std::clamp(Dot(Ray, L.Sun), 0.0, 1.0), Narrow = (Toward * 0.1296 - Toward) * Toward + 1.0;
			const double Behind = std::clamp((0.5 - NL) / 2.25, 0.0, 1.0) * 0.1296 / (Narrow * Narrow);
			const double SkyFront = 0.55 + 0.45 * N.Z, SkyBack = 0.55 - 0.45 * N.Z;
			const Sheen Gloss = bBough ? SheenOf(N, Ray, L.Sun, LeafGloss()) : Sheen{};
			double Water[3] = { 0.0, 0.0, 0.0 }, Own[3];
			if (Mat == MatWater) WaterAt(L, V, P, Ray, T.Depth[K], T.W, Lit, Paint, static_cast<float>(T.Whole[K]) / 255.0f, Water);
			for (int C = 0; C < 3; ++C)
			{
				const double A = Paint[C] * Swept;
				Own[C] = A;
				if (bBough)
				{
					const double Shut = (T.Bough[K] & Target::Twig) != 0 ? 1.0 : (T.Bough[K] & Target::Snowy) != 0 ? 0.8 : 0.0;
					const double Through = (1.0 - Shut) * 0.6 * (C == 0 ? 0.9 : C == 1 ? 1.0 : 0.45);
					Out[C] = A * (L.SunCol[C] * Lit * (std::max(0.0, NL) + Through * Behind) + (L.Sky[C] * (SkyFront + Through * SkyBack) + L.Bounce[C] * (1.0 - SkyFront + Through * (1.0 - SkyBack))) * Dim)
						+ Gloss.Sky * (L.Sky[C] * Gloss.Up + L.Bounce[C] * (1.0 - Gloss.Up)) * Dim + Gloss.Sun * L.SunCol[C] * Lit;
				}
				else if (Mat == MatWater) Out[C] = Water[C];
				else Out[C] = A * (L.SunCol[C] * Diffuse * Lit + L.Sky[C] * SkyK + L.Bounce[C] * BounceK);
			}
			if (Mat != MatWater) Lamped(P, N, Own, Near, Out);
			Hazed(P, Ray, V, Out);
		}

		static void Lamped(const V3& P, const V3& N, const double (&Paint)[3], const std::vector<LampAt>& Near, double (&Out)[3])
		{
			for (const LampAt& A : Near)
			{
				const V3 To = A.At - P;
				const double D2 = Dot(To, To);
				if (D2 >= A.R * A.R) continue;
				const double Away = std::sqrt(D2), NL = Dot(N, To) / std::max(1e-6, Away), Q = D2 / (A.R * A.R), Win = 1.0 - Q * Q;
				if (NL <= 0.0) continue;
				// (a fire or a flash is a metre or so across, not a point: near by it lights no more than from its edge)
				const double By = NL * Win * Win / (D2 + 1.2);
				for (int C = 0; C < 3; ++C) Out[C] += Paint[C] * A.Col[C] * By / (1.0 + A.Col[0] * By / 14.0);
			}
		}

		void Hazed(const V3& P, const V3& Ray, const View& V, double (&Out)[3]) const
		{
			// (thinner the higher it lies, as the game's own: a far ridge stands out of it)
			const double D = std::sqrt(Dot(P - V.Eye, P - V.Eye)), Keep = std::exp(-L.Beta * D * AirBetween(L, V.Eye.Z, P.Z));
			double Hz[3];
			HazeOf(L, Ray, Hz);
			for (int C = 0; C < 3; ++C) Out[C] = Out[C] * Keep + Hz[C] / L.Exposure * 0.82 * (1.0 - Keep);
		}

		// ---- the pieces of the air

		/** One see-through triangle, as the picture's pixels have it, and what it is a piece of. */
		struct Flake
		{
			float X[3], Y[3], Z[3], U[3], V[3];
			uint32_t C[3]; // (its corners' bytes)
			int Of = 0;
		};
		struct PieceOf
		{
			const FilmPic* Sheet = nullptr;
			int Kind = 0;               // (0 plain, 2 smoke, 3 flames, 6 a burst)
			float Told[6] = {};
			float Keep = 1.0f, Air[3] = {}; // (the haze between: what is left of its light, what is laid over)
			bool bEach = false;         // (thin: worked out at every spot, not once a pixel)
			const Card* Own = nullptr;
			float Light[3] = {}, SkyIn[3] = {}, Fade = 1.0f;
		};

		void AirOver(const View& V, const V3& Mid, bool bHaze, PieceOf& P) const
		{
			if (!bHaze) return;
			const V3 To = Mid - V.Eye;
			const double D = std::sqrt(Dot(To, To)), Keep = std::exp(-L.Beta * D * AirBetween(L, V.Eye.Z, Mid.Z));
			double Hz[3];
			HazeOf(L, Unit(To), Hz);
			P.Keep = static_cast<float>(Keep);
			for (int C = 0; C < 3; ++C) P.Air[C] = static_cast<float>(Hz[C] / L.Exposure * 0.82 * (1.0 - Keep));
		}

		void LayPieces(const View& V, const std::vector<Card>& Own)
		{
			const std::vector<TheaterFx::Vec>& Points = B.Core.Points();
			const std::vector<uint8_t>& Rgba = B.Core.Colours();
			const std::vector<float>& Films = B.Core.Films();
			const int Per = B.Core.PerPuff(), Rim = B.Core.Ring();
			const int N = Is.bEffects ? std::min(B.Puffs, static_cast<int>(Points.size()) / std::max(1, Per)) : 0;
			// (the hooks' cards put among the kit's pieces by how far they are; the kit's keep their own order)
			std::vector<int> Order; // (0 and up a piece of the kit's, under 0 a card: -1 - its place)
			std::vector<std::pair<double, int>> CardsBy;
			for (size_t K = 0; K < Own.size(); ++K)
			{
				const double Z = Dot(V3{ Own[K].At.X, Own[K].At.Y, Own[K].At.Z } - V.Eye, V.Fwd);
				if (Z > 0.1 && Own[K].Alpha > 0.002) CardsBy.emplace_back(Z, static_cast<int>(K));
			}
			std::sort(CardsBy.begin(), CardsBy.end(), [](const auto& A, const auto& C) { return A.first > C.first; });
			size_t NextCard = 0;
			Order.reserve(static_cast<size_t>(N) + CardsBy.size());
			for (int K = 0; K < N; ++K)
			{
				const TheaterFx::Vec& Mid = Points[static_cast<size_t>(K) * static_cast<size_t>(Per)];
				const double Z = Dot(V3{ Mid.X, Mid.Y, Mid.Z } - V.Eye, V.Fwd);
				while (NextCard < CardsBy.size() && CardsBy[NextCard].first >= Z) Order.push_back(-1 - CardsBy[NextCard++].second);
				Order.push_back(K);
			}
			while (NextCard < CardsBy.size()) Order.push_back(-1 - CardsBy[NextCard++].second);
			if (Order.empty()) return;
			Pieces.assign(Order.size(), PieceOf{});
			constexpr int Each = 96;
			const int Jobs = (static_cast<int>(Order.size()) + Each - 1) / Each, Rows = (Is.High + 7) / 8;
			Bins.Begin(static_cast<size_t>(Jobs));
			const double By = 1.0 / Is.S;
			Hands().For(Jobs, [&](int J) {
				auto& Job = *Bins.Jobs[static_cast<size_t>(J)];
				const auto Put = [&](Flake& F) {
					const float Ax = std::min({ F.X[0], F.X[1], F.X[2] }), Bx = std::max({ F.X[0], F.X[1], F.X[2] }), Ay = std::min({ F.Y[0], F.Y[1], F.Y[2] }), Cy = std::max({ F.Y[0], F.Y[1], F.Y[2] });
					if (!(Bx > 0.0f && Ax < static_cast<float>(Is.Wide) && Cy > 0.0f && Ay < static_cast<float>(Is.High))) return;
					Job.Items.push_back(F);
					Job.Rows.emplace_back(std::clamp(static_cast<int>(Ay), 0, Is.High - 1) / 8, std::clamp(static_cast<int>(Cy), 0, Is.High - 1) / 8);
				};
				std::vector<float> Sx(static_cast<size_t>(Per)), Sy(static_cast<size_t>(Per)), Sz(static_cast<size_t>(Per));
				for (int O = J * Each; O < std::min(static_cast<int>(Order.size()), (J + 1) * Each); ++O)
				{
					PieceOf& P = Pieces[static_cast<size_t>(O)];
					const int Which = Order[static_cast<size_t>(O)];
					if (Which < 0)
					{
						CardFlakes(V, Own[static_cast<size_t>(-1 - Which)], P, O, By, Put);
						continue;
					}
					const size_t First = static_cast<size_t>(Which) * static_cast<size_t>(Per);
					V3 Sum;
					float Lx = 1e9f, Hx = -1e9f, Ly = 1e9f, Hy = -1e9f;
					int Alive = 0;
					for (size_t K = 0; K < static_cast<size_t>(Per); ++K)
					{
						const TheaterFx::Vec& Pt = Points[First + K];
						const V3 W{ Pt.X, Pt.Y, Pt.Z }, Q = V.ToView(W);
						Sum = Sum + W;
						Sz[K] = static_cast<float>(Q.Z);
						if (Q.Z < V.Near) continue;
						double X, Y;
						V.ToScreen(Q.X, Q.Y, Q.Z, X, Y);
						Sx[K] = static_cast<float>(X * By);
						Sy[K] = static_cast<float>(Y * By);
						Lx = std::min(Lx, Sx[K]);
						Hx = std::max(Hx, Sx[K]);
						Ly = std::min(Ly, Sy[K]);
						Hy = std::max(Hy, Sy[K]);
						++Alive;
					}
					if (Alive < 3 || Hx < 0.0f || Lx > static_cast<float>(Is.Wide) || Hy < 0.0f || Ly > static_cast<float>(Is.High)) continue;
					AirOver(V, Sum * (1.0 / Per), true, P);
					const bool bFilms = Films.size() >= static_cast<size_t>(Which + 1) * TheaterFx::Battle::FilmTold;
					if (bFilms)
						for (size_t K = 0; K < 6; ++K) P.Told[K] = Films[static_cast<size_t>(Which) * TheaterFx::Battle::FilmTold + K];
					P.Kind = static_cast<int>(std::lround(P.Told[0]));
					P.Sheet = P.Kind == 2 ? &Sheets[1] : P.Kind == 3 ? &Sheets[0] : P.Kind == 6 ? &Sheets[2] : P.Kind == 9 ? &Sheets[4] : nullptr;
					if (P.Sheet && !P.Sheet->P->Ok()) P.Sheet = nullptr;
					// (thin or small: worked out at every spot. How thin: the fan's own area against its reach)
					double Area = 0.0;
					const auto Tri = [&](size_t A, size_t Bq, size_t C, bool bAdd) {
						if (Sz[A] < V.Near || Sz[Bq] < V.Near || Sz[C] < V.Near) return;
						const double Ar = 0.5 * std::fabs((static_cast<double>(Sx[Bq]) - Sx[A]) * (static_cast<double>(Sy[C]) - Sy[A]) - (static_cast<double>(Sx[C]) - Sx[A]) * (static_cast<double>(Sy[Bq]) - Sy[A]));
						if (!bAdd)
						{
							Area += Ar;
							return;
						}
						if (!(Ar > 1e-7) || !std::isfinite(Ar)) return;
						Flake F;
						F.Of = O;
						const size_t I[3] = { A, Bq, C };
						for (int K = 0; K < 3; ++K)
						{
							F.X[K] = Sx[I[K]];
							F.Y[K] = Sy[I[K]];
							F.Z[K] = Sz[I[K]];
							std::memcpy(&F.C[K], &Rgba[(First + I[K]) * 4], 4);
							double U = 0.0, Vv = 0.0;
							if (P.Sheet) B.Core.FilmSpot(static_cast<int>(I[K]), U, Vv);
							F.U[K] = static_cast<float>(U);
							F.V[K] = static_cast<float>(Vv);
						}
						if (((F.C[0] | F.C[1] | F.C[2]) >> 24) == 0) return;
						Put(F);
					};
					for (const bool bAdd : { false, true })
					{
						for (int K = 0; K < Rim; ++K)
						{
							const size_t In0 = 1 + static_cast<size_t>(K), In1 = 1 + static_cast<size_t>((K + 1) % Rim), Out0 = In0 + static_cast<size_t>(Rim), Out1 = In1 + static_cast<size_t>(Rim);
							Tri(0, In1, In0, bAdd);
							Tri(In0, In1, Out1, bAdd);
							Tri(In0, Out1, Out0, bAdd);
						}
						if (!bAdd) P.bEach = Area / std::max(1.0, static_cast<double>(std::hypot(Hx - Lx, Hy - Ly))) < 5.0;
					}
				}
				Binned<Flake>::Sort(Job, Rows);
			});
			Bins.Each(Rows, [&](int R, int, int, const Flake& F) { LayFlake(F, Pieces[static_cast<size_t>(F.Of)], R * 8, std::min(Is.High, R * 8 + 8)); });
		}

		template <class Fn>
		void CardFlakes(const View& V, const Card& C, PieceOf& P, int O, double By, const Fn& Put)
		{
			const V3 Mid{ C.At.X, C.At.Y, C.At.Z }, To = Mid - V.Eye;
			const double Away = std::sqrt(Dot(To, To));
			P.Own = &C;
			P.Fade = static_cast<float>(std::clamp((Away - C.NearGone) / std::max(0.01, C.NearWhole - C.NearGone), 0.0, 1.0) * C.Alpha);
			if (P.Fade <= 0.001f) return;
			AirOver(V, Mid, C.bHaze, P);
			P.Sheet = C.Of == Sheet::LandFire ? &Sheets[0] : C.Of == Sheet::Smoke ? &Sheets[1] : C.Of == Sheet::Burst ? &Sheets[2] : C.Of == Sheet::SeaFire ? &Sheets[3] : C.Of == Sheet::Plume ? &Sheets[5] : nullptr;
			P.Kind = C.Of == Sheet::Plume ? 12 : C.Of == Sheet::LandFire || C.Of == Sheet::SeaFire ? 3 : C.Of == Sheet::Smoke ? 2 : C.Of == Sheet::Burst ? 6 : 0;
			const V3 Look = Unit(To);
			V3 Right, Up;
			if (C.bUpright)
			{
				Right = Unit(Cross(Look, { 0, 0, 1 }));
				Up = { 0, 0, 1 };
			}
			else
			{
				Right = V.Right;
				Up = V.Up;
			}
			if (C.Roll != 0.0)
			{
				const V3 A = Right * std::cos(C.Roll) + Up * std::sin(C.Roll), D = Up * std::cos(C.Roll) - Right * std::sin(C.Roll);
				Right = A;
				Up = D;
			}
			// (its light: the sun from its side or from above, and the sky's)
			double Side = C.Side, Above = C.Above;
			if (Side > 1.5)
			{
				Side = std::clamp(Dot(L.Sun, Right), -1.0, 1.0);
				Above = std::clamp(Dot(L.Sun, Up), 0.0, 1.0);
				const double Most = std::fabs(Side) + Above;
				if (Most > 1.0)
				{
					Side /= Most;
					Above /= Most;
				}
			}
			P.Told[2] = static_cast<float>(P.Kind == 3 ? 1.0 : C.bFlip ? -Side : Side);
			P.Told[1] = static_cast<float>(C.Picture);
			P.Told[3] = static_cast<float>(Above);
			P.Told[4] = static_cast<float>(C.Worn);
			P.Told[5] = static_cast<float>(C.Under);
			const double Pn[3] = { C.Paint.X, C.Paint.Y, C.Paint.Z };
			// (toward the sun, thin smoke lets it through: brighter against it)
			const double Through = 0.8 + 0.7 * std::pow(std::max(0.0, Dot(Look, L.Sun)), 6.0);
			for (int K = 0; K < 3; ++K)
			{
				P.Light[K] = static_cast<float>(C.bLit ? Pn[K] * L.SunCol[K] * C.SunShare * Through : Pn[K]);
				P.SkyIn[K] = static_cast<float>(C.bLit ? Pn[K] * (0.75 * L.Sky[K] + 0.25 * L.Bounce[K]) : K == 0 ? C.InShade.X : K == 1 ? C.InShade.Y : C.InShade.Z);
			}
			if (C.bBand) P.Fade = 1.0f;
			V3 At[4] = { Mid - Right * C.HalfWide + Up * C.HalfHigh, Mid + Right * C.HalfWide + Up * C.HalfHigh, Mid + Right * C.HalfWide - Up * C.HalfHigh, Mid - Right * C.HalfWide - Up * C.HalfHigh };
			for (int K = 0; K < 4 && C.bBand; ++K) At[K] = { C.Corner[K].X, C.Corner[K].Y, C.Corner[K].Z };
			const float Us[4] = { 0, 1, 1, 0 }, Vs[4] = { 0, 0, 1, 1 };
			// (a band that runs past the lens: cut off before it, as a graphics chip does)
			struct Point
			{
				V3 S;
				double U = 0.0, Down = 0.0, Told[4] = {};
			};
			const double Cut = C.bBand ? std::max(0.5, static_cast<double>(V.Near)) : V.Near;
			Point From[4], Kept[8];
			int Many = 0;
			for (int K = 0; K < 4; ++K)
			{
				From[K].S = V.ToView(At[K]);
				From[K].U = C.bFlip ? 1.0 - Us[K] : Us[K];
				From[K].Down = C.bBand ? C.Down[K] : C.From + (C.To - C.From) * Vs[K];
				if (C.bBand)
				{
					const double Told[4] = { 0.5 + 0.5 * C.Sides[K], C.Aboves[K], C.Worns[K], C.Alphas[K] };
					std::copy(Told, Told + 4, From[K].Told);
				}
				if (From[K].S.Z < Cut && !C.bBand) return;
			}
			for (int K = 0; K < 4; ++K)
			{
				const Point &A = From[K], &Next = From[(K + 1) % 4];
				if (A.S.Z >= Cut) Kept[Many++] = A;
				if ((A.S.Z >= Cut) == (Next.S.Z >= Cut)) continue;
				const double On = (Cut - A.S.Z) / (Next.S.Z - A.S.Z);
				Point& M = Kept[Many++];
				M.S = A.S + (Next.S - A.S) * On;
				M.U = A.U + (Next.U - A.U) * On;
				M.Down = A.Down + (Next.Down - A.Down) * On;
				for (int T4 = 0; T4 < 4; ++T4) M.Told[T4] = A.Told[T4] + (Next.Told[T4] - A.Told[T4]) * On;
			}
			if (Many < 3) return;
			Flake Q[4];
			float X[8], Y[8], Z[8];
			for (int K = 0; K < Many; ++K)
			{
				double Xx, Yy;
				V.ToScreen(Kept[K].S.X, Kept[K].S.Y, Kept[K].S.Z, Xx, Yy);
				X[K] = static_cast<float>(Xx * By);
				Y[K] = static_cast<float>(Yy * By);
				Z[K] = static_cast<float>(Kept[K].S.Z);
			}
			for (int K = 0; K < Many - 2; ++K)
			{
				Q[K].Of = O;
				for (int I = 0; I < 3; ++I)
				{
					const int A = I == 0 ? 0 : K + I;
					Q[K].X[I] = X[A];
					Q[K].Y[I] = Y[A];
					Q[K].Z[I] = Z[A];
					Q[K].U[I] = static_cast<float>(Kept[A].U);
					Q[K].V[I] = static_cast<float>(Kept[A].Down);
					Q[K].C[I] = 0xFFFFFFFFu;
					// (a band's light, wear and thickness change along it: its four bytes carry them, in the paint's order below)
					const auto Byte = [](double Of_) { return static_cast<uint32_t>(std::lround(255.0 * std::clamp(Of_, 0.0, 1.0))); };
					if (C.bBand) Q[K].C[I] = Byte(Kept[A].Told[0]) | Byte(Kept[A].Told[1]) << 8 | Byte(Kept[A].Told[2]) << 16 | Byte(Kept[A].Told[3]) << 24;
				}
				Put(Q[K]);
			}
			P.bEach = std::min(std::hypot(X[1] - X[0], Y[1] - Y[0]), std::hypot(X[3] - X[0], Y[3] - Y[0])) < 5.0f;
		}

		// (two numbers for a place, and what lies smoothly between them: the shader's own)
		static void Dice(float X, float Y, float Out[2])
		{
			const auto Fr = [](float A) { return A - std::floor(A); };
			float A = Fr(X * 0.1031f), Bq = Fr(Y * 0.1030f), C = Fr(X * 0.0973f);
			const float D = A * (Bq + 33.33f) + Bq * (C + 33.33f) + C * (A + 33.33f);
			A += D; Bq += D; C += D;
			Out[0] = Fr((A + Bq) * C);
			Out[1] = Fr((A + C) * Bq);
		}
		static void Stir(float X, float Y, float Out[2])
		{
			const float Ix = std::floor(X), Iy = std::floor(Y);
			float Fx = X - Ix, Fy = Y - Iy;
			Fx = Fx * Fx * (3.0f - 2.0f * Fx);
			Fy = Fy * Fy * (3.0f - 2.0f * Fy);
			float A[2], Bq[2], C[2], D[2];
			Dice(Ix, Iy, A); Dice(Ix + 1.0f, Iy, Bq); Dice(Ix, Iy + 1.0f, C); Dice(Ix + 1.0f, Iy + 1.0f, D);
			for (int K = 0; K < 2; ++K)
			{
				const float Up = A[K] + (Bq[K] - A[K]) * Fx, Dn = C[K] + (D[K] - C[K]) * Fx;
				Out[K] = (Up + (Dn - Up) * Fy) * 2.0f - 1.0f;
			}
		}
		static void CloseLook(float Shows[4], float Fine)
		{
			for (int K = 0; K < 3; ++K) Shows[K] *= 1.0f + 0.11f * Fine;
			Shows[3] = std::clamp(Shows[3] + Fine * Shows[3] * (1.0f - Shows[3]), 0.0f, 1.0f);
		}
		/** Close by a film's dots are larger than the picture's: its place shaken by eddies smaller than a dot (CloseBy in
		 * build_content.py's BATTLE_FIRE_LOOK_HLSL, number for number). */
		static float CloseBy(float& U, float& V, float Frame, float Size, float Wide = 256.0f)
		{
			const float Nearness = std::clamp(1.5f - 2.5f * Size, 0.0f, 1.0f);
			if (Nearness <= 0.0f) return 0.0f;
			float Dx = U * Wide, Dy = V * 256.0f, Fine = 0.0f, Sx = 0.0f, Sy = 0.0f, Long = 3.5f;
			const float Tx = 1.2f * std::cos(Frame * 0.0490874f), Ty = 1.2f * std::sin(Frame * 0.0490874f);
			for (int Wave = 0; Wave < 4; ++Wave)
			{
				const float Holds = std::clamp(Long / std::max(Size, 0.0001f) / 3.0f - 1.0f, 0.0f, 1.0f), Px = Dx, Py = Dy, By = static_cast<float>(Wave);
				Dx = 0.8f * Px - 0.6f * Py;
				Dy = 0.6f * Px + 0.8f * Py;
				float N[2];
				Stir(Dx / Long + 17.3f * By + Tx * (By + 1.0f) + Fine, Dy / Long + 9.1f * By + Ty * (By + 1.0f), N);
				Sx += N[0] * 0.26f * Long * Holds;
				Sy += N[1] * 0.26f * Long * Holds;
				Fine += (N[0] - N[1]) * 0.5f * Holds;
				Long *= 0.47f;
			}
			U += Sx * Nearness / Wide;
			V += Sy * Nearness / 256.0f;
			return Fine * Nearness;
		}
		void LayFlake(const Flake& F, const PieceOf& P, int From, int To)
		{
			static const Curve P12(1.2), P14(1.4), P15(1.5);
			const double AX = F.X[0], AY = F.Y[0], BX = F.X[1], BY = F.Y[1], CX = F.X[2], CY = F.Y[2];
			const double Area = (BX - AX) * (CY - AY) - (BY - AY) * (CX - AX);
			if (std::fabs(Area) < 1e-9) return;
			const double Inv = 1.0 / Area;
			const double A0x = (BY - CY) * Inv, A0y = (CX - BX) * Inv, A0 = (BX * CY - BY * CX) * Inv;
			const double A1x = (CY - AY) * Inv, A1y = (AX - CX) * Inv, A1 = (CX * AY - CY * AX) * Inv;
			const double A2x = -A0x - A1x, A2y = -A0y - A1y, A2 = 1.0 - A0 - A1;
			const int S = Is.S;
			const int Fold = P.bEach ? S : 1;
			const double Unit_ = 1.0 / Fold;
			const int W = Is.Wide * Fold, H0 = From * Fold, H1 = To * Fold;
			// (what it carries: the bytes' own plain numbers over it, its depth, its place on the picture)
			float Cr[3][4];
			for (int K = 0; K < 3; ++K)
				for (int C = 0; C < 4; ++C) Cr[K][C] = static_cast<float>(F.C[K] >> (8 * C) & 255u) / 255.0f;
			const float Light = static_cast<float>(Is.EffectsLight);
			int Lv = 0;
			float TexPerPx = 1.0f;
			// (the row "nearsmoke", on in the game; CLOSE=0 leaves it out)
			static const bool bClose = [] { const char* Said = std::getenv("CLOSE"); return !Said || *Said != '0'; }();
			if (P.Sheet)
			{
				const double Told = std::fabs((static_cast<double>(F.U[1]) - F.U[0]) * (static_cast<double>(F.V[2]) - F.V[0]) - (static_cast<double>(F.U[2]) - F.U[0]) * (static_cast<double>(F.V[1]) - F.V[0]));
				const Pic::Level& Top = P.Sheet->P->L[0];
				Lv = P.Sheet->LevelFor(std::sqrt(Told * Top.W / P.Sheet->Across * Top.H / P.Sheet->Down / std::fabs(Area)));
				TexPerPx = static_cast<float>(std::sqrt(Told * Top.W / P.Sheet->Across * Top.H / P.Sheet->Down / std::fabs(Area)));
			}
			const int All = P.Sheet ? P.Sheet->All : 1, One = P.Sheet ? std::max(0, static_cast<int>(P.Told[1])) % All : 0;
			const int Next = P.Own ? One / 64 * 64 + (One % 64 + 1) % 64 : (One + 1) % All; // (a card keeps to its film of 64)
			const float On = P.Sheet ? P.Told[1] - std::floor(P.Told[1]) : 0.0f;
			const float Contact = P.Own ? 1.0f / static_cast<float>(std::max(0.02, P.Own->Contact)) : 10.0f;
			const double MinY = std::min({ AY, BY, CY }) * Fold, MaxY = std::max({ AY, BY, CY }) * Fold;
			const int Y0 = std::max(H0, static_cast<int>(std::ceil(MinY - 0.5))), Y1 = std::min(H1 - 1, static_cast<int>(std::floor(MaxY - 0.5)));
			const double MinX = std::min({ AX, BX, CX }) * Fold, MaxX = std::max({ AX, BX, CX }) * Fold;
			for (int Y = Y0; Y <= Y1; ++Y)
			{
				const double PY = (Y + 0.5) * Unit_;
				double Lo = std::max(0.0, MinX), Hi = std::min(static_cast<double>(W), MaxX);
				const double E0 = A0 + A0y * PY, E1 = A1 + A1y * PY, E2 = A2 + A2y * PY;
				for (int E = 0; E < 3; ++E)
				{
					const double Sx = (E == 0 ? A0x : E == 1 ? A1x : A2x) * Unit_, At = E == 0 ? E0 : E == 1 ? E1 : E2;
					if (Sx > 1e-14) Lo = std::max(Lo, -At / Sx);
					else if (Sx < -1e-14) Hi = std::min(Hi, -At / Sx);
					else if (At < 0.0) Hi = -1.0;
				}
				const int X0 = static_cast<int>(std::ceil(Lo - 0.5 - 1e-9)), X1 = static_cast<int>(std::floor(Hi - 0.5 - 1e-9));
				for (int X = X0; X <= X1; ++X)
				{
					const double PX = (X + 0.5) * Unit_;
					const float W0 = static_cast<float>(E0 + A0x * PX), W1 = static_cast<float>(E1 + A1x * PX), W2 = 1.0f - W0 - W1;
					const float Deep = W0 * F.Z[0] + W1 * F.Z[1] + W2 * F.Z[2];
					float A = W0 * Cr[0][3] + W1 * Cr[1][3] + W2 * Cr[2][3];
					// (what lies in front of it, spot by spot)
					float Hold[16];
					const int Px = P.bEach ? X / S : X, Py = P.bEach ? Y / S : Y;
					const int N = P.bEach ? 1 : S * S;
					bool bAny = false;
					for (int K = 0; K < N; ++K)
					{
						const int Xs = P.bEach ? X : X * S + K % S, Ys = P.bEach ? Y : Y * S + K / S;
						const float D = T.Depth[static_cast<size_t>(Ys) * static_cast<size_t>(T.W) + static_cast<size_t>(Xs)];
						Hold[K] = std::clamp((D - Deep) * Contact, 0.0f, 1.0f);
						bAny = bAny || Hold[K] > 0.0f;
					}
					if (!bAny) continue;
					float Shows[4] = { 1.0f, 1.0f, 1.0f, 1.0f }, Glow[3] = { 0.0f, 0.0f, 0.0f };
					float U = W0 * F.U[0] + W1 * F.U[1] + W2 * F.U[2], V = W0 * F.V[0] + W1 * F.V[1] + W2 * F.V[2];
					if (P.Sheet)
					{
						const float Fine = bClose && (P.Kind == 6 || P.Kind == 9 || P.Kind == 2) ? CloseBy(U, V, P.Told[1], TexPerPx, P.Kind == 9 ? 512.0f : 256.0f) : 0.0f;
						// (a standing column rolls on from one picture to the next: LAND_VEIL_LOOK_HLSL)
						const float Climbs = P.Kind == 12 ? 0.003f + (0.008f - 0.003f) * std::clamp(V * V, 0.0f, 1.0f) : 0.0f;
						P.Sheet->Read(One, U, std::min(V + On * Climbs, 0.998f), Lv, Shows);
						if (On > 0.002f)
						{
							float Two[4];
							P.Sheet->Read(Next, U, std::max(V - (1.0f - On) * Climbs, 0.002f), Lv, Two);
							for (int K = 0; K < 4; ++K) Shows[K] += (Two[K] - Shows[K]) * On;
						}
						if (Shows[3] <= 0.002f) continue;
						if (P.Kind == 12)
						{
							const float Aside = 2.0f * (W0 * Cr[0][0] + W1 * Cr[1][0] + W2 * Cr[2][0]) - 1.0f, Above = W0 * Cr[0][1] + W1 * Cr[1][1] + W2 * Cr[2][1], Worn = W0 * Cr[0][2] + W1 * Cr[1][2] + W2 * Cr[2][2];
							const float Side = std::fabs(Aside), Lights = Side * (Aside >= 0.0f ? Shows[0] : Shows[2]) + Above * Shows[1] + (1.0f - Side - Above) * 0.5f * (Shows[0] + Shows[2]);
							const float Lit = std::clamp(1.5f * P12(std::max(Lights, 0.0f)), 0.0f, 1.0f), Thin = 1.0f - std::clamp((Shows[3] - Worn) / std::max(1.0f - Worn, 0.02f), 0.0f, 1.0f);
							for (int K = 0; K < 3; ++K) Shows[K] = Lit;
							Shows[3] = 1.0f - Thin * std::sqrt(Thin);
						}
						else if (P.Kind >= 6)
						{
							const float Side = std::fabs(P.Told[2]), Lights = Side * (P.Told[2] >= 0.0f ? Shows[0] : Shows[2]) + P.Told[3] * Shows[1] + (1.0f - Side - P.Told[3]) * 0.5f * (Shows[0] + Shows[2]);
							const float Lit = std::clamp(1.5f * P12(Lights), 0.0f, 1.0f);
							const float Thin = 1.0f - std::clamp((Shows[3] - P.Told[4]) / std::max(1.0f - P.Told[4], 0.02f), 0.0f, 1.0f);
							const float Shade[3] = { 0.14f, 0.15f, 0.17f };
							for (int K = 0; K < 3; ++K) Shows[K] = Shade[K] + (1.0f - Shade[K]) * Lit;
							Shows[3] = 1.0f - Thin * std::sqrt(Thin);
							if (Fine != 0.0f) CloseLook(Shows, Fine);
						}
						else if (P.Kind == 2)
						{
							const float Aside = P.Told[2] >= 0.0f ? Shows[0] : std::clamp(Shows[1] + Shows[2] - Shows[0], 0.0f, 1.0f);
							const float Thin = 1.0f - std::clamp((Shows[3] - P.Told[4]) / (1.0f - 0.4f * P.Told[4]), 0.0f, 1.0f);
							const float Lit = P14(1.0f - std::fabs(P.Told[2]) * (1.0f - Aside) - P.Told[3] * (1.0f - Shows[1]));
							const float Below = P15(Shows[2]) * P.Told[5];
							const float Under[3] = { 0.55f, 0.15f, 0.022f };
							for (int K = 0; K < 3; ++K)
							{
								Shows[K] = Lit;
								Glow[K] = Under[K] * Below;
							}
							Shows[3] = 1.0f - Thin * Thin * Thin;
							if (Fine != 0.0f) CloseLook(Shows, Fine);
						}
						else
						{
							if (P.Own && P.Own->SootTo > 0.0) A *= static_cast<float>(P.Own->SootLeft + (1.0 - P.Own->SootLeft) * std::clamp((Shows[0] - P.Own->SootFrom) / (P.Own->SootTo - P.Own->SootFrom), 0.0, 1.0));
							const float Fire[3] = { Lit22(Shows[0]), Lit22(Shows[1]), Lit22(Shows[2]) }, Off[3] = { 1.0f, 0.94f, 0.89f };
							const float Soot = std::clamp((Fire[2] - 0.17f * Fire[0]) * 1.35f, 0.0f, 1.0f) * (1.0f - P.Told[2]);
							for (int K = 0; K < 3; ++K) Shows[K] = std::max(Fire[K] - Soot * Off[K], 0.0f) * 3.0f;
						}
						A *= Shows[3];
					}
					float Col[3];
					if (P.Own)
					{
						if (!P.Sheet)
						{
							const float Qx = 2.0f * U - 1.0f, Qy = 2.0f * V - 1.0f, Out = 1.0f - std::sqrt(Qx * Qx + Qy * Qy);
							if (Out <= 0.0f) continue;
							A *= std::pow(Out * (2.0f - Out), static_cast<float>(P.Own->Soft));
						}
						A *= P.Fade;
						if (P.Own->Foot > 0.0)
						{
							const float Low = std::clamp((1.0f - V) / static_cast<float>(P.Own->Foot), 0.0f, 1.0f);
							A *= Low * Low * (3.0f - 2.0f * Low);
						}
						if (P.Own->Rims > 0.0)
						{
							const float In = std::clamp(std::min(U, 1.0f - U) / static_cast<float>(P.Own->Rims), 0.0f, 1.0f);
							A *= In * In * (3.0f - 2.0f * In);
						}
						if (P.Own->Tips > 0.0)
						{
							const float High = std::clamp(static_cast<float>((V - P.Own->From) / ((P.Own->To - P.Own->From) * P.Own->Tips)), 0.0f, 1.0f);
							A *= High * High * (3.0f - 2.0f * High);
						}
						if (P.Kind == 3)
							for (int K = 0; K < 3; ++K) Col[K] = (P.Light[K] * Shows[K]) * (P.Own->bLit ? 1.0f : Light);
						else
							for (int K = 0; K < 3; ++K) Col[K] = P.Light[K] * Shows[K] + P.SkyIn[K] * (P.Sheet ? 0.35f + 0.65f * Shows[K] : 1.0f) + Glow[K] * Light;
					}
					else
					{
						for (int K = 0; K < 3; ++K) Col[K] = (Lit22(W0 * Cr[0][K] + W1 * Cr[1][K] + W2 * Cr[2][K]) * Gain * Shows[K] + Glow[K]) * Light;
					}
					if (A <= 0.002f) continue;
					A = std::min(A, 1.0f);
					// (how much of it is fire or a light, by its own colour: what Spread may work on)
					const float Most = std::max({ Col[0], Col[1], Col[2] }), Least = std::min({ Col[0], Col[1], Col[2] });
					const float Burns = Is.bSpread ? Ramp(0.35f, 0.6f, (Most - Least) / std::max(Most, 1e-4f)) * Ramp(0.2f, 0.7f, Most) : 0.0f;
					for (int K = 0; K < 3; ++K) Col[K] = Col[K] * P.Keep + P.Air[K];
					float Seen = 0.0f;
					for (int K = 0; K < N; ++K)
					{
						const int Xs = P.bEach ? X : X * S + K % S, Ys = P.bEach ? Y : Y * S + K / S;
						const float Al = A * Hold[K];
						Seen += Al;
						float* L3 = &Lin[(static_cast<size_t>(Ys) * static_cast<size_t>(T.W) + static_cast<size_t>(Xs)) * 3];
						for (int C = 0; C < 3; ++C) L3[C] += (Col[C] - L3[C]) * Al;
					}
					float& Mark = Covered[static_cast<size_t>(Py) * static_cast<size_t>(Is.Wide) + static_cast<size_t>(Px)];
					Mark += (Burns - Mark) * Seen / static_cast<float>(S * S);
				}
			}
		}
		std::vector<PieceOf> Pieces;
		Binned<Flake> Bins;

		// ---- the picture

		/** Fire keeps its orange under the grade (Tools/build_content.py: FIRE_SPREAD_HLSL). The game marks every pixel a
		 * piece of the kit's is a tenth seen over; a field in low sun has fire's hue itself, so dust before it would turn it
		 * yellow: here only as much of a pixel as is the kit's own fire or light. */
		static void Spread(float (&C)[3], float Share)
		{
			constexpr float By = 2.0f, Warm = 1.2f;
			const float Mx = std::max({ C[0], C[1], C[2] }), Mn = std::min({ C[0], C[1], C[2] }), S = (Mx - Mn) / std::max(Mx, 1e-4f);
			if (S < 0.08f) return;
			const float Hx = 2.0f * C[0] - C[1] - C[2], Hy = 1.7320508f * (C[1] - C[2]), H = std::fabs(Hx) + std::fabs(Hy) > 1e-5f ? std::atan2(Hy, Hx) * 57.29578f : 0.0f;
			const float Hue = Ramp(-25.0f, -12.0f, H) * (1.0f - Ramp(55.0f, 65.0f, H)), Y = 0.2126f * C[0] + 0.7152f * C[1] + 0.0722f * C[2], Top = 1.0f - Ramp(0.85f, 0.95f, Y);
			const float Fire = Hue * std::max(Ramp(0.30f, 0.45f, S), Ramp(0.70f, 0.85f, Y) * Ramp(0.08f, 0.18f, S) * Top);
			const float Green = Ramp(95.0f, 108.0f, H) * (1.0f - Ramp(160.0f, 175.0f, H)), Lit = Green * Ramp(0.66f, 0.78f, Y) * Ramp(0.12f, 0.20f, S) * Top;
			const float Dim = Ramp(0.01f, 0.04f, Y), Heat = std::max(Fire, Lit) * Dim * Share;
			for (float& One : C) One = Y + (One - Y) * (1.0f + (By - 1.0f) * Heat);
			C[1] *= 1.0f + (Warm - 1.0f) * Fire * Share * Dim * (1.0f - Ramp(32.0f, 42.0f, H));
			for (float& One : C) One = std::clamp(One, 0.0f, 1.0f);
		}

		void Tone(bool bFirst, float Share)
		{
			const int S = Is.S;
			Acc.resize(static_cast<size_t>(Is.Wide) * static_cast<size_t>(Is.High) * 3);
			Hands().For((Is.High + 7) / 8, [&](int R) {
				for (int Py = R * 8; Py < std::min(Is.High, R * 8 + 8); ++Py)
					for (int Px = 0; Px < Is.Wide; ++Px)
					{
						double Sum[3] = {};
						for (int A = 0; A < S; ++A)
							for (int C = 0; C < S; ++C)
							{
								const float* From = &Lin[(static_cast<size_t>(Py * S + A) * static_cast<size_t>(T.W) + static_cast<size_t>(Px * S + C)) * 3];
								double One[3] = { From[0], From[1], From[2] };
								GameTone(L, One);
								for (int Ch = 0; Ch < 3; ++Ch) Sum[Ch] += One[Ch];
							}
						const size_t At = static_cast<size_t>(Py) * static_cast<size_t>(Is.Wide) + static_cast<size_t>(Px);
						float C[3];
						for (int Ch = 0; Ch < 3; ++Ch) C[Ch] = static_cast<float>(ToPicture(Sum[Ch] / (S * S)) / 255.0);
						if (Is.bSpread && Covered[At] > 0.004f) Spread(C, std::min(1.0f, 1.6f * Covered[At]));
						for (size_t Ch = 0; Ch < 3; ++Ch) Acc[At * 3 + Ch] = (bFirst ? 0.0f : Acc[At * 3 + Ch]) + C[Ch] * Share;
					}
			});
		}
	};
}
