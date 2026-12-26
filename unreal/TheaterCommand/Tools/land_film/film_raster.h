#pragma once

// The film maker's way of drawing the field: the land field painter's own draws, levels and per-spot arithmetic
// (../land_field/land_field_picture.cpp: Gather and Fill), dealt out to the workers in small pieces, near things first,
// and with every triangle that covers no spot left out before it costs anything. And the sun's shadows: three maps of
// what stands still, kept from frame to frame, and three of what moves, laid every frame.
//
// Included by land_film.cpp after land_field_picture.cpp, in the same file.

namespace LandFilm
{
	using namespace LandFieldPicture;

	/** What the depth maps of the sun keep of a triangle. */
	struct SunTri
	{
		float X[3], Y[3], Z[3], U[3], V[3];
		const Leaves* Cards = nullptr;
	};

	/** A solid triangle's depths into some rows (From to To): straight across, as the sun sees. */
	inline void FillDepth(float* Depth, int W, int From, int To, const float* X, const float* Y, const float* Z)
	{
		const double AX = X[0], AY = Y[0], BX = X[1], BY = Y[1], CX = X[2], CY = Y[2];
		const double Area = (BX - AX) * (CY - AY) - (BY - AY) * (CX - AX);
		if (std::fabs(Area) < 1e-12) return;
		const double Inv = 1.0 / Area;
		// (the weight of a corner over the picture: K + Kx * x + Ky * y)
		const double A0x = (BY - CY) * Inv, A0y = (CX - BX) * Inv, A0 = (BX * CY - BY * CX) * Inv;
		const double A1x = (CY - AY) * Inv, A1y = (AX - CX) * Inv, A1 = (CX * AY - CY * AX) * Inv;
		const double A2x = -A0x - A1x, A2y = -A0y - A1y, A2 = 1.0 - A0 - A1;
		const double Zx = A0x * Z[0] + A1x * Z[1] + A2x * Z[2], Zy = A0y * Z[0] + A1y * Z[1] + A2y * Z[2], Z0 = A0 * Z[0] + A1 * Z[1] + A2 * Z[2];
		const int X0 = std::max(0, static_cast<int>(std::ceil(std::min({ X[0], X[1], X[2] }) - 0.5f))), X1 = std::min(W - 1, static_cast<int>(std::floor(std::max({ X[0], X[1], X[2] }) - 0.5f)));
		const int Y0 = std::max(From, static_cast<int>(std::ceil(std::min({ Y[0], Y[1], Y[2] }) - 0.5f))), Y1 = std::min(To - 1, static_cast<int>(std::floor(std::max({ Y[0], Y[1], Y[2] }) - 0.5f)));
		for (int Yy = Y0; Yy <= Y1; ++Yy)
		{
			const double PY = Yy + 0.5;
			double Lo = X0 + 0.5, Hi = X1 + 0.5;
			for (int E = 0; E < 3; ++E)
			{
				const double Sx = E == 0 ? A0x : E == 1 ? A1x : A2x, At = (E == 0 ? A0 + A0y * PY : E == 1 ? A1 + A1y * PY : A2 + A2y * PY);
				if (Sx > 1e-14) Lo = std::max(Lo, -At / Sx);
				else if (Sx < -1e-14) Hi = std::min(Hi, -At / Sx);
				else if (At < 0.0) Hi = -1.0;
			}
			const int I0 = static_cast<int>(std::ceil(Lo - 0.5 - 1e-9)), I1 = static_cast<int>(std::floor(Hi - 0.5 + 1e-9));
			if (I0 > I1) continue;
			float* Row = Depth + static_cast<size_t>(Yy) * static_cast<size_t>(W);
			const float Start = static_cast<float>(Z0 + Zy * PY + Zx * 0.5), Step = static_cast<float>(Zx);
			for (int I = I0; I <= I1; ++I) Row[I] = std::min(Row[I], Start + Step * static_cast<float>(I));
		}
	}

	/** One piece of the work: some triangles of some draws. */
	struct Piece
	{
		int Draw = 0;
		size_t From = 0, To = 0;
	};

