#pragma once

// A live sea battle on a bench (Tools/sea_live): the game's own rules in a pipe (serve.mjs), the signals officer
// (Battle/SeaLive), the show, the admiral's desk and the camera, in the order ASeaBattle runs them each frame.

#include "Battle/SeaAdmiral.h"
#include "Battle/SeaDirector.h"
#include "Battle/SeaLive.h"
#include "Battle/SeaLiveEye.h"

#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace LiveBench
{
	/** The rules, answering a line for a line. */
	class Pipe
	{
	public:
		Pipe(const std::string& Script, const std::string& Bundle)
		{
			int In[2], Out[2];
			if (pipe(In) || pipe(Out)) throw std::runtime_error("no pipe");
			Child = fork();
			if (Child < 0) throw std::runtime_error("no child");
			if (Child == 0)
			{
				dup2(In[0], 0);
				dup2(Out[1], 1);
				for (const int F : { In[0], In[1], Out[0], Out[1] }) close(F);
				execlp("node", "node", Script.c_str(), Bundle.c_str(), static_cast<char*>(nullptr));
				_exit(127);
			}
			close(In[0]);
			close(Out[1]);
			To = fdopen(In[1], "w");
			From = fdopen(Out[0], "r");
		}
		~Pipe()
		{
			fclose(To);
			fclose(From);
			int Status = 0;
			waitpid(Child, &Status, 0);
		}
		Pipe(const Pipe&) = delete;
		Pipe& operator=(const Pipe&) = delete;

		bool Ask(const std::string& Function, const std::string& Arguments, std::string& Reply, std::string& Error)
		{
			const auto Began = std::chrono::steady_clock::now();
			fprintf(To, "{\"fn\":\"%s\",\"args\":%s}\n", Function.c_str(), Arguments.c_str());
			fflush(To);
			std::string S;
			char B[65536];
			while (fgets(B, sizeof(B), From))
			{
				S += B;
				if (S.back() == '\n') break;
			}
			if (S.empty()) throw std::runtime_error("the rules stopped");
			S.pop_back();
			const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
			if (Function == "battleTick") { ++Ticks; TickMs += Ms; WorstMs = std::max(WorstMs, Ms); }
			(S[0] == '+' ? Reply : Error) = S.substr(1);
			return S[0] == '+';
		}
		int Ticks = 0;
		double TickMs = 0.0, WorstMs = 0.0;

	private:
		pid_t Child = -1;
		FILE* To = nullptr;
		FILE* From = nullptr;
	};

	/** Ships with a living crew, for a bench without their models: a hull and an upper works, two boxes for a ship of her
	 * length and beam, men along both rails and more at three guns a side. */
	struct Crews
	{
		struct Box
		{
			double Half, Wide, Up; // metres: half her length, half her beam there, to this height
		};
		static Box Hull(const SeaShow::ShipOut& Ship) { return { 0.5 * Ship.Long, 0.5 * Ship.Beam, 2.0 + 0.027 * Ship.Long }; }
		static Box Works(const SeaShow::ShipOut& Ship) { return { 0.2 * Ship.Long, 0.3 * Ship.Beam, 4.0 + 0.11 * Ship.Long }; }

		const SeaDeckEye::Shape* Of(int Key)
		{
			const SeaShow::ShipOut* Ship = Show ? Show->Ship(Key) : nullptr;
			if (!Ship) return nullptr;
			auto [At, bNew] = Made.try_emplace(Key);
			if (!bNew) return &At->second;
			const Box H = Hull(*Ship), W = Works(*Ship);
			ShipDecks::Grid G;
			G.X0 = -H.Half;
			G.Y0 = -H.Wide;
			G.Cols = static_cast<int>(2.0 * H.Half / G.Cell);
			G.Rows = static_cast<int>(2.0 * H.Wide / G.Cell);
			G.Tall = static_cast<int>(W.Up / G.Cell);
			G.Top.assign(1, 0.f);
			for (std::vector<float>& Side : G.Side)
			{
				Side.assign(static_cast<size_t>(G.Cols) * static_cast<size_t>(G.Tall), ShipDecks::Grid::Nothing);
				for (int T = 0; T < G.Tall; ++T)
					for (int C = 0; C < G.Cols; ++C)
					{
						const double X = G.X0 + (C + 0.5) * G.Cell, Z = (T + 0.5) * G.Cell;
						float& To = Side[static_cast<size_t>(T) * static_cast<size_t>(G.Cols) + static_cast<size_t>(C)];
						if (std::fabs(X) < W.Half) To = static_cast<float>(W.Wide);
						if (Z < H.Up) To = static_cast<float>(H.Wide);
					}
			}
			ShipCrew::Plan P;
			P.Long = Ship->Long;
			P.Beam = Ship->Beam;
			for (int Hand = 0; Hand < 2; ++Hand)
			{
				const double Out = Hand == 1 ? 1.0 : -1.0;
				for (double X = 0.86 * H.Half; X > -0.86 * H.Half; X -= 0.75)
				{
					ShipCrew::RailPlace Place;
					Place.At = { X, Out * (H.Wide - 0.4), H.Up };
					P.Rails[Hand].push_back(Place);
				}
				for (int K = -4; K <= 4; ++K)
					for (int N = 0; N < (K % 3 == 0 ? 4 : 1); ++N)
					{
						ShipCrew::Post Post;
						Post.At = { K * 0.2 * H.Half + 0.9 * N, Out * (H.Wide - 1.0 - 0.5 * (N % 2)), H.Up };
						P.Posts.push_back(Post);
					}
			}
			At->second = SeaDeckEye::ShapeOf(P, G);
			return &At->second;
		}
		/** Metres from a place on the board to the steel of that ship, as she lies (0: in her). */
		static double Off(const SeaShow::ShipOut& Ship, const SeaLiveEye::Vec& Eye)
		{
			const double Deg = 3.14159265358979 / 180.0, S = std::sin(Ship.Heading * Deg), C = std::cos(Ship.Heading * Deg), Dx = Eye.X - Ship.At.X, Dy = Eye.Y - Ship.At.Y;
			const double X = Dx * S + Dy * C, Y0 = Dx * C - Dy * S, Z0 = Eye.Z - Ship.Heave - X * std::sin(Ship.Pitch * Deg);
			// (her starboard side down: what stands on her leans to starboard)
			const double Ch = std::cos(Ship.Heel * Deg), Sh = std::sin(Ship.Heel * Deg), Y = Y0 * Ch - Z0 * Sh, Z = Y0 * Sh + Z0 * Ch;
			double Least = 1e9;
			for (const Box& B : { Hull(Ship), Works(Ship) })
				Least = std::min(Least, std::hypot(std::max(std::fabs(X) - B.Half, 0.0), std::max(std::fabs(Y) - B.Wide, 0.0), std::max(Z - B.Up, 0.0)));
			return Least;
		}

		const SeaShow::Show* Show = nullptr;
		std::map<int, SeaDeckEye::Shape> Made;
	};

	/** The scene's part, frame by frame. */
	struct Stage
	{
		explicit Stage(SeaLive::Rules InRules) : Rules(std::move(InRules)) {}

		/** Whether her ships have living crews (the row "deckcrew"), and theirs. */
		bool bCrews = false;
		mutable Crews Men;

		SeaLive::Rules Rules;
		SeaLive::Action Live;
		SeaFeed::Recording Rec;
		std::unique_ptr<SeaShow::Show> Show;
		size_t Taken = 0;
		SeaLiveEye::Keeper Camera;
		SeaFreeEye::Hands Hands;
		SeaFreeEye::Lengths Long;
		SeaLiveEye::Shot Seen;
		std::vector<SeaAdmiral::Stand> Stands;
		double Wide = 1440.0, High = 900.0, T = 0.0;
		int Side = 0;
		std::string Why;
		/** Called with the frame's effects before they are cleared (the film camera's tests, the pictures). */
		std::function<void(const std::vector<SeaShow::Fx>&)> OnEffects;
		/** The game's own film camera, and another's picture in its place while the desk looks at the film. */
		SeaDirector::Director Reel;
		std::function<SeaLiveEye::Shot(double Dt)> Film;
		/** The quiet minutes at this pace while that camera rolls, the time made good at its cuts: is it rolling, does its shot
		 * end this frame, begin a fresh one; and each second run on by. */
		double Stroll = 0.0;
		std::function<bool()> Rolling;
		/** The pace it holds the battle to, 0 none (the row "seaepic"). */
		std::function<double()> Holds;
		/** And the battle time no leap goes past, -1 none. */
		std::function<double()> Awaits;
		std::function<bool(double Dt)> Ends;
		std::function<void()> Leave;
		std::function<void(const std::vector<SeaShow::Fx>&)> OnRunOn;
		std::function<void()> OnLeap;
		/** (A convoy's night: ASeaBattle::StepLive and LiveAim.) The convoy's middle as shown, and how far it came in a cut. */
		double MidX = 0.0, MidY = 0.0, CameX = 0.0, CameY = 0.0;
		bool bCame = false;
		SeaLiveEye::NightFilm Hours;
		/** (A test that plays the views from under the water: the picture is one of them.) */
		bool bUnder = false;
		/** The film the battle opens on (the row "seaopening"; ASeaBattle::OpensOn), asked every frame before the camera: true with
		 * its picture; and does its last picture end this frame. */
		std::function<bool(double Dt, SeaLiveEye::Shot& Out)> Opens;
		std::function<bool(double Dt)> OpeningEnds;

		/** What the picture has fallen behind is made good (ASeaBattle::RunOnTo). */
		void Leap()
		{
			const double To = Live.RunOn(Rec.Views);
			for (double At = T + 1.0; At < To; At += 1.0) RunOnBy(At);
			RunOnBy(To);
		}

		void RunOnBy(double To)
		{
			T = To;
			Feed();
			Show->Advance(T);
			if (OnRunOn) OnRunOn(Show->Effects);
			Show->Effects.clear();
		}

		SeaLiveEye::Seen Looking(double Dt) const
		{
			SeaLiveEye::Seen S;
			S.Show = Show.get();
			S.Long = &Long;
			if (bCrews)
			{
				Men.Show = Show.get();
				S.Beside.Of = [](const void* Context, int Key) { return const_cast<Crews*>(static_cast<const Crews*>(Context))->Of(Key); };
				S.Beside.Context = &Men;
			}
			S.MySide = Side;
			S.RealDt = Dt;
			S.Pace = Live.Asked();
			S.Aspect = Wide / High;
			S.BoardSize = Rec.Board.Size;
			if (Live.IsNight())
			{
				S.BoardX = MidX - 0.5 * S.BoardSize;
				S.BoardY = MidY - 0.5 * S.BoardSize;
				S.bConvoy = true;
			}
			return S;
		}

		void Feed()
		{
			while (Taken < Rec.Views.size() && (Taken == 0 || Rec.Views[Taken - 1].Head.T <= T + 1e-9))
			{
				const SeaFeed::Frame& F = Rec.Views[Taken++];
				Show->Take(F.Head.T, F.Pieces, F.Events, F.bZones ? &F.Zones : nullptr, F.Head.Contact);
			}
		}

		bool Open(const std::string& Function, const std::string& Arguments)
		{
			if (!Live.Begin(Rules, Function, Arguments, Why)) return false;
			if (!SeaFeed::ReadRecording(Live.Recording(), Rec, Why)) return false;
			Show = std::make_unique<SeaShow::Show>(Rec.Seed);
			Show->SetField(Rec.Board);
			Side = SeaFeed::SideOf(Rec.Views.front().Head.Me);
			Show->bOnlyKnown = Live.IsNight();
			Show->SetMine(Side);
			T = Rec.Views.front().Head.T;
			Taken = 0;
			if (Live.IsNight()) Live.Hours().Middle(T, MidX, MidY);
			Feed();
			Show->Advance(T);
			Camera.Open(Looking(0.0));
			SeaAdmiral::Desk& D = Live.Desk();
			D.SetMeasure([](const std::string& Words, int, bool) { return 7.0 * static_cast<double>(Words.size()); });
			if (ConvoyDesk::Desk* Night = Live.NightDesk()) Night->SetMeasure([](const std::string& Words, int, bool) { return 7.0 * static_cast<double>(Words.size()); });
			return true;
		}

		/** One frame of Dt real seconds. */
		void Frame(double Dt)
		{
			SeaAdmiral::Desk& D = Live.Desk();
			Live.Orders();
			// (ASeaBattle::StepLive with the row "seagrand")
			const bool bRolls = Rolling && Rolling(), bOpening = OpeningEnds && D.Opening();
			Live.Stroll = bRolls || bOpening ? Stroll : 0.0;
			Live.Holds = Holds && bRolls ? Holds() : 0.0;
			Live.Awaits = Awaits && bRolls ? Awaits() : -1.0;
			if (Stroll > 0.0 && bRolls && Live.Behind() > 1.0 && Ends && Ends(Dt))
			{
				Leap();
				if (Leave) Leave();
			}
			if (Stroll > 0.0 && bOpening && Live.Behind() > 1.0 && OpeningEnds(Dt)) Leap();
			if (Live.IsNight() && Camera.Craning()) Live.Holds = 1.0;
			T = Live.Step(Dt, Rec.Views);
			if (Live.IsNight())
			{
				double X = 0.0, Y = 0.0;
				Live.Hours().Middle(T, X, Y);
				if (Live.Leapt())
				{
					CameX = X - MidX;
					CameY = Y - MidY;
					bCame = true;
				}
				MidX = X;
				MidY = Y;
			}
			Feed();
			Show->Eye = SeaShow::Vec(Seen.Eye.X, Seen.Eye.Y, std::max(Seen.Eye.Z, 2.0));
			if (Live.IsNight()) Show->SouthWest = SeaShow::Vec(MidX - 0.5 * Rec.Board.Size, MidY - 0.5 * Rec.Board.Size, 0.0);
			if (Live.Leapt()) // (a convoy's night: the empty hours cut over, ASeaBattle::LeapTo)
			{
				Show->Leap(T);
				if (OnLeap) OnLeap();
			}
			else Show->Advance(T);
			SeaLive::StandsOf(*Show, Long, Stands);
			SeaLiveEye::Shot Filmed;
			if (Live.IsNight()) Hours.Frame(D, Live.NightLook() || SeaFreeEye::HandsMove(Hands), bCame, false);
			if (bCame)
			{
				Camera.Carry(Looking(Dt), SeaLiveEye::Vec{ CameX, CameY, 0.0 });
				Reel.Leave();
				bCame = false;
			}
			const bool bOpens = Opens && Opens(Dt, Filmed);
			const bool bFilm = Camera.Films(D, Dt);
			Reel.Note(Show->Effects, T);
			if (OnEffects) OnEffects(Show->Effects);
			if (bFilm && !bOpens) Filmed = Film ? Film(Dt) : Reel.Frame(Looking(Dt), T);
			else if (!bFilm)
			{
				Reel.Leave();
				if (Leave) Leave();
			}
			Show->Effects.clear();
			Seen = Camera.Frame(Looking(Dt), D, Hands, bFilm ? &Filmed : nullptr);
			if (ConvoyDesk::Desk* Night = Live.NightDesk())
			{
				Night->Room(Wide, High, 1.0);
				Night->See(Dt, bUnder ? ConvoyDesk::Lens{} : Live.NightGlass(SeaLive::GlassOf(Seen.Eye, Seen.Look, Seen.Lens, Wide / High)), 0.0, 0.0, 1.0);
				Night->Paint();
				Live.NightSounds();
			}
			D.Room(Wide, High, 1.0);
			D.See(T, Dt, Stands, SeaLive::GlassOf(Seen.Eye, Seen.Look, Seen.Lens, Wide / High), 0.0, 0.0, 1.0);
			D.Paint();
			D.TakeSounds();
		}

		/** Where a board point stands on the screen, its own units; false off it. */
		bool OnScreen(double X, double Y, double Up, double& Sx, double& Sy) const
		{
			double U = 0.0, V = 0.0, Deep = 0.0;
			if (!SeaLive::GlassOf(Seen.Eye, Seen.Look, Seen.Lens, Wide / High).OnScreen(X, Y, Up, U, V, Deep)) return false;
			Sx = U * Wide;
			Sy = V * High;
			return U > 0.0 && U < 1.0 && V > 0.0 && V < 1.0;
		}
	};
}
