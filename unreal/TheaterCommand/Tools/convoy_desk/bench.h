#pragma once

// The convoy night's order desk on a bench (Tools/convoy_desk): the scene's part played in plain C++. A night from the
// game's own bridge (live.ts, through two pipes), an eye over the sea, and the frame's order as the scene keeps it: the
// rules' view, See, Paint, his orders to the rules and their answers back, the clock's speed. (The pipes, the eye and the
// page's checks are the admiral's desk's own, Tools/sea_admiral/bench.h and sheet_check.h, copied so that neither tool
// leans on the other.)

#include "Battle/ConvoyDesk.h"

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
#include <tuple>
#include <vector>

namespace Bench
{
	using Json = AirFeed::Json;
	using SeaAdmiral::Item;
	using SeaAdmiral::Shape;
	using SeaAdmiral::Sheet;

	inline Json Read(const std::string& Text)
	{
		Json J;
		std::string Why;
		if (!AirFeed::Parse(Text, J, Why)) throw std::runtime_error("no JSON: " + Why + ": " + Text.substr(0, 200));
		return J;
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

	/** The rules, answering a line for a line (live.ts). */
	class Rules
	{
	public:
		Rules(const std::string& Script, int Which, int Seed, bool bPack)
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
				execlp("node", "node", Script.c_str(), "serve", W.c_str(), S.c_str(), bPack ? "att" : "def", static_cast<char*>(nullptr));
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
				if (S.empty() || S.back() != '\n') continue;
				Json J = Read(S);
				if (J["threw"].IsString()) throw std::runtime_error("the rules threw " + J["threw"].Str("") + " at " + J["at"].Str(""));
				return J;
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
		double X = 15000.0, Y = 4000.0, Z = 2600.0, Heading = 0.0, Pitch = -17.0, Fov = 60.0, Aspect = 1.6;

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
		ConvoyDesk::Desk D;
		Eye Cam;
		Json Last;
		double Pw = 1440.0, Ph = 900.0, Scale = 0.833, T = 0.0, Back = 9000.0;
		/** The eye keeps behind the convoy as it steams (the view's convoy.at), unless the test holds it. */
		bool bFollow = true, bLens = true;
		/** RefusedPlain: of those refused, the ones that named no ship, boat or place (what a button offers as it stands). */
		int Orders = 0, Refused = 0, RefusedPlain = 0, Ticks = 0;
		/** How wide words are: a plain count of letters, until a tool gives the picture's own (draw.cpp). */
		SeaAdmiral::Measure How = [](const std::string& S, int Points, bool bBold)
		{
			size_t N = 0;
			for (const char C : S) N += (static_cast<unsigned char>(C) & 0xC0) != 0x80;
			return static_cast<double>(N) * Points * 4.0 / 3.0 * (bBold ? 0.6 : 0.55);
		};
		std::vector<std::string> Log;
		std::string LastRefused, LastWhy;

		void Window(double W, double H)
		{
			Pw = W;
			Ph = H;
			Scale = DpiOf(W, H);
			Cam.Aspect = W / H;
		}
		double Wide() const { return Pw / Scale; }
		double High() const { return Ph / Scale; }

		void Follow()
		{
			const Json& At = Last["convoy"]["at"];
			if (bFollow && At.IsObject()) Cam.Over(At["x"].Num(15000.0), At["y"].Num(15000.0), 0.0, Back, Cam.Z, -Cam.Pitch);
		}
		void Open(const Json& Opened)
		{
			D.Begin(Opened);
			Last = Opened["view"];
			T = Last["t"].Num();
			Follow();
		}
		void Give(const Json& View)
		{
			Last = View;
			T = View["t"].Num();
			D.Take(View);
			// (what the rules say of an order they did not take)
			for (size_t K = 0; K < View["events"].Count(); ++K)
				if (View["events"].At(K)["what"].Str("") == "sea:order" && View["events"].At(K)["extra"]["ok"].Kind == Json::Type::Bool && !View["events"].At(K)["extra"]["ok"].Flag) LastWhy = View["events"].At(K)["text"].Str("");
			Follow();
		}
		ConvoyDesk::Lens Glass() const
		{
			ConvoyDesk::Lens L;
			if (!bLens) return L;
			L.OnScreen = [this](double X, double Y, double Up, double& U, double& V, double& Deep) { return Cam.On(X, Y, Up, U, V, Deep); };
			L.SeaUnder = [this](double U, double V, double& X, double& Y) { return Cam.Under(U, V, X, Y); };
			return L;
		}
		/** One frame's looking and painting. */
		const Sheet& Look(double Dt)
		{
			D.See(Dt, Glass(), Wide(), High(), Scale);
			if (D.NeedsMeasure()) D.SetMeasure(How);
			double X = 0.0, Y = 0.0;
			if (D.TakeLook(X, Y)) { bFollow = false; Cam.Over(X, Y, Cam.Heading, 2500.0, 900.0, 18.0); }
			D.TakeSounds();
			return D.Paint();
		}
		/** One frame with the rules: his orders to them and their answers, the clock's speed, their view. */
		const Sheet& Frame(Rules& R, double Dt)
		{
			for (const std::string& O : D.TakeOrders())
			{
				const bool bOk = R.Ask("{\"order\":" + O + "}")["ok"].Truth();
				D.Answered(bOk);
				++Orders;
				Log.push_back(O);
				if (!bOk) { ++Refused; LastRefused = O; RefusedPlain += O.find("\"target\":") == std::string::npos && O.find("\"x\":") == std::string::npos; }
			}
			double To = 0.0;
			if (D.TakeSpeed(To)) R.Ask("{\"speed\":" + std::to_string(To) + "}");
			if (!D.Closing())
			{
				Give(R.Ask("{\"tick\":" + std::to_string(Dt) + "}"));
				++Ticks;
			}
			if (D.Over()) D.Ended(R.Ask("{\"end\":1}"));
			return Look(Dt);
		}
	};

	// ---- What every page of the desk must keep to (sheet_check.h's rules) ----------------------------------------------

	struct Room
	{
		double L = 0.0, T = 0.0, R = 0.0, B = 0.0;
		bool Meets(const Room& O, double By) const { return std::min(R, O.R) - std::max(L, O.L) > By && std::min(B, O.B) - std::max(T, O.T) > By; }
		double Shares(const Room& O) const { return std::max(0.0, std::min(R, O.R) - std::max(L, O.L)) * std::max(0.0, std::min(B, O.B) - std::max(T, O.T)); }
		double Area() const { return std::max(0.0, R - L) * std::max(0.0, B - T); }
		bool Holds(const Room& O) const { return L <= O.L + 0.5 && T <= O.T + 0.5 && R >= O.R - 0.5 && B >= O.B - 0.5; }
	};

	/** What an item covers; a line of words only its letters, not its line's empty head and foot. */
	inline Room RoomOf(const Sheet& P, const Item& I)
	{
		if (I.What == Shape::Line || I.What == Shape::Triangle)
		{
			Room A{ 1e9, 1e9, -1e9, -1e9 };
			for (int K = 0; K < I.Count; ++K)
			{
				const auto& Q = P.Points[static_cast<size_t>(I.First + K)];
				A.L = std::min(A.L, static_cast<double>(Q.X));
				A.R = std::max(A.R, static_cast<double>(Q.X));
				A.T = std::min(A.T, static_cast<double>(Q.Y));
				A.B = std::max(A.B, static_cast<double>(Q.Y));
			}
			const double H = I.Thick * 0.5;
			return { A.L - H, A.T - H, A.R + H, A.B + H };
		}
		if (I.What == Shape::Words)
		{
			const double Em = I.Size * 4.0 / 3.0;
			return { I.X, I.Y + Em * 0.2, I.X + I.W, I.Y + Em * 1.0 };
		}
		return { I.X, I.Y, I.X + I.W, I.Y + I.H };
	}

	/** The first fault of a page, or nothing: nothing to be read or clicked off the picture, no words on other words. */
	inline std::string Fault(const Sheet& P)
	{
		char Said[600];
		const auto Called = [&P](const Item& I) { return I.What == Shape::Words ? "\"" + P.WordOf(I) + "\"" : "shape " + std::to_string(static_cast<int>(I.What)); };
		int Layer = 0;
		std::vector<Room> At(P.Items.size());
		for (size_t K = 0; K < P.Items.size(); ++K)
		{
			const Item& I = P.Items[K];
			if (I.Layer < Layer || I.Layer > 40) return "layers out of order";
			Layer = I.Layer;
			if ((I.What == Shape::Line || I.What == Shape::Triangle) && (I.First < 0 || I.Count < 2 || static_cast<size_t>(I.First + I.Count) > P.Points.size())) return "points out of the list";
			const Room R = At[K] = RoomOf(P, I);
			if (!std::isfinite(R.L + R.T + R.R + R.B) || !std::isfinite(I.Radius + I.Thick + I.Fill.A + I.Edge.A)) return "not a number in " + Called(I);
			if (std::abs(R.L) > 60000.0 || std::abs(R.R) > 60000.0 || std::abs(R.T) > 60000.0 || std::abs(R.B) > 60000.0) return "far off the picture: " + Called(I);
			if (I.What == Shape::Words)
			{
				if (I.Word < 0 || P.WordOf(I).empty()) return "empty words";
				if (I.Size < 6) return "words too small: " + Called(I);
				if (I.Fill.A > 0.05f && (R.L < -0.5 || R.T < -0.5 || R.R > P.Wide + 0.5 || R.B > P.High + 0.5))
				{
					std::snprintf(Said, sizeof Said, "words off the picture: %s at %.0f %.0f to %.0f %.0f of %.0f x %.0f", Called(I).c_str(), R.L, R.T, R.R, R.B, P.Wide, P.High);
					return Said;
				}
			}
		}
		for (const auto& S : P.Spots)
			if (S.X < -0.5 || S.Y < -0.5 || S.X + S.W > P.Wide + 0.5 || S.Y + S.H > P.High + 0.5 || S.W < 8.0 || S.H < 8.0)
			{
				std::snprintf(Said, sizeof Said, "a button off the picture or too small: %s at %.0f %.0f, %.0f x %.0f of %.0f x %.0f", P.Book->Text(S.Name).c_str(), S.X, S.Y, S.W, S.H, P.Wide, P.High);
				return Said;
			}
		// Words on words: only where a plate between the two hides the lower.
		std::vector<size_t> Lines;
		for (size_t K = 0; K < P.Items.size(); ++K)
			if (P.Items[K].What == Shape::Words && P.Items[K].Fill.A > 0.12f) Lines.push_back(K);
		for (size_t A = 0; A < Lines.size(); ++A)
			for (size_t B = A + 1; B < Lines.size(); ++B)
			{
				const size_t I = Lines[A], J = Lines[B];
				// (bare words have their own shadow under them)
				if (!At[I].Meets(At[J], 1.5) || P.Items[I].Word == P.Items[J].Word) continue;
				bool bHid = false;
				for (size_t K = I + 1; K < J && !bHid; ++K)
					bHid = (P.Items[K].What == Shape::Box || P.Items[K].What == Shape::Round) && P.Items[K].Fill.A >= 0.5f * P.Items[J].Fill.A && At[K].Holds(At[J]);
				if (!bHid) return "words on words: " + Called(P.Items[I]) + " under " + Called(P.Items[J]);
			}
		return std::string();
	}

	/** Slate's own order: in one layer it lays all of a kind together, where the first of that kind stood, so a thing over
	 * another of its own layer must be of a kind that came no earlier. bFine: rounded boxes of another size, words of another
	 * size and lines of another thickness are kinds of their own, as where the engine cannot lay them together. */
	inline std::string SlateFault(const Sheet& P, bool bFine)
	{
		using Kind = std::tuple<int, int, int, int, int>;
		std::vector<Room> At(P.Items.size());
		for (size_t K = 0; K < P.Items.size(); ++K) At[K] = RoomOf(P, P.Items[K]);
		const auto KindOf = [bFine](const Item& I) -> Kind
		{
			const int W = I.What == Shape::Triangle ? static_cast<int>(Shape::Line) : static_cast<int>(I.What);
			if (I.What == Shape::Flag) return { W, I.Picture, 0, 0, 0 };
			if (!bFine) return { W, 0, 0, 0, 0 };
			if (I.What == Shape::Round) return { W, static_cast<int>(std::lround(I.W * 8)), static_cast<int>(std::lround(I.H * 8)), static_cast<int>(std::lround(I.Radius * 8)), static_cast<int>(std::lround(I.Thick * 8)) };
			if (I.What == Shape::Words) return { W, I.Size, I.bBold, 0, 0 };
			if (I.What == Shape::Line || I.What == Shape::Triangle) return { W, I.What == Shape::Line ? static_cast<int>(std::lround(I.Thick * 8)) : -1, 0, 0, 0 };
			return { W, 0, 0, 0, 0 };
		};
		for (size_t From = 0; From < P.Items.size();)
		{
			size_t To = From;
			std::map<Kind, int> First;
			std::vector<int> Rank;
			for (; To < P.Items.size() && P.Items[To].Layer == P.Items[From].Layer; ++To) Rank.push_back(First.emplace(KindOf(P.Items[To]), static_cast<int>(First.size())).first->second);
			// (the one laid last by Slate, I, hides a good part of J, which should lie over it. A line hides little, a frame nothing.)
			for (size_t I = From; I < To; ++I)
			{
				const Item& A = P.Items[I];
				if (A.Fill.A < 0.3f || A.What == Shape::Line) continue;
				for (size_t J = I + 1; J < To; ++J)
				{
					const Item& B = P.Items[J];
					if (Rank[I - From] <= Rank[J - From] || B.Fill.A + B.Edge.A < 0.05f || At[I].Shares(At[J]) < (B.What == Shape::Words ? 0.05 : 0.25) * At[J].Area()) continue;
					char Said[400];
					std::snprintf(Said, sizeof Said, "Slate would lay kind %d \"%s\" over kind %d \"%s\" in layer %d (%.0f %.0f)", static_cast<int>(A.What), P.WordOf(A).c_str(), static_cast<int>(B.What), P.WordOf(B).c_str(),
						static_cast<int>(A.Layer), At[J].L, At[J].T);
					return Said;
				}
			}
			From = To;
		}
		return std::string();
	}
}
