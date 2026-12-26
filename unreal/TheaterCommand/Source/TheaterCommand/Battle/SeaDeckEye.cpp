#include "Battle/SeaDeckEye.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace SeaDeckEye
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846, Rad = Pi / 180.0;

		/** What he looks at stands this far over the deck: a man's chest. */
		constexpr double Chest = 1.15;
		/** The eye never nearer to the water, metres. */
		constexpr double OverWater = 3.2;
		/** How far a turn of the wheel by one notch brings him, as a share of the way off. */
		constexpr double Notch = 0.16;
		/** How far under her rail's deck he may look: men stand in galleries and on lower decks too. */
		constexpr double Lower = 3.0;
		/** How far off square to her side he begins at the least, degrees. */
		constexpr double LeastAslant = 26.0;

		double Turned(double A) { return std::remainder(A, 2.0 * Pi); }

		double Finite(double A) { return std::isfinite(A) ? A : 0.0; }

		/** How far her rocking has moved a place on her: up, and over to starboard (her starboard side down, her bow up). */
		void Rocked(const Lying& Lies, const Vec& At, double& OutUp, double& OutOver)
		{
			OutUp = Lies.Heave - At.Y * std::sin(Lies.Heel) + At.X * std::sin(Lies.Pitch);
			OutOver = At.Z * std::sin(Lies.Heel);
		}
	}

	// ---- What her model gives ------------------------------------------------------------------------------------------

	double Shape::Of(const std::vector<float>& Row, double X) const
	{
		if (Row.empty()) return 0.0;
		const double At = std::clamp((X - From) / Cell, 0.0, static_cast<double>(Row.size() - 1));
		const size_t K = std::min(static_cast<size_t>(At), Row.size() - 1), N = std::min(K + 1, Row.size() - 1);
		const double Share = At - static_cast<double>(K);
		return static_cast<double>(Row[K]) * (1.0 - Share) + static_cast<double>(Row[N]) * Share;
	}

	double Shape::DeckAt(int Hand, double X) const { return Of(Deck[Hand], X); }
	double Shape::HighAt(int Hand, double X) const { return Of(High[Hand], X); }

	double Shape::WallAt(int Hand, double X, double Z) const
	{
		if (Cols < 2 || Tall < 2) return 0.0;
		const double AtX = std::clamp((X - From) / Cell, 0.0, static_cast<double>(Cols - 1)), AtZ = std::clamp(Z / Cell, 0.0, static_cast<double>(Tall - 1));
		const int CX = std::min(static_cast<int>(AtX), Cols - 2), CZ = std::min(static_cast<int>(AtZ), Tall - 2);
		const double SX = AtX - CX, SZ = AtZ - CZ;
		auto Has = [&](int A, int B) { return static_cast<double>(Wall[Hand][static_cast<size_t>(B) * static_cast<size_t>(Cols) + static_cast<size_t>(A)]); };
		const double Out = (Has(CX, CZ) * (1.0 - SX) + Has(CX + 1, CZ) * SX) * (1.0 - SZ) + (Has(CX, CZ + 1) * (1.0 - SX) + Has(CX + 1, CZ + 1) * SX) * SZ;
		// (past her ends and over her top it goes on falling away as steeply)
		const double Past = std::max({ From - X, X - (From + (Cols - 1) * Cell), Z - (Tall - 1) * Cell, 0.0 });
		return std::max(0.0, Out - Steep * Past);
	}

	Vec Shape::Outside(int Hand, const Vec& At) const
	{
		const double Least = WallAt(Hand, At.X, At.Z), Out = Hand == 1 ? At.Y : -At.Y;
		// (over her, or before her bow, there is no wall: any place will do)
		if (Least <= 0.0) return At;
		// (he feels it before he is at it: pushed out softly from some metres off, and all the way at it)
		const double Near = (Least + Clear - Out) / Feel, Push = Near > 30.0 ? Near : std::log1p(std::exp(Near));
		const double Now = Out + Feel * Push * std::min(1.0, Least / Clear);
		return Vec{ At.X, Hand == 1 ? Now : -Now, At.Z };
	}

	Shape ShapeOf(const ShipCrew::Plan& Plan, const ShipDecks::Grid& Decks)
	{
		Shape S;
		if (!Decks.Good() || Decks.Tall < 1) return S;
		// (the model's frame has her bow at -X and her starboard at -Y)
		const double Bow = -Decks.X0, Stern = -(Decks.X0 + Decks.Cols * Decks.Cell), Top = Decks.Z0 + Decks.Tall * Decks.Cell;
		S.Cols = std::max(2, static_cast<int>(std::ceil((Bow - Stern) / Shape::Cell)) + 1);
		S.Tall = std::clamp(static_cast<int>(std::ceil(Top / Shape::Cell)) + 2, 2, 90);
		S.From = Stern;
		const size_t Cells = static_cast<size_t>(S.Cols) * static_cast<size_t>(S.Tall);
		for (int Hand = 0; Hand < 2; ++Hand)
		{
			// How far out her steel stands, over each cell.
			std::vector<float> Steel(Cells, 0.f);
			const std::vector<float>& Hers = Decks.Side[Hand];
			for (int T = 0; T < Decks.Tall; ++T)
			{
				const double Z = Decks.Z0 + (T + 0.5) * Decks.Cell;
				const int Up = static_cast<int>(std::lround(Z / Shape::Cell));
				if (Up < 0 || Up >= S.Tall) continue;
				for (int C = 0; C < Decks.Cols; ++C)
				{
					const size_t K = static_cast<size_t>(T) * static_cast<size_t>(Decks.Cols) + static_cast<size_t>(C);
					if (K >= Hers.size() || !(Hers[K] > 0.f)) continue;
					const int A = std::clamp(static_cast<int>(std::lround((-(Decks.X0 + (C + 0.5) * Decks.Cell) - S.From) / Shape::Cell)), 0, S.Cols - 1);
					float& Has = Steel[static_cast<size_t>(Up) * static_cast<size_t>(S.Cols) + static_cast<size_t>(A)];
					Has = std::max(Has, Hers[K]);
				}
			}
			// The wall: her steel grown by three cells and rounded off over two (so it is nowhere nearer to her than her steel),
			// and over every place of it a roof that falls away on all sides: he slides along it and never round a corner.
			// (Two sweeps over the cells carry a roof all the way: a step along, up, or both, costs its length.)
			std::vector<float>& Wall = S.Wall[Hand];
			Wall = Steel;
			std::vector<float> Row;
			auto Run = [&](bool bAlong, bool bGrow)
			{
				const int Lines = bAlong ? S.Tall : S.Cols, Long = bAlong ? S.Cols : S.Tall;
				const size_t Step = bAlong ? 1 : static_cast<size_t>(S.Cols), Next = bAlong ? static_cast<size_t>(S.Cols) : 1;
				Row.resize(static_cast<size_t>(Long));
				for (int L = 0; L < Lines; ++L)
				{
					float* Line = Wall.data() + static_cast<size_t>(L) * Next;
					for (int K = 0; K < Long; ++K) Row[static_cast<size_t>(K)] = Line[static_cast<size_t>(K) * Step];
					auto At = [&](int K) { return K < 0 || K >= Long ? 0.f : Row[static_cast<size_t>(K)]; };
					for (int K = 0; K < Long; ++K)
					{
						float& To = Line[static_cast<size_t>(K) * Step];
						if (bGrow) for (int N = -3; N <= 3; ++N) To = std::max(To, At(K + N));
						else To = 0.0625f * (At(K - 2) + At(K + 2)) + 0.25f * (At(K - 1) + At(K + 1)) + 0.375f * At(K);
					}
				}
			};
			for (const bool bGrow : { true, false }) { Run(true, bGrow); Run(false, bGrow); }
			const float Side = static_cast<float>(Shape::Steep * Shape::Cell), Slant = Side * 1.41421356f;
			auto From = [&](size_t K, int A, int U, float Cost)
			{
				if (A < 0 || U < 0 || A >= S.Cols || U >= S.Tall) return;
				const float Has = Wall[static_cast<size_t>(U) * static_cast<size_t>(S.Cols) + static_cast<size_t>(A)];
				Wall[K] = std::max(Wall[K], Has - Cost);
			};
			for (int Sweep = 0; Sweep < 2; ++Sweep)
			{
				for (int UK = 0; UK < S.Tall; ++UK)
				{
					const int U = Sweep == 0 ? UK : S.Tall - 1 - UK, Under = Sweep == 0 ? U - 1 : U + 1;
					for (int AK = 0; AK < S.Cols; ++AK)
					{
						const int A = Sweep == 0 ? AK : S.Cols - 1 - AK, Behind = Sweep == 0 ? A - 1 : A + 1;
						const size_t K = static_cast<size_t>(U) * static_cast<size_t>(S.Cols) + static_cast<size_t>(A);
						From(K, Behind, U, Side);
						From(K, A, Under, Side);
						From(K, A - 1, Under, Slant);
						From(K, A + 1, Under, Slant);
					}
				}
			}
			// Her men, and her deck at the rail: the height most of the places at it have about there. (One tub or gallery between
			// them, higher or lower, is no step for the eye to climb.)
			for (const ShipCrew::Post& Post : Plan.Posts)
			{
				if (Hand == 1 ? Post.At.Y > 0.4 : Post.At.Y < -0.4) S.Men[Hand].push_back(Vec{ Post.At.X, Post.At.Y, Post.At.Z });
			}
			std::vector<Vec> Rail;
			for (const ShipCrew::RailPlace& Place : Plan.Rails[Hand])
			{
				if (Place.Row == 0) Rail.push_back(Vec{ Place.At.X, Place.At.Y, Place.At.Z });
			}
			// (a boat has no rail but her tower's: there her men's own height does)
			if (Rail.size() < 4) Rail.insert(Rail.end(), S.Men[Hand].begin(), S.Men[Hand].end());
			std::sort(Rail.begin(), Rail.end(), [](const Vec& A, const Vec& B) { return A.X < B.X; });
			std::vector<float>& Deck = S.Deck[Hand];
			Deck.assign(static_cast<size_t>(S.Cols), 0.f);
			std::vector<float>& High = S.High[Hand];
			High.assign(static_cast<size_t>(S.Cols), 0.f);
			const size_t Asked = std::min<size_t>(15, Rail.size());
			std::vector<double> Most(static_cast<size_t>(S.Cols), 0.0), Votes(Asked, 0.0);
			size_t First = 0;
			for (int C = 0; C < S.Cols && !Rail.empty(); ++C)
			{
				// (the places nearest to there, and the middle one of their heights)
				const double X = S.From + C * Shape::Cell;
				while (First + Asked < Rail.size() && Rail[First + Asked].X - X < X - Rail[First].X) ++First;
				for (size_t K = 0; K < Asked; ++K) Votes[K] = Rail[First + K].Z;
				std::nth_element(Votes.begin(), Votes.begin() + static_cast<std::ptrdiff_t>(Asked / 2), Votes.end());
				Most[static_cast<size_t>(C)] = Votes[Asked / 2];
			}
			const int Reach = static_cast<int>(4.0 / Shape::Cell);
			for (int C = 0; C < S.Cols && !Rail.empty(); ++C)
			{
				double Sum = 0.0;
				for (int K = C - Reach; K <= C + Reach; ++K) Sum += Most[static_cast<size_t>(std::clamp(K, 0, S.Cols - 1))];
				Deck[static_cast<size_t>(C)] = static_cast<float>(Sum / (2 * Reach + 1));
				for (int U = S.Tall - 1; U >= 0; --U)
				{
					if (Steel[static_cast<size_t>(U) * static_cast<size_t>(S.Cols) + static_cast<size_t>(C)] < 1.2f) continue;
					High[static_cast<size_t>(C)] = static_cast<float>(std::max(0.0, U * Shape::Cell - 2.0 - static_cast<double>(Deck[static_cast<size_t>(C)])));
					break;
				}
			}
			// (and as high as men stand there: a boat's on her tower, which is narrow)
			for (const Vec& Man : S.Men[Hand])
			{
				for (int C = std::max(0, static_cast<int>(std::floor((Man.X - S.From) / Shape::Cell)) - 2); C < S.Cols && S.From + C * Shape::Cell < Man.X + 3.0; ++C)
				{
					float& Has = High[static_cast<size_t>(C)];
					Has = std::max(Has, static_cast<float>(Man.Z) - Deck[static_cast<size_t>(C)]);
				}
			}
			if (!Rail.empty())
			{
				S.Aft = Hand == 0 || S.Men[0].empty() ? Rail.front().X : std::min(S.Aft, Rail.front().X);
				S.Fore = Hand == 0 || S.Men[0].empty() ? Rail.back().X : std::max(S.Fore, Rail.back().X);
			}
		}
		return S;
	}

	// ---- The view ------------------------------------------------------------------------------------------------------------

	void View::Spring::Step(double Rate, double Fastest, double Dt)
	{
		// (critically damped, solved over the step; one that would go faster than it may is led by a nearer goal)
		const double Reach = 2.0 * Fastest / Rate, Goal = X + std::clamp(Want - X, -Reach, Reach);
		const double Gone = X - Goal, Fall = std::exp(-Rate * Dt), Turn = (V + Rate * Gone) * Dt;
		X = Goal + (Gone + Turn) * Fall;
		V = (V - Rate * Turn) * Fall;
	}

	Vec View::Board(const Lying& Lies, const Vec& Hers) const
	{
		const double S = std::sin(Lies.Heading), C = std::cos(Lies.Heading), Y = Hers.Y + RockOver;
		return Vec{ Lies.At.X + Hers.X * S + Y * C, Lies.At.Y + Hers.X * C - Y * S, Hers.Z + RockUp };
	}

	Vec View::Mine(const Lying& Lies, const Vec& Board) const
	{
		const double S = std::sin(Lies.Heading), C = std::cos(Lies.Heading), Dx = Board.X - Lies.At.X, Dy = Board.Y - Lies.At.Y;
		return Vec{ Dx * S + Dy * C, Dx * C - Dy * S - RockOver, Board.Z - RockUp };
	}

	void View::Place(const Shape& Her, const Lying& Lies)
	{
		const double Out = Side == 1 ? 1.0 : -1.0, X = Along.X;
		const double Up = Rail.X + Chest + Above.X;
		// (what he looks at: on her side at that height, or a little within it, where her men are)
		const double Wide = std::max(Her.WallAt(Side, X, Up) - 0.8, 0.0);
		const Vec At{ X, Out * Wide, Up };
		// (from her bow clockwise: to port from her starboard side, to starboard from her port side)
		const double Way = -Out * 0.5 * Pi + Around.X, Level = Off.X * std::cos(Down.X);
		Vec From{ At.X - Level * std::cos(Way), At.Y - Level * std::sin(Way), At.Z + Off.X * std::sin(Down.X) };
		From.Z = std::max(From.Z, OverWater);
		From = Her.Outside(Side, From);
		EyeAt = Board(Lies, From);
		LookAt = Board(Lies, At);
		EyeAt.Z = std::max(EyeAt.Z, OverWater - 0.7);
		HeadingNow = Turned(Lies.Heading + Way);
	}

	void View::Begin(const Shape& Her, const Lying& Lies, const Vec& Eye, const Vec& Look, double Heading)
	{
		*this = View();
		const Vec EyeHers = Mine(Lies, Eye), LookHers = Mine(Lies, Look);
		Side = EyeHers.Y >= 0.0 ? 1 : 0;
		if (Her.Men[Side].empty()) Side = 1 - Side;
		const double Out = Side == 1 ? 1.0 : -1.0;
		const double X = std::clamp(LookHers.X, Her.Aft, Her.Fore);
		// The nearest place with men about it: a gun's crew before a man alone, those at hand before those far along.
		double Best = -1e9;
		Vec To{ X, 0.0, Her.DeckAt(Side, X) };
		for (const Vec& Man : Her.Men[Side])
		{
			double About = 0.0;
			for (const Vec& Other : Her.Men[Side])
			{
				const double D = (Other - Man).Length();
				if (D < 8.0) About += std::exp(-D * D / 18.0);
			}
			const double Worth = std::min(About, 6.0) - std::fabs(Man.X - X) / 8.0;
			if (Worth <= Best) continue;
			Best = Worth;
			To = Man;
		}
		Along.Set(std::clamp(To.X, Her.Aft, Her.Fore));
		Rail.Set(Her.DeckAt(Side, Along.X));
		Above.Set(std::clamp(To.Z - Rail.X, -Lower, std::max(0.0, Her.HighAt(Side, Along.X))));
		// (as he looked at her, as far as he may look from beside her)
		const double Way = Turned(Heading - Lies.Heading);
		// (and never quite square to her: aslant, along her deck, men stand behind men, where straight on she is a wall)
		const double Aslant = std::clamp(Turned(Way + Out * 0.5 * Pi), -0.75 * Round * Rad, 0.75 * Round * Rad);
		const double Toward = std::fabs(Aslant) < 6.0 * Rad ? Out : Aslant < 0.0 ? -1.0 : 1.0; // (straight on: toward her bow)
		Around.Set(Toward * std::max(std::fabs(Aslant), LeastAslant * Rad));
		Down.Set(8.0 * Rad);
		Off.Set(First);
		Rocked(Lies, Vec{ Along.X, Out * Her.WallAt(Side, Along.X, Rail.X), Rail.X + Above.X }, RockUp, RockOver);
		Place(Her, Lies);
	}

	void View::Update(const Shape& Her, const Lying& Lies, const FreeEye::Input& Feed, double InDt)
	{
		const double Dt = std::clamp(Finite(InDt), 0.0, 0.25);
		const double Out = Side == 1 ? 1.0 : -1.0, S = std::sin(Around.X), C = std::cos(Around.X);
		// Along her and up her as the picture has them: right is right, ahead is in over her deck, or along it.
		const double Wide = 2.0 * Off.X * std::tan(25.0 * Rad), Tall = Wide / std::clamp(Finite(Feed.Aspect), 0.5, 4.0);
		const double Right = Finite(Feed.PanRight) * 0.75 * Off.X * Dt + Finite(Feed.SlideRight) * Wide, Ahead = Finite(Feed.PanAhead) * 0.6 * Off.X * Dt + Finite(Feed.SlideAhead) * Tall;
		Along.Want = std::clamp(Along.Want + Out * (Right * C + Ahead * S), Her.Aft, Her.Fore);
		Above.Want = std::clamp(Above.Want + Ahead * C + Finite(Feed.Rise) * 0.5 * Off.X * Dt, -Lower, std::max(0.0, Her.HighAt(Side, Along.Want)));
		Around.Want = std::clamp(Around.Want + Finite(Feed.Turn) * Rad, -Round * Rad, Round * Rad);
		Down.Want = std::clamp(Down.Want + Finite(Feed.Tilt) * Rad, TiltLeast * Rad, TiltMost * Rad);
		if (const double In = Finite(Feed.Zoom); In != 0.0)
		{
			const double Want = Off.Want * std::exp(-Notch * In);
			bLeft = bLeft || (In < 0.0 && Want > Leaves);
			Off.Want = std::clamp(Want, Nearest, Leaves);
		}
		Along.Step(6.0, 1.5 * Off.X, Dt);
		Above.Step(5.0, 1.2 * Off.X, Dt);
		Around.Step(7.0, 85.0 * Rad, Dt);
		Down.Step(7.0, 60.0 * Rad, Dt);
		Off.Step(5.0, 30.0, Dt);
		Rail.Want = Her.DeckAt(Side, Along.X);
		Rail.Step(4.0, 20.0, Dt);
		double Up = 0.0, Over = 0.0;
		Rocked(Lies, Vec{ Along.X, Out * Her.WallAt(Side, Along.X, Rail.X), Rail.X + Above.X }, Up, Over);
		const double Ease = 1.0 - std::exp(-Dt / 0.45);
		RockUp += (Up - RockUp) * Ease;
		RockOver += (Over - RockOver) * Ease;
		Place(Her, Lies);
	}
}
