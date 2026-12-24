// What a struck ship shows in an air battle (AIR-SCENE.md items 160 to 162), no engine: the game's own effects kit and its
// recipe with the air battle's overlays, a frame every thirtieth of a second:
//
//   - her water (160): every row the air battle names for a torpedo, a bomb, a shell or an aircraft in the sea stands in its
//     recipe, is one filmed column with the film of water on, is seen past the kit's own reach, and is gone in the end;
//   - her fire (161): it breaks out where she was struck, no flame and no smoke stands anywhere it has not come to, it is at
//     both ends of the burning deck when the row's run_s says, and there it burns lower than amidships; nothing of it is as wide
//     from one frame to the next as all at once; what goes up on her in those seconds does so behind its edge; and the
//     scene's numbers (Effects/ShipFireRun.h) are the recipe's;
//   - a bomb on her deck and burning petrol (162): fire first and smoke after, so wide and so high, and a handful of pieces;
//   - without the overlays, the film or a place to break out at, every frame is as it was, to the byte;
//   - and that the scene lays and calls all this (--source).
//
//     air_struck_test <the project's folder>
#include "../fx_lamps/fx_lamps_recipe.h"

#include "Battle/SeaSplashRows.h"
#include "Effects/ShipFireRun.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using TheaterFx::Battle;
	using TheaterFx::Vec;

	int Failed = 0;
	void Check(bool bOk, const std::string& What, const std::string& Measured = std::string())
	{
		std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What.c_str(), Measured.empty() ? "" : ": ", Measured.c_str());
		Failed += bOk ? 0 : 1;
	}
	std::string Say(const char* Form, double A, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Text[256];
		std::snprintf(Text, sizeof(Text), Form, A, B, C, D);
		return Text;
	}
	std::string ReadAll(const std::string& Path)
	{
		std::ifstream File(Path, std::ios::binary);
		std::stringstream Text;
		Text << File.rdbuf();
		return Text.str();
	}
	bool Lay(const std::string& Path, FxLamps::JsonRecipe& Out)
	{
		LandJson::Json Parsed;
		std::string Error;
		if (!LandJson::Parse(ReadAll(Path), Parsed, Error))
		{
			std::printf("%s: %s\n", Path.c_str(), Error.c_str());
			return false;
		}
		Out.Walk(Parsed, "");
		return true;
	}

	double Flat(void*, double, double) { return 0.0; }

	Battle::View Looking(const Vec& Eye, const Vec& At)
	{
		Battle::View V;
		V.Eye = Eye;
		V.Forward = (At - Eye).Unit(Vec(1.0, 0.0, 0.0));
		V.Right = Vec(-V.Forward.Y, V.Forward.X, 0.0).Unit(Vec(0.0, 1.0, 0.0));
		V.Up = V.Forward.Cross(V.Right);
		if (V.Up.Z < 0.0)
		{
			V.Up = V.Up * -1.0;
		}
		V.PixelsPerRadian = 1700.0;
		V.Sun = Vec(-0.3, 0.7, 0.65).Unit(Vec(0.0, 0.0, 1.0));
		return V;
	}

	void Begin(Battle& Kit, const FxLamps::JsonRecipe& Recipe, bool bFilm, bool bWater, int Seed = 23)
	{
		Kit.Setup(&Recipe, &Flat, nullptr, Seed);
		Kit.SetSrgbBytes(true);
		Kit.SetWind(Vec(-2.0, 1.0, 0.0));
		Kit.SetFilm(bFilm, bFilm);
		Kit.SetFilmWater(bWater);
	}

	/** One laid piece: what it is (0 painted, 1 a filmed flame, 2 filmed smoke, 5 a column of water), its middle, its half
	 * width and half height as they are seen, and its own colour and cover. */
	struct Piece
	{
		int Film = 0;
		Vec At;
		double Half = 0.0, Tall = 0.0, Red = 0.0, Green = 0.0, Blue = 0.0, Alpha = 0.0;
	};
	std::vector<Piece> Pieces(Battle& Kit, double Now, const Battle::View& Eye)
	{
		std::vector<Piece> Out;
		const int Laid = Kit.Draw(Now, Eye), Each = Kit.PerPuff(), Ring = Kit.Ring();
		const std::vector<Vec>& P = Kit.Points();
		const std::vector<uint8_t>& C = Kit.Colours();
		const std::vector<float>& F = Kit.Films();
		for (int K = 0; K < Laid; ++K)
		{
			const size_t First = static_cast<size_t>(K) * static_cast<size_t>(Each), Tell = static_cast<size_t>(K) * static_cast<size_t>(Battle::FilmTold);
			Piece Is;
			for (size_t I = First; I < First + static_cast<size_t>(Each); ++I)
			{
				if (C[I * 4 + 3] / 255.0 > Is.Alpha)
				{
					Is.Alpha = C[I * 4 + 3] / 255.0;
					Is.Red = C[I * 4];
					Is.Green = C[I * 4 + 1];
					Is.Blue = C[I * 4 + 2];
				}
			}
			if (Is.Alpha <= 0.02)
			{
				continue;
			}
			Is.Film = F.size() > Tell ? static_cast<int>(std::lround(F[Tell])) : 0;
			double Left = 1.0e9, Right = -1.0e9, Low = 1.0e9, High = -1.0e9;
			for (int I = 0; I < Ring; ++I)
			{
				const Vec& A = P[First + static_cast<size_t>(Each - Ring + I)];
				Is.At = Is.At + A * (1.0 / Ring);
				Left = std::min(Left, A.Dot(Eye.Right));
				Right = std::max(Right, A.Dot(Eye.Right));
				Low = std::min(Low, A.Dot(Eye.Up));
				High = std::max(High, A.Dot(Eye.Up));
			}
			Is.Half = 0.5 * (Right - Left);
			Is.Tall = 0.5 * (High - Low);
			Out.push_back(Is);
		}
		return Out;
	}

	uint64_t SumOf(const Battle& Kit)
	{
		uint64_t Sum = 1469598103934665603ull;
		auto Fold = [&Sum](const void* From, size_t Bytes)
		{
			const unsigned char* At = static_cast<const unsigned char*>(From);
			for (size_t I = 0; I < Bytes; ++I) { Sum = (Sum ^ At[I]) * 1099511628211ull; }
		};
		for (const Vec& V : Kit.Points()) { const double At[3] = { V.X, V.Y, V.Z }; Fold(At, sizeof(At)); }
		Fold(Kit.Colours().data(), Kit.Colours().size());
		return Sum;
	}

	/** Every frame of a scene as one number: Do sets it off at its first frame. */
	uint64_t Film(const FxLamps::JsonRecipe& Recipe, bool bFilm, double Seconds, const Battle::View& Eye, const std::function<void(Battle&)>& Do)
	{
		Battle Kit;
		Begin(Kit, Recipe, bFilm, false);
		Kit.Draw(0.0, Eye);
		Do(Kit);
		uint64_t Sum = 0;
		for (int F = 0; F < static_cast<int>(Seconds * 30.0); ++F)
		{
			Kit.Draw(F / 30.0, Eye);
			Sum = Sum * 31ull + SumOf(Kit);
		}
		return Sum;
	}

	// ---- 160: her water ----
	void Water(const FxLamps::JsonRecipe& Air, const FxLamps::JsonRecipe& Old)
	{
		std::printf("a torpedo, a bomb, a shell and an aircraft in the sea (item 160)\n");
		std::set<std::string> Names = { SeaSplashRows::InTheAir("bomb", 250.0), SeaSplashRows::InTheAir("bomb", 500.0), SeaSplashRows::InTheAir("wall", 0.0),
			SeaSplashRows::InTheAir("plane", 11.0), SeaSplashRows::InTheAir("plane", 31.0) };
		for (const auto& Row : SeaSplashRows::Columns(true, true)) { Names.insert(Row.second); }
		Check(!Names.count("") && Names.size() >= 6, "each has a row of its size", Say("%.0f rows", static_cast<double>(Names.size())));
		Check(SeaSplashRows::InTheAir("ditch", 15.0).empty() && SeaSplashRows::InTheAir("piece", 2.0).empty(), "an aircraft put down on the water and a scrap of one keep their few metres of spray");
		int Bad = 0, Unseen = 0, Left = 0, Most = 0;
		for (const std::string& Name : Names)
		{
			if (Air.Get("sizes." + Name + ".scale", 0.0) <= 0.0 || Air.Get("sizes." + Name + ".spout.hang_s.0", 0.0) <= 0.0) { std::printf("    no row: %s\n", Name.c_str()); ++Bad; continue; }
			for (const double Away : { 500.0, 5500.0 })
			{
				Battle Kit;
				Begin(Kit, Air, true, true);
				const Battle::View Eye = Looking(Vec(-Away, 0.0, 0.2 * Away), Vec(0.0, 0.0, 15.0));
				Kit.Draw(0.0, Eye);
				Kit.Shell(0.02, Vec(), Name.c_str(), "water", false);
				int Columns = 0, All = 0;
				for (const Piece& Is : Pieces(Kit, 1.6, Eye)) { Columns += Is.Film == 5 ? 1 : 0; ++All; }
				Bad += Away < 1000.0 && Columns != 1 ? 1 : 0;
				Unseen += Away > 1000.0 && Columns != 1 ? 1 : 0;
				Most = std::max(Most, All);
				for (double T = 1.7; T < 60.0; T += 0.5) { Kit.Draw(T, Eye); }
				for (const Piece& Is : Pieces(Kit, 60.0, Eye)) { Left += Is.Film == 5 ? 1 : 0; }
			}
		}
		Check(Bad == 0, "each is one filmed column");
		Check(Unseen == 0, "and is seen from 5.5 km, past the kit's own reach");
		Check(Left == 0, "and is gone a minute later");
		Check(Most <= 60, "a handful of pieces each", Say("%.0f at most", Most));
		Battle Kit;
		Begin(Kit, Old, true, true);
		const Battle::View Eye = Looking(Vec(-5500.0, 0.0, 1100.0), Vec(0.0, 0.0, 15.0));
		Kit.SetDrawBeyond(4000.0);
		Kit.Draw(0.0, Eye);
		Kit.Shell(0.02, Vec(), "sea_torpedo", "water", false);
		int Columns = 0;
		for (const Piece& Is : Pieces(Kit, 1.6, Eye)) { Columns += Is.Film == 5 ? 1 : 0; }
		Check(Columns == 0, "(without battle-fx-air-splash.json it is not seen from there)");
	}

	// ---- 161: her fire ----
	constexpr double Long = 260.0, Beam = 31.0, Deck = 20.0;
	const Vec Ahead(1.0, 0.0, 0.0);
	void Light(Battle& Kit, double From, int Id = 7) { Kit.ShipFire(0.0, Id, Vec(0.0, 0.0, Deck), 0.6 * Long, "wall", Ahead * (0.5 * Long), 0.42 * Beam, 0.0, 0.0, From); }

	void Fire(const FxLamps::JsonRecipe& Air)
	{
		std::printf("her fire (item 161)\n");
		const double A = Air.Get("oil_fires.wall.line.0", 0.0), B = Air.Get("oil_fires.wall.line.1", 0.0), Run = Air.Get("oil_fires.wall.run_s", 0.0), Ragged = Air.Get("oil_fires.wall.run_ragged_s", 0.0);
		Check(A == ShipFireRun::Stern && B == ShipFireRun::Bow && Run == ShipFireRun::Seconds, "the scene's numbers are the recipe's (Effects/ShipFireRun.h)", Say("line %.2f to %.2f, %.1f s", A, B, Run));
		const Battle::View Eye = Looking(Vec(0.0, 420.0, 70.0), Vec(0.0, 0.0, 30.0));
		int Ahead_ = 0;
		double Short = 0.0, WorstFlame = 0.0, WorstSmoke = 0.0, Ends = 0.0, Amid = 0.0, Jump = 0.0, Whole = 0.0;
		for (const double From : { -0.85, -0.55, -0.2, 0.1, 0.4 })
		{
			Battle Kit;
			Begin(Kit, Air, true, false);
			Kit.Draw(0.0, Eye);
			Light(Kit, From);
			const double Seat = std::clamp(ShipFireRun::OnDeck(From), -0.95, 0.95);
			double Was = 0.0, Reach[2] = { 0.0, 0.0 };
			double High[2] = { 0.0, 0.0 };
			int Many[2] = { 0, 0 };
			for (int F = 1; F <= 30 * 16; ++F)
			{
				const double Now = F / 30.0, Come = ShipFireRun::Come(Seat, Run, Now) * 0.5 * (B - A) * 0.5 * Long, From0 = ShipFireRun::OnShip(Seat) * 0.5 * Long;
				double Much = 0.0;
				for (const Piece& Is : Pieces(Kit, Now, Eye))
				{
					if (Is.Film == 1)
					{
						// (a flame stands on its seat: how far past the fire's edge its middle is. Half a seat's own width is not a fault)
						const double Past = std::fabs(Is.At.X - From0) - Come - 9.0;
						WorstFlame = std::max(WorstFlame, Past);
						Ahead_ += Past > 0.0 ? 1 : 0;
						Much += 4.0 * Is.Half * Is.Tall;
						Reach[Is.At.X > From0 ? 1 : 0] = std::max(Reach[Is.At.X > From0 ? 1 : 0], Now <= Run + Ragged + 0.6 ? std::fabs(Is.At.X - From0) : 0.0);
						if (Now > 11.0)
						{
							const double On = ShipFireRun::OnDeck(Is.At.X / (0.5 * Long));
							const int Which = std::fabs(On) > 0.72 ? 1 : std::fabs(On) < 0.4 ? 0 : -1;
							if (Which >= 0) { High[Which] += Is.Tall; ++Many[Which]; }
						}
					}
					else if (Is.Film == 2 && Now < 2.5)
					{
						// (its smoke: from its own middle, the wind having had it less than two and a half seconds)
						const double Past = std::fabs(Is.At.X - From0) - Come - Is.Half - 2.5 * 2.7 * Now - 6.0;
						WorstSmoke = std::max(WorstSmoke, Past);
						Ahead_ += Past > 0.0 ? 1 : 0;
					}
				}
				if (Now < Run) { Jump = std::max(Jump, Much - Was); }
				Whole = std::max(Whole, Much);
				Was = Much;
			}
			const double ToBow = (B - ShipFireRun::OnShip(Seat)) * 0.5 * Long, ToStern = (ShipFireRun::OnShip(Seat) - A) * 0.5 * Long;
			Short = std::max({ Short, ToBow - Reach[1], ToStern - Reach[0] });
			Ends += High[1] / std::max(Many[1], 1) / 5.0;
			Amid += High[0] / std::max(Many[0], 1) / 5.0;
		}
		Check(Ahead_ == 0, "no flame and no smoke stands where it has not come to yet", Say("flames %.1f m, smoke %.1f m past its edge at worst", WorstFlame, WorstSmoke));
		// (its flames stand on seats of a throw of their own, and the outermost one's middle is some way in from the end)
		Check(Short < 20.0, "and it is at both ends of the burning deck when its row says", Say("%.1f s and %.1f s of raggedness, the last flame's middle %.1f m from the end at most", Run, Ragged, Short));
		Check(Ends < 0.75 * Amid && Ends > 0.2 * Amid, "there it burns lower than amidships", Say("flames %.1f m high at the ends, %.1f m amidships", 2.0 * Ends, 2.0 * Amid));
		Check(Jump < 0.22 * Whole, "it grows by degrees, never by a great part of itself from one frame to the next", Say("%.0f of a hundred at most", 100.0 * Jump / std::max(Whole, 1.0)));
		int Out = 0;
		double First = 9.0, Last = 0.0;
		for (int Ship = 0; Ship < 200; ++Ship)
		{
			const double Share = -0.85 + 1.3 * Ship / 199.0;
			for (int K = 0; K < 6; ++K)
			{
				const double After = 0.05 + 1.1 * K, On = ShipFireRun::OnDeck(ShipFireRun::Edge(Share, K, After)), Seat = std::clamp(ShipFireRun::OnDeck(Share), -0.95, 0.95);
				const double Off = std::fabs(On - Seat), Come = ShipFireRun::Come(Seat, ShipFireRun::Seconds, After);
				Out += Off > Come + 1e-9 || std::fabs(On) > 0.9501 ? 1 : 0;
				if (Come < 0.8 && std::fabs(On) < 0.94) { First = std::min(First, Off / std::max(Come, 1e-6)); Last = std::max(Last, Off / std::max(Come, 1e-6)); }
			}
		}
		Check(Out == 0 && First > 0.85, "what goes up on her goes up behind its edge, and close behind", Say("%.2f to %.2f of the way it has come", First, Last));
	}

	// ---- 162: a bomb on her deck, and her petrol ----
	void Burst(const FxLamps::JsonRecipe& Air)
	{
		std::printf("a bomb on her deck, and her petrol (item 162)\n");
		struct Case { const char* Name; double Across, Climb; };
		for (const Case& Is : { Case{ "bomb500", 23.0, 26.0 }, Case{ "bomb250", 16.0, 19.0 }, Case{ "how150", 8.5, 9.0 }, Case{ "how105", 6.0, 7.0 }, Case{ "petrol", 20.0, 12.0 } })
		{
			const std::string Name = Is.Name;
			const Vec Seat(0.0, 0.0, Deck);
			const Battle::View Eye = Looking(Vec(0.0, 300.0, 60.0), Seat);
			double Early[3] = { 0.0, 0.0, 0.0 }, Late[3] = { 0.0, 0.0, 0.0 }, Wide = 0.0, High = 0.0, Most = 0.0, Under = 0.0;
			int Filmed = 0;
			constexpr int Hits = 12;
			for (int Seed = 0; Seed < Hits; ++Seed)
			{
				Battle Kit;
				Begin(Kit, Air, true, false, 100 + Seed);
				Kit.Draw(0.0, Eye);
				if (Name == "petrol") { Kit.FuelBall(0.02, Seat, Is.Across, Vec(0.0, 0.0, 8.0)); }
				else { Kit.Shell(0.02, Seat, Is.Name, "town", true); }
				for (int F = 1; F <= 90; ++F)
				{
					const double Now = 0.02 + F / 30.0;
					double Sum[4] = { 0.0, 0.0, 0.0, 0.0 }, Left = 0.0, Right = 0.0, Top = 0.0;
					const std::vector<Piece> Laid = Pieces(Kit, Now, Eye);
					Most = std::max(Most, static_cast<double>(Laid.size()));
					for (const Piece& P : Laid)
					{
						if (P.Film != 2) { continue; }
						++Filmed;
						const double Much = P.Alpha * P.Half * P.Tall;
						Sum[0] += P.Red * Much;
						Sum[1] += P.Green * Much;
						Sum[2] += P.Blue * Much;
						Sum[3] += Much;
						Left = std::min(Left, P.At.Dot(Eye.Right) - 0.75 * P.Half);
						Right = std::max(Right, P.At.Dot(Eye.Right) + 0.75 * P.Half);
						Top = std::max(Top, P.At.Z + 0.75 * P.Tall - Deck);
						Under = std::max(Under, F > 3 ? Deck - P.At.Z : 0.0);
					}
					if (Sum[3] > 0.0 && (F == 2 || F == 90))
					{
						for (int K = 0; K < 3; ++K) { (F == 2 ? Early : Late)[K] += Sum[K] / Sum[3] / Hits; }
					}
					if (F == 18) { Wide += (Right - Left) / Hits; High += Top / Hits; }
				}
			}
			std::printf("    %s: after a fifteenth of a second %.0f %.0f %.0f, after three %.0f %.0f %.0f; %.0f m wide and %.0f m high at 0.6 s; %.0f pieces\n", Is.Name, Early[0], Early[1], Early[2], Late[0], Late[1], Late[2], Wide, High, Most);
			Check(Filmed > 0 && Early[0] > 2.0 * Early[2] && Early[0] > 130.0, Name + " is fire first");
			Check(Late[0] < 1.45 * Late[2] && Late[0] < 110.0, Name + " and dark smoke after");
			Check(Wide > 0.7 * Is.Across && Wide < 2.4 * Is.Across && High > 0.5 * Is.Climb && High < 3.0 * Is.Climb, Name + " is of its size");
			Check(Most <= 75.0, Name + " is a handful of pieces");
			Check(Under < 0.25 * Is.Across, Name + " stands on her deck and not under it", Say("%.1f m", Under));
		}
	}

	// ---- as it was ----
	void AsItWas(const FxLamps::JsonRecipe& Base, const FxLamps::JsonRecipe& Air, const FxLamps::JsonRecipe& NoRun)
	{
		std::printf("without them, as it was\n");
		const Battle::View Eye = Looking(Vec(0.0, 300.0, 60.0), Vec(0.0, 0.0, Deck));
		const std::function<void(Battle&)> Struck = [](Battle& Kit)
		{
			Kit.Shell(0.02, Vec(0.0, 0.0, Deck), "bomb500", "town", true);
			Kit.Shell(0.4, Vec(60.0, 0.0, Deck), "bomb250", "town", true);
			Kit.FuelBall(0.6, Vec(-60.0, 0.0, Deck), 18.0, Vec(0.0, 0.0, 6.0));
			Kit.Shell(1.0, Vec(0.0, 30.0, 0.0), "bomb500", "water", false);
			Kit.Shell(1.1, Vec(90.0, 30.0, 0.0), "bomb250", "town", false);
		};
		const std::function<void(Battle&)> Burning = [](Battle& Kit) { Light(Kit, 9.0); };
		const std::function<void(Battle&)> Running = [](Battle& Kit) { Light(Kit, -0.4); };
		Check(Film(Base, false, 6.0, Eye, Struck) == Film(Air, false, 6.0, Eye, Struck), "without the filmed smoke the overlays change nothing");
		Check(Film(Base, true, 6.0, Eye, Struck) != Film(Air, true, 6.0, Eye, Struck), "(with it they do)");
		Check(Film(Base, true, 8.0, Eye, Burning) == Film(NoRun, true, 8.0, Eye, Burning), "a ship's fire with no place to break out at takes all of her at once, as before");
		Check(Film(NoRun, true, 8.0, Eye, Burning) == Film(NoRun, true, 8.0, Eye, Running), "and so does one whose row has no run_s");
		Check(Film(Base, true, 8.0, Eye, Burning) != Film(Base, true, 8.0, Eye, Running), "(with both it runs)");
	}

	// ---- the scene's side ----
	void Scene(const std::string& Root)
	{
		std::printf("the scene (its source)\n");
		const std::string Src = Root + "/Source/TheaterCommand/", Open = ReadAll(Src + "Battle/AirBattle.cpp"), Stage = ReadAll(Src + "Battle/AirStage.cpp"), Looks = ReadAll(Src + "Battle/ShipLooks.cpp"), Kit = ReadAll(Src + "Effects/BattleEffects.cpp");
		auto Has = [](const std::string& In, const std::string& What) { return In.find(What) != std::string::npos; };
		Check(Has(Open, "S.bFilmWater = S.GroundFireOn == 1") && Has(Open, "TheaterSeaSplashFilm=") && Has(Open, "TheaterAirOldSplash"), "the filmed water goes with the sea battles' row, and can be left out");
		const size_t Torpedo = Open.find("Kit.LayOver(UTF8_TO_TCHAR(SeaSplashRows::TorpedoFile))"), Splashes = Open.find("Kit.LayOver(UTF8_TO_TCHAR(SeaSplashRows::SplashesFile))"), Own = Open.find("Kit.LayOver(TEXT(\"battle-fx-air-splash.json\"))");
		Check(Torpedo != std::string::npos && Splashes != std::string::npos && Own != std::string::npos && Torpedo < Own && Splashes < Own, "its own overlay lies over the sea battles' two");
		Check(Has(Open, "GroundFx->SetFilm(true, S.bFilmWater)") && Has(Open, "SeaSplashRows::Columns(S.bFilmWater, bTorpedoColumn || S.bFilmWater)"), "the ground's kit has the film of water, the stage its rows");
		const size_t Struck = Open.find("GroundFx->LayOver(TEXT(\"battle-fx-air-struck.json\"))"), Begun = Open.find("if (GroundFx->Begin(");
		Check(Struck != std::string::npos && Begun != std::string::npos && Struck < Begun && Has(Open, "TheaterAirOldBursts"), "the bursts' overlay is laid before the ground's kit begins, and can be left out");
		Check(Has(Stage, "Looks.StruckAt(Ship.Given.Id, Share)") && Has(Stage, "bAtOnce ? 9.0f : static_cast<float>(Ship.BurnsFrom)") && Has(Stage, "TheaterShipFireAtOnce"), "a ship's fire breaks out where her looks have her struck");
		Check(Has(Stage, "ShipFireRun::Edge(Ship.BurnsFrom, K,"), "what goes up on her follows its edge");
		Check(Has(Stage, "Soot, Now + Later, ShipScarCore::FireSpreads)"), "nothing on her is burnt out before it has come there");
		Check(Has(Looks, "StruckShares.Add(Id") && Has(Looks, "StruckShares.Reset()"), "her looks keep where");
		Check(Has(Kit, "UntilSeconds, SinceSeconds, From);"), "and the kit is told");
	}
}

