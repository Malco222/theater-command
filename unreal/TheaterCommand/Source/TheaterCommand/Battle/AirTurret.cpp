#include "Battle/AirTurret.h"

#include "Battle/LandJson.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>

namespace AirTurret
{
	namespace
	{
		constexpr double TurretRad = 3.14159265358979323846 / 180.0;

		/** The text of the list named Name after From, brackets and all; empty where there is none. */
		std::string ListText(const std::string& Text, const std::string& Name, size_t From)
		{
			const size_t Key = Text.find("\"" + Name + "\"", From);
			const size_t Open = Key == std::string::npos ? Key : Text.find('[', Key);
			if (Open == std::string::npos) return std::string();
			int Deep = 0;
			bool bQuoted = false;
			for (size_t At = Open; At < Text.size(); ++At)
			{
				const char C = Text[At];
				if (C == '"' && Text[At - 1] != '\\') bQuoted = !bQuoted;
				if (bQuoted) continue;
				if (C == '[') ++Deep;
				else if (C == ']' && --Deep == 0) return Text.substr(Open, At - Open + 1);
			}
			return std::string();
		}

		bool VecOf(const LandJson::Json& J, Vec& Out)
		{
			if (J.Count() != 3) return false;
			Out = Vec(J.At(0).Num(), J.At(1).Num(), J.At(2).Num());
			return true;
		}

		Vec About(const Vec& Axis, double Degrees, const Vec& V)
		{
			const double C = std::cos(Degrees * TurretRad), S = std::sin(Degrees * TurretRad);
			return V * C + Axis.Cross(V) * S + Axis * (Axis.Dot(V) * (1.0 - C));
		}

		double Within(double V, double Lo, double Hi)
		{
			return std::min(std::max(V, Lo), Hi);
		}

		/** The same bearing, more than -180 and at most 180. */
		double Wrapped(double Degrees)
		{
			const double Round = std::fmod(Degrees, 360.0);
			return Round > 180.0 ? Round - 360.0 : Round <= -180.0 ? Round + 360.0 : Round;
		}

		double RiseOf(const Vec& Way)
		{
			return std::atan2(Way.Z, std::hypot(Way.X, Way.Y)) / TurretRad;
		}

		double BearingOf(const Vec& Way)
		{
			return std::atan2(Way.Y, Way.X) / TurretRad;
		}
	}

