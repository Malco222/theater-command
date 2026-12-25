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

	/** The scene's part, frame by frame. */
	struct Stage
	{
		explicit Stage(SeaLive::Rules InRules) : Rules(std::move(InRules)) {}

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
		std::function<bool(double Dt)> Ends;
		std::function<void()> Leave;
		std::function<void(const std::vector<SeaShow::Fx>&)> OnRunOn;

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
			S.MySide = Side;
			S.RealDt = Dt;
			S.Pace = Live.Pace();
			S.Aspect = Wide / High;
			S.BoardSize = Rec.Board.Size;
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
			Show->SetMine(Side);
			T = Rec.Views.front().Head.T;
			Taken = 0;
			Feed();
			Show->Advance(T);
			Camera.Open(Looking(0.0));
			SeaAdmiral::Desk& D = Live.Desk();
			D.SetMeasure([](const std::string& Words, int, bool) { return 7.0 * static_cast<double>(Words.size()); });
			return true;
		}

		/** One frame of Dt real seconds. */
		void Frame(double Dt)
		{
			SeaAdmiral::Desk& D = Live.Desk();
			Live.Orders();
			// (ASeaBattle::StepLive with the row "seagrand")
			Live.Stroll = Stroll > 0.0 && Rolling && Rolling() ? Stroll : 0.0;
			if (Live.Stroll > 0.0 && Live.Behind() > 1.0 && Ends && Ends(Dt))
			{
				const double To = Live.RunOn(Rec.Views);
				for (double At = T + 1.0; At < To; At += 1.0) RunOnBy(At);
				RunOnBy(To);
				if (Leave) Leave();
			}
			T = Live.Step(Dt, Rec.Views);
			Feed();
			Show->Eye = SeaShow::Vec(Seen.Eye.X, Seen.Eye.Y, std::max(Seen.Eye.Z, 2.0));
			Show->Advance(T);
			SeaLive::StandsOf(*Show, Long, Stands);
			SeaLiveEye::Shot Filmed;
			const bool bFilm = Camera.Films(D, Dt);
			Reel.Note(Show->Effects, T);
			if (OnEffects) OnEffects(Show->Effects);
			if (bFilm) Filmed = Film ? Film(Dt) : Reel.Frame(Looking(Dt), T);
			else
			{
				Reel.Leave();
				if (Leave) Leave();
			}
			Show->Effects.clear();
			Seen = Camera.Frame(Looking(Dt), D, Hands, bFilm ? &Filmed : nullptr);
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
