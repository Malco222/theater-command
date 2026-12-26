// What a round leaves on the aircraft it strikes (AIR-SCENE.md item 192, 25 December 2026; Brian: "Make this the new go forward
// standard on all graphicw"). A 20 mm shell was a painted star of three points for two frames and then a soft black blob shaped
// like a spade; a machine gun's round one white chip.
//
// It strikes an aircraft that flies on at 105 m/s through the effects kit the air battle draws its aircraft with, with the
// recipes it lays, once as before and once with battle-fx-air-strike.json over them, and looks at every piece drawn:
//   A. a 20 mm shell: a light at once, fire and then smoke out of the filmed smoke, left behind where she was struck and never
//      ahead of her; a line of smoke from the hole that ends with it; sheets of her skin; all of it gone in four seconds;
//   B. a bullet's is far smaller and lighter, and has no fire; a ship's 25 and 40 mm shells burst as shells, the larger wider;
//   C. from far off a few pieces, and never more than near by;
//   D. a long hard fight, twenty rounds a second for a minute, stays well inside the kit's room, and nothing is left after it;
//   E. without its recipe or without filmed smoke to the byte as before; and nothing that is not a number, however wild.
//
// Usage: air_strike_test <Content/Effects>
//        air_strike_test --source <Source/TheaterCommand>: the scene's side, read from its source.
// Exit 1 on a failure.