	File Read(const std::string& FileText)
	{
		File Out;
		const size_t Near = FileText.find("\"near\"");
		if (Near == std::string::npos) return Out;
		LandJson::Json Parts, Sockets;
		std::string Why;
		if (!LandJson::Parse(ListText(FileText, "parts", 0), Parts, Why) || !LandJson::Parse(ListText(FileText, "sockets", 0), Sockets, Why)) return Out;
		for (size_t K = 0; K < Parts.Count(); ++K)
		{
			const LandJson::Json& Part = Parts.At(K);
			const std::string& Name = Part["name"].Str();
			Mount M;
			M.Name = Name;
			M.TrainAxis = Vec(0.0, 0.0, 1.0);
			if (!VecOf(Part["pivot"], M.Pivot)) continue;
			if (Name.rfind("flexgun.", 0) == 0)
			{
				M.Guns = static_cast<int>(K);
				M.TrainLo = -FreeTrain;
				M.TrainHi = FreeTrain;
				M.LiftLo = FreeDown;
				M.LiftHi = FreeUp;
			}
			else if (Name.rfind("turret.", 0) == 0 && Name.find('.', 7) == std::string::npos && Part["kind"].Str() == "turn" && Part["limits"].Count() == 2 && VecOf(Part["axis"], M.TrainAxis))
			{
				// (its guns are its child, about the same point: one about another point would need a second pivot, and none has)
				for (size_t G = 0; G < Parts.Count() && M.Guns < 0; ++G)
				{
					const LandJson::Json& Child = Parts.At(G);
					Vec Pivot;
					if (Child["name"].Str() != Name + ".guns" || Child["kind"].Str() != "turn" || Child["parent"].Int(-1) != static_cast<int>(K) || Child["limits"].Count() != 2
						|| !VecOf(Child["pivot"], Pivot) || (Pivot - M.Pivot).Length() > 0.001) continue;
					M.Guns = static_cast<int>(G);
					M.LiftLo = Child["limits"].At(0).Num();
					M.LiftHi = Child["limits"].At(1).Num();
				}
				if (M.Guns < 0 || M.TrainAxis.Unit().Z < 0.999) continue;
				M.Base = static_cast<int>(K);
				M.TrainLo = Part["limits"].At(0).Num();
				M.TrainHi = Part["limits"].At(1).Num();
				M.bRound = M.TrainHi - M.TrainLo >= 360.0;
			}
			else continue;
			Vec Points, Places;
			for (size_t S = 0; S < Sockets.Count(); ++S)
			{
				const LandJson::Json& Socket = Sockets.At(S);
				Vec At, Facing;
				if (Socket["part"].Int(-1) != M.Guns || !VecOf(Socket["at"], At) || !VecOf(Socket["facing"], Facing)) continue;
				M.Muzzles.push_back(At);
				Places += At;
				Points += Facing.Unit();
			}
			if (M.Muzzles.empty() || std::hypot(Points.X, Points.Y) < 0.1) continue;
			M.Middle = Places * (1.0 / static_cast<double>(M.Muzzles.size()));
			M.Rest = Points.Unit();
			// (lifted about the level line across its guns, plus up whichever way they point; a turret's own axis is that line, and
			// one whose is not would not lift as this law says: left as modelled)
			M.LiftAxis = Vec(M.Rest.X, M.Rest.Y, 0.0).Unit().Cross(Vec(0.0, 0.0, 1.0));
			if (M.Base >= 0)
			{
				Vec Own;
				if (!VecOf(Parts.At(static_cast<size_t>(M.Guns))["axis"], Own) || Own.Unit().Dot(M.LiftAxis) < 0.999) continue;
			}
			// (the files give a turret's guns' limits as heights over level, the very arcs of the rules' guns.ts (a Lancaster's
			// mid-upper 0 to 70, her tail -60 to 60), while her guns are modelled a little up or down: taken from there)
			if (M.Base >= 0)
			{
				M.LiftLo = std::min(0.0, M.LiftLo - RiseOf(M.Rest));
				M.LiftHi = std::max(0.0, M.LiftHi - RiseOf(M.Rest));
			}
			Out.Mounts.push_back(M);
		}
		if (Out.Mounts.empty()) return Out;
		// (each point's part, a list of whole numbers after "near": read by hand, as AirScrew::NearPaints reads the paints)
		const size_t Key = FileText.find("\"part\"", Near);
		const size_t Open = Key == std::string::npos ? Key : FileText.find('[', Key);
		const size_t Close = Open == std::string::npos ? Open : FileText.find(']', Open);
		if (Close == std::string::npos) return File();
		const char* At = FileText.c_str() + Open + 1;
		const char* const End = FileText.c_str() + Close;
		while (At < End)
		{
			char* Next = nullptr;
			const long Value = std::strtol(At, &Next, 10);
			if (Next == At) { ++At; continue; }
			Out.Part.push_back(static_cast<int>(Value));
			At = Next;
		}
		return Out;
	}

