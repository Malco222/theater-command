#pragma once

// The admiral's desk on a bench (Tools/sea_admiral): the scene's part played in plain C++. A battle from a file or from the
// rules themselves (live.ts, through two pipes), an eye over the sea, the ships as drawn, and the frame's order as
// ASeaBattle keeps it: the rules' view, See, Paint, his orders to the rules and their answers back.

#include "Battle/SeaAdmiral.h"

#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace Bench
{
	using Json = SeaAdmiral::Json;

	inline Json Read(const std::string& Text)
	{
		Json J;
		std::string Why;
		if (!AirFeed::Parse(Text, J, Why)) throw std::runtime_error("no JSON: " + Why + ": " + Text.substr(0, 200));
		return J;
	}

	inline Json ReadFile(const std::string& Path)
	{
		std::ifstream F(Path, std::ios::binary);
		if (!F) throw std::runtime_error("cannot read " + Path);
		std::stringstream S;
		S << F.rdbuf();
		return Read(S.str());
	}

	/** Unreal's own scale for a window with no curve set (UUserInterfaceSettings' default points on its shorter side). */
	inline double DpiOf(double Pw, double Ph)
	{
		const double S = std::min(Pw, Ph);
		const double At[4] = { 480.0, 720.0, 1080.0, 8640.0 }, To[4] = { 0.444, 0.666, 1.0, 8.0 };
		if (S <= At[0]) return To[0];
		for (int I = 1; I < 4; ++I)
			if (S <= At[I]) return To[I - 1] + (To[I] - To[I - 1]) * (S - At[I - 1]) / (At[I] - At[I - 1]);
		return To[3];
	}

	/** The rules, answering a line for a line. */
	class Rules
	{
	public:
		/** (bAdmiral: with live.ts's stand-in for the rules' answers to the admiral's orders; bNight: a night action, with them too) */
		Rules(const std::string& Script, int Which, int Seed, bool bAttacker, bool bAdmiral = false, bool bNight = false)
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
				const std::string W = std::to_string(Which), S = std::to_string(Seed);
				execlp("node", "node", Script.c_str(), "serve", W.c_str(), S.c_str(), bAttacker ? "att" : "def", bNight ? "night" : bAdmiral ? "admiral" : "plain", static_cast<char*>(nullptr));
				_exit(127);
			}
			close(In[0]);
			close(Out[1]);
			To = fdopen(In[1], "w");
			From = fdopen(Out[0], "r");
			Opened = Line();
		}
		~Rules()
		{
			fclose(To);
			fclose(From);
			int Status = 0;
			waitpid(Child, &Status, 0);
		}
		Rules(const Rules&) = delete;
		Rules& operator=(const Rules&) = delete;

		Json Ask(const std::string& Say)
		{
			fputs(Say.c_str(), To);
			fputc('\n', To);
			fflush(To);
			return Line();
		}
		Json Opened;

	private:
		Json Line()
		{
			std::string S;
			char B[65536];
			while (fgets(B, sizeof(B), From))
			{
				S += B;
				if (!S.empty() && S.back() == '\n') return Read(S);
			}
			throw std::runtime_error("the rules stopped");
		}
		pid_t Child = -1;
		FILE* To = nullptr;
		FILE* From = nullptr;
	};

	/** An eye over the board: a plain pinhole. Heading and pitch in degrees (pitch below the horizon is negative). */
	struct Eye
	{
		double X = 10000.0, Y = 4000.0, Z = 420.0, Heading = 0.0, Pitch = -7.0, Fov = 60.0, Aspect = 1.6;

		void Axes(double (&F)[3], double (&R)[3], double (&U)[3]) const
		{
			const double H = Heading * M_PI / 180.0, P = Pitch * M_PI / 180.0;
			F[0] = std::sin(H) * std::cos(P); F[1] = std::cos(H) * std::cos(P); F[2] = std::sin(P);
			R[0] = std::cos(H); R[1] = -std::sin(H); R[2] = 0.0;
			U[0] = -std::sin(H) * std::sin(P); U[1] = -std::cos(H) * std::sin(P); U[2] = std::cos(P);
		}
		bool On(double Bx, double By, double Up, double& Uo, double& Vo, double& Deep) const
		{
			double F[3], R[3], U[3];
			Axes(F, R, U);
			const double D[3] = { Bx - X, By - Y, Up - Z };
			Deep = D[0] * F[0] + D[1] * F[1] + D[2] * F[2];
			if (Deep < 5.0) return false;
			const double T = std::tan(Fov * M_PI / 360.0);
			Uo = 0.5 + 0.5 * (D[0] * R[0] + D[1] * R[1]) / (Deep * T);
			Vo = 0.5 - 0.5 * (D[0] * U[0] + D[1] * U[1] + D[2] * U[2]) / (Deep * T / Aspect);
			return true;
		}
		bool Under(double Us, double Vs, double& Bx, double& By) const
		{
			double F[3], R[3], U[3];
			Axes(F, R, U);
			const double T = std::tan(Fov * M_PI / 360.0), A = (2.0 * Us - 1.0) * T, B = (1.0 - 2.0 * Vs) * T / Aspect;
			const double Dx = F[0] + R[0] * A + U[0] * B, Dy = F[1] + R[1] * A + U[1] * B, Dz = F[2] + U[2] * B;
			if (Dz > -1e-4) return false;
			const double K = Z / -Dz;
			if (K > 80000.0) return false;
			Bx = X + Dx * K;
			By = Y + Dy * K;
			return true;
		}
		/** Behind a place, looking over it along a heading. */
		void Over(double Px, double Py, double Head, double Back, double High, double Down)
		{
			Heading = Head;
			Pitch = -Down;
			Z = High;
			X = Px - std::sin(Head * M_PI / 180.0) * Back;
			Y = Py - std::cos(Head * M_PI / 180.0) * Back;
		}
	};

	/** The scene's part. */
	struct Scene
	{
		SeaAdmiral::Desk D;
		Eye Cam;
		Json Last;
		double Pw = 1440.0, Ph = 900.0, Scale = 0.833, Owed = 0.0, T = 0.0;
		std::vector<SeaAdmiral::Stand> Ships;
		/** The dyes in the shells of a piece's ships (Stand::Dyes), by the piece; none said: none. */
		std::map<int, std::vector<std::string>> Dyes;
		int Orders = 0, Refused = 0;
		std::vector<std::string> Log;
		std::string LastRefused;

		void Window(double W, double H)
		{
			Pw = W;
			Ph = H;
			Scale = DpiOf(W, H);
			Cam.Aspect = W / H;
		}
		double Wide() const { return Pw / Scale; }
		double High() const { return Ph / Scale; }
		double Of(double V) const { return V; }

		void Stands()
		{
			Ships.clear();
			const Json& U = Last["units"];
			for (size_t I = 0; I < U.Count(); ++I)
			{
				const Json& P = U.At(I);
				SeaAdmiral::Stand S;
				S.Piece = P["id"].Int(-1);
				S.X = P["x"].Num();
				S.Y = P["y"].Num();
				S.Face = P["face"].Num() * 180.0 / M_PI;
				const std::string C = P["extra"]["cls"].Str("dd");
				S.Long = C == "bb" || C == "cv" ? 240.0 : C == "ca" ? 180.0 : 110.0;
				// (by night the scene draws no enemy his side has not made out)
				S.bShown = P["state"].Str("") != "gone" && P["state"].Str("") != "withdrawn" && !(P["side"].Str("") != Last["me"].Str("") && P["extra"]["unseen"].Truth());
				if (const auto Hers = Dyes.find(S.Piece); Hers != Dyes.end()) S.Dyes = Hers->second;
				Ships.push_back(S);
			}
		}

		void Open(const Json& Opened)
		{
			D.Begin(Opened);
			Last = Opened["view"];
			T = Last["t"].Num();
			Owed = 0.0;
			Stands();
		}
		void Give(const Json& View)
		{
			Last = View;
			T = View["t"].Num();
			D.Take(View);
			Stands();
		}
		SeaAdmiral::Lens Glass() const
		{
			SeaAdmiral::Lens L;
			L.OnScreen = [this](double X, double Y, double Up, double& U, double& V, double& Deep) { return Cam.On(X, Y, Up, U, V, Deep); };
			L.SeaUnder = [this](double U, double V, double& X, double& Y) { return Cam.Under(U, V, X, Y); };
			return L;
		}
		/** One frame's looking and painting. */
		const SeaAdmiral::Sheet& Look(double Dt)
		{
			D.See(T, Dt, Ships, Glass(), Wide(), High(), Scale);
			double X = 0.0, Y = 0.0;
			if (D.TakeLook(X, Y)) Cam.Over(X, Y, Cam.Heading, 1500.0, Cam.Z, -Cam.Pitch);
			return D.Paint();
		}
		/** One frame with the rules: their view, his orders to them, their answers. */
		const SeaAdmiral::Sheet& Frame(Rules& R, double Dt)
		{
			bool bAsk = false;
			for (const std::string& O : D.TakeOrders())
			{
				const bool bOk = R.Ask("{\"order\":" + O + "}")["ok"].Truth();
				D.Answered(bOk);
				++Orders;
				Log.push_back(O);
				if (!bOk) { ++Refused; LastRefused = O; }
				bAsk = true;
			}
			Owed += D.Pace() * Dt;
			if (Owed >= 0.1 || bAsk)
			{
				const double Go = std::floor(Owed * 10.0) / 10.0;
				Owed -= Go;
				Give(R.Ask("{\"tick\":" + std::to_string(Go) + "}"));
			}
			if (D.Over()) D.Ended(R.Ask("{\"end\":1}"));
			return Look(Dt);
		}
	};
}