#include "Battle/AirSky.h"
#include "Battle/LandJson.h"
#include "Effects/TheaterFxCore.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using TheaterFx::Vec;
	constexpr double Pi = 3.14159265358979323846;

	int Failures = 0;

	void Check(bool bOk, const std::string& What, const std::string& Found)
	{
		std::printf("  %s: %s (%s)\n", bOk ? "pass" : "FAIL", What.c_str(), Found.c_str());
		Failures += bOk ? 0 : 1;
	}

	template <typename... T>
	std::string Said(const char* Form, T... V)
	{
		char B[400];
		std::snprintf(B, sizeof B, Form, V...);
		return B;
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream S;
		S << In.rdbuf();
		Out = S.str();
		return true;
	}

	/** The kit's recipe out of the game's own files, each laid over the ones before it as FBattleEffects::LayOver does. */
	class JsonRecipe : public TheaterFx::Recipe
	{
	public:
		bool Lay(const std::string& Path)
		{
			std::string Text, Why;
			LandJson::Json J;
			if (!LandJson::ReadFile(Path, Text) || !LandJson::Parse(Text, J, Why)) return false;
			Walk(J, "");
			return true;
		}
		bool Find(const char* Path, double& Out) const override
		{
			const auto I = Numbers.find(Path);
			if (I == Numbers.end()) return false;
			Out = I->second;
			return true;
		}
		bool FindWord(const char* Path, std::string& Out) const override
		{
			const auto I = Words.find(Path);
			if (I == Words.end()) return false;
			Out = I->second;
			return true;
		}

	private:
		void Walk(const LandJson::Json& J, const std::string& Path)
		{
			using Type = LandJson::Json::Type;
			const auto Under = [&Path](const std::string& Key) { return Path.empty() ? Key : Path + "." + Key; };
			if (J.Kind == Type::Object)
			{
				for (size_t I = 0; I < J.Keys.size(); ++I) Walk(J.Values[I], Under(J.Keys[I]));
			}
			else if (J.Kind == Type::Array)
			{
				for (size_t I = 0; I < J.Items.size(); ++I) Walk(J.Items[I], Under(std::to_string(I)));
			}
			else if (J.Kind == Type::Number || J.Kind == Type::Bool) Numbers[Path] = J.Num();
			else if (J.Kind == Type::String) Words[Path] = J.Text;
		}
		std::map<std::string, double> Numbers;
		std::map<std::string, std::string> Words;
	};

	/** What is drawn at one moment. Along: metres along the way she flies, from where the round struck her, as she is now. */
	struct Seen
	{
		int Drawn = 0, Film = 0, Lights = 0;
		double Hot = 0.0;                              // how bright the filmed smoke's brightest is, 0 to 255
		double SmokeFrom = 1.0e9, SmokeTo = -1.0e9;    // along her way, of the filmed smoke's edges
		double Across = 0.0;                           // how far the filmed smoke reaches from her way, metres
		double Pale = 0.0;                             // the mean green of the filmed smoke
		bool bNumbers = true;
		uint64_t Told = 1469598103934665603ull;
	};

	void Mix(uint64_t& Hash, const void* Data, size_t Bytes)
	{
		const unsigned char* P = static_cast<const unsigned char*>(Data);
		for (size_t I = 0; I < Bytes; ++I) Hash = (Hash ^ P[I]) * 1099511628211ull;
	}

	/** The air kit as the air battle sets it up, and an aircraft that flies along +X through it, 3,000 m up. */
	class Sky
	{
	public:
		explicit Sky(const JsonRecipe& R, bool bFilm = true, double OffM = 20.0) : Off(OffM)
		{
			Fx.Setup(&R, +[](void*, double, double) { return 0.0; }, nullptr, 7);
			Fx.SetWind(Vec(AirSky::Wind.X, AirSky::Wind.Y, 0.0));
			Fx.SetDrawBeyond(4000.0);
			Fx.SetSky(0.75, 0.78, 0.82);
			Fx.SetSrgbBytes(true);
			if (bFilm) Fx.SetFilmFires(false, true);
			After(0.02);
		}
		void Strike(const char* Kind, const Vec& Beside = Vec())
		{
			Fx.AirHit(Now, Her() + Beside, Vec(0.0, 0.0, 1.0), Vec(Speed, 0.0, 0.0), Kind);
		}
		Seen After(double Seconds)
		{
			const double Till = Now + Seconds, Dt = 1.0 / 60.0;
			while (Now + Dt < Till)
			{
				Now += Dt;
				Most = std::max(Most, Fx.Draw(Now, View()));
			}
			Now = Till;
			return Look();
		}
		Vec Her() const { return Vec(Speed * (Now - 100.0), 0.0, 3000.0); }

		static constexpr double Speed = 105.0;
		TheaterFx::Battle Fx;
		double Now = 100.0;
		int Most = 0;

	private:
		TheaterFx::Battle::View View() const
		{
			TheaterFx::Battle::View V;
			V.Eye = Her() + Vec(-0.3 * Off, -0.95 * Off, 0.1 * Off);
			V.Forward = (Her() - V.Eye).Unit();
			V.Right = V.Forward.Cross(Vec(0.0, 0.0, 1.0)).Unit();
			V.Up = V.Right.Cross(V.Forward).Unit();
			V.HalfAcross = std::tan(0.5 * 60.0 * Pi / 180.0);
			V.HalfUp = V.HalfAcross * 9.0 / 16.0;
			V.PixelsPerRadian = 960.0 / V.HalfAcross;
			V.Sun = Vec(0.5, -0.55, 0.67).Unit();
			return V;
		}
		Seen Look()
		{
			Seen S;
			S.Drawn = Fx.Draw(Now, View());
			Most = std::max(Most, S.Drawn);
			const size_t Per = static_cast<size_t>(Fx.PerPuff());
			int Points = 0;
			for (size_t E = 0; E < static_cast<size_t>(S.Drawn); ++E)
			{
				const Vec* At = &Fx.Points()[E * Per];
				const uint8_t* Col = &Fx.Colours()[E * Per * 4];
				Mix(S.Told, Col, Per * 4);
				const float Film = Fx.HasFilm() ? Fx.Films()[E * TheaterFx::Battle::FilmTold] : 0.0f;
				if (Fx.HasFilm()) Mix(S.Told, &Fx.Films()[E * TheaterFx::Battle::FilmTold], sizeof(float) * TheaterFx::Battle::FilmTold);
				const bool bFilm = Film > 1.5f && Film < 2.5f;
				bool bLight = false;
				for (size_t I = 0; I < Per; ++I)
				{
					const double Three[3] = { At[I].X, At[I].Y, At[I].Z };
					Mix(S.Told, Three, sizeof Three);
					S.bNumbers = S.bNumbers && std::isfinite(At[I].X) && std::isfinite(At[I].Y) && std::isfinite(At[I].Z);
					bLight = bLight || (Col[I * 4 + 3] >= 100 && Col[I * 4] >= 200);
					if (bFilm && Col[I * 4 + 3] >= 20)
					{
						S.SmokeFrom = std::min(S.SmokeFrom, At[I].X - Her().X);
						S.SmokeTo = std::max(S.SmokeTo, At[I].X - Her().X);
						S.Across = std::max(S.Across, std::hypot(At[I].Y - Her().Y, At[I].Z - Her().Z));
						S.Hot = std::max(S.Hot, static_cast<double>(Col[I * 4]));
						S.Pale += Col[I * 4 + 1];
						++Points;
					}
				}
				S.Film += bFilm ? 1 : 0;
				S.Lights += bLight && !bFilm ? 1 : 0;
			}
			S.Pale /= std::max(1, Points);
			return S;
		}
		double Off = 20.0;
	};

	/** The mean over many rounds of what one leaves, one at a time in a fresh sky. */
	struct Many
	{
		double Drawn = 0.0, Film = 0.0, Hot = 0.0, Across = 0.0, Pale = 0.0;
	};
	Many Mean(const JsonRecipe& R, const char* Kind, double Age, double OffM = 20.0)
	{
		constexpr int Rounds = 24;
		Many M;
		Sky S(R, true, OffM);
		for (int I = 0; I < Rounds; ++I)
		{
			S.Strike(Kind);
			const Seen A = S.After(Age);
			M.Drawn += static_cast<double>(A.Drawn) / Rounds;
			M.Film += static_cast<double>(A.Film) / Rounds;
			M.Hot += A.Hot / Rounds;
			M.Across += A.Across / Rounds;
			M.Pale += A.Pale / Rounds;
			S.After(5.0); // (all of it gone)
		}
		return M;
	}

	void PartShell(const JsonRecipe& Was, const JsonRecipe& Now)
	{
		std::printf("A. a 20 mm shell\n");
		Sky Today(Was, true, 40.0), New(Now, true, 40.0); // (from far enough that what is left behind stays in the picture)
		Today.Strike("cannon20");
		New.Strike("cannon20");
		const Seen T0 = Today.After(0.012), N0 = New.After(0.012);
		Check(N0.Lights >= 1 && N0.Hot >= 150.0, "a light and fire at once", Said("%d lights, the fire %.0f of 255", N0.Lights, N0.Hot));
		const Seen N1 = New.After(0.09);
		Check(N1.Film >= 4 && T0.Film == 0, "out of the filmed smoke", Said("%d pieces of it, before %d", N1.Film, T0.Film));
		const Seen N2 = New.After(0.2);
		Check(N2.Hot < 0.6 * N0.Hot, "that burns out into smoke", Said("%.0f, then %.0f, then %.0f of 255", N0.Hot, N1.Hot, N2.Hot));
		Check(N2.SmokeFrom < -20.0, "and is left behind where she was struck", Said("from %.0f m behind", -N2.SmokeFrom));
		Check(N0.SmokeTo < 1.6 && N1.SmokeTo < 1.6 && N2.SmokeTo < 1.6, "none of it ahead of the hole", Said("%.1f, %.1f, %.1f m", N0.SmokeTo, N1.SmokeTo, N2.SmokeTo));
		int Trailing = 0, Skin = 0;
		double Longest = 0.0;
		for (int I = 0; I < 24; ++I)
		{
			Sky S(Now);
			for (int K = 0; K < I; ++K) S.Strike("cannon20", Vec(-3000.0 - 40.0 * K, 0.0, 0.0)); // (other dice each time: those lie far behind)
			S.Strike("cannon20");
			const Seen A = S.After(0.2);
			Trailing += A.SmokeTo > -8.0 ? 1 : 0;
			Skin += A.Drawn - A.Film >= 2 ? 1 : 0;
			Longest = std::max(Longest, S.After(3.8).Drawn * 1.0);
		}
		Check(Trailing >= 20, "the hole trails smoke as she flies on", Said("%d of 24, a fifth of a second later", Trailing));
		Check(Skin >= 20, "sheets of her skin fly off", Said("%d of 24", Skin));
		Check(Longest == 0.0, "and all of it is gone in four seconds", Said("%.0f pieces left", Longest));
		Check(New.Most <= 60, "a few dozen pieces", Said("at most %d, before %d", New.Most, Today.Most));
	}

	void PartKinds(const JsonRecipe& Was, const JsonRecipe& Now)
	{
		std::printf("B. a bullet, and a ship's shells\n");
		const Many Shell = Mean(Now, "cannon20", 0.05), Bullet = Mean(Now, "hmg", 0.05), Rifle = Mean(Now, "rifle", 0.05), Splinter = Mean(Now, "flak", 0.05);
		Check(Bullet.Across < 0.6 * Shell.Across && Rifle.Across < Bullet.Across, "a bullet's smoke is smaller than a shell's, a rifle's smaller still", Said("%.1f and %.1f m, a shell's %.1f", Bullet.Across, Rifle.Across, Shell.Across));
		const Many ShellNew = Mean(Now, "cannon20", 0.012), BulletNew = Mean(Now, "hmg", 0.012), Aa25New = Mean(Now, "aa25", 0.012);
		Check(BulletNew.Hot < 0.6 * ShellNew.Hot, "and has no fire in it", Said("%.0f of 255, a shell's %.0f", BulletNew.Hot, ShellNew.Hot));
		Check(Bullet.Drawn < 0.5 * Shell.Drawn && Bullet.Film >= 0.8, "far fewer pieces", Said("%.1f, a shell's %.1f", Bullet.Drawn, Shell.Drawn));
		Check(std::fabs(Splinter.Drawn - Bullet.Drawn) < 2.5, "a flak splinter strikes as a bullet does", Said("%.1f pieces", Splinter.Drawn));
		const Many Late = Mean(Now, "cannon20", 0.4), Pale = Mean(Now, "hmg", 0.2);
		Check(Pale.Pale > 1.2 * Late.Pale, "a bullet's smoke is paler than a shell's", Said("%.0f against %.0f", Pale.Pale, Late.Pale));
		const Many Aa25 = Mean(Now, "aa25", 0.05), Aa40 = Mean(Now, "aa40", 0.05), Old25 = Mean(Was, "aa25", 0.05);
		Check(Aa25New.Hot > 0.9 * ShellNew.Hot && Aa40.Across > 1.15 * Shell.Across, "a ship's 25 and 40 mm shells burst as shells, the larger wider", Said("fire %.0f of 255; %.1f and %.1f m", Aa25New.Hot, Aa25.Across, Aa40.Across));
		Check(Old25.Film < 0.5, "where before a 25 mm shell struck as a bullet did", Said("%.1f pieces of smoke", Old25.Film));
	}

	void PartFar(const JsonRecipe& Now)
	{
		std::printf("C. from far off\n");
		const Many Near = Mean(Now, "cannon20", 0.12), Half = Mean(Now, "cannon20", 0.12, 320.0), Far = Mean(Now, "cannon20", 0.12, 700.0);
		Check(Far.Drawn <= 5.0 && Far.Drawn >= 1.0, "from 700 m a few pieces", Said("%.1f", Far.Drawn));
		Check(Near.Drawn > Half.Drawn && Half.Drawn > Far.Drawn, "fewer the farther off", Said("%.1f at 20 m, %.1f at 320, %.1f at 700", Near.Drawn, Half.Drawn, Far.Drawn));
	}

	void PartRoom(const JsonRecipe& Was, const JsonRecipe& Now)
	{
		std::printf("D. a long hard fight\n");
		int Most[2] = { 0, 0 }, Left[2] = { 0, 0 };
		for (int W = 0; W < 2; ++W)
		{
			Sky S(W ? Now : Was, true, 60.0);
			for (int I = 0; I < 1200; ++I)
			{
				S.Strike(I % 3 == 0 ? "cannon20" : "hmg", Vec((I * 7) % 40 - 20.0, (I * 13) % 60 - 30.0, (I * 5) % 20 - 10.0));
				S.After(0.05);
			}
			Most[W] = S.Most;
			Left[W] = S.After(5.0).Drawn;
		}
		Check(Most[1] < 700, "twenty rounds a second for a minute fit well inside the kit's 3,000 pieces", Said("at most %d, before %d", Most[1], Most[0]));
		Check(Left[1] == 0, "and nothing is left after it", Said("%d", Left[1]));
	}

	void PartOff(const JsonRecipe& Was, const JsonRecipe& Now)
	{
		std::printf("E. off, and wild\n");
		for (const char* Kind : { "cannon20", "hmg", "rifle", "aa25", "flak" })
		{
			Sky A(Was, false), B(Now, false), C(Was), D(Now);
			bool bSame = true, bOther = false;
			for (int I = 0; I < 6; ++I)
			{
				for (Sky* S : { &A, &B, &C, &D }) S->Strike(Kind, Vec(-1.0 * I, 0.5 * I, 0.0));
				const Seen Sa = A.After(0.03), Sb = B.After(0.03), Sc = C.After(0.03), Sd = D.After(0.03);
				bSame = bSame && Sa.Told == Sb.Told && Sa.Drawn == Sb.Drawn;
				bOther = bOther || Sc.Told != Sd.Told;
			}
			Check(bSame, std::string(Kind) + " without filmed smoke: to the byte as without its recipe", "six rounds");
			Check(bOther, std::string(Kind) + " with it: another picture", "six rounds");
		}
		const double None = std::numeric_limits<double>::quiet_NaN(), Huge = std::numeric_limits<double>::infinity();
		bool bNumbers = true;
		int Most = 0;
		for (const char* Kind : { "cannon20", "hmg", "aa40", "aa", "a", "", "nothing" })
		{
			for (const Vec& Way : { Vec(), Vec(105.0, 0.0, 0.0), Vec(0.0, 0.0, -400.0), Vec(None, 0.0, 0.0), Vec(1.0e6, 0.0, 0.0) })
			{
				for (const Vec& Skin : { Vec(), Vec(0.0, 0.0, 1.0), Vec(0.0, -5.0, 0.0) })
				{
					Sky S(Now);
					S.Fx.AirHit(S.Now, S.Her(), Skin, Way, Kind);
					S.Fx.AirHit(S.Now, Vec(Huge, 0.0, 0.0), Skin, Way, Kind);
					for (int I = 0; I < 4; ++I)
					{
						bNumbers = bNumbers && S.After(0.05 + 0.2 * I).bNumbers;
					}
					Most = std::max(Most, S.Most);
				}
			}
		}
		Check(bNumbers && Most < 200, "whatever the round, the way and the skin, every point a number", Said("at most %d pieces", Most));
	}

	int Source(const std::string& Src)
	{
		std::printf("The scene's side, from its source\n");
		std::string Air;
		if (!ReadText(Src + "/Battle/AirBattle.cpp", Air)) { Check(false, "the source to read", Src); return 1; }
		const size_t None = std::string::npos, Rows = Air.find("auto LayRows = "), Lay = Air.find("Kit.LayOver(TEXT(\"battle-fx-air-strike.json\"))"), Switch = Air.find("TEXT(\"TheaterAirOldStrikes\")"), Used = Air.find("LayRows(*Effects)");
		Check(Rows != None && Lay != None && Rows < Lay && Lay < Used && Used != None, "its recipe is laid on the air's kit", Said("%d", static_cast<int>(Lay)));
		Check(Switch != None && Switch < Lay && Lay - Switch < 200, "and not with -TheaterAirOldStrikes", Said("%d", static_cast<int>(Switch)));
		Check(Air.find("a shell that strikes an aircraft %s (-TheaterAirOldStrikes:") != None, "and the log says so", "UE_LOG");
		const size_t Case = Air.find("case AirShow::FxKind::Hit:");
		Check(Case != None && Air.find("AirParts::AirHit(Kit, Now, At,", Case) - Case < 900, "every hit of the battle goes to the kit's AirHit", "FxKind::Hit");
		return Failures > 0 ? 1 : 0;
	}
}