	std::vector<int> Whose(const File& Of, const std::vector<int>& Triangles)
	{
		std::vector<int> Out(Triangles.size() / 3, -1);
		std::map<int, int> PieceOf;
		for (size_t K = 0; K < Of.Mounts.size(); ++K)
		{
			if (Of.Mounts[K].Base >= 0) PieceOf[Of.Mounts[K].Base] = static_cast<int>(K) * 2;
			PieceOf[Of.Mounts[K].Guns] = static_cast<int>(K) * 2 + 1;
		}
		auto PartAt = [&Of](int Point) { return Point >= 0 && static_cast<size_t>(Point) < Of.Part.size() ? Of.Part[static_cast<size_t>(Point)] : -1; };
		for (size_t T = 0; T < Out.size(); ++T)
		{
			const int First = PartAt(Triangles[T * 3]);
			if (First < 0 || PartAt(Triangles[T * 3 + 1]) != First || PartAt(Triangles[T * 3 + 2]) != First) continue;
			const auto Its = PieceOf.find(First);
			if (Its != PieceOf.end()) Out[T] = Its->second;
		}
		return Out;
	}

	void LiftsAt(const Mount& M, double Train, double& Lo, double& Hi)
	{
		Lo = M.LiftLo;
		Hi = M.LiftHi;
		if (M.Low.empty() || M.Low.size() != M.High.size()) return;
		const double Place = Within((Train - M.TrainLo) / ClearStep, 0.0, static_cast<double>(M.Low.size() - 1));
		const size_t A = static_cast<size_t>(Place), B = std::min(A + 1, M.Low.size() - 1);
		const double Share = Place - static_cast<double>(A);
		Lo = M.Low[A] + (M.Low[B] - M.Low[A]) * Share;
		Hi = M.High[A] + (M.High[B] - M.High[A]) * Share;
	}