	/** Where a draw is, near enough to sort by. */
	inline double AwayOf(const Draw& D, const V3& Eye)
	{
		V3 P{ D.X, D.Y, D.Z };
		if (!D.bPlaced && !D.M->Positions.empty())
		{
			const size_t K = D.M->Points() / 2 * 3;
			P = { D.M->Positions[K], D.M->Positions[K + 1], D.M->Positions[K + 2] };
		}
		const V3 Q = P - Eye;
		return Dot(Q, Q);
	}

	/** The wind in the grass, the corn, the shrubs and the trees as the game's materials bend them (Tools/build_content.py's
	 * wind_sway, with what LandBattle's Blow hands it): a lean from the foot, more in a gust, its own beat, and leaves that
	 * shake. */
	struct Breeze
	{
		struct Blow
		{
			double Bend = 0.0, Curve = 0.0, Tall = 12.0, Spring = 0.25, Hz = 0.55, Flutter = 0.0, FlutterHz = 2.2;
		};
		std::unordered_map<const LandField::Mesh*, Blow> Of;
		double Way[2] = { 0.91, 0.41 }, Travel = 2.6, Gusty = 0.2, Time = 0.0; // (Time: seconds of life)

		/** How hard it blows at a place now, 0 to 1. */
		double Gust(double X, double Y) const { return AirAt((Y - Way[1] * Travel * Time) / 150.0, (X - Way[0] * Travel * Time) / 150.0, 1); }
		void Begin(const LandField::Ground& G, double WindX, double WindY, double Asked)
		{
			const double Speed = std::hypot(WindX, WindY);
			if (Speed > 0.1)
			{
				Way[0] = WindX / Speed;
				Way[1] = WindY / Speed;
			}
			Travel = std::max(1.8, 0.9 * Speed);
			Gusty = 0.6 * std::clamp((Speed - 0.5) / 5.0, 0.03, 1.0) * std::clamp(Asked, 0.0, 6.0);
			const Blow Grass{ 0.14 }, Grain{ 0.11, 1.0, 1.0, 0.45, 0.6 }, Stalk{ 0.06, 1.0, 2.5, 0.45, 0.5 }, Bush{ 0.05, 0.0, 12.0, 0.25, 0.45 }, Wood{ 0.009, 1.0, 12.0, 0.25, 0.3 }, Lively{ 0.015, 1.0, 12.0, 0.4, 0.4 };
			using LandField::Base;
			for (int K = 0; K < static_cast<int>(Base::Count); ++K)
			{
				const Base Kind = static_cast<Base>(K);
				const LandField::BaseMesh& Bm = G.BaseOf(Kind);
				Blow Is;
				switch (Kind)
				{
				case Base::ShrubA: case Base::ShrubB: case Base::ShrubC: case Base::Bramble: Is = Bush; break;
				case Base::Oak: case Base::Elm: case Base::Ash: case Base::Beech: case Base::Pollard: case Base::Apple: Is = Wood; break;
				case Base::Birch: Is = Lively; break;
				case Base::Tuft: case Base::TallGrass: case Base::Poppies: case Base::Flowers: case Base::Fern: case Base::Reed: Is = Grass; break;
				case Base::Wheat: Is = Grain; break;
				case Base::Stalks: Is = Stalk; break;
				default:
					if (Bm.bTree) Is = Wood;
					break;
				}
				if (Is.Bend <= 0.0) continue;
				for (const LandField::Mesh* M : { &Bm.Near, &Bm.Far, &Bm.Crown }) Of[M] = Is;
				if (Bm.bBoughs || Bm.bTree || Is.Bend == Wood.Bend || Is.Bend == Lively.Bend)
				{
					Is.Flutter = Is.Bend == Lively.Bend ? 0.05 : 0.025;
					Is.FlutterHz = Is.Bend == Lively.Bend ? 3.2 : 2.2;
				}
				for (const LandField::Mesh* M : { &Bm.Cards, &Bm.FarCards, &Bm.CrownCards, &Bm.Sprigs }) Of[M] = Is;
			}
		}
	};

