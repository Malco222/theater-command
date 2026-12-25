// An aircraft that goes into the ground, and what comes down of one (AIR-SCENE.md item 191, 25 December 2026; Brian: "Make
// this the new go forward standard on all graphicw"). A heavy bomber's crash was a small bomb's ring of painted spikes, a
// ball of fire for half a second, and then one tall candle's flame with no smoke over it.
//
// It crashes aircraft through the effects kit the air battle's ground is drawn with, with the recipes it lays, once as today
// (the bomb, the ball and the fire AirBattle.cpp asked for) and once with TheaterFx::Battle::AirCrash, and looks at every
// piece drawn:
//   A. a heavy bomber: fire at once, ahead along the way she was going and never far behind; far fewer pieces than today;
//      and a minute later flames on the ground under filmed smoke that stands over a hundred metres high, where today has none;
//   B. a fighter's is smaller, a wing's that falls by itself smaller still, and a small scrap or a belly landing has no flame;
//   C. it goes out when it is told to, its smoke after it, and a second crash of the same number puts the first one's out;
//   D. as many wrecks as AAirBattle::WreckBurns lets burn at once fit well inside the kit's room;
//   E. without its recipe, without filmed smoke, for a kind it does not know or a place that is none: false, and to the byte
//      what is drawn without it; and nothing that is not a number, however she struck.
//
// Usage: air_crash_test <Content/Effects>
//        air_crash_test --source <Source/TheaterCommand>: the scene's side, read from its source.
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

	/** What stands over the ground at one moment. Ahead: metres along the way she was going, from where she struck. */
	struct Seen
	{
		int Drawn = 0, Film = 0, Flames = 0;
		double FireFrom = 1.0e9, FireTo = -1.0e9; // of the middles of what is bright, along her way
		double SmokeTop = 0.0;                    // the top of the filmed smoke, metres up
		double Wide = 0.0;                        // from side to side across her way, of all that is filmed fire, earth and smoke
		bool bNumbers = true;
		uint64_t Told = 1469598103934665603ull;
	};

	void Mix(uint64_t& Hash, const void* Data, size_t Bytes)
	{
		const unsigned char* P = static_cast<const unsigned char*>(Data);
		for (size_t I = 0; I < Bytes; ++I) Hash = (Hash ^ P[I]) * 1099511628211ull;
	}

	struct Hit
	{
		double Span = 31.6;
		Vec Velocity = Vec(70.0, 0.0, -80.0);
		std::string Kind = "plane";
		Vec At = Vec();
		double Until = 0.0; // seconds after she struck; 0: burning on
		int Id = 1;
		std::string Ground = "earth";
	};

	/** The ground kit as the air battle sets it up, seen from 700 m off and 150 m up. */
	class Ground
	{
	public:
		explicit Ground(const JsonRecipe& R, bool bFilm = true)
		{
			Fx.Setup(&R, +[](void*, double, double) { return 0.0; }, nullptr, 7);
			Fx.SetWind(Vec(AirSky::Wind.X, AirSky::Wind.Y, 0.0));
			Fx.SetDrawBeyond(14000.0);
			Fx.SetSky(0.75, 0.78, 0.82);
			Fx.SetFilmWater(true);
			if (bFilm) Fx.SetFilm(true, true);
		}
		bool Strike(const Hit& H)
		{
			return Fx.AirCrash(Now, H.Id, H.At, H.Span, H.Velocity, H.Ground.c_str(), H.Kind.c_str(), H.Until > 0.0 ? Now + H.Until : 0.0);
		}
		/** As AirBattle.cpp drew a whole aircraft's before. */
		void StrikeAsToday(const Hit& H)
		{
			Fx.Shell(Now, H.At, "bomb250", "earth", false);
			Fx.FuelBall(Now, H.At, std::clamp(H.Span * 0.8, 15.0, 25.0), H.Velocity);
			Fx.Burn(Now, H.At, H.Span * 0.6, 90.0);
		}
		Seen After(double Seconds)
		{
			const double Till = Now + Seconds, Dt = 1.0 / 30.0;
			while (Now + Dt < Till)
			{
				Now += Dt;
				Fx.Draw(Now, View());
			}
			Now = Till;
			return Look();
		}
		TheaterFx::Battle Fx;
		double Now = 100.0;

	private:
		TheaterFx::Battle::View View() const
		{
			TheaterFx::Battle::View V;
			V.Eye = Vec(0.0, -700.0, 150.0);
			V.Forward = (Vec(0.0, 0.0, 60.0) - V.Eye).Unit();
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
			const size_t Per = static_cast<size_t>(Fx.PerPuff());
			double Left = 1.0e9, Right = -1.0e9;
			for (size_t E = 0; E < static_cast<size_t>(S.Drawn); ++E)
			{
				const Vec* At = &Fx.Points()[E * Per];
				const uint8_t* Col = &Fx.Colours()[E * Per * 4];
				Mix(S.Told, Col, Per * 4);
				const float Film = Fx.HasFilm() ? Fx.Films()[E * TheaterFx::Battle::FilmTold] : 0.0f;
				if (Fx.HasFilm()) Mix(S.Told, &Fx.Films()[E * TheaterFx::Battle::FilmTold], sizeof(float) * TheaterFx::Battle::FilmTold);
				int Thick = 0, Red = 0;
				double Top = 0.0;
				for (size_t I = 0; I < Per; ++I)
				{
					const double Three[3] = { At[I].X, At[I].Y, At[I].Z };
					Mix(S.Told, Three, sizeof Three);
					S.bNumbers = S.bNumbers && std::isfinite(At[I].X) && std::isfinite(At[I].Y) && std::isfinite(At[I].Z);
					Thick = std::max(Thick, static_cast<int>(Col[I * 4 + 3]));
					Red = std::max(Red, static_cast<int>(Col[I * 4]) - static_cast<int>(Col[I * 4 + 2]));
					Top = std::max(Top, At[I].Z);
					if (Film > 1.5f && Film < 2.5f && Col[I * 4 + 3] >= 40)
					{
						Left = std::min(Left, At[I].Y);
						Right = std::max(Right, At[I].Y);
					}
				}
				S.Flames += Film > 0.5f && Film < 1.5f ? 1 : 0;
				if (Film > 1.5f && Film < 2.5f)
				{
					++S.Film;
					if (Thick >= 40) S.SmokeTop = std::max(S.SmokeTop, Top);
				}
				if (Thick >= 40 && Red >= 90)
				{
					S.FireFrom = std::min(S.FireFrom, At[0].X);
					S.FireTo = std::max(S.FireTo, At[0].X);
				}
			}
			S.Wide = std::max(0.0, Right - Left);
			return S;
		}
	};

	void PartHeavy(const JsonRecipe& Was, const JsonRecipe& Now)
	{
		std::printf("A. a heavy bomber\n");
		Ground Today(Was), New(Now);
		const Hit H;
		Today.StrikeAsToday(H);
		Check(New.Strike(H), "she crashes", "drawn");
		Seen A[4], B[4];
		const double Ages[4] = { 0.5, 1.1, 8.4, 50.0 }; // (0.5, 1.6, 10 and 60 s after)
		int MostWas = 0, MostNow = 0;
		bool bNumbers = true;
		for (int I = 0; I < 4; ++I)
		{
			A[I] = Today.After(Ages[I]);
			B[I] = New.After(Ages[I]);
			MostWas = std::max(MostWas, A[I].Drawn);
			MostNow = std::max(MostNow, B[I].Drawn);
			bNumbers = bNumbers && B[I].bNumbers;
		}
		Check(B[0].FireTo > 4.0 && B[0].FireFrom > -22.0, "fire at once, on along the way she was going", Said("from %.0f to %.0f m", B[0].FireFrom, B[0].FireTo));
		Check(B[0].Film >= 12 && B[1].Film >= 12, "out of the filmed smoke", Said("%d and %d pieces of it", B[0].Film, B[1].Film));
		Check(MostNow <= 150 && 3 * MostNow < MostWas, "for far fewer pieces than today", Said("at most %d, today %d", MostNow, MostWas));
		Check(B[3].Flames >= 3 && B[3].Film >= 20 && B[3].SmokeTop > 100.0, "a minute later she burns under her own column", Said("%d flames, %d of smoke, %.0f m high", B[3].Flames, B[3].Film, B[3].SmokeTop));
		Check(A[3].Film < B[3].Film / 2, "where today's has next to no smoke", Said("%d of smoke", A[3].Film));
		Check(bNumbers, "every point a number", "all ages");
	}

	void PartKinds(const JsonRecipe& Now)
	{
		std::printf("B. the smaller ones\n");
		const auto Of = [&Now](const char* Kind, double Span, const char* On = "earth")
		{
			// (six of them, each with dice of its own from the place it struck: how wide they are on the average)
			std::vector<Seen> S;
			double Wide = 0.0;
			for (int I = 0; I < 6; ++I)
			{
				Ground G(Now);
				Hit H;
				H.Kind = Kind;
				H.Span = Span;
				H.Ground = On;
				H.At = Vec(13.0 * I - 32.0, 0.0, 0.0);
				const bool bDrawn = G.Strike(H);
				S = { G.After(1.5), G.After(18.5) };
				S[0].bNumbers = S[0].bNumbers && S[1].bNumbers && bDrawn;
				Wide += S[0].Wide / 6.0;
			}
			S[0].Wide = Wide;
			return S;
		};
		const std::vector<Seen> Heavy = Of("plane", 31.6), Fighter = Of("plane", 11.3), Wing = Of("piece", 12.0), Scrap = Of("scrap", 4.0), Belly = Of("belly", 31.6), Sea = Of("water", 11.3, "water");
		Check(Heavy[0].Wide > 1.4 * Fighter[0].Wide && Fighter[0].Wide > Wing[0].Wide && Wing[0].Wide > Scrap[0].Wide, "a fighter's is smaller, a wing's smaller still, a scrap's the least",
			Said("%.0f, %.0f, %.0f and %.0f m across", Heavy[0].Wide, Fighter[0].Wide, Wing[0].Wide, Scrap[0].Wide));
		Check(Fighter[1].Flames > 0 && Wing[1].Flames > 0 && Sea[1].Flames > 0, "a fighter burns, and a wing, and one alight in the water", Said("%d, %d and %d flames after 20 s", Fighter[1].Flames, Wing[1].Flames, Sea[1].Flames));
		Check(Scrap[0].Film > 0 && Scrap[0].Flames + Scrap[1].Flames == 0 && Belly[0].Film > 0 && Belly[0].Flames + Belly[1].Flames == 0, "a scrap and a belly landing throw dust and never burn",
			Said("%d and %d of dust", Scrap[0].Film, Belly[0].Film));
		Check(Heavy[0].bNumbers && Fighter[0].bNumbers && Wing[0].bNumbers && Scrap[0].bNumbers && Belly[0].bNumbers && Sea[0].bNumbers, "each kind drawn, every point a number", "six kinds and sizes");
	}

	void PartOut(const JsonRecipe& Now)
	{
		std::printf("C. how it ends\n");
		{
			Ground G(Now);
			Hit H;
			H.Until = 40.0;
			G.Strike(H);
			const Seen Burning = G.After(35.0), Smoking = G.After(15.0), Gone = G.After(200.0);
			Check(Burning.Flames > 0 && Smoking.Flames == 0 && Smoking.Film > 10, "at its time the flames go out and the smoke stands on", Said("%d flames, then %d and %d of smoke", Burning.Flames, Smoking.Flames, Smoking.Film));
			Check(Gone.Drawn == 0, "and nothing of it stays for ever", Said("%d pieces", Gone.Drawn));
		}
		{
			Ground One(Now), Two(Now);
			Hit H, Next;
			Next.At = Vec(400.0, 300.0, 0.0);
			One.Strike(H);
			Two.Strike(H);
			One.After(20.0);
			Two.After(20.0);
			Next.Id = H.Id;
			One.Strike(Next);
			Next.Id = H.Id + 1;
			Two.Strike(Next);
			const Seen A = One.After(15.0), B = Two.After(15.0);
			Check(A.Flames > 0 && A.Flames <= B.Flames * 2 / 3, "a second crash of the same number puts the first one's fire out", Said("%d flames, with two numbers %d", A.Flames, B.Flames));
		}
	}

	void PartRoom(const JsonRecipe& Now)
	{
		std::printf("D. a hard day over the target\n");
		Ground G(Now);
		int Most = 0;
		// (a heavy every 12 s and a fighter or a wing every 9 s for five minutes, by the numbers WreckBurns gives them)
		int Big = 0, Small = 0;
		for (int T = 0; T < 300; T += 3)
		{
			Hit H;
			H.At = Vec(-900.0 + 137.0 * (T % 41) / 3.0, 200.0 + 311.0 * (T % 29) / 3.0, 0.0);
			if (T % 12 == 0)
			{
				H.Id = 151000 + Big++ % 8;
				H.Until = 240.0;
				G.Strike(H);
			}
			if (T % 9 == 0)
			{
				H.Id = 151100 + Small % 6;
				H.Span = 11.3;
				H.Kind = Small++ % 2 ? "piece" : "plane";
				H.At = H.At + Vec(260.0, 90.0, 0.0);
				H.Until = 110.0;
				G.Strike(H);
			}
			Most = std::max(Most, G.After(3.0).Drawn);
		}
		Check(Most > 200 && Most < 1250, "25 bombers and 34 smaller wrecks in five minutes fit in the kit's 3,000 pieces", Said("at most %d", Most));
	}

	void PartOff(const JsonRecipe& Was, const JsonRecipe& Now)
	{
		std::printf("E. where it is not to be drawn, and what is not a crash\n");
		const auto Told = [](const JsonRecipe& R, bool bFilm, const Hit* H, bool& bDrawn)
		{
			Ground G(R, bFilm);
			bDrawn = H && G.Strike(*H);
			G.Fx.Shell(G.Now, Vec(60.0, 20.0, 0.0), "bomb250", "earth", false);
			const Seen A = G.After(0.6), B = G.After(6.0);
			return std::make_pair(A.Told, B.Told);
		};
		const Hit Whole;
		Hit Odd, Nowhere, Far;
		Odd.Kind = "balloon";
		Nowhere.At = Vec(std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0);
		Far.At = Vec(std::numeric_limits<double>::infinity(), 0.0, 0.0);
		bool bA = false, bB = false;
		Check(Told(Was, true, nullptr, bA) == Told(Was, true, &Whole, bB) && !bB, "without its recipe: false, and to the byte as without it", "a bomb beside it");
		Check(Told(Now, false, nullptr, bA) == Told(Now, false, &Whole, bB) && !bB, "without filmed smoke: the same", "a bomb beside it");
		for (const Hit* H : { &Odd, &Nowhere, &Far })
		{
			Check(Told(Now, true, nullptr, bA) == Told(Now, true, H, bB) && !bB, H == &Odd ? "a kind it does not know: the same" : "a place that is none: the same", "a bomb beside it");
		}
		bool bNumbers = true;
		int Most = 0;
		const double Nan = std::numeric_limits<double>::quiet_NaN();
		for (const Vec& V : { Vec(), Vec(0.0, 0.0, -200.0), Vec(Nan, Nan, Nan), Vec(1.0e12, 0.0, 0.0), Vec(-1.0e-9, 0.0, 0.0) })
		{
			for (const double Span : { 0.0, -5.0, Nan, 1.0e9, 11.0 })
			{
				Ground G(Now);
				Hit H;
				H.Velocity = V;
				H.Span = Span;
				G.Strike(H);
				const Seen A = G.After(1.0), B = G.After(5.0);
				bNumbers = bNumbers && A.bNumbers && B.bNumbers;
				Most = std::max(Most, std::max(A.Drawn, B.Drawn));
			}
		}
		Check(bNumbers && Most < 200, "however she struck and whatever her size, every point a number and no more pieces", Said("at most %d", Most));
	}

	int Source(const std::string& Src)
	{
		std::printf("The scene's side, from its source\n");
		std::string Air, Show, Kit;
		if (!ReadText(Src + "/Battle/AirBattle.cpp", Air) || !ReadText(Src + "/Battle/AirShow.cpp", Show) || !ReadText(Src + "/Effects/BattleEffects.cpp", Kit)) { Check(false, "the sources to read", Src); return 1; }
		const auto At = [&Air](const char* What, size_t From = 0) { return Air.find(What, From); };
		const size_t None = std::string::npos, Lay = At("GroundFx->LayOver(TEXT(\"battle-fx-air-crash.json\"))"), Begun = At("GroundFx->Begin(Root"), Switch = At("TEXT(\"TheaterAirOldCrash\")");
		Check(Lay != None && Begun != None && Lay < Begun && Switch != None && Switch < Lay && Lay - Switch < 200, "its recipe is laid on the ground's kit before it begins, and not with -TheaterAirOldCrash", Said("%d", static_cast<int>(Lay)));
		Check(At("S.GroundFireOn == 1 && !FParse::Param(FCommandLine::Get(), TEXT(\"TheaterAirOldCrash\"))") != None, "only where the ground's fires are filmed", "flyGroundFire");
		Check(At("goes up in burning petrol and lies burning under her own smoke (-TheaterAirOldCrash: as before)") != None, "and the log says so", "UE_LOG");
		const size_t Case = At("case AirShow::FxKind::Crash:"), Asked = At("WreckBurns(Kit, Now, E, At, BombGround(E.At.X, E.At.Y))", Case), Old = At("Kit->FuelBall(At, static_cast<float>(Across)", Case);
		Check(Case != None && Asked != None && Old != None && Asked < Old, "a crash asks for it first, and is drawn as before without it", Said("%d before %d", static_cast<int>(Asked), static_cast<int>(Old)));
		Check(At("E.What == \"plane\" && E.Text == \"fire\"") != None && Show.find("End.Text = \"fire\"") != None, "one that goes into the sea burns there only if she was alight", "Text");
		const size_t Body = At("bool AAirBattle::WreckBurns("), Held = At("151000 + S.WrecksBig++ % 8 : 151100 + S.WrecksSmall % 6", Body), Ball = At("NoteFuelBall(At,", Body);
		Check(Body != None && Held != None && Ball != None && Ball - Body < 3500, "at most eight heavies and six smaller ones burn at once, and the eye is told of the ball", Said("%d", static_cast<int>(Held)));
		Check(Kit.find("Core.AirCrash(Time(), Id, ToFx(WorldAt), SpanMetres, ToFx(Velocity)") != None, "the kit passes it on", "BattleEffects.cpp");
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
	// (the ground kit's own, as AAirBattle lays them)
	for (const char* File : { "battle-fx.json", "battle-fx-air-splash.json", "battle-fx-air-struck.json", "battle-fx-air-bombs.json" })
	{
		bRead = Was.Lay(Effects + "/" + File) && Now.Lay(Effects + "/" + File) && bRead;
	}
	bRead = Now.Lay(Effects + "/battle-fx-air-crash.json") && bRead;
	if (!bRead)
	{
		std::printf("FAIL: the recipes in %s\n", Effects.c_str());
		return 1;
	}
	PartHeavy(Was, Now);
	PartKinds(Now);
	PartOut(Now);
	PartRoom(Now);
	PartOff(Was, Now);
	std::printf("%s: an aircraft that crashes (%d failed)\n", Failures ? "FAIL" : "pass", Failures);
	return Failures ? 1 : 0;
}