	void Clear(File& Of, const std::vector<Vec>& Points, const std::vector<int>& Triangles)
	{
		constexpr double Thick = 0.05; // (metres between two cuts across her)
		constexpr double Give = 0.02; // (metres of a hand gun's breech or its gunner's arms let through her side)
		struct Edge { double Ay, Az, By, Bz; };
		const std::vector<int> Has = Whose(Of, Triangles);
		for (size_t Which = 0; Which < Of.Mounts.size(); ++Which)
		{
			Mount& M = Of.Mounts[Which];
			M.Low.clear();
			M.High.clear();
			// Cuts across her own skin wherever a muzzle of this mount can come.
			double Reach = 0.0;
			for (const Vec& Each : M.Muzzles) Reach = std::max(Reach, (Each - M.Pivot).Length());
			// (and what a hand gun has behind its mount, its breech and grips and its gunner's forearms: a spread of its points)
			std::vector<Vec> Behind;
			for (size_t K = 0; M.Free() && K < std::min(Of.Part.size(), Points.size()); ++K)
			{
				if (Of.Part[K] == M.Guns && (Points[K] - M.Pivot).Dot(M.Rest) < -0.02) Behind.push_back(Points[K]);
			}
			if (Behind.size() > 240)
			{
				std::vector<Vec> Spread;
				for (size_t K = 0; K < 240; ++K) Spread.push_back(Behind[K * Behind.size() / 240]);
				Behind.swap(Spread);
			}
			for (const Vec& Each : Behind) Reach = std::max(Reach, (Each - M.Pivot).Length());
			const double From = M.Pivot.X - Reach - Thick;
			const int Cuts = static_cast<int>(2.0 * Reach / Thick) + 4;
			std::vector<std::vector<Edge>> Across(static_cast<size_t>(Cuts));
			for (size_t T = 0; T < Has.size(); ++T)
			{
				if (Has[T] >= 0) continue;
				Vec Three[3];
				bool bWhole = true;
				for (size_t K = 0; K < 3; ++K)
				{
					const int Corner = Triangles[T * 3 + K];
					bWhole = bWhole && Corner >= 0 && static_cast<size_t>(Corner) < Points.size();
					if (bWhole) Three[K] = Points[static_cast<size_t>(Corner)];
				}
				if (!bWhole) continue;
				const double Least = std::min({ Three[0].X, Three[1].X, Three[2].X }), Most = std::max({ Three[0].X, Three[1].X, Three[2].X });
				const int First = static_cast<int>(std::ceil(std::max(0.0, (Least - From) / Thick)));
				for (int C = First; C < Cuts && From + C * Thick <= Most; ++C)
				{
					const double X = From + C * Thick;
					double Ends[2][2] = { { 0.0, 0.0 }, { 0.0, 0.0 } };
					int N = 0;
					for (int K = 0; K < 3 && N < 2; ++K)
					{
						const Vec& A = Three[K];
						const Vec& B = Three[(K + 1) % 3];
						if ((A.X <= X) == (B.X <= X)) continue;
						const double Share = (X - A.X) / (B.X - A.X);
						Ends[N][0] = A.Y + (B.Y - A.Y) * Share;
						Ends[N++][1] = A.Z + (B.Z - A.Z) * Share;
					}
					if (N == 2) Across[static_cast<size_t>(C)].push_back(Edge{ Ends[0][0], Ends[0][1], Ends[1][0], Ends[1][1] });
				}
			}
			// (boxed in: her skin over it, under it, and on either side of it)
			auto Boxed = [&Across, From, Cuts](const Vec& At)
			{
				const int C = static_cast<int>(std::lround((At.X - From) / Thick));
				if (C < 0 || C >= Cuts) return false;
				bool bUp = false, bDown = false, bLeft = false, bRight = false;
				for (const Edge& E : Across[static_cast<size_t>(C)])
				{
					if ((E.Ay <= At.Y) != (E.By <= At.Y)) (E.Az + (E.Bz - E.Az) * (At.Y - E.Ay) / (E.By - E.Ay) > At.Z ? bUp : bDown) = true;
					if ((E.Az <= At.Z) != (E.Bz <= At.Z)) (E.Ay + (E.By - E.Ay) * (At.Z - E.Az) / (E.Bz - E.Az) > At.Y ? bRight : bLeft) = true;
				}
				return bUp && bDown && bLeft && bRight;
			};
			auto Nearer = [](double V, double To) { return V > To ? std::max(To, V - Give) : std::min(To, V + Give); };
			// (within her sides: her skin over it and under it, whatever window is beside it; under it alone, at an open cockpit)
			auto Indoors = [&Across, From, Cuts](const Vec& At, bool bOpen)
			{
				const int C = static_cast<int>(std::lround((At.X - From) / Thick));
				if (C < 0 || C >= Cuts) return false;
				bool bUp = false, bDown = false;
				for (const Edge& E : Across[static_cast<size_t>(C)])
				{
					if ((E.Ay <= At.Y) != (E.By <= At.Y)) (E.Az + (E.Bz - E.Az) * (At.Y - E.Ay) / (E.By - E.Ay) > At.Z ? bUp : bDown) = true;
				}
				return (bUp || bOpen) && bDown;
			};
			bool bOpenTop = false;
			for (const Vec& Each : Behind) bOpenTop = bOpenTop || (Indoors(Each, true) && !Indoors(Each, false));
			Behind.erase(std::remove_if(Behind.begin(), Behind.end(), [&Indoors, bOpenTop](const Vec& Each) { return !Indoors(Each, bOpenTop); }), Behind.end());
			const int Steps = static_cast<int>(std::lround((M.TrainHi - M.TrainLo) / ClearStep)) + 1;
			std::vector<double> Lo(static_cast<size_t>(Steps)), Hi(static_cast<size_t>(Steps));
			std::vector<bool> Open(static_cast<size_t>(Steps));
			const double Home = Within(0.0, M.LiftLo, M.LiftHi);
			for (int S = 0; S < Steps; ++S)
			{
				const double Train = M.TrainLo + S * ClearStep;
				auto Free = [&](double Lift)
				{
					for (const Vec& Each : M.Muzzles) if (Boxed(Turned(M, Angles{ Train, Lift }, Each, true))) return false;
					// (what is behind a hand gun's mount and in her stays in her, but for a finger's breadth)
					for (const Vec& Each : Behind)
					{
						const Vec At = Turned(M, Angles{ Train, Lift }, Each, true);
						if (!Indoors(At, bOpenTop) && !Indoors(Vec(At.X, Nearer(At.Y, 0.0), Nearer(At.Z, M.Pivot.Z)), bOpenTop)) return false;
					}
					return true;
				};
				// (from the clear lift nearest the modelled one, up and down as far as it stays clear, 5 degrees short of the skin)
				double Start = Home;
				bool bFound = Free(Start);
				for (double Off = 2.5; !bFound && Off <= M.LiftHi - M.LiftLo; Off += 2.5)
				{
					for (const double Try : { Home + Off, Home - Off })
					{
						if (bFound || Try > M.LiftHi || Try < M.LiftLo || !Free(Try)) continue;
						Start = Try;
						bFound = true;
					}
				}
				Open[static_cast<size_t>(S)] = bFound;
				if (!bFound) continue;
				double Up = Start, Down = Start;
				while (Up < M.LiftHi && Free(std::min(M.LiftHi, Up + 2.5))) Up = std::min(M.LiftHi, Up + 2.5);
				while (Down > M.LiftLo && Free(std::max(M.LiftLo, Down - 2.5))) Down = std::max(M.LiftLo, Down - 2.5);
				// (as modelled is always allowed: she was drawn so)
				const bool bAtHome = std::fabs(Train) < 0.5 * ClearStep;
				Hi[static_cast<size_t>(S)] = Up < M.LiftHi ? (bAtHome ? std::max(Home, Up - 5.0) : Up - 5.0) : Up;
				Lo[static_cast<size_t>(S)] = Down > M.LiftLo ? (bAtHome ? std::min(Home, Down + 5.0) : Down + 5.0) : Down;
				Open[static_cast<size_t>(S)] = Lo[static_cast<size_t>(S)] <= Hi[static_cast<size_t>(S)];
			}
			// Only what can be reached from rest: from the modelled train out, while the next step's lifts share some with it.
			const int Mid = static_cast<int>(std::lround(-M.TrainLo / ClearStep));
			if (Mid < 0 || Mid >= Steps || !Open[static_cast<size_t>(Mid)]) continue;
			auto Joined = [&](int A, int B)
			{
				const size_t Ia = static_cast<size_t>(A), Ib = static_cast<size_t>(B);
				return Open[Ib] && std::max(Lo[Ia], Lo[Ib]) <= std::min(Hi[Ia], Hi[Ib]);
			};
			int Left = Mid, Right = Mid;
			while (Left > 0 && Joined(Left, Left - 1)) --Left;
			while (Right + 1 < Steps && Joined(Right, Right + 1)) ++Right;
			// (each step no wider than its neighbours, so that nothing between two steps is in the skin)
			for (int S = Left; S <= Right; ++S)
			{
				double Low = Lo[static_cast<size_t>(S)], High = Hi[static_cast<size_t>(S)];
				for (const int Next : { S - 1, S + 1 })
				{
					if (Next < Left || Next > Right) continue;
					Low = std::max(Low, Lo[static_cast<size_t>(Next)]);
					High = std::min(High, Hi[static_cast<size_t>(Next)]);
				}
				M.Low.push_back(S == Mid ? std::min(Low, Home) : std::min(Low, High));
				M.High.push_back(S == Mid ? std::max(High, Home) : std::max(Low, High));
			}
			if (Left > 0 || Right + 1 < Steps) M.bRound = false;
			const double Was = M.TrainLo;
			M.TrainLo = Was + Left * ClearStep;
			M.TrainHi = Was + Right * ClearStep;
			// (a gun shut in so close that its breech lets it turn hardly at all, a B-17's in her tail: it turns at the mount, and
			// what is behind it, out of sight, stays hers as modelled)
			if (M.Free() && !M.bShut && M.TrainHi - M.TrainLo < ShutTrain)
			{
				M.bShut = true;
				for (size_t K = 0; K < std::min(Of.Part.size(), Points.size()); ++K)
				{
					if (Of.Part[K] == M.Guns && (Points[K] - M.Pivot).Dot(M.Rest) < -0.02) Of.Part[K] = -1;
				}
				M.TrainLo = M.LiftLo = -ShutTrain;
				M.TrainHi = M.LiftHi = ShutTrain;
				--Which; // (and its travel found again)
			}
		}
	}