	/** One draw's lean now. */
	struct Swayed
	{
		double Lean[2] = {}, Curve = 0.0, Tall = 1.0, Shake = 0.0, Hz = 0.0, Time = 0.0;
		bool bOn = false;
		Swayed(const Breeze* Wind, const Draw& D)
		{
			if (!Wind || !D.bPlaced || Wind->Gusty <= 0.0) return;
			const auto Found = Wind->Of.find(D.M);
			if (Found == Wind->Of.end()) return;
			const Breeze::Blow& B = Found->second;
			const double Gust = Wind->Gust(D.X, D.Y), Beat = std::fmod(std::fabs(D.X * 12.9898 + D.Y * 78.233) * 43.7585, 1.0);
			const double Spring = std::sin(2.0 * Pi * (Wind->Time * B.Hz * 0.7 + (D.X * Wind->Way[0] + D.Y * Wind->Way[1]) * 0.04 + Beat));
			const double Push = 0.45 + 0.55 * Gust + Spring * B.Spring * 0.6 * Gust;
			for (int K = 0; K < 2; ++K) Lean[K] = Wind->Way[K] * Push * B.Bend * Wind->Gusty;
			Curve = B.Curve;
			Tall = B.Tall;
			Shake = B.Flutter * Wind->Gusty * (0.4 + 0.6 * Gust);
			Hz = B.FlutterHz * 0.8;
			Time = Wind->Time;
			bOn = true;
		}
		/** High: over the foot, the mesh's own metres. */
		void operator()(V3& W, double High) const
		{
			High = std::max(0.0, High);
			const double Reach = High * (1.0 + (High / Tall - 1.0) * Curve);
			if (Shake > 0.0)
			{
				const double Ph[3] = { 1.7 * W.X + 0.9 * W.Y + 2.3 * W.Z, 0.8 * W.X + 2.1 * W.Y + 1.3 * W.Z, 2.6 * W.X + 1.4 * W.Y + 0.7 * W.Z };
				W.X += Shake * std::sin(2.0 * Pi * (Time * Hz + Ph[0]));
				W.Y += 0.8 * Shake * std::sin(2.0 * Pi * (Time * Hz * 0.83 + Ph[1]));
				W.Z += 0.6 * Shake * std::sin(2.0 * Pi * (Time * Hz * 1.21 + Ph[2]));
			}
			W.X += Lean[0] * Reach;
			W.Y += Lean[1] * Reach;
		}
	};

