// Ships that rock when they are struck, and what comes off them (AIR-SCENE.md item 171, 25 December 2026; Brian: "if a
// boat gets hit shouldnt it rock a bit or a lot?" and "i also think debris should come off"). In the air battles a carrier
// took a torpedo without stirring, and a bomb threw up a few glowing scraps that were gone in two seconds.
//
// It holds:
//   A. how a ship moves (Battle/ShipRock.h): away from a torpedo, back over a slow roll, less each time and still again;
//      a carrier a few degrees, a destroyer more and quicker; her bow up when it is struck; no jump from one frame to the
//      next; many blows together held; the swell's ride small, and none in harbour; the same clock, the same ship;
//   B. what is torn off her (the effects kit's ShipBits): nothing from a recipe without its rows, and nothing else drawn
//      any different for it; sheets, planks and plates that fly for some seconds, come down round her and splash; no piece
//      under the sea or stuck in the air; a whole strike's in a fifth of the kit's room; the same of the filmed blast and
//      its few great pieces (item 173: "The debris doesn't look good"), in a third of the pieces, each showing a picture
//      there is, and all of it as before for a kit that cannot show them;
//   C. the scene's side, read from its source.
//
// Usage: air_ship_rock_test <Content/Effects>
//        air_ship_rock_test --source <Source/TheaterCommand>
// Exit 1 on a failure.