	Angles Aim(const Mount& M, const Vec& Way, double Now)
	{
		Angles Out;
		const Vec Along = Way.Unit(M.Rest);
		const double Bearing = std::hypot(Along.X, Along.Y) < 0.02 ? Now : Wrapped(BearingOf(Along) - BearingOf(M.Rest));
		Out.Train = M.bRound ? Bearing : Within(Bearing, M.TrainLo, M.TrainHi);
		double Lo = 0.0, Hi = 0.0;
		LiftsAt(M, Out.Train, Lo, Hi);
		Out.Lift = Within(RiseOf(Along) - RiseOf(M.Rest), Lo, Hi);
		return Out;
	}

	Vec Turned(const Mount& M, const Angles& At, const Vec& Point, bool bGuns)
	{
		const Vec From = Point - M.Pivot;
		return M.Pivot + About(M.TrainAxis, At.Train, bGuns ? About(M.LiftAxis, At.Lift, From) : From);
	}

	Vec WayOf(const Mount& M, const Angles& At)
	{
		return About(M.TrainAxis, At.Train, About(M.LiftAxis, At.Lift, M.Rest));
	}

	bool Laid::Due() const
	{
		const double Off = std::max(std::fabs(Wrapped(Is.Train - Drawn.Train)), std::fabs(Is.Lift - Drawn.Lift));
		const bool bHome = Is.Train == 0.0 && Is.Lift == 0.0;
		return Off > DrawnStep || (bHome && Off > 0.0);
	}