int main(int ArgC, char** ArgV)
{
	if (ArgC == 3 && std::string(ArgV[1]) == "--source") return Source(ArgV[2]);
	if (ArgC != 2) return 1;
	const std::string Effects = ArgV[1];
	JsonRecipe Was, Now;
	bool bRead = true;
	// (the air kit's own, as AAirBattle lays them)
	for (const char* File : { "battle-fx.json", "battle-fx-air-flak.json", "battle-fx-air-guns.json", "battle-fx-air-tracers.json", "battle-fx-air-shipflak.json", "battle-fx-air-flakfilm.json", "battle-fx-air-enginesmoke.json" })
	{
		bRead = Was.Lay(Effects + "/" + File) && Now.Lay(Effects + "/" + File) && bRead;
	}
	bRead = Now.Lay(Effects + "/battle-fx-air-strike.json") && bRead;
	if (!bRead)
	{
		std::printf("FAIL: the recipes in %s\n", Effects.c_str());
		return 1;
	}
	PartShell(Was, Now);
	PartKinds(Was, Now);
	PartFar(Now);
	PartRoom(Was, Now);
	PartOff(Was, Now);
	std::printf("%s: what a round leaves on the aircraft it strikes (%d failed)\n", Failures ? "FAIL" : "pass", Failures);
	return Failures ? 1 : 0;
}
