#include "Battle/LandReplay.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>

namespace LandReplay
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846;

		/** The short way round from A to B (radians, -pi to pi). */
		double Turned(double A, double B)
		{
			double D = std::fmod(B - A, 2.0 * Pi);
			if (D > Pi) D -= 2.0 * Pi;
			if (D < -Pi) D += 2.0 * Pi;
			return D;
		}

		using Point = std::pair<double, double>;

		/** The distance from P to the straight stretch from A to B (to A where they are one point). */
		double Off(const Point& P, const Point& A, const Point& B)
		{
			const double Dx = B.first - A.first, Dy = B.second - A.second, Long = std::hypot(Dx, Dy);
			if (Long < 1.0e-9)
			{
				return std::hypot(P.first - A.first, P.second - A.second);
			}
			return std::abs((P.first - A.first) * Dy - (P.second - A.second) * Dx) / Long;
		}

		/** A closed ring's area, anticlockwise counted up (shoelace). */
		double Area(const std::vector<Point>& Ring)
		{
			double Sum = 0.0;
			for (size_t K = 0; K < Ring.size(); ++K)
			{
				const Point& A = Ring[K];
				const Point& B = Ring[(K + 1) % Ring.size()];
				Sum += A.first * B.second - B.first * A.second;
			}
			return Sum * 0.5;
		}

		/** Whether P lies inside a closed ring (even-odd). */
		bool Inside(const std::vector<Point>& Ring, const Point& P)
		{
			bool bIn = false;
			for (size_t K = 0, J = Ring.size() - 1; K < Ring.size(); J = K++)
			{
				const Point& A = Ring[K];
				const Point& B = Ring[J];
				if ((A.second > P.second) != (B.second > P.second) && P.first < (B.first - A.first) * (P.second - A.second) / (B.second - A.second) + A.first)
				{
					bIn = !bIn;
				}
			}
			return bIn;
		}

		/** Whether any of a block's ground lies in a shape: its box read every 20 m or so along its front and three deep,
		 * by the shape's outer edge (fieldworks have no clearings to speak of). */
		bool StandsIn(const Shape& S, const Piece& P, const Mark& At)
		{
			if (S.Rings.empty())
			{
				return false;
			}
			const std::vector<Point>& Ring = S.Rings.front();
			double X0 = Ring.front().first, X1 = X0, Y0 = Ring.front().second, Y1 = Y0;
			for (const Point& Each : Ring)
			{
				X0 = std::min(X0, Each.first);
				X1 = std::max(X1, Each.first);
				Y0 = std::min(Y0, Each.second);
				Y1 = std::max(Y1, Each.second);
			}
			const double Reach = 0.5 * std::hypot(P.W, P.D);
			if (At.X + Reach < X0 || At.X - Reach > X1 || At.Y + Reach < Y0 || At.Y - Reach > Y1)
			{
				return false;
			}
			const double Fx = std::sin(At.Face), Fy = std::cos(At.Face);
			const int Along = std::max(2, static_cast<int>(std::ceil(P.W / 20.0)));
			for (int J = -1; J <= 1; ++J)
			{
				for (int K = 0; K <= Along; ++K)
				{
					const double Across = (static_cast<double>(K) / Along - 0.5) * P.W, Ahead = 0.5 * J * P.D;
					if (Inside(Ring, { At.X + Fy * Across + Fx * Ahead, At.Y - Fx * Across + Fy * Ahead }))
					{
						return true;
					}
				}
			}
			return false;
		}

		/** Every block of the recording's views on the map, each with its marks, its way and its end (Map's Pieces and what is
		 * read off them), laid afresh. */
		void LayUnits(const LandFeed::Recording& Rec, Map& M)
		{
			M.Pieces.clear();
			M.bUnfound = M.bDestroyed = M.bFled = M.bFellBack = M.bGone = false;
			for (std::vector<std::string>& Names : M.Nations)
			{
				Names.clear();
			}
			// (the views the rules took as the battle ended: they know every block, so a live map takes what his side knew
			// the view before)
			auto After = [&](const LandFeed::View& V) { return V.bOver || (Rec.bOver && Rec.End > 0.0 && V.T >= Rec.End - 1.0e-6); };
			std::map<int, size_t> Index;
			std::vector<char> Stopped;
			for (const LandFeed::View& V : Rec.Views)
			{
				const bool bAfter = After(V);
				if (M.Me >= 0 && !bAfter)
				{
					M.PlayEnd = V.T;
					M.Found = 0;
					M.Enemies = 0;
					for (const LandFeed::Unit& U : V.Units)
					{
						if (U.Side >= 0 && U.Side <= 1 && U.Side != M.Me)
						{
							++M.Enemies;
							M.Found += U.bKnown ? 1 : 0;
						}
					}
				}
				for (const LandFeed::Unit& U : V.Units)
				{
					if (U.Side < 0 || U.Side > 1)
					{
						continue;
					}
					auto Found = Index.find(U.Id);
					if (Found == Index.end())
					{
						Piece P;
						P.Id = U.Id;
						P.Side = U.Side;
						for (const LandFeed::Block& B : Rec.Blocks)
						{
							if (B.Id == U.Id)
							{
								P.Nat = B.Nat;
								if (B.W > 0.0 && B.D > 0.0)
								{
									P.W = B.W;
									P.D = B.D;
								}
								break;
							}
						}
						Found = Index.emplace(U.Id, M.Pieces.size()).first;
						M.Pieces.push_back(P);
						Stopped.push_back(0);
					}
					Piece& P = M.Pieces[Found->second];
					if (Stopped[Found->second])
					{
						// (destroyed: held where it stood)
						continue;
					}
					// (a view twice at one time: the later stands)
					if (!P.Marks.empty() && P.Marks.back().T >= V.T)
					{
						P.Marks.pop_back();
					}
					Mark K;
					K.T = V.T;
					K.X = U.X;
					K.Y = U.Y;
					K.Face = U.Face;
					K.State = U.State;
					K.bSeen = M.Me < 0 || U.Side == M.Me || (bAfter ? !P.Marks.empty() && P.Marks.back().bSeen : U.bKnown);
					P.Marks.push_back(K);
					if (K.bSeen && U.Str <= 0.0 && U.State != "gone" && U.State != "withdrawn")
					{
						P.Ended = End::Destroyed;
						P.EndedAt = V.T;
						Stopped[Found->second] = 1;
					}
					if (K.bSeen && P.Kind.empty())
					{
						for (const LandFeed::Block& B : Rec.Blocks)
						{
							if (B.Id == U.Id)
							{
								P.Kind = B.Kind;
								break;
							}
						}
					}
				}
			}
			for (Piece& P : M.Pieces)
			{
				if (P.Ended == End::None && !P.Marks.empty() && P.Marks.back().T < M.T1 - 1.0e-6 && P.Marks.back().State != "gone" && P.Marks.back().State != "withdrawn")
				{
					// (in no later view, the recording silent on why: gone from the first view without it)
					P.Ended = End::Gone;
					P.EndedAt = M.T1;
					for (const LandFeed::View& V : Rec.Views)
					{
						if (V.T > P.Marks.back().T + 1.0e-6)
						{
							P.EndedAt = V.T;
							break;
						}
					}
				}
				M.bDestroyed = M.bDestroyed || P.Ended == End::Destroyed;
				M.bGone = M.bGone || P.Ended == End::Gone;
				for (const Mark& K : P.Marks)
				{
					M.bUnfound = M.bUnfound || !K.bSeen;
					M.bFled = M.bFled || K.State == "gone";
					M.bFellBack = M.bFellBack || K.State == "withdrawn";
				}
				for (size_t K = 0; K < P.Marks.size(); ++K)
				{
					const Mark& A = P.Marks[K];
					if (P.Way.empty() || K + 1 == P.Marks.size() || std::hypot(A.X - P.Way.back().X, A.Y - P.Way.back().Y) >= WayStep)
					{
						// (the last mark replaces a kept point too near it, so the way ends where the block does)
						if (K + 1 == P.Marks.size() && P.Way.size() > 1 && std::hypot(A.X - P.Way.back().X, A.Y - P.Way.back().Y) < WayStep)
						{
							P.Way.pop_back();
						}
						P.Way.push_back({ A.T, A.X, A.Y });
					}
				}
			}
		}

		/** When each of the map's fieldworks is found (Shape::bFound), once its blocks' marks are laid. */
		void FindWorks(const LandFeed::Field& F, Map& M)
		{
			// (his own side's ground: the zone it set out in, west, south, east and north)
			const double* Zone = M.Me == 1 ? F.ZoneDef : F.ZoneAtt;
			for (Shape& S : M.Shapes)
			{
				if (S.Kind != Look::Works || S.Rings.empty())
				{
					continue;
				}
				S.bFound = false;
				S.FoundAt = 0.0;
				bool bOwn = M.Me < 0;
				for (const Point& Each : S.Rings.front())
				{
					bOwn = bOwn || (Each.first > Zone[0] && Each.first < Zone[2] && Each.second > Zone[1] && Each.second < Zone[3]);
				}
				if (bOwn)
				{
					S.bFound = true;
					S.FoundAt = M.T0;
					continue;
				}
				for (const Piece& P : M.Pieces)
				{
					for (const Mark& K : P.Marks)
					{
						if (S.bFound && K.T >= S.FoundAt)
						{
							break;
						}
						if (K.bSeen && StandsIn(S, P, K))
						{
							S.bFound = true;
							S.FoundAt = K.T;
							break;
						}
					}
				}
			}
		}

		/** A nation's word for the key: the recording's adjective for it (its nations, else the side's whose lead nation it
		 * is), else its code. The rules' practice armies are no nation's (sample.ts: RED and BLU, "Your" and "Enemy"), so
		 * theirs reads as what it is, "Your army" and "Enemy army". */
		std::string NationWord(const LandFeed::Recording& Rec, const std::string& Nat, int Side)
		{
			std::string Word;
			for (const std::pair<std::string, std::string>& Each : Rec.Nations)
			{
				if (Each.first == Nat)
				{
					Word = Each.second;
				}
			}
			for (const int S : { Side, 1 - Side })
			{
				if (Word.empty() && (Rec.Sides[S].Nat == Nat || (S == Side && Nat.empty())))
				{
					Word = Rec.Sides[S].Adj.empty() ? Rec.Sides[S].Nat : Rec.Sides[S].Adj;
				}
			}
			if (Word.empty())
			{
				Word = Nat;
			}
			return Word == "Your" || Word == "Enemy" ? Word + " army" : Word;
		}

		/** The nations each ink's bars stand for (Map::Nations), once every block's marks are laid. */
		void NameNations(const LandFeed::Recording& Rec, Map& M)
		{
			for (int Ink = 0; Ink < 2; ++Ink)
			{
				const int Brass = M.Me == 1 ? 1 : 0, Side = Ink == 0 ? Brass : 1 - Brass;
				const std::string& Lead = Rec.Sides[Side].Nat;
				std::vector<std::string>& Names = M.Nations[Ink];
				// (the lead nation's blocks first, then every other's; a block no view showed him leaves its nation out)
				for (const bool bLead : { true, false })
				{
					for (const Piece& P : M.Pieces)
					{
						if (P.Side != Side || (P.Nat.empty() || P.Nat == Lead) != bLead || std::none_of(P.Marks.begin(), P.Marks.end(), [](const Mark& K) { return K.bSeen; }))
						{
							continue;
						}
						const std::string Word = NationWord(Rec, P.Nat, Side);
						if (!Word.empty() && std::find(Names.begin(), Names.end(), Word) == Names.end())
						{
							Names.push_back(Word);
						}
					}
				}
				if (Names.empty())
				{
					Names.push_back(NationWord(Rec, Lead, Side));
				}
			}
		}

		/** A closed ring straightened (Douglas and Peucker's way, Tolerance metres): its first point and the point
		 * furthest from it kept, then in each stretch between kept points the point furthest from the stretch, while that
		 * is further than Tolerance. Fewer than four left: the ring as it was. */
		std::vector<Point> Straightened(const std::vector<Point>& Ring, double Tolerance)
		{
			const size_t N = Ring.size();
			if (N <= 4)
			{
				return Ring;
			}
			size_t Far = 0;
			double Most = -1.0;
			for (size_t K = 1; K < N; ++K)
			{
				const double D = std::hypot(Ring[K].first - Ring[0].first, Ring[K].second - Ring[0].second);
				if (D > Most)
				{
					Most = D;
					Far = K;
				}
			}
			std::vector<char> Kept(N + 1, 0);
			Kept[0] = Kept[Far] = Kept[N] = 1;
			auto PointAt = [&](size_t K) -> const Point& { return Ring[K % N]; };
			std::vector<std::pair<size_t, size_t>> Stretches = { { 0, Far }, { Far, N } };
			while (!Stretches.empty())
			{
				const auto [From, To] = Stretches.back();
				Stretches.pop_back();
				size_t Worst = From;
				double Furthest = Tolerance;
				for (size_t K = From + 1; K < To; ++K)
				{
					const double D = Off(PointAt(K), PointAt(From), PointAt(To));
					if (D > Furthest)
					{
						Furthest = D;
						Worst = K;
					}
				}
				if (Worst != From)
				{
					Kept[Worst] = 1;
					Stretches.push_back({ From, Worst });
					Stretches.push_back({ Worst, To });
				}
			}
			std::vector<Point> Out;
			for (size_t K = 0; K < N; ++K)
			{
				if (Kept[K])
				{
					Out.push_back(Ring[K]);
				}
			}
			return Out.size() >= 4 ? Out : Ring;
		}

		/** A closed ring's corners cut once (Chaikin's way): each stretch's quarter and three quarters. */
		std::vector<Point> Cut(const std::vector<Point>& Ring)
		{
			std::vector<Point> Out;
			Out.reserve(Ring.size() * 2);
			for (size_t K = 0; K < Ring.size(); ++K)
			{
				const Point& A = Ring[K];
				const Point& B = Ring[(K + 1) % Ring.size()];
				Out.emplace_back(A.first * 0.75 + B.first * 0.25, A.second * 0.75 + B.second * 0.25);
				Out.emplace_back(A.first * 0.25 + B.first * 0.75, A.second * 0.25 + B.second * 0.75);
			}
			return Out;
		}

		/**
		 * The field's woods, built ground and wet ground as shapes. For each look, the edges of its cells that face a cell
		 * of another look (or none) are walked round, the look on the left: at a corner where two of its cells meet only
		 * there, the walk turns right, so the two are one piece. A walk that goes round anticlockwise is a piece's outer
		 * edge, one that goes clockwise a clearing in it. Each ring is put through the middles of its cells' sides (a cell
		 * stepping beside the next runs straight between them), straightened, and its corners cut. The field's edge
		 * cells are read once more beyond it, so a wood that runs off the field is cut by the field's edge, not rounded.
		 */
		void Trace(const LandFeed::Field& F, std::vector<Shape>& Out)
		{
			const int Cols = F.Cols, Rows = F.Rows;
			if (Cols <= 0 || Rows <= 0 || F.Cell <= 0.0 || F.Ground.size() < static_cast<size_t>(Cols) * static_cast<size_t>(Rows))
			{
				return;
			}
			// (each ground word's look once, -1 for none)
			std::vector<int> Of(F.Grounds.size(), -1);
			for (size_t K = 0; K < F.Grounds.size(); ++K)
			{
				Look L = Look::Woods;
				if (LookOf(F.Grounds[K], L))
				{
					Of[K] = static_cast<int>(L);
				}
			}
			// (the cells from -1 to Cols and -1 to Rows: the edge's cells read again beyond it)
			auto At = [&](int C, int R) -> int
			{
				if (C < -1 || C > Cols || R < -1 || R > Rows)
				{
					return -1;
				}
				C = std::clamp(C, 0, Cols - 1);
				R = std::clamp(R, 0, Rows - 1);
				const size_t G = F.Ground[static_cast<size_t>(R) * static_cast<size_t>(Cols) + static_cast<size_t>(C)];
				return G < Of.size() ? Of[G] : -1;
			};
			// A cell side walked: from corner (I, J) one cell east, north, west or south (0 to 3).
			struct Side
			{
				int I = 0, J = 0, Dir = 0;
			};
			constexpr int Dx[4] = { 1, 0, -1, 0 }, Dy[4] = { 0, 1, 0, -1 };
			// (the corners from -1 to Cols + 1 and -1 to Rows + 1)
			const int CornersAcross = Cols + 3;
			auto CornerOf = [&](int I, int J) { return static_cast<size_t>(J + 1) * static_cast<size_t>(CornersAcross) + static_cast<size_t>(I + 1); };
			const size_t CornerCount = static_cast<size_t>(Rows + 3) * static_cast<size_t>(CornersAcross);
			for (int L = 0; L < Looks; ++L)
			{
				const bool bSquare = static_cast<Look>(L) == Look::Works;
				std::vector<Side> Sides;
				// (the sides leaving each corner: at most two)
				std::vector<std::array<int, 2>> Leaving(CornerCount, { -1, -1 });
				auto Add = [&](int I, int J, int Dir)
				{
					std::array<int, 2>& Slot = Leaving[CornerOf(I, J)];
					Slot[Slot[0] < 0 ? 0 : 1] = static_cast<int>(Sides.size());
					Sides.push_back({ I, J, Dir });
				};
				for (int R = -1; R <= Rows; ++R)
				{
					for (int C = -1; C <= Cols; ++C)
					{
						if (At(C, R) != L)
						{
							continue;
						}
						// (each side facing another look, walked with this cell on the left)
						if (At(C, R - 1) != L)
						{
							Add(C, R, 0);
						}
						if (At(C + 1, R) != L)
						{
							Add(C + 1, R, 1);
						}
						if (At(C, R + 1) != L)
						{
							Add(C + 1, R + 1, 2);
						}
						if (At(C - 1, R) != L)
						{
							Add(C, R + 1, 3);
						}
					}
				}
				std::vector<char> Walked(Sides.size(), 0);
				std::vector<std::vector<Point>> Outer, Clearing;
				for (size_t First = 0; First < Sides.size(); ++First)
				{
					if (Walked[First])
					{
						continue;
					}
					std::vector<Point> Ring;
					size_t Now = First;
					int Prev = static_cast<int>(First);
					bool bShut = false;
					for (size_t Guard = 0; Guard <= Sides.size(); ++Guard)
					{
						Walked[Now] = 1;
						const Side& E = Sides[Now];
						if (!bSquare)
						{
							Ring.emplace_back((E.I + 0.5 * Dx[E.Dir]) * F.Cell, (E.J + 0.5 * Dy[E.Dir]) * F.Cell);
						}
						else if (Ring.empty() || Sides[Now].Dir != Sides[static_cast<size_t>(Prev)].Dir)
						{
							// (works: the cells' own corners, one point a corner)
							Ring.emplace_back(E.I * F.Cell, E.J * F.Cell);
						}
						Prev = static_cast<int>(Now);
						const std::array<int, 2>& Next = Leaving[CornerOf(E.I + Dx[E.Dir], E.J + Dy[E.Dir])];
						int Take = Next[0];
						if (Next[1] >= 0)
						{
							// (two cells meeting only at this corner: the right turn)
							const int Right = (E.Dir + 3) % 4;
							Take = Sides[static_cast<size_t>(Next[0])].Dir == Right ? Next[0] : Next[1];
						}
						if (Take < 0)
						{
							break;
						}
						if (static_cast<size_t>(Take) == First)
						{
							bShut = true;
							break;
						}
						if (Walked[static_cast<size_t>(Take)])
						{
							break;
						}
						Now = static_cast<size_t>(Take);
					}
					if (!bShut || Ring.size() < 3)
					{
						continue;
					}
					if (bSquare && Ring.size() >= 2 && Sides[First].Dir == Sides[static_cast<size_t>(Prev)].Dir)
					{
						// (the walk began part way along a side: that side's corner is where the last stretch began)
						Ring.erase(Ring.begin());
					}
					if (Ring.size() < 3)
					{
						continue;
					}
					const bool bOuter = Area(Ring) > 0.0;
					std::vector<Point> Smooth = bSquare ? Ring : Straightened(Ring, Straight * F.Cell);
					for (int K = 0; K < (bSquare ? 0 : Cuts); ++K)
					{
						Smooth = Cut(Smooth);
					}
					(bOuter ? Outer : Clearing).push_back(std::move(Smooth));
				}
				// Each clearing to the smallest piece round it.
				std::vector<Shape> Pieces(Outer.size());
				std::vector<double> Sizes(Outer.size());
				for (size_t K = 0; K < Outer.size(); ++K)
				{
					Pieces[K].Kind = static_cast<Look>(L);
					Sizes[K] = Area(Outer[K]);
					Pieces[K].Rings.push_back(std::move(Outer[K]));
				}
				for (std::vector<Point>& Hole : Clearing)
				{
					size_t Best = Pieces.size();
					for (size_t K = 0; K < Pieces.size(); ++K)
					{
						if ((Best == Pieces.size() || Sizes[K] < Sizes[Best]) && Inside(Pieces[K].Rings.front(), Hole.front()))
						{
							Best = K;
						}
					}
					if (Best < Pieces.size())
					{
						Pieces[Best].Rings.push_back(std::move(Hole));
					}
				}
				for (Shape& Piece : Pieces)
				{
					Out.push_back(std::move(Piece));
				}
			}
		}
	}

	bool LookOf(const std::string& Ground, Look& Out)
	{
		if (Ground == "woods" || Ground == "park")
		{
			Out = Look::Woods;
			return true;
		}
		if (Ground == "buildings" || Ground == "suburb" || Ground == "industry")
		{
			Out = Look::Town;
			return true;
		}
		if (Ground == "works" || Ground == "bunker")
		{
			Out = Look::Works;
			return true;
		}
		if (Ground == "water" || Ground == "marsh")
		{
			Out = Look::Wet;
			return true;
		}
		return false;
	}

	bool Filled(const Shape& S, double T)
	{
		return S.Kind != Look::Works || (S.bFound && T >= S.FoundAt - 1.0e-6);
	}

	std::string Listed(const std::vector<std::string>& Names)
	{
		std::string Out;
		for (size_t K = 0; K < Names.size(); ++K)
		{
			Out += (K == 0 ? "" : K + 1 == Names.size() ? " and " : ", ") + Names[K];
		}
		return Out;
	}

	bool Build(const LandFeed::Recording& Rec, Map& Out, std::string& OutWhy)
	{
		if (Rec.Ground.W <= 0.0 || Rec.Ground.H <= 0.0)
		{
			OutWhy = "the recording has no field";
			return false;
		}
		if (Rec.Views.size() < 2)
		{
			OutWhy = "the recording has fewer than two views";
			return false;
		}
		Map M;
		M.W = Rec.Ground.W;
		M.H = Rec.Ground.H;
		M.T0 = Rec.Views.front().T;
		M.T1 = Rec.Views.back().T;
		if (M.T1 - M.T0 < 1.0)
		{
			OutWhy = "the battle lasted under a second";
			return false;
		}
		M.Me = Rec.bLive ? Rec.Me : -1;
		M.Title = Rec.Title;
		M.TownName = Rec.Ground.TownName;
		M.TownX = Rec.Ground.TownX;
		M.TownY = Rec.Ground.TownY;
		M.TownR = Rec.Ground.TownR;
		Trace(Rec.Ground, M.Shapes);
		for (const Shape& Each : M.Shapes)
		{
			M.bWorks = M.bWorks || Each.Kind == Look::Works;
		}

		LayUnits(Rec, M);
		if (M.Pieces.empty())
		{
			OutWhy = "the views hold no units";
			return false;
		}
		FindWorks(Rec.Ground, M);
		NameNations(Rec, M);
		Out = std::move(M);
		return true;
	}

	void Refresh(const LandFeed::Recording& Rec, Map& M)
	{
		if (Rec.Views.empty())
		{
			return;
		}
		M.T1 = Rec.Views.back().T;
		LayUnits(Rec, M);
		FindWorks(Rec.Ground, M);
		NameNations(Rec, M);
	}

	std::vector<std::pair<double, double>> Across(const Shape& S, double Y)
	{
		std::vector<double> Xs;
		for (const std::vector<std::pair<double, double>>& Ring : S.Rings)
		{
			for (size_t K = 0; K < Ring.size(); ++K)
			{
				const std::pair<double, double>& A = Ring[K];
				const std::pair<double, double>& B = Ring[(K + 1) % Ring.size()];
				// (a stretch counts where it runs from at or below the line to above it, or back)
				if ((A.second <= Y) != (B.second <= Y))
				{
					Xs.push_back(A.first + (B.first - A.first) * (Y - A.second) / (B.second - A.second));
				}
			}
		}
		std::sort(Xs.begin(), Xs.end());
		std::vector<std::pair<double, double>> Runs;
		for (size_t K = 0; K + 1 < Xs.size(); K += 2)
		{
			if (Xs[K + 1] > Xs[K])
			{
				Runs.emplace_back(Xs[K], Xs[K + 1]);
			}
		}
		return Runs;
	}

	std::vector<Patch> Bands(const Shape& S, double Step, double W, double H)
	{
		std::vector<Patch> Out;
		if (!(Step > 0.0) || W <= 0.0 || H <= 0.0 || S.Rings.empty())
		{
			return Out;
		}
		double Low = H, High = 0.0;
		for (const std::pair<double, double>& P : S.Rings.front())
		{
			Low = std::min(Low, P.second);
			High = std::max(High, P.second);
		}
		Low = std::max(0.0, Low);
		High = std::min(H, High);
		// (the bands from the field's foot, a whole number of steps, so shapes side by side band alike)
		std::vector<Patch> Open;
		for (double Y0 = std::floor(Low / Step) * Step; Y0 < High; Y0 += Step)
		{
			const double Y1 = std::min(H, Y0 + Step);
			std::vector<std::pair<double, double>> Runs = Across(S, std::clamp(0.5 * (Y0 + Y1), 0.0, H));
			std::vector<Patch> Here;
			for (const std::pair<double, double>& R : Runs)
			{
				Patch P;
				P.X0 = std::max(0.0, R.first);
				P.X1 = std::min(W, R.second);
				P.Y0 = std::max(0.0, Y0);
				P.Y1 = Y1;
				P.Kind = S.Kind;
				if (P.X1 > P.X0 && P.Y1 > P.Y0)
				{
					Here.push_back(P);
				}
			}
			bool bSame = Here.size() == Open.size();
			for (size_t K = 0; bSame && K < Here.size(); ++K)
			{
				bSame = std::abs(Here[K].X0 - Open[K].X0) <= 0.25 * Step && std::abs(Here[K].X1 - Open[K].X1) <= 0.25 * Step;
			}
			if (bSame)
			{
				for (Patch& P : Open)
				{
					P.Y1 = Y1;
				}
				continue;
			}
			Out.insert(Out.end(), Open.begin(), Open.end());
			Open = std::move(Here);
		}
		Out.insert(Out.end(), Open.begin(), Open.end());
		return Out;
	}

	const std::vector<Patch>& BandsOf(const Map& M, double Step)
	{
		if (!(Step > 0.0))
		{
			M.Banded.clear();
			M.BandedStep = 0.0;
			return M.Banded;
		}
		if (M.BandedStep > 0.0 && std::abs(M.BandedStep - Step) <= 0.01 * Step)
		{
			return M.Banded;
		}
		M.Banded.clear();
		for (size_t K = 0; K < M.Shapes.size(); ++K)
		{
			for (Patch P : Bands(M.Shapes[K], Step, M.W, M.H))
			{
				P.Of = static_cast<int>(K);
				M.Banded.push_back(P);
			}
		}
		M.BandedStep = Step;
		return M.Banded;
	}

	std::vector<std::vector<std::pair<double, double>>> Clip(const std::vector<std::pair<double, double>>& Points, bool bClosed, double W, double H)
	{
		std::vector<std::vector<std::pair<double, double>>> Out;
		if (W <= 0.0 || H <= 0.0 || Points.size() < 2)
		{
			return Out;
		}
		std::vector<std::pair<double, double>> Now;
		auto Close = [&]()
		{
			if (Now.size() >= 2)
			{
				Out.push_back(Now);
			}
			Now.clear();
		};
		const size_t Count = bClosed ? Points.size() + 1 : Points.size();
		for (size_t K = 1; K < Count; ++K)
		{
			const std::pair<double, double>& From = Points[K - 1];
			const std::pair<double, double>& To = Points[K % Points.size()];
			// (the stretch cut to the field: Liang and Barsky's way, its part from T0 to T1)
			const double X0 = From.first, Y0 = From.second, Dx = To.first - X0, Dy = To.second - Y0;
			double T0 = 0.0, T1 = 1.0;
			bool bIn = true;
			const double Ps[4] = { -Dx, Dx, -Dy, Dy }, Qs[4] = { X0, W - X0, Y0, H - Y0 };
			for (int E = 0; E < 4 && bIn; ++E)
			{
				if (Ps[E] == 0.0)
				{
					bIn = Qs[E] >= 0.0;
				}
				else
				{
					const double R = Qs[E] / Ps[E];
					if (Ps[E] < 0.0)
					{
						T0 = std::max(T0, R);
					}
					else
					{
						T1 = std::min(T1, R);
					}
					bIn = T0 <= T1;
				}
			}
			if (!bIn)
			{
				Close();
				continue;
			}
			if (T0 > 0.0 || Now.empty())
			{
				Close();
				Now.emplace_back(X0 + Dx * T0, Y0 + Dy * T0);
			}
			Now.emplace_back(X0 + Dx * T1, Y0 + Dy * T1);
			if (T1 < 1.0)
			{
				Close();
			}
		}
		Close();
		// (a closed path wholly inside: one path, shut where it began; one that began inside and ran out and back: its
		// last piece joined to its first)
		if (bClosed && Out.size() >= 2)
		{
			std::vector<std::pair<double, double>>& First = Out.front();
			const std::vector<std::pair<double, double>>& Last = Out.back();
			if (std::hypot(Last.back().first - First.front().first, Last.back().second - First.front().second) < 1.0e-9)
			{
				std::vector<std::pair<double, double>> Joined = Last;
				Joined.insert(Joined.end(), First.begin() + 1, First.end());
				First = std::move(Joined);
				Out.pop_back();
			}
		}
		return Out;
	}

	void AddLine(Map& M, const std::vector<std::pair<double, double>>& Points, Edge Kind)
	{
		const double Step = Kind == Edge::Wall ? WallStep : LineStep;
		for (const std::vector<std::pair<double, double>>& Piece : Clip(Points, false, M.W, M.H))
		{
			Line Now;
			Now.Kind = Kind;
			for (size_t K = 0; K < Piece.size(); ++K)
			{
				const double X = Piece[K].first, Y = Piece[K].second;
				const bool bLast = K + 1 == Piece.size();
				// (a wall's corner is kept wherever it falls: it turns there by more than a third of a right angle)
				bool bCorner = false;
				if (Kind == Edge::Wall && K > 0 && !bLast)
				{
					const double Ux = X - Piece[K - 1].first, Uy = Y - Piece[K - 1].second;
					const double Vx = Piece[K + 1].first - X, Vy = Piece[K + 1].second - Y;
					const double Lu = std::hypot(Ux, Uy), Lv = std::hypot(Vx, Vy);
					bCorner = Lu > 1.0e-9 && Lv > 1.0e-9 && (Ux * Vx + Uy * Vy) / (Lu * Lv) < std::cos(30.0 * 3.14159265358979323846 / 180.0);
				}
				if (Now.Points.empty() || bLast || bCorner || std::hypot(X - Now.Points.back().first, Y - Now.Points.back().second) >= Step)
				{
					// (the last point replaces a kept one too near it, so the line ends where it does)
					if (bLast && Now.Points.size() > 1 && std::hypot(X - Now.Points.back().first, Y - Now.Points.back().second) < Step)
					{
						Now.Points.pop_back();
					}
					Now.Points.emplace_back(X, Y);
				}
			}
			if (Now.Points.size() >= 2)
			{
				M.Lines.push_back(std::move(Now));
			}
		}
	}

	void AddBuilding(Map& M, double X, double Y, double Yaw, double Long, double Deep)
	{
		if (Long > 0.0 && Deep > 0.0 && X >= 0.0 && Y >= 0.0 && X <= M.W && Y <= M.H)
		{
			M.Buildings.push_back({ X, Y, Yaw, Long, Deep });
		}
	}

	Pose PoseAt(const Piece& P, double T)
	{
		Pose Out;
		if (P.Marks.empty() || T < P.Marks.front().T - 1.0e-6)
		{
			return Out;
		}
		auto After = std::upper_bound(P.Marks.begin(), P.Marks.end(), T, [](double Time, const Mark& K) { return Time < K.T; });
		if (After == P.Marks.begin())
		{
			// (within a millionth of a second before its first view: at it)
			++After;
		}
		const Mark& A = *(After - 1);
		Out.bThere = true;
		Out.X = A.X;
		Out.Y = A.Y;
		Out.Face = A.Face;
		if (After != P.Marks.end())
		{
			const Mark& B = *After;
			const double Share = B.T > A.T ? std::clamp((T - A.T) / (B.T - A.T), 0.0, 1.0) : 0.0;
			Out.X = A.X + (B.X - A.X) * Share;
			Out.Y = A.Y + (B.Y - A.Y) * Share;
			Out.Face = A.Face + Turned(A.Face, B.Face) * Share;
		}
		Out.bSeen = A.bSeen;
		Out.bGone = A.State == "gone";
		Out.bOff = A.State == "withdrawn";
		Out.bRouting = A.State == "routing";
		if (P.Ended == End::Destroyed && T >= P.EndedAt - 1.0e-6)
		{
			Out.Ended = End::Destroyed;
		}
		else if (Out.bGone)
		{
			Out.Ended = End::Fled;
		}
		else if (Out.bOff)
		{
			Out.Ended = End::FellBack;
		}
		else if (P.Ended == End::Gone && T >= P.EndedAt - 1.0e-6)
		{
			Out.Ended = End::Gone;
		}
		return Out;
	}

	std::vector<std::pair<double, double>> WayTo(const Piece& P, double T)
	{
		std::vector<std::pair<double, double>> Out;
		const Pose Now = PoseAt(P, T);
		if (!Now.bThere)
		{
			return Out;
		}
		for (const Step& S : P.Way)
		{
			if (S.T >= T)
			{
				break;
			}
			Out.emplace_back(S.X, S.Y);
		}
		if (Out.empty() || std::hypot(Out.back().first - Now.X, Out.back().second - Now.Y) > 1.0e-6)
		{
			Out.emplace_back(Now.X, Now.Y);
		}
		return Out;
	}

	std::vector<std::pair<double, double>> WayKnown(const Piece& P, double From, double T)
	{
		std::vector<std::pair<double, double>> Out;
		const Pose Now = PoseAt(P, T);
		if (!Now.bThere || !Now.bSeen)
		{
			return Out;
		}
		// (where it was at From, if he knew it then; each view's place since, from nothing again after one that did not
		// know it)
		if (const Pose Then = PoseAt(P, From); From < T && Then.bThere && Then.bSeen)
		{
			Out.emplace_back(Then.X, Then.Y);
		}
		for (const Mark& K : P.Marks)
		{
			if (K.T >= T)
			{
				break;
			}
			if (K.T <= From)
			{
				continue;
			}
			if (!K.bSeen)
			{
				Out.clear();
			}
			else
			{
				Out.emplace_back(K.X, K.Y);
			}
		}
		Out.emplace_back(Now.X, Now.Y);
		return Out;
	}

	Pose Drawn(const Map& M, const Piece& P, const Pose& At)
	{
		Pose Out = At;
		double Hx = 0.0, Hy = 0.0;
		if (At.Ended == End::Fled)
		{
			// (half its box east to west and south to north, never more than half the field)
			const double Fx = std::fabs(std::sin(At.Face)), Fy = std::fabs(std::cos(At.Face));
			Hx = std::min(0.5 * M.W, 0.5 * (P.W * Fy + P.D * Fx));
			Hy = std::min(0.5 * M.H, 0.5 * (P.W * Fx + P.D * Fy));
		}
		Out.X = std::clamp(At.X, Hx, M.W - Hx);
		Out.Y = std::clamp(At.Y, Hy, M.H - Hy);
		return Out;
	}

	double Length(const std::vector<std::pair<double, double>>& Way)
	{
		double Sum = 0.0;
		for (size_t K = 1; K < Way.size(); ++K)
		{
			Sum += std::hypot(Way[K].first - Way[K - 1].first, Way[K].second - Way[K - 1].second);
		}
		return Sum;
	}

	std::vector<std::pair<double, double>> Corners(const Piece& P, const Pose& At)
	{
		// (forward along the facing, 0 north and clockwise; across it to the right)
		const double Fx = std::sin(At.Face), Fy = std::cos(At.Face);
		const double Rx = Fy, Ry = -Fx;
		const double Hw = P.W * 0.5, Hd = P.D * 0.5;
		return {
			{ At.X - Rx * Hw + Fx * Hd, At.Y - Ry * Hw + Fy * Hd },
			{ At.X + Rx * Hw + Fx * Hd, At.Y + Ry * Hw + Fy * Hd },
			{ At.X + Rx * Hw - Fx * Hd, At.Y + Ry * Hw - Fy * Hd },
			{ At.X - Rx * Hw - Fx * Hd, At.Y - Ry * Hw - Fy * Hd },
		};
	}

	void Fit::Into(double FieldW, double FieldH, double BoxX, double BoxY, double BoxW, double BoxH)
	{
		W = FieldW;
		H = FieldH;
		Scale = FieldW > 0.0 && FieldH > 0.0 ? std::max(0.0, std::min(BoxW / FieldW, BoxH / FieldH)) : 0.0;
		X0 = BoxX + (BoxW - FieldW * Scale) * 0.5;
		Y0 = BoxY + (BoxH - FieldH * Scale) * 0.5;
	}

	std::pair<double, double> Fit::On(double X, double Y) const
	{
		return { X0 + (bTurned ? W - X : X) * Scale, Y0 + (bTurned ? Y : H - Y) * Scale };
	}

	void Player::Open()
	{
		bOpen = true;
		Age = 0.0;
	}

	void Player::Again()
	{
		Age = 0.0;
	}

	void Player::Close()
	{
		bOpen = false;
	}

	void Player::Tick(double Real)
	{
		if (bOpen)
		{
			Age = std::min(Length, Age + std::max(0.0, Real));
		}
	}

	double Player::BattleAt(const Map& M) const
	{
		const double Share = std::clamp((Age - Lead) / (Length - Lead), 0.0, 1.0);
		return M.T0 + (M.T1 - M.T0) * Share;
	}

	std::string Clock(double Seconds)
	{
		const long Whole = std::max(0L, std::lround(std::floor(Seconds)));
		char Text[32];
		std::snprintf(Text, sizeof(Text), "%ld:%02ld", Whole / 60, Whole % 60);
		return Text;
	}
}