#include "Battle/LandJson.h"
#include "Battle/ShipRock.h"
#include "Effects/TheaterFxCore.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using FxVec = TheaterFx::Vec;
	using ShipRock::Blow;
	using ShipRock::Body;
	using ShipRock::Lean;

	int Failures = 0;

	void Check(bool bOk, const char* What, const std::string& Seen)
	{
		std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What, Seen.empty() ? "" : ": ", Seen.c_str());
		Failures += bOk ? 0 : 1;
	}

	std::string Said(const char* Form, ...)
	{
		char Text[400];
		va_list Given;
		va_start(Given, Form);
		std::vsnprintf(Text, sizeof Text, Form, Given);
		va_end(Given);
		return Text;
	}

	const Body Carrier{ 247.0, 33.0, true, 3 }, Destroyer{ 106.0, 11.0, true, 8 };

	/** One blow, watched for as long as it is remembered: its two first swings, and when. */
	struct Seen
	{
		double First = 0.0, FirstAt = 0.0, Second = 0.0, Trim = 0.0, Heave = 0.0, Step = 0.0, Late = 0.0, Shake = 0.0;
	};

	Seen Watch(const Body& Ship, Blow What, double Side, double Along)
	{
		ShipRock::Rock R;
		R.Take({ 50.0, What, Side, Along, 1.0 });
		Seen S;
		Lean Was;
		const double Half = 0.5 * ShipRock::RollSeconds(Ship);
		for (double T = 50.0; T < 50.0 + ShipRock::Forgotten + 2.0; T += 1.0 / 60.0)
		{
			const Lean Is = R.Lies(Ship, T, 0.0);
			const double Since = T - 50.0;
			if (Since < Half && std::fabs(Is.List) > std::fabs(S.First))
			{
				S.First = Is.List;
				S.FirstAt = Since;
			}
			if (Since > Half + 0.5 && Since < 2.0 * Half && std::fabs(Is.List) > std::fabs(S.Second)) S.Second = Is.List;
			if (Since < 3.0 && std::fabs(Is.Trim) > std::fabs(S.Trim)) S.Trim = Is.Trim;
			if (std::fabs(Is.Heave) > std::fabs(S.Heave)) S.Heave = Is.Heave;
			S.Step = std::max(S.Step, ShipRock::Apart(Ship, Is, Was));
			if (Since > 50.0) S.Late = std::max(S.Late, ShipRock::Apart(Ship, Is, Lean()));
			Was = Is;
		}
		return S;
	}

	void PartRock()
	{
		std::printf("A. how a ship moves\n");
		const Seen Big = Watch(Carrier, Blow::Torpedo, 1.0, -0.3), Small = Watch(Destroyer, Blow::Torpedo, 1.0, -0.3), Port = Watch(Carrier, Blow::Torpedo, -1.0, -0.3);
		Check(Big.First < -2.0 && Big.First > -5.0, "a torpedo heels a carrier a few degrees, away from it", Said("%.1f degrees after %.1f s, then %.1f the other way", Big.First, Big.FirstAt, Big.Second));
		Check(Small.First < -5.0 && Small.First > -12.0 && Small.FirstAt < Big.FirstAt, "a destroyer more, and quicker", Said("%.1f degrees after %.1f s, then %.1f", Small.First, Small.FirstAt, Small.Second));
		Check(Big.Second > 0.4 * std::fabs(Big.First) && Big.Second < std::fabs(Big.First), "she rolls back past upright, less", "");
		Check(Big.FirstAt > 2.0 && Big.FirstAt < 5.0, "slowly, as something of her weight does", "");
		Check(std::fabs(Port.First + Big.First) < 0.7, "struck on her other side, the other way", Said("%.1f", Port.First));
		Check(Big.Trim < 0.0 && Watch(Carrier, Blow::Torpedo, 1.0, 0.3).Trim > 0.0, "struck forward her bow goes up, struck aft it goes down", Said("%.2f degrees", Big.Trim));
		double Step = 0.0, Late = 0.0;
		for (int W = 0; W < static_cast<int>(Blow::Count); ++W)
		{
			for (const Body& Ship : { Carrier, Destroyer })
			{
				const Seen S = Watch(Ship, static_cast<Blow>(W), 1.0, 0.4);
				Step = std::max(Step, S.Step);
				Late = std::max(Late, S.Late);
			}
		}
		Check(Step < 0.45, "no jump, whatever strikes her", Said("%.2f m from one frame to the next at most, at her end", Step));
		Check(Late < 0.25, "all but still again within a minute", Said("%.2f m", Late));
		const Seen Bomb = Watch(Carrier, Blow::Bomb, 1.0, -0.3);
		Check(std::fabs(Bomb.First) < 1.2 && std::fabs(Bomb.First) > 0.2, "a bomb on her deck hardly rolls a carrier", Said("%.1f degrees", Bomb.First));
		// The shake: her bow goes up and down some times in the first two seconds.
		ShipRock::Rock R;
		R.Take({ 0.0, Blow::HeavyBomb, 1.0, 0.0, 1.0 });
		int Turns = 0;
		double Was = 0.0, Going = 0.0, Most = 0.0;
		for (double T = 0.0; T < 2.0; T += 0.01)
		{
			const double Is = R.Lies(Carrier, T, 0.0).Trim;
			if ((Is - Was) * Going < 0.0) ++Turns;
			if (Is != Was) Going = Is - Was;
			Was = Is;
			Most = std::max(Most, std::fabs(Is) * 3.14159 / 180.0 * 0.5 * Carrier.Long);
		}
		Check(Turns >= 3 && Turns <= 8 && Most > 0.08 && Most < 0.6, "but it shakes her from end to end", Said("%d times up and down in two seconds, %.2f m at her bow", Turns, Most));
		// Many at once, and a bomb close by.
		ShipRock::Rock Many;
		for (int K = 0; K < 30; ++K) Many.Take({ 10.0 + 0.02 * K, Blow::Torpedo, 1.0, -0.4, 1.0 });
		double Roll = 0.0, Pitch = 0.0;
		for (double T = 10.0; T < 100.0; T += 0.05)
		{
			const Lean Is = Many.Lies(Destroyer, T, 1.0);
			Roll = std::max(Roll, std::fabs(Is.List));
			Pitch = std::max(Pitch, std::fabs(Is.Trim));
		}
		Check(Roll < ShipRock::MostRoll(Destroyer) + 2.7 && Pitch < 6.0, "thirty torpedoes together do not throw her over", Said("%.1f degrees of roll, %.1f of pitch", Roll, Pitch));
		// The swell, harbour, and the clock.
		double Ride[2] = {}, Bay = 0.0;
		for (double T = 0.0; T < 900.0; T += 0.1)
		{
			Ride[0] = std::max(Ride[0], std::fabs(ShipRock::Ride(Carrier, T).List));
			Ride[1] = std::max(Ride[1], std::fabs(ShipRock::Ride(Destroyer, T).List));
			Bay = std::max(Bay, ShipRock::Apart(Carrier, ShipRock::Ride(Body{ 247.0, 33.0, false, 3 }, T), Lean()));
		}
		Check(Ride[0] > 0.3 && Ride[0] < 1.2 && Ride[1] > 1.0 && Ride[1] < 3.0, "at sea they ride the swell, the small one more", Said("%.1f and %.1f degrees at most", Ride[0], Ride[1]));
		Check(Bay == 0.0, "in harbour they lie still", "");
		const Lean A = Many.Lies(Destroyer, 14.0), B = (Many.Lies(Destroyer, 60.0), Many.Lies(Destroyer, 14.0));
		Check(A.List == B.List && A.Trim == B.Trim && A.Heave == B.Heave && !Many.Moving(9.0) && Many.Moving(11.0), "a clock run back shows the ship that belongs to it", "");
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

	TheaterFx::Battle::View Eye(const FxVec& From, const FxVec& At)
	{
		TheaterFx::Battle::View V;
		V.Eye = From;
		V.Forward = (At - From).Unit(FxVec(0.0, 1.0, 0.0));
		V.Right = V.Forward.Cross(FxVec(0.0, 0.0, 1.0)).Unit(FxVec(1.0, 0.0, 0.0));
		V.Up = V.Right.Cross(V.Forward);
		V.PixelsPerRadian = 1250.0;
		V.HalfAcross = 0.58;
		V.HalfUp = 0.36;
		return V;
	}

	void Begin(TheaterFx::Battle& Fx, const JsonRecipe& R)
	{
		Fx.Setup(&R, +[](void*, double, double) { return 0.0; }, nullptr, 7);
		Fx.SetWind(FxVec(5.0, 2.0, 0.0));
		Fx.SetDrawBeyond(4000.0);
		Fx.SetFilm(true, true);
	}

	void Mix(uint64_t& Hash, const void* What, size_t Bytes)
	{
		const unsigned char* P = static_cast<const unsigned char*>(What);
		for (size_t I = 0; I < Bytes; ++I) Hash = (Hash ^ P[I]) * 1099511628211ull;
	}

	/** Bombs on a deck, drawn: with Bits the ship's debris asked for too, but out of the eye's picture. */
	uint64_t Laid(const JsonRecipe& R, bool bBits, bool bElsewhere, bool bWreck = false)
	{
		TheaterFx::Battle Fx;
		Begin(Fx, R);
		Fx.SetFilmWreck(bWreck);
		uint64_t Hash = 1469598103934665603ull;
		TheaterFx::Battle::Hulk Ship;
		Ship.HalfLong = 124.0;
		Ship.HalfBeam = 16.0;
		if (bElsewhere) Ship.Middle = FxVec(0.0, -9000.0, 0.0);
		for (int F = 0; F < 300; ++F)
		{
			const double T = F / 30.0;
			if (F % 40 == 5)
			{
				const FxVec At(20.0 * (F % 7) - 60.0, 3.0, 20.0);
				Fx.Shell(T, At, "bomb250", "town", true);
				if (bBits) Fx.ShipBits(T, bElsewhere ? At + Ship.Middle : At, "bomb250", Ship);
			}
			const int N = Fx.Draw(T, Eye(FxVec(0.0, -420.0, 90.0), FxVec(0.0, 0.0, 20.0)));
			Mix(Hash, &N, sizeof N);
			Mix(Hash, Fx.Points().data(), static_cast<size_t>(N * Fx.PerPuff()) * sizeof(FxVec));
			Mix(Hash, Fx.Colours().data(), static_cast<size_t>(N * Fx.PerPuff()) * 4);
		}
		return Hash;
	}

	/** The recipe as it is, but for the rows of the filmed debris. */
	class NoFilmRows final : public TheaterFx::Recipe
	{
	public:
		explicit NoFilmRows(const JsonRecipe& In) : R(In) {}
		bool Find(const char* Path, double& Out) const override { return !std::strstr(Path, ".film_m") && R.Find(Path, Out); }

	private:
		const JsonRecipe& R;
	};

	void PartFilmed(const JsonRecipe& Without, const JsonRecipe& With)
	{
		std::printf("B2. the same as a filmed blast\n");
		using Kit = TheaterFx::Battle;
		{
			Kit A, B;
			Begin(A, With);
			Begin(B, Without);
			Check(A.HasWreckRows() && !B.HasWreckRows(), "the recipe asks for it, one without its rows does not", "");
		}
		Check(Laid(Without, true, false, true) == Laid(Without, false, false), "a kit that can show it, from a recipe without the rows: nothing, to the byte", "");
		Check(Laid(With, true, true, true) == Laid(With, false, true), "every other burst is as it was, to the byte", "");
		Check(Laid(With, true, false, true) != Laid(With, true, false, false), "and hers is another", "");
		const NoFilmRows Older(With);
		for (const char* Kind : { "bomb250", "bomb500", "torpedo", "boom", "magazine" })
		{
			const bool bSide = std::string(Kind) == "torpedo", bEnd = std::string(Kind) == "magazine";
			Kit::Hulk Ship;
			Ship.HalfLong = 124.0;
			Ship.HalfBeam = 16.0;
			const FxVec At = bSide ? FxVec(30.0, 17.0, 11.0) : FxVec(30.0, 2.0, 20.5);
			const auto Look = Eye(FxVec(0.0, -650.0, 120.0), FxVec(0.0, 0.0, 40.0));
			int Most = 0, Blasts = 0, Pieces = 0;
			double High = 0.0, Low = 1e9, Last = 0.0, Fallen = 0.0, Was = -1.0;
			bool bThere = true, bOn = true, bLit = true;
			Kit Fx, Flat;
			for (Kit* F : { &Fx, &Flat })
			{
				if (F == &Fx) Begin(*F, With);
				else
				{
					F->Setup(&Older, +[](void*, double, double) { return 0.0; }, nullptr, 7);
					F->SetDrawBeyond(4000.0);
					F->SetFilm(true, true);
				}
				F->SetFilmWater(true);
				F->SetFilmWreck(true);
				F->Draw(0.0, Look);
				F->ShipBits(1.0, At, Kind, Ship, bSide ? FxVec(0.0, 1.0, 0.0) : FxVec());
			}
			const int Per = Fx.PerPuff();
			for (double T = 1.0; T < 26.0; T += 1.0 / 30.0)
			{
				const int N = Fx.Draw(T, Look);
				Most = std::max(Most, N);
				if (N > 0) Last = T - 1.0;
				int Now7 = 0, Now8 = 0;
				for (int I = 0; I < N; ++I)
				{
					const float* Told = Fx.Films().data() + static_cast<size_t>(I) * Kit::FilmTold;
					const int Shows = static_cast<int>(std::lround(Told[0]));
					if (Shows != 7 && Shows != 8) continue;
					(Shows == 7 ? Now7 : Now8)++;
					bThere &= Told[1] >= 0.0f && Told[1] <= static_cast<float>(Shows == 7 ? Kit::DebrisFrames - 1 : Kit::WreckKinds * Kit::WreckPoses);
					bLit &= std::fabs(Told[2]) <= 1.0f && Told[3] >= 0.0f && std::fabs(Told[2]) + Told[3] <= 1.001f;
					FxVec Mid;
					for (int K = 0; K < Per; ++K) Mid = Mid + Fx.Points()[static_cast<size_t>(I * Per + K)] * (1.0 / Per);
					if (Shows == 7 && !bEnd)
					{
						bOn &= Told[1] >= static_cast<float>(Was);
						Was = Told[1];
					}
					if (Shows == 8)
					{
						High = std::max(High, Mid.Z);
						Low = std::min(Low, Mid.Z);
						Fallen = T - 1.0;
					}
				}
				Blasts = std::max(Blasts, Now7);
				Pieces = std::max(Pieces, Now8);
			}
			int Before = 0;
			bool bFlat = true;
			for (double T = 1.0; T < 5.0; T += 1.0 / 15.0)
			{
				const int N = Flat.Draw(T, Look);
				Before = std::max(Before, N);
				for (int I = 0; I < N; ++I) bFlat &= Flat.Films()[static_cast<size_t>(I) * Kit::FilmTold] < 6.5f;
			}
			const std::string Named = Kind;
			Check(Blasts == (bEnd ? 2 : 1) && Pieces >= 2 && Pieces <= (bEnd ? 16 : 7), (Named + ": one filmed blast and a few great pieces").c_str(), Said("%d and %d, %d of the kit's pieces in all, %d as flat ones", Blasts, Pieces, Most, Before));
			Check(3 * Most <= Before + 60 && Most >= 4, (Named + ": in far fewer of the kit's pieces").c_str(), "");
			Check(bThere && bOn && bLit, (Named + ": each shows a picture there is, the blast's from first to last, its light shared out once").c_str(), "");
			Check(High > 20.0 && High < (bEnd ? 230.0 : 90.0) && Low > -8.0 && Fallen > 2.5 && Fallen < (bEnd ? 16.0 : 9.0), (Named + ": the great ones go up over her deck and are soon down in the sea").c_str(), Said("%.0f m high, lowest %.1f m, the last down after %.1f s", High, Low, Fallen));
			Check(Last < 24.0, (Named + ": and nothing is left hanging").c_str(), Said("%.0f s", Last));
			Check(bFlat && Before >= 25, (Named + ": rows without a film are flat pieces as before").c_str(), "");
		}
	}

	void PartBits(const JsonRecipe& Without, const JsonRecipe& With)
	{
		std::printf("B. what is torn off her\n");
		Check(Laid(Without, false, false) == Laid(Without, true, false), "a recipe without its rows throws nothing, to the byte", "");
		Check(Laid(With, false, true) == Laid(With, true, true), "with them every other burst is as it was, to the byte", "");
		for (const char* Kind : { "bomb250", "bomb500", "torpedo", "boom", "magazine" })
		for (const bool bFilmWater : { false, true })
		{
			TheaterFx::Battle Fx;
			Begin(Fx, With);
			Fx.SetFilmWater(bFilmWater); // (its splashes painted, or out of the filmed ones: the row splashfilm)
			TheaterFx::Battle::Hulk Ship;
			Ship.HalfLong = 124.0;
			Ship.HalfBeam = 16.0;
			const bool bSide = std::string(Kind) == "torpedo";
			const FxVec At = bSide ? FxVec(30.0, 17.0, 11.0) : FxVec(30.0, 2.0, 20.5);
			const auto Look = Eye(FxVec(0.0, -650.0, 120.0), FxVec(0.0, 0.0, 40.0));
			Fx.Draw(0.0, Look);
			Fx.ShipBits(1.0, At, Kind, Ship, bSide ? FxVec(0.0, 1.0, 0.0) : FxVec());
			int Most = 0;
			double High = 0.0, Low = 1e9, Out = 0.0, Last = 0.0, Sea = 0.0;
			const int Per = Fx.PerPuff();
			for (double T = 1.0; T < 26.0; T += 1.0 / 30.0)
			{
				const int N = Fx.Draw(T, Look);
				Most = std::max(Most, N);
				if (N > 0) Last = T - 1.0;
				for (int I = 0; I < N; ++I)
				{
					FxVec Mid;
					for (int K = 0; K < Per; ++K) Mid = Mid + Fx.Points()[static_cast<size_t>(I * Per + K)] * (1.0 / Per);
					High = std::max(High, Mid.Z);
					Low = std::min(Low, Mid.Z);
					Out = std::max(Out, std::hypot(Mid.X - At.X, Mid.Y - At.Y));
					if (T > 3.0 && Mid.Z < 1.5) Sea += 1.0;
				}
			}
			const bool bEnd = std::string(Kind) == "magazine";
			const std::string Named = std::string(Kind) + (bFilmWater ? ", filmed water" : "");
			Check(Most >= 25 && Most <= (bEnd ? 640 : 280), (Named + ": a blow's pieces").c_str(), Said("%d at once at most, up to %.0f m high and %.0f m out, the last %.0f s after it", Most, High, Out, Last));
			Check(High > 35.0 && High < (bEnd ? 260.0 : 130.0) && Low > -4.0, (Named + ": up over her mast and down to the sea, no deeper than a sheet of deck goes in on its end").c_str(), Said("lowest %.1f m", Low));
			Check(Last > 5.0 && Last < 24.0, (Named + ": they come down, and nothing is left hanging").c_str(), "");
			Check(Sea > 0.0, (Named + ": and splash").c_str(), "");
		}
		// A whole strike: nine bombs and four torpedoes in six seconds.
		TheaterFx::Battle Fx;
		Begin(Fx, With);
		TheaterFx::Battle::Hulk Ship;
		Ship.HalfLong = 124.0;
		Ship.HalfBeam = 16.0;
		const auto Look = Eye(FxVec(0.0, -650.0, 120.0), FxVec(0.0, 0.0, 40.0));
		int Most = 0, Next = 0;
		for (double T = 0.0; T < 20.0; T += 1.0 / 30.0)
		{
			while (Next < 13 && 0.5 * Next <= T)
			{
				Fx.ShipBits(T, FxVec(18.0 * Next - 110.0, 0.0, 20.0), Next % 3 == 2 ? "torpedo" : "bomb500", Ship, Next % 3 == 2 ? FxVec(0.0, 1.0, 0.0) : FxVec());
				++Next;
			}
			Most = std::max(Most, Fx.Draw(T, Look));
		}
		Check(Most <= 600, "a whole strike's in a fifth of the kit's room", Said("%d pieces of 3,000 at once", Most));
		// Wild numbers draw nothing and stop nothing.
		const double Bad = std::nan("");
		Fx.ShipBits(21.0, FxVec(Bad, 0.0, 0.0), "bomb250", Ship);
		Fx.ShipBits(Bad, FxVec(), "bomb250", Ship);
		Fx.ShipBits(21.0, FxVec(), nullptr, Ship);
		Fx.ShipBits(21.0, FxVec(), "how105", Ship);
		Check(Fx.Draw(60.0, Look) == 0, "no number, no kind: nothing", "");
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream F(Path, std::ios::binary);
		std::stringstream S;
		S << F.rdbuf();
		Out = S.str();
		return !Out.empty();
	}

	size_t Times(const std::string& Text, const std::string& What)
	{
		size_t N = 0;
		for (size_t At = Text.find(What); At != std::string::npos; At = Text.find(What, At + What.size())) ++N;
		return N;
	}

	int Source(const std::string& Root)
	{
		std::printf("C. the scene's side\n");
		std::string Battle, Stage, Looks, Sea, Kit, Content;
		if (!ReadText(Root + "/Effects/BattleEffects.cpp", Kit) || !ReadText(Root + "/../../Tools/build_content.py", Content) || !ReadText(Root + "/Battle/AirBattle.cpp", Battle) || !ReadText(Root + "/Battle/AirStage.cpp", Stage) || !ReadText(Root + "/Battle/ShipLooks.cpp", Looks) || !ReadText(Root + "/Battle/SeaBattle.cpp", Sea))
		{
			std::printf("FAIL: no source at %s\n", Root.c_str());
			return 1;
		}
		Check(Times(Battle, "Stage->SetRocking(bRocks);") == 1 && Times(Battle, "TEXT(\"TheaterAirNoShipRock\")") == 1, "ships rock in the air battles, with a word to stop it", "");
		Check(Times(Battle, "GroundFx->LayOver(TEXT(\"battle-fx-air-shipbits.json\"));") == 1 && Times(Battle, "TEXT(\"TheaterAirNoShipDebris\")") == 1, "and shed debris, with a word to stop it", "");
		Check(Battle.find("battle-fx-air-shipbits.json") < Battle.find("if (GroundFx->Begin("), "its rows are laid before the kit begins", "");
		Check(Times(Battle, "Stage->NearMiss(") == 1, "a bomb close beside her shakes her", "");
		Check(Times(Sea, "SetRocking(") == 1 && Sea.find("Stage->SetRocking(bRock, true);") != std::string::npos && Sea.find("battle-fx-air-shipbits.json") == std::string::npos, "the sea battles rock and shed theirs by their own rows and their own recipe (SEA-STRUCK.md)", "");
		const size_t Moves = Stage.find("void AAirStage::RockShips("), Skips = Stage.find("if (Ship.bUnderWay || Ship.bDocked || Ship.bGone", Moves), Steers = Stage.find("void AAirStage::Steer(");
		Check(Moves != std::string::npos && Skips != std::string::npos && Skips - Moves < 900 && Steers != std::string::npos, "a ship somebody steers is left to whoever steers her", "");
		const size_t Ticks = Stage.find("void AAirStage::Advance("), Rocks = Stage.find("RockShips(Now);", Ticks), Moved = Stage.find("MoveShip(Pair.Value, Now);", Ticks);
		Check(Ticks != std::string::npos && Rocks != std::string::npos && Moved != std::string::npos && Rocks < Moved, "she is rocked before she is laid", "");
		Check(Times(Looks, "Bits(Lie, Effects, ") == 3, "a gun house blown out, a burst of her looks and a torpedo's column throw it", "");
		// (item 173: the sheet and who reads it. 56 pictures eight to a row, and under them, from row 28 of the pieces' own
		// grid, 32 poses to a row)
		using Fx = TheaterFx::Battle;
		Check(Fx::DebrisFrames == 56 && Fx::WreckPoses == 32 && Fx::WreckKinds == 4 && Content.find("float Across = bPiece ? 32.0 : 8.0;") != std::string::npos && Content.find("min(One + 1.0, 55.0)") != std::string::npos && Content.find("float Down = bPiece ? 28.0 : 0.0;") != std::string::npos, "M_SeaFilm's text and the kit agree on the sheet of debris", "");
		Check(Times(Content, "sea_film_sheet(\"T_ShipDebris\", \"ship_debris\", \"make_sheet.sh\")") == 1 && Times(Content, "parameter_name=\"Wreck\"") == 1 && Times(Kit, "K2_GetTextureParameterValue(TEXT(\"Wreck\"))") == 1 && Times(Kit, "Core.SetFilmWreck(bWreck);") == 1, "and it is asked for by its name before a piece shows it", "");
		return Failures ? 1 : 0;
	}
}

int main(int Count, char** Given)
{
	if (Count == 3 && std::string(Given[1]) == "--source") return Source(Given[2]);
	if (Count != 2)
	{
		std::printf("Usage: air_ship_rock_test <Content/Effects> | --source <Source/TheaterCommand>\n");
		return 2;
	}
	PartRock();
	const std::string Root = std::string(Given[1]) + "/";
	JsonRecipe Without, With;
	for (JsonRecipe* R : { &Without, &With })
	{
		if (!R->Lay(Root + "battle-fx.json") || !R->Lay(Root + "battle-fx-air-struck.json"))
		{
			std::printf("FAIL: no recipe at %s\n", Root.c_str());
			return 1;
		}
	}
	if (!With.Lay(Root + "battle-fx-air-shipbits.json"))
	{
		std::printf("FAIL: no battle-fx-air-shipbits.json\n");
		return 1;
	}
	PartBits(Without, With);
	PartFilmed(Without, With);
	std::printf("%d failed\n", Failures);
	return Failures ? 1 : 0;
}