	/** The painter's Rasterize, dealt out: the same draws, the same spots; and the wind in them. */
	inline void Lay(Target& T, const View& V, const std::vector<Draw>& Given, bool bCull, const Breeze* Wind = nullptr)
	{
		std::vector<int> Order(Given.size());
		for (size_t K = 0; K < Order.size(); ++K) Order[K] = static_cast<int>(K);
		if (!V.bOrtho)
		{
			std::vector<double> Away(Given.size());
			for (size_t K = 0; K < Given.size(); ++K) Away[K] = AwayOf(Given[K], V.Eye);
			std::sort(Order.begin(), Order.end(), [&](int A, int B) { return Away[static_cast<size_t>(A)] != Away[static_cast<size_t>(B)] ? Away[static_cast<size_t>(A)] < Away[static_cast<size_t>(B)] : A < B; });
		}
		const int Strips = (T.H + Strip - 1) / Strip;
		constexpr size_t PieceTris = 3000, BatchTris = 500000;

		struct Tri
		{
			Vtx P[3];
			const Leaves* Cards = nullptr;
			uint8_t Mat = 0;
		};
		struct Job
		{
			std::vector<Piece> Pieces;
			std::vector<Tri> Tris;
			std::vector<SunTri> Sun;
			std::vector<int> First, In; // (each strip's triangles)
			std::vector<std::pair<int, int>> Rows;
		};
		size_t NextDraw = 0, NextTri = 0;
		std::vector<std::unique_ptr<Job>> Jobs;
		while (NextDraw < Order.size())
		{
			// a batch of jobs
			size_t NJobs = 0, In = 0;
			while (NextDraw < Order.size() && In < BatchTris)
			{
				if (NJobs == Jobs.size()) Jobs.push_back(std::make_unique<Job>());
				Job& J = *Jobs[NJobs++];
				J.Pieces.clear();
				J.Tris.clear();
				J.Sun.clear();
				J.Rows.clear();
				size_t Have = 0;
				while (NextDraw < Order.size() && Have < PieceTris)
				{
					const Draw& D = Given[static_cast<size_t>(Order[NextDraw])];
					const size_t Of = D.M->Triangles.size() / 3, Take = std::min(Of - NextTri, PieceTris - Have + PieceTris / 2);
					if (Take > 0) J.Pieces.push_back({ Order[NextDraw], NextTri, NextTri + Take });
					Have += Take;
					NextTri += Take;
					if (NextTri >= Of)
					{
						++NextDraw;
						NextTri = 0;
					}
				}
				In += Have;
			}
			Hands().For(static_cast<int>(NJobs), [&](int Which) {
				Job& J = *Jobs[static_cast<size_t>(Which)];
				thread_local std::vector<V3> At;
				thread_local std::vector<Vtx> Whole;
				thread_local std::vector<uint32_t> Seen, Done;
				thread_local uint32_t Mark = 0;
				for (const Piece& Pc : J.Pieces)
				{
					const Draw& D = Given[static_cast<size_t>(Pc.Draw)];
					const LandField::Mesh& M = *D.M;
					const size_t N = M.Points();
					if (Seen.size() < N)
					{
						At.resize(N);
						Whole.resize(N);
						Seen.assign(N, 0);
						Done.assign(N, 0);
						Mark = 0;
					}
					++Mark;
					const Swayed Sway(Wind, D);
					auto See = [&](uint32_t K) -> const V3& {
						if (Seen[K] != Mark)
						{
							Seen[K] = Mark;
							V3 W{ M.Positions[K * 3], M.Positions[K * 3 + 1], M.Positions[K * 3 + 2] };
							if (D.bPlaced)
							{
								const double LX = W.X * D.Scale, LY = W.Y * D.Scale;
								const double High = W.Z;
								const V3 Off = Leant(D, { LX * D.C - LY * D.S, LX * D.S + LY * D.C, W.Z * D.ScaleZ });
								W = { D.X + Off.X, D.Y + Off.Y, D.Z + Off.Z };
								if (Sway.bOn) Sway(W, High);
							}
							At[K] = V.ToView(W);
						}
						return At[K];
					};
					auto Fully = [&](uint32_t K) -> const Vtx& {
						if (Done[K] != Mark)
						{
							Done[K] = Mark;
							Vtx& O = Whole[K];
							O = Vtx{};
							const V3& Q = At[K];
							O.X = Q.X;
							O.Y = Q.Y;
							O.Z = Q.Z;
							if ((D.Cards || !M.Marks.empty()) && M.Uvs.size() >= 2 * N)
							{
								O.U = M.Uvs[K * 2];
								O.V = M.Uvs[K * 2 + 1];
							}
							O.Mark = M.Marks.empty() || M.Uvs.empty() ? -1 : M.Marks[K];
							O.Wall = M.Marks.empty() || !M.Uvs.empty() ? -1 : M.Marks[K];
							V3 Nm{ M.Normals[K * 3], M.Normals[K * 3 + 1], M.Normals[K * 3 + 2] };
							if (D.bPlaced)
							{
								const double NX = Nm.X / D.Scale, NY = Nm.Y / D.Scale;
								Nm = Leant(D, Unit({ NX * D.C - NY * D.S, NX * D.S + NY * D.C, Nm.Z / D.ScaleZ }));
							}
							const LandField::Rgb8 Cl = D.Thin ? D.Thin->Colours[K] : M.Colours[K];
							// (a sheet of water's own mark says what lies under it: a river 255, a flooded rice plot 125 times its leaf)
							O.Whole = D.Mat == MatWater && O.Wall >= 0 ? static_cast<float>(O.Wall) / 255.0f : D.Thin ? static_cast<float>(D.Thin->Whole[K]) / 255.0f : 1.0f;
							for (size_t Pin = 0; Pin < 2 && D.Thin && !D.Thin->Lit.empty(); ++Pin) O.Lit[Pin] = D.Thin->Lit[2 * K + Pin];
							O.C[0] = LinearOf[Cl.R] * D.Tint[0];
							O.C[1] = LinearOf[Cl.G] * D.Tint[1];
							O.C[2] = LinearOf[Cl.B] * D.Tint[2];
							O.N[0] = static_cast<float>(Nm.X);
							O.N[1] = static_cast<float>(Nm.Y);
							O.N[2] = static_cast<float>(Nm.Z);
						}
						return Whole[K];
					};
					const Leaves* Cards = D.Cards && D.Cards->bRinds && T.bDepthOnly ? nullptr : D.Cards;
					const bool bBack = bCull && (!Cards || Cards->bRinds || (Cards->bBothInMesh && !T.bDepthOnly));
					auto Rows = [&](const double (&SX)[3], const double (&SY)[3], int& R0, int& R1) {
						// (false where it covers no spot's middle)
						const double Ax = std::min({ SX[0], SX[1], SX[2] }), Bx = std::max({ SX[0], SX[1], SX[2] }), Ay = std::min({ SY[0], SY[1], SY[2] }), By = std::max({ SY[0], SY[1], SY[2] });
						if (Bx < 0.5 || Ax > T.W - 0.5 || By < 0.5 || Ay > T.H - 0.5) return false;
						if (std::ceil(Ax - 0.5) > std::floor(Bx - 0.5) || std::ceil(Ay - 0.5) > std::floor(By - 0.5)) return false;
						R0 = std::max(0, static_cast<int>(std::ceil(Ay - 0.5))) / Strip;
						R1 = std::min(T.H - 1, static_cast<int>(std::floor(By - 0.5))) / Strip;
						return true;
					};
					for (size_t Tr = Pc.From; Tr < Pc.To; ++Tr)
					{
						const uint32_t* I = &M.Triangles[Tr * 3];
						const V3 &A = See(I[0]), &B = See(I[1]), &C = See(I[2]);
						double SX[3], SY[3];
						int R0 = 0, R1 = 0;
						if (V.bOrtho)
						{
							V.ToScreen(A.X, A.Y, A.Z, SX[0], SY[0]);
							V.ToScreen(B.X, B.Y, B.Z, SX[1], SY[1]);
							V.ToScreen(C.X, C.Y, C.Z, SX[2], SY[2]);
							if (!Rows(SX, SY, R0, R1)) continue;
							SunTri S;
							const V3* P[3] = { &A, &B, &C };
							for (int K = 0; K < 3; ++K)
							{
								S.X[K] = static_cast<float>(Cards ? P[K]->X : SX[K]);
								S.Y[K] = static_cast<float>(Cards ? P[K]->Y : SY[K]);
								S.Z[K] = static_cast<float>(P[K]->Z);
								S.U[K] = Cards && M.Uvs.size() >= 2 * N ? M.Uvs[I[K] * 2] : 0.0f;
								S.V[K] = Cards && M.Uvs.size() >= 2 * N ? M.Uvs[I[K] * 2 + 1] : 0.0f;
							}
							S.Cards = Cards;
							J.Sun.push_back(S);
							J.Rows.emplace_back(R0, R1);
							continue;
						}
						const bool bA = A.Z >= V.Near, bB = B.Z >= V.Near, bC = C.Z >= V.Near;
						if (!bA && !bB && !bC) continue;
						auto Keep = [&](const Vtx& Pa, const Vtx& Pb, const Vtx& Pc2) {
							J.Tris.push_back({ { Pa, Pb, Pc2 }, Cards, D.Mat });
							J.Rows.emplace_back(R0, R1);
						};
						auto Tried = [&](const double (&Px)[3], const double (&Py)[3]) {
							if (bBack && (Px[1] - Px[0]) * (Py[2] - Py[0]) - (Py[1] - Py[0]) * (Px[2] - Px[0]) >= 0.0) return false;
							return Rows(Px, Py, R0, R1);
						};
						if (bA && bB && bC)
						{
							V.ToScreen(A.X, A.Y, A.Z, SX[0], SY[0]);
							V.ToScreen(B.X, B.Y, B.Z, SX[1], SY[1]);
							V.ToScreen(C.X, C.Y, C.Z, SX[2], SY[2]);
							if (Tried(SX, SY)) Keep(Fully(I[0]), Fully(I[1]), Fully(I[2]));
							continue;
						}
						Vtx Poly[4];
						int NP = 0;
						for (int K = 0; K < 3; ++K)
						{
							const Vtx Cur = Fully(I[K]), Nxt = Fully(I[(K + 1) % 3]);
							const bool bCur = Cur.Z >= V.Near, bNxt = Nxt.Z >= V.Near;
							if (bCur) Poly[NP++] = Cur;
							if (bCur != bNxt) Poly[NP++] = Between(Cur, Nxt, V.Near);
						}
						for (int K = 1; K + 1 < NP; ++K)
						{
							V.ToScreen(Poly[0].X, Poly[0].Y, Poly[0].Z, SX[0], SY[0]);
							V.ToScreen(Poly[K].X, Poly[K].Y, Poly[K].Z, SX[1], SY[1]);
							V.ToScreen(Poly[K + 1].X, Poly[K + 1].Y, Poly[K + 1].Z, SX[2], SY[2]);
							if (Tried(SX, SY)) Keep(Poly[0], Poly[K], Poly[K + 1]);
						}
					}
				}
				// (each strip's own list)
				J.First.assign(static_cast<size_t>(Strips) + 1, 0);
				for (const auto& [R0, R1] : J.Rows)
					for (int R = R0; R <= R1; ++R) ++J.First[static_cast<size_t>(R) + 1];
				for (int R = 0; R < Strips; ++R) J.First[static_cast<size_t>(R) + 1] += J.First[static_cast<size_t>(R)];
				J.In.resize(static_cast<size_t>(J.First[static_cast<size_t>(Strips)]));
				std::vector<int> Put(J.First.begin(), J.First.end() - 1);
				for (size_t K = 0; K < J.Rows.size(); ++K)
					for (int R = J.Rows[K].first; R <= J.Rows[K].second; ++R) J.In[static_cast<size_t>(Put[static_cast<size_t>(R)]++)] = static_cast<int>(K);
			});
			Hands().For(Strips, [&](int R) {
				for (size_t K = 0; K < NJobs; ++K)
				{
					const Job& J = *Jobs[K];
					for (int At = J.First[static_cast<size_t>(R)]; At < J.First[static_cast<size_t>(R) + 1]; ++At)
					{
						const size_t Of = static_cast<size_t>(J.In[static_cast<size_t>(At)]);
						if (!V.bOrtho)
						{
							const Tri& Tr = J.Tris[Of];
							Fill(T, V, Tr.P[0], Tr.P[1], Tr.P[2], Tr.Mat, bCull, R, Strips, Tr.Cards);
							continue;
						}
						const SunTri& S = J.Sun[Of];
						if (!S.Cards)
						{
							FillDepth(T.Depth.data(), T.W, R * Strip, std::min(T.H, (R + 1) * Strip), S.X, S.Y, S.Z);
							continue;
						}
						Vtx P[3];
						for (int C = 0; C < 3; ++C)
						{
							P[C].X = S.X[C];
							P[C].Y = S.Y[C];
							P[C].Z = S.Z[C];
							P[C].U = S.U[C];
							P[C].V = S.V[C];
						}
						Fill(T, V, P[0], P[1], P[2], MatGround, false, R, Strips, S.Cards);
					}
				}
			});
		}
	}