int main(int Argc, char** Argv)
{
	const std::string Root = Argc > 1 ? Argv[1] : ".", Effects = Root + "/Content/Effects/";
	FxLamps::JsonRecipe Base, Air, Sea, NoRun;
	bool bRead = Lay(Effects + "battle-fx.json", Base) && Lay(Effects + "battle-fx.json", Air) && Lay(Effects + "battle-fx.json", Sea) && Lay(Effects + "battle-fx.json", NoRun);
	for (const char* File : { SeaSplashRows::TorpedoFile, SeaSplashRows::SplashesFile }) { bRead = bRead && Lay(Effects + File, Air) && Lay(Effects + File, Sea); }
	bRead = bRead && Lay(Effects + "battle-fx-air-splash.json", Air) && Lay(Effects + "battle-fx-air-struck.json", Air);
	if (!bRead)
	{
		return 1;
	}
	for (const char* Key : { "run_s", "run_grow_s", "run_ragged_s", "run_ends" }) { NoRun.Numbers.erase(std::string("oil_fires.wall.") + Key); }
	Water(Air, Sea);
	Fire(Air);
	Burst(Air);
	AsItWas(Base, Air, NoRun);
	Scene(Root);
	std::printf("%s: what a struck ship shows (%d failed)\n", Failed ? "FAIL" : "pass", Failed);
	return Failed ? 1 : 0;
}
