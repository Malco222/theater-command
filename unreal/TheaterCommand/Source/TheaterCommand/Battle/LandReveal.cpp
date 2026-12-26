#include "Battle/LandReveal.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace LandReveal
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846, Rad = Pi / 180.0;

		/** From 0 to 1, starting and stopping with no speed and no push (its first and second slopes 0 at both ends). */
		double Smooth(double U)
		{
			U = std::clamp(U, 0.0, 1.0);
			return U * U * U * (U * (U * 6.0 - 15.0) + 10.0);
		}

		/** Smooth's own running sum: how far a thing has gone whose speed falls from 1 to 0 as Smooth rises. */
		double Slowing(double U)
		{
			if (U <= 0.0) return U;
			const double V = std::min(U, 1.0);
			// (the integral of 1 - (6v^5 - 15v^4 + 10v^3))
			return V - V * V * V * V * (V * (V - 3.0) + 2.5);
		}

		/** From 0 to 1 as something seen from a point goes away from it: by the same share of its distance each moment, so
		 * the first metres are slow and the last ones fast, eased at both ends. */
		double Away(double U, double Growth)
		{
			return (std::pow(Growth, Smooth(U)) - 1.0) / (Growth - 1.0);
		}

		Vec Along(double Heading, double Pitch)
		{
			return Vec(std::sin(Heading) * std::cos(Pitch), std::cos(Heading) * std::cos(Pitch), std::sin(Pitch));
		}

		double Turn(double From, double To)
		{
			return std::remainder(To - From, 2.0 * Pi);
		}

		bool LiesDown(const std::string& Pose)
		{
			return Pose == "fire_prone" || Pose == "hide" || Pose == "observe" || Pose == "crawl" || Pose == "cower" || Pose == "lmg_burst";
		}

		/** One of his, as the move's search has him: where he is now, his way (metres a battle second) and how tall he
		 * stands. */
		struct One
		{
			int Track = -1, Block = -1;
			bool bVehicle = false, bTank = false, bUp = false, bLine = false;
			double X = 0.0, Y = 0.0, Z = 0.0, Vx = 0.0, Vy = 0.0, Top = 1.75, Facing = 0.0;
			/** Where he will be a moment on and towards the end of the time among them (Find, FindEnd). */
			double X1 = 0.0, Y1 = 0.0, X2 = 0.0, Y2 = 0.0;
		};

		/** Where a track is at a battle second; a live battle's, fought only a little way ahead, carried on at his speed. */
		void PlaceAt(const LandFeed::Recording& Rec, const One& O, double From, double T, double& OutX, double& OutY)
		{
			const LandFeed::Track& Tr = Rec.Tracks[static_cast<size_t>(O.Track)];
			const double Known = Rec.bLive && !Rec.bOver ? std::max(From, Rec.Fought) : std::numeric_limits<double>::max();
			const LandFeed::Spot S = LandFeed::SpotAt(Tr, std::min(T, Known));
			OutX = S.X + (T > Known ? O.Vx * (T - Known) : 0.0);
			OutY = S.Y + (T > Known ? O.Vy * (T - Known) : 0.0);
		}

		/** His men and vehicles now: up or down, going or standing. */
		std::vector<One> Gather(const LandFeed::Recording& Rec, int Side, double Battle, const LandEye::World& World)
		{
			std::vector<One> His;
			for (size_t I = 0; I < Rec.Tracks.size(); ++I)
			{
				const LandFeed::Track& Tr = Rec.Tracks[I];
				if (Tr.bTwin || Tr.At.empty() || Tr.Start() > Battle || (Tr.Fell >= 0.0 && Tr.Fell <= Battle + 2.0) || (Tr.Out >= 0.0 && Tr.Out <= Battle + 6.0) || Tr.Gone >= 0.0 || LandFeed::IsPatrolMan(Tr)) continue;
				const LandFeed::Block* const B = Rec.BlockOf(Tr.Block);
				if (!B || B->Side != Side) continue;
				const LandFeed::Change* const C = LandFeed::ChangeAt(Tr, Battle);
				const std::string Pose = C ? C->Pose : std::string("idle");
				// (a man riding in a lorry's bed is the lorry's)
				if (Pose == "mounted") continue;
				One O;
				O.Track = static_cast<int>(I);
				O.Block = Tr.Block;
				O.bVehicle = Tr.IsVehicle();
				O.bTank = Tr.Role == "tank";
				// (one of a company on foot, not of a battery or a headquarters far behind it)
				O.bLine = !O.bVehicle && B->Kind != "art" && B->Kind != "arm";
				const LandFeed::Spot S = LandFeed::SpotAt(Tr, Battle);
				O.X = S.X;
				O.Y = S.Y;
				O.Facing = S.V > 0.3 ? S.Way : S.F;
				O.Z = World.Height(S.X, S.Y);
				const double Ahead = Rec.bLive && !Rec.bOver ? std::clamp(Rec.Fought - Battle, 0.2, 1.5) : 1.5;
				const LandFeed::Spot On = LandFeed::SpotAt(Tr, Battle + Ahead);
				O.Vx = (On.X - S.X) / Ahead;
				O.Vy = (On.Y - S.Y) / Ahead;
				const bool bDug = C && C->Cover == "trench";
				O.bUp = !O.bVehicle && !bDug && !LiesDown(Pose) && Pose != "fire_kneel" && Pose != "wait";
				O.Top = O.bVehicle ? 3.2 : bDug ? 0.75 : LiesDown(Pose) ? 0.5 : O.bUp ? 1.8 : 1.2;
				His.push_back(O);
			}
			return His;
		}

		/** How high the corn stands there, or anything else that grows as tall (reeds, a country's own maize and rice). */
		double CornAt(const LandEye::World& World, double X, double Y)
		{
			return World.Growth ? World.Growth(X, Y) : World.Crop ? World.Crop(X, Y) : 0.0;
		}

		/** Whether a thing (not a man) stands within Far of a point, asked on two rings and over and under it. */
		bool ThingNear(const LandEye::World& World, const Vec& At, double Far)
		{
			if (!World.Solid) return false;
			if (World.Solid(At, -1) == 2) return true;
			for (const double Up : { 0.0, 0.6, -0.5 })
				for (int K = 0; K < 8; ++K)
				{
					const double A = (K + (Up != 0.0 ? 0.5 : 0.0)) * Pi / 4.0;
					if (World.Solid(At + Vec(std::sin(A) * Far * (Up != 0.0 ? 0.7 : 1.0), std::cos(A) * Far * (Up != 0.0 ? 0.7 : 1.0), Up * Far), -1) == 2) return true;
				}
			return World.Solid(At + Vec(0.0, 0.0, Far), -1) == 2 || World.Solid(At - Vec(0.0, 0.0, Far), -1) == 2;
		}

		/** The share of a picture filled by things within Far of its lens (Across by Down rays). */
		double Screened(const LandEye::World& World, const LandEye::Pose& P, double Far, int Across, int Down)
		{
			if (!World.Solid) return 0.0;
			const Vec Fwd = (P.Look - P.Eye).Unit();
			Vec Right(Fwd.Y, -Fwd.X, 0.0);
			Right = Right.Length() < 1e-6 ? Vec(1.0, 0.0, 0.0) : Right.Unit();
			const Vec Up(Right.Y * Fwd.Z - Right.Z * Fwd.Y, Right.Z * Fwd.X - Right.X * Fwd.Z, Right.X * Fwd.Y - Right.Y * Fwd.X);
			const double TanV = std::tan(0.5 * P.Fov * Rad), TanH = TanV * 16.0 / 9.0;
			int Hits = 0;
			for (int J = 0; J < Down; ++J)
				for (int I = 0; I < Across; ++I)
				{
					const Vec Way = (Fwd + Right * (((I + 0.5) / Across * 2.0 - 1.0) * TanH) + Up * (((J + 0.5) / Down * 2.0 - 1.0) * TanV)).Unit();
					for (double D = 0.6; D <= Far; D += D < 4.0 ? 0.6 : 1.2)
					{
						const Vec At = P.Eye + Way * D;
						if (World.Solid(At, -1) != 2) continue;
						++Hits;
						break;
					}
				}
			return static_cast<double>(Hits) / (Across * Down);
		}

		/** The height the eye keeps over a place while it is low: over the ground round it and over any corn. */
		double FloorAt(const LandEye::World& World, const Settings& Set, double X, double Y, double Up)
		{
			double Floor = World.Height(X, Y) + std::max(Up, CornAt(World, X, Y) + Set.OverCrop + 0.1);
			for (int K = 0; K < 4; ++K)
			{
				const double A = K * Pi / 2.0;
				Floor = std::max(Floor, World.Height(X + std::sin(A) * 0.9, Y + std::cos(A) * 0.9) + std::max(Set.GroundClear, Up - 0.45) + 0.05);
			}
			return Floor;
		}

		/** The low part's height from its knots: a cubic B-spline, smooth to its second slope, never over its highest knot. */
		double HeightOf(const Plan& P, double T)
		{
			if (P.Heights.empty()) return P.Eye.Z;
			const int N = static_cast<int>(P.Heights.size());
			const double At = std::clamp(T / P.Knot, 0.0, static_cast<double>(N - 1));
			const int I = std::min(static_cast<int>(At), N - 1);
			const double U = At - I;
			auto H = [&P, N](int K) { return P.Heights[static_cast<size_t>(std::clamp(K, 0, N - 1))]; };
			const double U2 = U * U, U3 = U2 * U;
			return ((1.0 - 3.0 * U + 3.0 * U2 - U3) * H(I - 1) + (4.0 - 6.0 * U2 + 3.0 * U3) * H(I) + (1.0 + 3.0 * U + 3.0 * U2 - 3.0 * U3) * H(I + 1) + U3 * H(I + 2)) / 6.0;
		}
	}

	const char* NameOf(Start S)
	{
		switch (S)
		{
		case Start::Among: return "among the men";
		case Start::Over: return "over their heads";
		case Start::High: return "high over them";
		case Start::None: break;
		}
		return "none";
	}

	Vec SunAt(const Plan& P)
	{
		// (FindEnd lays his nearest men across the picture's lower third some eighty metres off and as many more as may be
		// beyond them; the disc holds 280 m round, and its rim is soft)
		constexpr double Ahead = 140.0, Holds = 220.0, Most = 120.0;
		Vec Way = P.End.Look - P.End.Eye, At = P.End.Eye;
		Way.Z = 0.0;
		At = At + Way.Unit() * Ahead;
		At.Z = 0.0;
		Vec Back = P.Eye - At;
		Back.Z = 0.0;
		const double Off = Back.Length();
		return Off > Holds ? At + Back * (std::min(Off - Holds, Most) / Off) : At;
	}

	LandEye::Pose At(const Plan& P, double Real, const LandEye::Pose* EndNow)
	{
		const LandEye::Pose& End = EndNow ? *EndNow : P.End;
		if (!P.bFound || Real >= P.Seconds) return End;
		const double T = std::max(0.0, Real);
		// (with the men, slowing to a stand over the first part of the rise)
		const double Slow = std::max(0.5, 0.45 * (P.Seconds - P.Low));
		const double Gone = std::min(T, P.Low) + (T > P.Low ? Slow * Slowing((T - P.Low) / Slow) : 0.0);
		const Vec Low(P.Eye.X + P.Going.X * Gone, P.Eye.Y + P.Going.Y * Gone, HeightOf(P, Gone));
		// (up first, then back: each by the share of the way still small, so the men near it are left slowly)
		const double Rise = Away((T - P.Low) / (P.Seconds - P.Low), P.Growth);
		const double Draw = Away((T - P.Low - P.Lag) / (P.Seconds - P.Low - P.Lag), P.Growth);
		LandEye::Pose Out = End;
		Out.Eye = Vec(Low.X + (End.Eye.X - Low.X) * Draw, Low.Y + (End.Eye.Y - Low.Y) * Draw, Low.Z + (End.Eye.Z - Low.Z) * Rise);
		// (the look turned as an operator turns his head on a crane, from his men to the whole front; its end the end
		// pose's own look, to the last bit)
		const Vec Way = End.Look - End.Eye;
		const double Long = std::max(1e-6, Way.Length()), EndHeading = std::atan2(Way.X, Way.Y), EndPitch = std::asin(std::clamp(Way.Z / Long, -1.0, 1.0));
		const double From = 0.55 * P.Low, Share = Smooth((T - From) / (P.Seconds - From)), Tip = Smooth((T - 0.8 * P.Low) / (0.92 * P.Seconds - 0.8 * P.Low));
		const double Heading = P.Heading + Turn(P.Heading, EndHeading) * Share, Pitch = P.Pitch + (EndPitch - P.Pitch) * Tip;
		const double Reach = 12.0 * std::pow(Long / 12.0, Share);
		Out.Look = Out.Eye + Along(Heading, Pitch) * Reach;
		Out.Fov = P.Lens + (End.Fov - P.Lens) * Share;
		Out.Roll = End.Roll * Share;
		Out.Shot = LandEye::Kind::Wide;
		Out.Subject = -1;
		Out.bCut = false;
		Out.Focus = 0.0;
		return Out;
	}

	double ScreenAway(const Plan& P, double Real)
	{
		if (!P.bFound || Real >= P.Seconds) return 0.0;
		const double Going = std::max(0.02, Smooth(Real / std::max(1e-3, P.Gone))), Left = 1.0 - Smooth((Real - (P.Seconds - P.Back)) / std::max(1e-3, P.Back));
		return std::min(Going, Left);
	}

	LandEye::Pose Rest(LandGeneralEye::Eye& Eye, const LandGeneralEye::Input& Open, double Battle)
	{
		// (a quarter of a second first at the pace of a frame, so the press is taken as one; then on till nothing of the
		// picture moves any more)
		constexpr double Step = 1.0 / 30.0;
		const LandGeneralEye::Input None;
		LandEye::Pose Was = Eye.Update(Open, Step, Battle);
		int Still = 0;
		for (int K = 0; K < 900 && Still < 15; ++K)
		{
			const LandEye::Pose Now = Eye.Update(None, Step, Battle);
			const double Moved = (Now.Eye - Was.Eye).Length() + (Now.Look - Was.Look).Length() + std::abs(Now.Fov - Was.Fov);
			Still = Moved < 1e-4 ? Still + 1 : 0;
			Was = Now;
		}
		Was.bCut = false;
		return Was;
	}

	LandGeneralEye::OpenShot FindEnd(const LandFeed::Recording& Rec, int Side, double Battle, double Facing, const LandEye::World& World, const LandGeneralEye::Settings& Eye, const std::vector<Vec>& Not)
	{
		LandGeneralEye::OpenShot Best;
		if (!World.Height) return Best;
		std::vector<One> His = Gather(Rec, Side, Battle, World);
		// (where they will be as the view is given to him, about: five battle seconds on)
		for (One& O : His) PlaceAt(Rec, O, Battle, Battle + 5.0, O.X1, O.Y1);
		// The places it may stand behind: along the front of each company on foot, five to a company, each on the men who
		// stand there.
		struct Post { double X = 0.0, Y = 0.0, Dx = 0.0, Dy = 0.0; };
		std::vector<Post> Posts;
		const Vec Ahead(std::sin(Facing), std::cos(Facing), 0.0), Abreast(Ahead.Y, -Ahead.X, 0.0);
		std::vector<int> Seen;
		for (const One& First : His)
		{
			if (!First.bLine || std::find(Seen.begin(), Seen.end(), First.Block) != Seen.end()) continue;
			Seen.push_back(First.Block);
			std::vector<const One*> Men;
			for (const One& O : His)
				if (O.Block == First.Block && O.bLine) Men.push_back(&O);
			std::sort(Men.begin(), Men.end(), [&Abreast](const One* A, const One* B) { return A->X1 * Abreast.X + A->Y1 * Abreast.Y < B->X1 * Abreast.X + B->Y1 * Abreast.Y; });
			for (const double Share : { 0.1, 0.3, 0.5, 0.7, 0.9 })
			{
				const One& O = *Men[static_cast<size_t>(Share * static_cast<double>(Men.size() - 1))];
				Posts.push_back({ O.X1, O.Y1, 0.0, 0.0 });
			}
		}
		// (and those of them who go beside a tank: the move then begins with both)
		for (const One& V : His)
		{
			if (!V.bTank) continue;
			// (the men nearest it, and those behind it on either hand)
			for (const double Aside : { 0.0, -40.0, 40.0 })
			{
				const One* By = nullptr;
				double Least = 90.0;
				for (const One& O : His)
				{
					const double Gap = std::hypot(V.X1 - O.X1, V.Y1 - O.Y1);
					if (!O.bLine || Gap >= Least || Gap < 14.0 || std::abs(Turn(Facing + Aside * Rad, std::atan2(V.X1 - O.X1, V.Y1 - O.Y1))) > 60.0 * Rad) continue;
					Least = Gap;
					By = &O;
				}
				if (By) Posts.push_back({ By->X1, By->Y1, V.X1 - By->X1, V.Y1 - By->Y1 });
			}
		}
		if (Posts.empty()) return Best;
		// (a share of them asked, every company's alike: some two hundred)
		std::vector<const One*> Asked;
		const size_t Every = std::max<size_t>(1, His.size() / 200);
		for (size_t I = 0; I < His.size(); ++I)
			if (His[I].bVehicle || I % Every == 0) Asked.push_back(&His[I]);
		// (a man in corn to his chest is no man in a picture from up there)
		std::vector<double> Worth;
		for (const One* const O : Asked)
			Worth.push_back((O->bVehicle ? (O->bTank ? 8.0 : 2.0) / static_cast<double>(Every) : O->bLine ? 1.0 : 0.3) * (O->bVehicle || CornAt(World, O->X1, O->Y1) < 0.9 ? 1.0 : 0.25));
		struct View
		{
			double Score = 0.0, Heading = 0.0, Up = 0.0, Tilt = 0.0;
			/** Men by how large they are in it, those close by, the share of all he has, what the tank beside it is worth, and what it costs. */
			double Near = 0.0, Close = 0.0, Held = 0.0, Beside = 0.0, Less = 0.0;
			Vec LookAt, Eye, Tank;
		};
		// (what a view is worth where a share Open of those near it are really seen)
		auto Marks = [](const View& V, double Open, bool bTank)
		{
			const double Close = V.Close * Open;
			return 2.4 * std::min(1.0, V.Near * Open / 130.0) + 1.4 * std::min(1.0, Close / 70.0) + 1.2 * V.Held * Open + (bTank ? V.Beside : 0.0) - V.Less - 0.8 * std::max(0.0, 1.0 - Close / 30.0) - 1.0 * (1.0 - Open);
		};
		std::vector<View> Views;
		const double HalfWide = 34.0 * Rad;
		// (as large as in a crowd scene up to Large metres off; a man past Dots is a dot)
		constexpr double Large = 110.0, Dots = 300.0;
		struct Height { double Up, Tilt, Cost; };
		const Height Heights[] = { { 18.0, 10.0, 0.0 }, { 25.0, 12.5, 0.12 }, { Eye.HillUp, Eye.HillTilt, 0.3 }, { Eye.HillUp * 1.4, Eye.HillTilt + 4.0, 0.55 }, { Eye.HillUp * 1.9, Eye.HillTilt + 9.0, 0.9 } };
		for (const Height& Hi : Heights)
			for (const Post& U : Posts)
				for (int Aside = -3; Aside <= 3; ++Aside)
				{
					// (as FindOpening has it: a unit seen some twelve degrees under the middle stands on the lower third)
					const double Behind = Hi.Up / std::tan(Hi.Tilt * Rad), ToUnit = Hi.Up / std::tan((Hi.Tilt + 12.0) * Rad);
					View V;
					V.Heading = Facing + Aside * 12.0 * Rad;
					V.Up = Hi.Up;
					V.Tilt = Hi.Tilt;
					const Vec Fwd(std::sin(V.Heading), std::cos(V.Heading), 0.0);
					V.LookAt = Vec(U.X + Fwd.X * (Behind - ToUnit), U.Y + Fwd.Y * (Behind - ToUnit), 0.0);
					if (V.LookAt.X < -Eye.Margin || V.LookAt.Y < -Eye.Margin || V.LookAt.X > Rec.Ground.W + Eye.Margin || V.LookAt.Y > Rec.Ground.H + Eye.Margin) continue;
					bool bNot = false;
					for (const Vec& Q : Not) bNot = bNot || std::hypot(V.LookAt.X - Q.X, V.LookAt.Y - Q.Y) < NotNear;
					if (bNot) continue;
					V.Eye = Vec(V.LookAt.X - Fwd.X * Behind, V.LookAt.Y - Fwd.Y * Behind, 0.0);
					V.Eye.Z = World.Height(V.LookAt.X, V.LookAt.Y) + Hi.Up;
					if (V.Eye.Z - World.Height(V.Eye.X, V.Eye.Y) < 0.6 * Hi.Up) continue;
					// (what it holds: his men near most, the rest by how small they are; a tank as eight men; and how many
					// of all he has are in it at all. Fewer than a platoon close by is a picture of a field, whatever stands
					// farther off)
					double Near = 0.0, Close = 0.0, Held = 0.0, Of = 0.0;
					for (size_t K = 0; K < Asked.size(); ++K)
					{
						const double Dx = Asked[K]->X1 - V.Eye.X, Dy = Asked[K]->Y1 - V.Eye.Y, On = Dx * Fwd.X + Dy * Fwd.Y, Off = Dx * Fwd.Y - Dy * Fwd.X;
						Of += Worth[K];
						if (On < 1.3 * Hi.Up || On > 900.0 || std::abs(std::atan2(Off, On)) > HalfWide) continue;
						Held += Worth[K] * (On < Dots ? 1.0 : Dots * Dots / (On * On));
						Near += Worth[K] * (On < Large ? 1.0 : Large * Large / (On * On));
						Close += On < 0.6 * Large ? Worth[K] : 0.0;
					}
					if (Near <= 0.0) continue;
					V.Beside = U.Dx * Fwd.X + U.Dy * Fwd.Y > 0.35 * std::hypot(U.Dx, U.Dy) ? 0.8 - std::hypot(U.Dx, U.Dy) / 180.0 : 0.0;
					V.Tank = Vec(U.X + U.Dx, U.Y + U.Dy, 0.0);
					V.Near = Near * static_cast<double>(Every);
					V.Close = Close * static_cast<double>(Every);
					V.Held = Held / std::max(1.0, Of);
					V.Less = 0.05 * std::abs(Aside) + Hi.Cost;
					V.Score = Marks(V, 1.0, true);
					Views.push_back(V);
				}
		std::stable_sort(Views.begin(), Views.end(), [](const View& A, const View& B) { return A.Score > B.Score; });
		// The best of them looked through: how much of the men near it and of the ground ahead is behind a tree or a house.
		auto OpenTo = [&World, &Eye](const Vec& From, const Vec& To)
		{
			if (!World.Solid) return true;
			const Vec Way = To - From;
			const double Long = Way.Length();
			const double Start = From.Z - To.Z > 1.0 ? std::clamp(1.0 - Eye.Tallest / (From.Z - To.Z), 0.0, 1.0) * Long : 0.0;
			for (double D = std::max(Start, 2.0); D < Long - 5.0; D += 4.0)
				if (World.Solid(From + Way * (D / Long), -1) == 2) return false;
			return true;
		};
		// (up to 160 that show some of his men: with 48 the seven tanks under an avenue's trees filled the list, and the
		// company in the open behind them was never asked; under a jungle's roof the best of them, low as they are, show
		// none, and a view that is shut costs next to nothing)
		double Most = -1e9;
		int Shown = 0;
		std::vector<const View*> Weighed;
		for (size_t K = 0; K < Views.size() && K < 960 && Shown < 160; ++K)
		{
			const View& V = Views[K];
			// (nothing it is still to be weighed for can bring it over one already weighed)
			if (V.Score + 1.4 <= Most) break;
			// (and one that stands where another has been weighed is no other)
			bool bSame = false;
			for (const View* const W : Weighed) bSame = bSame || (W->Up == V.Up && std::abs(Turn(W->Heading, V.Heading)) < 0.1 && std::hypot(W->Eye.X - V.Eye.X, W->Eye.Y - V.Eye.Y) < 4.0);
			if (bSame) continue;
			Weighed.push_back(&V);
			const Vec Fwd(std::sin(V.Heading), std::cos(V.Heading), 0.0), Right(Fwd.Y, -Fwd.X, 0.0);
			// (each for what he was weighed as: a platoon of tanks under an avenue's trees was what one view was taken for, and
			// it ended over an empty meadow)
			int Clear = 0, Turn1 = 0;
			double Seen1 = 0.0, All = 0.0;
			for (size_t I = 0; I < Asked.size(); ++I)
			{
				const One* const O = Asked[I];
				const double Dx = O->X1 - V.Eye.X, Dy = O->Y1 - V.Eye.Y, On = Dx * Fwd.X + Dy * Fwd.Y, Off = Dx * Right.X + Dy * Right.Y;
				if (On < 1.3 * V.Up || On > 320.0 || std::abs(std::atan2(Off, On)) > HalfWide || (!O->bVehicle && Turn1++ % 3 != 0)) continue;
				const double Of = Worth[I] * (O->bVehicle ? 1.0 : 3.0) * (On < Large ? 1.0 : Large * Large / (On * On));
				All += Of;
				const Vec Chest(O->X1, O->Y1, World.Height(O->X1, O->Y1) + (O->bVehicle ? 1.8 : 1.2));
				if (!OpenTo(V.Eye, Chest) || (World.Open && !World.Open(V.Eye, Chest))) continue; // (nor behind a fold of the ground)
				++Clear;
				Seen1 += Of;
			}
			if (Clear == 0) continue;
			++Shown;
			int Far = 0, FarAll = 0;
			for (const double On : { 300.0, 600.0, 900.0 })
				for (int J = -5; J <= 5; J += 2)
				{
					const double Off = On * std::tan(HalfWide * 0.18 * J);
					const double X = V.Eye.X + Fwd.X * On + Right.X * Off, Y = V.Eye.Y + Fwd.Y * On + Right.Y * Off;
					if (X < 0.0 || Y < 0.0 || X > Rec.Ground.W || Y > Rec.Ground.H) continue;
					++FarAll;
					Far += OpenTo(V.Eye, Vec(X, Y, World.Height(X, Y) + 2.0)) ? 1 : 0;
				}
			const double Open = Seen1 / std::max(1e-6, All), Field = FarAll > 0 ? static_cast<double>(Far) / FarAll : 0.0;
			// (and the tank it begins beside counts only where she is seen)
			bool bTank = V.Beside > 0.0;
			if (bTank)
			{
				const Vec Hull(V.Tank.X, V.Tank.Y, World.Height(V.Tank.X, V.Tank.Y) + 1.8);
				bTank = OpenTo(V.Eye, Hull) && (!World.Open || World.Open(V.Eye, Hull));
			}
			const double Score = Marks(V, Open, bTank) + 1.4 * Field;
			if (Score <= Most) continue;
			Most = Score;
			Best.bFound = true;
			Best.LookAt = V.LookAt;
			Best.Heading = V.Heading;
			Best.Up = V.Up;
			Best.Tilt = V.Tilt;
			Best.Ahead = Field;
			// (how many of his units it has in the picture)
			std::vector<int> Units;
			for (const One* const O : Asked)
			{
				const double Dx = O->X1 - V.Eye.X, Dy = O->Y1 - V.Eye.Y, On = Dx * Fwd.X + Dy * Fwd.Y, Off = Dx * Right.X + Dy * Right.Y;
				if (On < 1.3 * V.Up || On > 700.0 || std::abs(std::atan2(Off, On)) > HalfWide) continue;
				if (std::find(Units.begin(), Units.end(), O->Block) == Units.end()) Units.push_back(O->Block);
			}
			Best.Units = static_cast<int>(Units.size());
		}
		return Best;
	}

	Plan Find(const LandFeed::Recording& Rec, int Side, double Battle, double Pace, const LandEye::World& World, const LandEye::Pose& End, const Settings& Set)
	{
		Plan Best;
		Best.End = End;
		Best.End.bCut = false;
		Best.Seconds = std::max(5.0, Set.Seconds);
		Best.Low = std::clamp(Set.Low, 0.8, 0.5 * Best.Seconds);
		Best.Gone = std::clamp(Set.Gone, 0.0, Best.Seconds);
		Best.Back = std::clamp(Set.Back, 0.1, Best.Seconds);
		Best.TakeOver = std::max(0.05, Set.TakeOver);
		Best.Lens = Set.Lens;
		if (!World.Height) return Best;
		const Vec EndWay = End.Look - End.Eye;
		const double EndHeading = std::atan2(EndWay.X, EndWay.Y);
		const Vec Fwd(std::sin(EndHeading), std::cos(EndHeading), 0.0), Right(Fwd.Y, -Fwd.X, 0.0);

		std::vector<One> His = Gather(Rec, Side, Battle, World);
		constexpr double Early = 0.2;
		const double Late = 0.8 * Best.Low;
		for (One& O : His)
		{
			PlaceAt(Rec, O, Battle, Battle + Early * Pace, O.X1, O.Y1);
			PlaceAt(Rec, O, Battle, Battle + Late * Pace, O.X2, O.Y2);
		}
		if (His.empty()) return Best;

		// The men it may begin beside: in the end's picture, near its middle and well up its field, up and on the move
		// rather than down, with others round them; one of each fifteen metres.
		struct Beside
		{
			double Score = 0.0;
			size_t Who = 0;
			double Vx = 0.0, Vy = 0.0;
			int Mates = 0;
			/** The way to a vehicle near him that could stand in the picture beside him (none: no such vehicle). */
			bool bNearTank = false;
			double ToTank = 0.0;
		};
		std::vector<Beside> Tries;
		for (size_t I = 0; I < His.size(); ++I)
		{
			const One& O = His[I];
			if (O.bVehicle) continue;
			const double Dx = O.X - End.Eye.X, Dy = O.Y - End.Eye.Y;
			const double On = Dx * Fwd.X + Dy * Fwd.Y, Off = Dx * Right.X + Dy * Right.Y;
			if (On < 25.0 || On > Set.FarMost || std::abs(Off) > 0.62 * On + 6.0) continue;
			Beside T;
			T.Who = I;
			double Vx = 0.0, Vy = 0.0, NearTank = 1e9;
			int Ahead = 0;
			for (const One& M : His)
			{
				const double Gap = std::hypot(M.X - O.X, M.Y - O.Y);
				if (M.bVehicle)
				{
					// (a vehicle ahead of him or to his side: in the picture beside him)
					if (Gap < 90.0 && (M.X - O.X) * Fwd.X + (M.Y - O.Y) * Fwd.Y > -8.0 && (M.bTank ? Gap : Gap + 40.0) < NearTank)
					{
						NearTank = M.bTank ? Gap : Gap + 40.0;
						T.ToTank = std::atan2(M.X - O.X, M.Y - O.Y);
					}
					continue;
				}
				if (Gap > 16.0) continue;
				++T.Mates;
				Vx += M.Vx;
				Vy += M.Vy;
				if (M.Block != O.Block && (M.X - O.X) * Fwd.X + (M.Y - O.Y) * Fwd.Y > 0.0) ++Ahead;
			}
			T.Vx = Vx / std::max(1, T.Mates);
			T.Vy = Vy / std::max(1, T.Mates);
			T.bNearTank = NearTank < 90.0;
			const double Speed = std::hypot(T.Vx, T.Vy);
			T.Score = 0.16 * std::min(T.Mates, 10) + (O.bLine ? 0.9 : 0.0) + (O.bUp ? 1.6 : O.Top > 1.0 ? 0.7 : 0.0) + (Speed > 0.4 ? 0.7 : 0.0) + (NearTank < 90.0 ? 1.1 - NearTank / 150.0 : 0.0)
				- 1.1 * std::abs(Off) / std::max(30.0, On) - 0.014 * std::max(0.0, On - 120.0) - 0.02 * std::max(0.0, 45.0 - On) - 0.1 * Ahead;
			Tries.push_back(T);
		}
		std::sort(Tries.begin(), Tries.end(), [&His](const Beside& A, const Beside& B) { return A.Score != B.Score ? A.Score > B.Score : His[A.Who].Track < His[B.Who].Track; });
		{
			std::vector<Beside> Apart;
			for (const Beside& T : Tries)
			{
				bool bNear = false;
				for (const Beside& A : Apart) bNear = bNear || std::hypot(His[A.Who].X - His[T.Who].X, His[A.Who].Y - His[T.Who].Y) < 9.0;
				if (!bNear) Apart.push_back(T);
				if (static_cast<int>(Apart.size()) >= std::max(1, Set.Beside)) break;
			}
			Tries.swap(Apart);
		}

		// Each man, a few places round him, each looking a few ways: what its first picture holds.
		struct Try
		{
			double Score = 0.0;
			Plan P;
		};
		const double Slow = std::max(0.5, 0.45 * (Best.Seconds - Best.Low));
		auto MakePlan = [&](const Beside& T, Start From, double Behind, double Across, double Up, double Heading, double Pitch)
		{
			Plan P = Best;
			P.bFound = true;
			P.From = From;
			const One& O = His[T.Who];
			P.Man = O.Track;
			// (behind him and to his side by the way he looks to go: his own way where he moves, else toward the front)
			const double Speed = std::hypot(T.Vx, T.Vy), Way = Speed > 0.4 ? std::atan2(T.Vx, T.Vy) : EndHeading;
			const Vec F(std::sin(Way), std::cos(Way), 0.0), R(F.Y, -F.X, 0.0);
			P.Eye = Vec(O.X, O.Y, 0.0) - F * Behind + R * Across;
			// (never faster than a man runs, whatever pace he plays at: it falls behind them then, and rises)
			const double Real = Speed * Pace, Go = From == Start::Among ? std::min(Real, 4.0) : 0.5 * std::min(Real, 4.0);
			P.Going = Real > 0.05 ? Vec(T.Vx * Pace / Real * Go, T.Vy * Pace / Real * Go, 0.0) : F * (From == Start::Among ? 0.35 : 0.2);
			P.Heading = Heading;
			P.Pitch = Pitch;
			P.Eye.Z = World.Height(P.Eye.X, P.Eye.Y) + Up;
			return P;
		};
		auto LayHeights = [&](Plan& P, double Up)
		{
			const double Long = P.Low + Slow * 0.5;
			const int Knots = static_cast<int>(std::ceil(Long / P.Knot)) + 2;
			P.Heights.clear();
			for (int K = 0; K < Knots; ++K) P.Heights.push_back(FloorAt(World, Set, P.Eye.X + P.Going.X * P.Knot * K, P.Eye.Y + P.Going.Y * P.Knot * K, Up));
			// (a rise in the ground ahead is met early: each knot no lower than a gentle slope down to it from the next)
			for (int K = Knots - 2; K >= 0; --K) P.Heights[static_cast<size_t>(K)] = std::max(P.Heights[static_cast<size_t>(K)], P.Heights[static_cast<size_t>(K + 1)] - 0.3);
			P.Eye.Z = HeightOf(P, 0.0);
		};
		// What a pose shows of his: men by how near, their sides rather than their backs, a vehicle with them. (Near: those
		// within its reach, by where each is early and late in the time among them)
		std::vector<const One*> Near130;
		auto Shows = [&](const Plan& P, bool bLate, int& OutMen, int& OutVehicle)
		{
			const LandEye::Pose Seen = At(P, bLate ? Late : Early);
			const Vec Look = (Seen.Look - Seen.Eye).Unit();
			const Vec Side1 = Vec(Look.Y, -Look.X, 0.0).Unit();
			const double TanH = std::tan(0.5 * Seen.Fov * Rad) * 16.0 / 9.0;
			double Near = 0.0, Mid = 0.0, Machine = 0.0, Hides = 0.0;
			OutMen = 0;
			OutVehicle = -1;
			for (const One* const Each : Near130)
			{
				const One& M = *Each;
				const double X = bLate ? M.X2 : M.X1, Y = bLate ? M.Y2 : M.Y1;
				const double Dx = X - Seen.Eye.X, Dy = Y - Seen.Eye.Y;
				if (Dx * Look.X + Dy * Look.Y < 0.3) continue;
				const double Gap = std::hypot(Dx, Dy);
				if (Gap > 130.0) continue;
				const Vec Chest(X, Y, M.Z + 0.65 * M.Top);
				if (!LandEye::InPicture(Seen, Chest, 0.97)) continue;
				const double Depth = (Chest - Seen.Eye).Dot(Look), Place = (Chest - Seen.Eye).Dot(Side1) / std::max(0.1, Depth * TanH);
				if (M.bVehicle)
				{
					if (Gap < 9.0 || Gap > 110.0) continue;
					const double W = (M.bTank ? 2.2 : 1.1) * (Gap < 60.0 ? 1.0 : 60.0 / Gap);
					if (W > Machine) { Machine = W; OutVehicle = M.Track; }
					continue;
				}
				if (Gap < 60.0) ++OutMen;
				// (a man near on the picture's third is what it begins on; one near in its middle hides the rest)
				if (Gap < 7.5) Near += (Gap < 2.2 ? 0.5 : 1.0) * (std::abs(Place) > 0.18 ? 1.0 : 0.45) * (M.Top > 1.0 ? 1.0 : 0.5) * (0.75 + 0.5 * std::abs(std::sin(M.Facing - std::atan2(Look.X, Look.Y))));
				else Mid += Gap < 30.0 ? 1.0 : 30.0 / Gap;
				if (Gap < 2.4 && std::abs(Place) < 0.3) Hides += 1.0;
			}
			return 1.25 * std::min(Near, 3.0) + 0.24 * std::min(Mid, 14.0) + Machine - 1.6 * Hides;
		};
		// Flown: every tenth of a second, the eye clear of the ground, the corn, every thing, every vehicle and every man.
		auto Clear = [&](const Plan& P)
		{
			std::vector<const One*> Round;
			for (const One& M : His)
				if (std::hypot(M.X - P.Eye.X, M.Y - P.Eye.Y) < 70.0) Round.push_back(&M);
			const int Steps = static_cast<int>(std::ceil(P.Seconds / 0.1));
			Vec Was = At(P, 0.0).Eye;
			for (int K = 0; K <= Steps; ++K)
			{
				const double Real = std::min(P.Seconds, 0.1 * K);
				const LandEye::Pose Now = At(P, Real);
				const double Ground = World.Height(Now.Eye.X, Now.Eye.Y), Over = Now.Eye.Z - Ground;
				// (and as it goes fast, every half metre between: a wall or a trunk is thinner than a tenth of a second's way)
				const Vec Went = Now.Eye - Was;
				if (Over < Set.Tallest)
					for (int Part = 1, Parts = static_cast<int>(std::ceil(Went.Length() / 0.5)); Part < Parts; ++Part)
					{
						const Vec Mid = Was + Went * (static_cast<double>(Part) / Parts);
						const double High = Mid.Z - World.Height(Mid.X, Mid.Y);
						if (High < Set.GroundClear || (High < 12.0 && World.Free && !World.Free(Mid))) return false;
						if (ThingNear(World, Mid, 0.9)) return false;
					}
				Was = Now.Eye;
				if (Over < Set.GroundClear) return false;
				if (Over < 4.0 && Over < CornAt(World, Now.Eye.X, Now.Eye.Y) + Set.OverCrop - 0.05) return false;
				if (Over < Set.Tallest)
				{
					if (Over < 12.0 && World.Free && !World.Free(Now.Eye)) return false;
					if (ThingNear(World, Now.Eye, Over < 6.0 ? Set.ThingClear : Set.ThingClear + 0.4)) return false;
				}
				if (Over < 5.0)
				{
					const double T = Battle + Real * Pace;
					for (const One* M : Round)
					{
						double X = 0.0, Y = 0.0;
						PlaceAt(Rec, *M, Battle, T, X, Y);
						const double Gap = std::hypot(X - Now.Eye.X, Y - Now.Eye.Y);
						if (M->bVehicle ? Gap < Set.VehicleClear && Over < 4.5 : Gap < Set.ManClear && Over < 1.8 + 0.5) return false;
					}
				}
			}
			// (and its picture open: at the start all but clear, on the way never shut in by a crown or a wall)
			if (Screened(World, At(P, 0.0), 28.0, 8, 5) > Set.ScreenedFirst) return false;
			for (int K = 1; K <= 9; ++K)
				if (Screened(World, At(P, P.Seconds * K / 10.0), 14.0, 6, 4) > Set.ScreenedMost) return false;
			return true;
		};

		int Flown = 0;
		auto Fly = [&](std::vector<Try>& All, int Most)
		{
			std::stable_sort(All.begin(), All.end(), [](const Try& A, const Try& B) { return A.Score > B.Score; });
			int Mine = 0;
			// (the best four beside each man first, the rest of them only when no man's four are clear: among men who stand
			// close or under trees sixty ways were flown round three of them)
			std::vector<std::pair<int, int>> Had;
			std::vector<char> Done(All.size(), 0);
			for (const bool bRest : { false, true })
			for (size_t K = 0; K < All.size(); ++K)
			{
				Try& T = All[K];
				if (Mine >= Most) break;
				if (Done[K]) continue;
				if (!bRest)
				{
					auto It = std::find_if(Had.begin(), Had.end(), [&T](const std::pair<int, int>& H) { return H.first == T.P.Man; });
					if (It == Had.end()) It = Had.insert(Had.end(), { T.P.Man, 0 });
					if (++It->second > 4) continue;
				}
				Done[K] = 1;
				++Mine;
				++Flown;
				LayHeights(T.P, T.P.Eye.Z - World.Height(T.P.Eye.X, T.P.Eye.Y));
				if (!Clear(T.P)) continue;
				Best = T.P;
				Best.Tried = Flown;
				Near130.clear();
				for (const One& M : His) Near130.push_back(&M);
				Shows(Best, false, Best.Men, Best.Vehicle);
				return true;
			}
			return false;
		};

		auto Reach = [&](const One& O)
		{
			Near130.clear();
			for (const One& M : His)
				if (std::hypot(M.X - O.X, M.Y - O.Y) < 145.0) Near130.push_back(&M);
		};
		std::vector<Try> All;
		for (const Beside& T : Tries)
		{
			const One& O = His[T.Who];
			Reach(O);
			const double Up = O.bUp ? Set.UpStanding : O.Top > 1.0 ? Set.UpKneeling : Set.UpDown;
			for (const double Behind : { 2.4, 3.6, 5.2 })
				for (const double Across : { -2.6, -1.5, 1.5, 2.6 })
				{
					double Top = -1e9;
					Plan Of;
					// (looking past him along the line, never out of it: from his right the line runs on to the left; or with
					// the vehicle near him a little off the middle of the picture)
					double Asides[6] = { 0.0, 18.0, 36.0, 54.0, 0.0, 0.0 };
					int Count = 4;
					if (T.bNearTank)
						for (const double Off : { 14.0, -14.0 })
						{
							const double Aside = Turn(EndHeading, T.ToTank) / Rad * (Across > 0.0 ? -1.0 : 1.0) + Off;
							if (std::abs(Aside) < 66.0) Asides[Count++] = Aside;
						}
					for (int A = 0; A < Count; ++A)
					{
						const double Aside = Asides[A];
						const double Heading = EndHeading + (Across > 0.0 ? -Aside : Aside) * Rad;
						Plan P = MakePlan(T, Start::Among, Behind, Across, Up, Heading, 1.0 * Rad);
						int Men = 0, Vehicle = -1, MenOn = 0, VehicleOn = -1;
						const double Score = 0.6 * Shows(P, false, Men, Vehicle) + 0.4 * Shows(P, true, MenOn, VehicleOn) + 0.35 * T.Score - 0.012 * std::abs(Aside) - 0.05 * Behind;
						if (Men >= 1 && MenOn >= 1 && Score > Top) { Top = Score; Of = P; }
					}
					if (Top > -1e8) All.push_back({ Top, Of });
				}
		}
		if (Fly(All, Set.Flown)) return Best;
		if (Set.bAmongOnly)
		{
			Best.Tried = Flown;
			return Best;
		}

		// Over their heads: a few metres up and behind them, looking down on them a little.
		All.clear();
		for (const Beside& T : Tries)
		{
			Reach(His[T.Who]);
			for (const double Up : { 3.4, 5.0, 7.5 })
				for (const double Across : { 0.0, -4.0, 4.0 })
				{
					Plan P = MakePlan(T, Start::Over, 1.9 * Up + 1.5, Across, Up, EndHeading, -8.0 * Rad);
					int Men = 0, Vehicle = -1;
					const double Score = Shows(P, false, Men, Vehicle) + 0.35 * T.Score - 0.25 * Up;
					if (Men >= 1) All.push_back({ Score, P });
				}
		}
		if (Fly(All, Set.Flown)) return Best;

		// High over them: over the treetops, a plain rise.
		All.clear();
		for (const Beside& T : Tries)
			for (const double Up : { 12.0, 18.0, 24.0 })
			{
				if (World.Height(His[T.Who].X, His[T.Who].Y) + Up > End.Eye.Z) continue;
				All.push_back({ 0.35 * T.Score - 0.05 * Up, MakePlan(T, Start::High, 1.6 * Up, 0.0, Up, EndHeading, -16.0 * Rad) });
			}
		if (Fly(All, Set.Flown)) return Best;
		Best.bFound = false;
		Best.Tried = Flown;
		return Best;
	}

	Plan FindWhole(const LandFeed::Recording& Rec, int Side, double Battle, double Pace, double Facing, const LandEye::World& World, LandGeneralEye::Eye& Own, LandGeneralEye::OpenShot& OutShot, const LandGeneralEye::Settings& Eye, const Settings& Set)
	{
		Settings Among = Set;
		Among.bAmongOnly = true;
		OutShot = LandGeneralEye::OpenShot();
		LandGeneralEye::Eye FirstEye = Own;
		LandEye::Pose FirstEnd;
		std::vector<Vec> Not;
		int Tried = 0;
		for (int K = 0; K < Ends; ++K)
		{
			const LandGeneralEye::OpenShot Shot = FindEnd(Rec, Side, Battle, Facing, World, Eye, Not);
			if (!Shot.bFound) break;
			LandGeneralEye::Input Press;
			Press.bOpen = true;
			Press.OpenAt = Shot.LookAt;
			Press.OpenHeading = Shot.Heading;
			Press.OpenUp = Shot.Up;
			Press.OpenTilt = Shot.Tilt;
			// (tried on a copy: where no way to it is clear, his own view stays where he left it)
			LandGeneralEye::Eye Its = Own;
			const LandEye::Pose End = Rest(Its, Press, Battle);
			if (K == 0)
			{
				OutShot = Shot;
				FirstEye = Its;
				FirstEnd = End;
			}
			Plan P = Find(Rec, Side, Battle, Pace, World, End, Among);
			Tried += P.Tried;
			if (P.bFound)
			{
				P.Tried = Tried;
				OutShot = Shot;
				Own = Its;
				return P;
			}
			Not.push_back(Shot.LookAt);
		}
		if (Not.empty()) return Plan();
		Plan P = Find(Rec, Side, Battle, Pace, World, FirstEnd, Set);
		P.Tried += Tried;
		if (P.bFound) Own = FirstEye;
		return P;
	}

	void Runner::Begin(const Plan& P)
	{
		Now = P;
		bOn = bFirst = P.bFound;
		Clock = Since = 0.0;
		TakenAt = -1.0;
		AwayWas = 1.0;
	}

	void Runner::Take()
	{
		if (!bOn || TakenAt >= 0.0) return;
		TakenAt = Clock;
		Since = 0.0;
		AwayWas = ScreenAway(Now, Clock);
	}

	LandEye::Pose Runner::Update(double RealDt, const LandEye::Pose& Own, double& OutAway)
	{
		OutAway = 0.0;
		if (!bOn) return Own;
		const double Dt = std::clamp(RealDt, 0.0, 0.1);
		if (!bFirst) Clock += Dt;
		double T = Clock;
		OutAway = ScreenAway(Now, Clock);
		if (TakenAt >= 0.0)
		{
			// (the rest of the way in TakeOver seconds: from the speed it had, along the way that is known to be clear)
			Since += Dt;
			const double Left = Now.Seconds - TakenAt, U = std::clamp(Since / Now.TakeOver, 0.0, 1.0);
			const double Had = Left > 1e-6 ? std::min(3.0, Now.TakeOver / Left) : 1.0;
			T = U >= 1.0 ? Now.Seconds : TakenAt + Left * (Had * U * (1.0 - U) * (1.0 - U) + U * U * (3.0 - 2.0 * U));
			OutAway = AwayWas * (1.0 - Smooth(Since / (0.6 * Now.TakeOver)));
		}
		if (T >= Now.Seconds)
		{
			bOn = false;
			OutAway = 0.0;
			return Own;
		}
		LandEye::Pose Out = At(Now, T, &Own);
		Out.bCut = bFirst;
		bFirst = false;
		return Out;
	}
}