	/** A shadow map of the film's: what stands still, kept, and what moves, laid anew each frame, from the same place. */
	struct SunMap
	{
		Shadow Still;                 // (the painter's: its view, depths, spot and softness)
		std::vector<float> Moving;
		double Size = 0.0;
		bool bLaid = false;
		V3 At;
	};

	/** The sun's maps for a film: a fine one about what the eye is near, a middling one and a wide one over the field. */
	class SunMaps
	{
	public:
		SunMap Maps[3];
		int Side = 4096;
		double Took = 0.0;
		int Relaid = 0;

		/** Before a frame: the eye and where it looks; what must be laid anew is. */
		void Lay(const LandField::Ground& G, const Light& L, const V3& Eye, const V3& Fwd, double High, double FieldWide)
		{
			const auto T0 = Clock::now();
			Relaid = 0;
			V3 Ahead = Unit({ Fwd.X, Fwd.Y, 0.0 });
			const double Down = std::max(0.0, -Fwd.Z);
			const double Size0 = std::clamp(90.0 + 4.0 * High, 90.0, 420.0);
			const double Sizes[3] = { Size0, std::clamp(4.0 * Size0, 480.0, 1500.0), std::max(1900.0, 0.8 * FieldWide) };
			// (how far ahead of the eye its middle lies: a level look sees far, one straight down only what is under it)
			const double Reach = Down > 0.2 ? std::min(0.42, High / std::max(0.05, Down / std::sqrt(std::max(1e-6, 1.0 - Down * Down))) / Size0) : 0.42;
			for (int K = 0; K < 3; ++K)
			{
				SunMap& M = Maps[K];
				const V3 Mid = V3{ Eye.X, Eye.Y, 0.0 } + Ahead * (Sizes[K] * (K == 0 ? Reach : 0.40));
				const V3 Off = V3{ Mid.X, Mid.Y, 0.0 } - V3{ M.At.X, M.At.Y, 0.0 };
				const double Moved = std::sqrt(Dot(Off, Off));
				if (M.bLaid && Moved < M.Size * (K == 2 ? 0.22 : 0.14) && Sizes[K] < M.Size * 1.35 && Sizes[K] > M.Size * 0.6) continue;
				M.Size = Sizes[K];
				M.At = { Mid.X, Mid.Y, G.HeightAt(Mid.X, Mid.Y) };
				M.Still.V = FromSun(L.Sun, M.At, M.Size, Side);
				M.Still.Texel = M.Size / Side;
				M.Still.Soft = K == 0 ? 2.5 : K == 1 ? 1.8 : 1.3;
				// (its middle on whole spots, so that a shadow's edge stays where it is when the map moves on)
				{
					const double A = Dot(M.Still.V.Eye, M.Still.V.Right), B = Dot(M.Still.V.Eye, M.Still.V.Up), Tx = M.Still.Texel;
					M.Still.V.Eye = M.Still.V.Eye + M.Still.V.Right * (std::round(A / Tx) * Tx - A) + M.Still.V.Up * (std::round(B / Tx) * Tx - B);
				}
				M.Still.T.W = M.Still.T.H = Side;
				M.Still.T.bDepthOnly = true;
				M.Still.T.Depth.resize(static_cast<size_t>(Side) * static_cast<size_t>(Side));
				Blank(M.Still.T.Depth);
				Scene Sc;
				Gather(Sc, G, M.Still.V, Eye, 700.0, false, {}, true);
				LandFilm::Lay(M.Still.T, M.Still.V, Sc.Draws, false);
				M.bLaid = true;
				++Relaid;
			}
			Took = Since(T0);
		}