	void Step(Laid& L, const Mount& M, const Vec* Way, double Dt)
	{
		L.Idle = Way ? 0.0 : L.Idle + std::max(0.0, Dt);
		const bool bAtOnce = !L.bSeen || Dt > 0.5 || Dt < 0.0;
		L.bSeen = true;
		if (!Way && L.Idle <= RestAfter && !bAtOnce) return;
		const Angles To = Way ? Aim(M, *Way, L.Is.Train) : Angles();
		if (bAtOnce) { L.Is = To; return; }
		const double Most = (M.Free() ? HandSpeed : TurretSpeed) * Dt;
		// (one that turns all the way round goes the short way; one that cannot, back through the way it came. It is the line that
		// is laid no faster: with the guns well up or down a turret trains farther for the same swing of it)
		const double Rise = std::min(std::fabs(RiseOf(M.Rest) + L.Is.Lift), 75.0);
		const double Round = M.bRound ? Wrapped(To.Train - L.Is.Train) : To.Train - L.Is.Train, Up = To.Lift - L.Is.Lift;
		const double Swing = std::hypot(Round * std::cos(Rise * TurretRad), Up);
		if (Swing <= Most) L.Is = To;
		else
		{
			L.Is.Train += Round * (Most / Swing);
			L.Is.Lift += Up * (Most / Swing);
			if (M.bRound) L.Is.Train = Wrapped(L.Is.Train);
		}
		// (and clear of her own skin on the way there)
		double Lo = 0.0, Hi = 0.0;
		LiftsAt(M, L.Is.Train, Lo, Hi);
		L.Is.Lift = Within(L.Is.Lift, Lo, Hi);
	}

	int MountAt(const File& Of, const Vec& At, const Vec& Middle, double Fit)
	{
		if (!(Fit > 0.0)) return -1;
		const Vec Here = At * (1.0 / Fit) + Middle;
		int Best = -1;
		double Least = 0.4;
		for (size_t K = 0; K < Of.Mounts.size(); ++K)
		{
			const double Away = (Of.Mounts[K].Middle - Here).Length();
			if (Away < Least) { Least = Away; Best = static_cast<int>(K); }
		}
		return Best;
	}
}