		/** The ground was torn at (X, Y), Reach metres round: the maps' own depths there are laid anew. */
		void Mend(const LandField::Ground& G, const V3& Eye, double X, double Y, double Reach)
		{
			for (SunMap& M : Maps)
			{
				if (!M.bLaid) continue;
				const V3 Q = M.Still.V.ToView({ X, Y, G.HeightAt(X, Y) });
				double SX = 0.0, SY = 0.0;
				M.Still.V.ToScreen(Q.X, Q.Y, Q.Z, SX, SY);
				const int R = static_cast<int>(std::ceil(Reach / M.Still.Texel)) + 2;
				const int X0 = std::clamp(static_cast<int>(SX) - R, 0, Side), X1 = std::clamp(static_cast<int>(SX) + R, 0, Side), Y0 = std::clamp(static_cast<int>(SY) - R, 0, Side), Y1 = std::clamp(static_cast<int>(SY) + R, 0, Side);
				if (X1 - X0 < 2 || Y1 - Y0 < 2) continue;
				const int N = std::max(X1 - X0, Y1 - Y0);
				Target T;
				T.Init(N, N, true);
				View V = M.Still.V;
				V.W = V.H = N;
				V.Half = 0.5 * N * M.Still.Texel;
				V.Eye = M.Still.V.Eye + M.Still.V.Right * ((X0 + 0.5 * N - 0.5 * Side) * M.Still.Texel) - M.Still.V.Up * ((Y0 + 0.5 * N - 0.5 * Side) * M.Still.Texel);
				Scene Sc;
				Gather(Sc, G, V, Eye, 700.0, false, {}, true);
				LandFilm::Lay(T, V, Sc.Draws, false);
				for (int Yy = Y0; Yy < Y1; ++Yy)
					std::memcpy(&M.Still.T.Depth[static_cast<size_t>(Yy) * static_cast<size_t>(Side) + static_cast<size_t>(X0)], &T.Depth[static_cast<size_t>(Yy - Y0) * static_cast<size_t>(N)], static_cast<size_t>(X1 - X0) * sizeof(float));
			}
		}

		void BlankMoving()
		{
			for (SunMap& M : Maps)
			{
				M.Moving.resize(static_cast<size_t>(Side) * static_cast<size_t>(Side));
				Blank(M.Moving);
			}
		}

		static void Blank(std::vector<float>& D)
		{
			constexpr size_t Part = 1u << 18;
			Hands().For(static_cast<int>((D.size() + Part - 1) / Part), [&](int K) { std::fill(D.begin() + static_cast<std::ptrdiff_t>(static_cast<size_t>(K) * Part), D.begin() + static_cast<std::ptrdiff_t>(std::min(D.size(), (static_cast<size_t>(K) + 1) * Part)), Empty); });
		}

		/** The painter's LitBy over both of a map's depths, the finest map that holds the place first. */
		double Lit(const V3& P, const V3& N, double Lean, bool bPlane) const
		{
			for (const SunMap& M : Maps)
			{
				const Shadow& S = M.Still;
				const V3 Q = S.V.ToView(P + N * (S.Texel * (1.5 + Lean)) + S.V.Fwd * -(S.Texel * 0.6));
				double SX, SY;
				S.V.ToScreen(Q.X, Q.Y, Q.Z, SX, SY);
				const double Margin = S.Soft + 2.0;
				if (SX < Margin || SY < Margin || SX > S.T.W - Margin || SY > S.T.H - Margin) continue;
				double GX = 0.0, GY = 0.0;
				const double Away = Dot(N, S.V.Fwd);
				if (bPlane && Away < -1e-3)
				{
					GX = -Dot(N, S.V.Right) / Away * S.Texel;
					GY = Dot(N, S.V.Up) / Away * S.Texel;
					const double Run = std::hypot(GX, GY), Most = 8.0 * S.Texel;
					if (Run > Most)
					{
						GX *= Most / Run;
						GY *= Most / Run;
					}
				}
				int Got = 0;
				for (const auto& Tp : Taps)
				{
					const int X = static_cast<int>(SX + Tp[0] * S.Soft), Y = static_cast<int>(SY + Tp[1] * S.Soft);
					const double Z = Q.Z + GX * (X + 0.5 - SX) + GY * (Y + 0.5 - SY) - S.Texel * 0.5;
					const size_t At = static_cast<size_t>(Y) * static_cast<size_t>(S.T.W) + static_cast<size_t>(X);
					if (Z <= S.T.Depth[At] && Z <= M.Moving[At]) ++Got;
				}
				return Got / 12.0;
			}
			return 1.0;
		}
	};
}
