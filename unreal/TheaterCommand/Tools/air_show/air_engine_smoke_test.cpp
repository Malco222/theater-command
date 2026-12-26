// The smoke of a hit or dead engine and every aircraft's old smoke out of the filmed smoke, and a flame that begins as a
// tongue (AIR-SCENE.md item 179, 25 December 2026; Brian: "Make this the new go forward standard on all graphicw"). Seen
// from ahead of her, as the chasing camera sees it, the soft strip was a comb of grey spikes; seen from beside, old smoke
// was a rope of soft balls; and near by the flame began at the engine with a straight edge, like a strip cut from paper.
//
// It flies one aircraft straight and level with each kind of trail through the effects kit the air battle draws with,
// once with today's recipe and once with battle-fx-air-enginesmoke.json laid over it, and looks at every piece drawn:
//   A. from ahead of her no spikes, where today's recipe has them;
//   B. her smoke is filmed from the engine on, and no soft piece stands between them;
//   C. the old smoke of every kind has filmed lumps and no soft balls;
//   D. the filmed flame's root is narrow, thin and gone at its corners, at the engine; today's is a straight edge; and the
//      soft strip that ended square under the flame's lower side is gone; and a burning tank's long flame widens on its way
//      back, where it had been a pipe with square shoulders a few metres behind the engine;
//   E. about as many pieces as today; nothing that is not a number; and without filmed fires no filmed piece at all;
//   F. a holed radiator's white vapour and an aircraft that is not hit: to the byte as today;
//   I. battle-fx-air-fine.json over them (item 220, the row flyPassFire): the billows of a thin smoke reach well into one
//      another, where from below they hung as a string of beads; they come thick and thin by turns; a radiator's vapour
//      begins from nothing at the engine; of as many pieces; and with its numbers at their rest, to the byte as without it.
//      No smoke stands ahead of the engine it comes from; and when the camera cuts to her from far off, the billows are there
//      on that picture, where a flat strip hung for seconds.
//
// Usage: air_engine_smoke_test <Content/Effects>
//        air_engine_smoke_test --source <Source/TheaterCommand>: the scene's side, read from its source.
// Exit 1 on a failure.

#include "Battle/AirSky.h"
#include "Battle/LandJson.h"
#include "Effects/TheaterFxCore.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <utility>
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
		void Set(const char* Path, double Value) { Numbers[Path] = Value; }
		bool FindWord(const char* Path, std::string& Out) const override
		{
			const auto I = Words.find(Path);
			if (I == Words.end()) return false;
			Out = I->second;
			return true;
		}
		bool Has(const std::string& Path) const { return Numbers.count(Path) > 0; }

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

	/** What the eye has of one aircraft's trail. Places are metres ahead of her engine, to her right and above. */
	struct Seen
	{
		int Drawn = 0, Film = 0, Flames = 0;
		int Spikes = 0;    // soft pieces at least four times as long on the screen as they are wide
		int Balls = 0;     // soft pieces nearly round on the screen, behind the flame
		int SoftNear = 0;  // soft pieces within 25 m behind the engine
		int SootNear = 0;  // the dark ones of them (a flame's own heart is a soft piece too, and bright)
		double FilmFrom = -1.0e9; // the foremost point a piece of filmed smoke reaches
		double Nose = -1.0e9; // and the foremost its smoke shows, which fills the middle three quarters of its picture
		// the flame's first points against the rest of its picture: strength and width, and how far they are from the engine
		double RootThick = 0.0, CornerThick = 0.0, RootWide = 0.0, RootOff = 0.0;
		double Wide5 = 0.0, Wide20 = 0.0; // how wide the widest flame's body is 5 m and 20 m behind the engine
		// how bright the filmed smoke's points are above and below their pieces' middles, and all together (0 to 255)
		double FilmTop = 0.0, FilmFoot = 0.0, FilmAll = 0.0;
		double Glare = 0.0; // and the brightest of them
		double VapourAt = 0.0, VapourOn = 0.0; // how strong the soft pieces are within a metre of the engine, and 10 to 20 m behind it
		std::vector<std::pair<double, double>> Billows; // (the filmed smoke's pieces: how far behind the engine, and half their length along the trail)
		std::vector<std::pair<double, double>> Widths;  // (and half their width across it)
		int Slabs = 0;     // soft pieces as solid at their outer edge as anywhere, over a tenth of the picture long
		bool bNumbers = true;
		uint64_t Told = 1469598103934665603ull;
	};

	void Mix(uint64_t& Hash, const void* Data, size_t Bytes)
	{
		const unsigned char* P = static_cast<const unsigned char*>(Data);
		for (size_t I = 0; I < Bytes; ++I) Hash = (Hash ^ P[I]) * 1099511628211ull;
	}

	struct Place { Vec At, Look; double Lens; };

	/** How strong a soft piece is at the engine, and some way behind it. */
	void Soft(Seen& S, const Vec* At, const uint8_t* Col, size_t Per, const Vec& Engine)
	{
		for (size_t I = 0; I < Per; ++I)
		{
			const double Behind = Engine.X - At[I].X, A = Col[I * 4 + 3];
			if (std::fabs(Behind) < 1.0) S.VapourAt = std::max(S.VapourAt, A);
			if (Behind > 10.0 && Behind < 20.0) S.VapourOn = std::max(S.VapourOn, A);
		}
	}

	/** Flies her for ForS seconds with Kind behind her (Then from ThenAt on, if named) and looks from each place at the end. With
	 * CutS, the camera has been three kilometres off until that many seconds before the end, and cuts to the first place then. */
	std::vector<Seen> Fly(const JsonRecipe& R, const char* Kind, double ForS, const std::vector<Place>& Places, bool bFilm = true, const char* Then = nullptr, double ThenAt = 0.0, double CutS = -1.0)
	{
		TheaterFx::Battle Fx;
		Fx.Setup(&R, +[](void*, double, double) { return 0.0; }, nullptr, 7);
		Fx.SetWind(Vec(AirSky::Wind.X, AirSky::Wind.Y, 0.0));
		Fx.SetDrawBeyond(4000.0);
		Fx.SetSky(0.75, 0.78, 0.82);
		if (bFilm) Fx.SetFilmFires(false, true);
		const Vec Carry(105.0, 0.0, 0.0);
		Vec Engine(0.0, 0.0, 3000.0);
		const auto ViewFrom = [&Engine](const Place& P)
		{
			TheaterFx::Battle::View V;
			V.Eye = Engine + P.At;
			V.Forward = (Engine + P.Look - V.Eye).Unit();
			V.Right = V.Forward.Cross(Vec(0.0, 0.0, 1.0)).Unit();
			V.Up = V.Right.Cross(V.Forward).Unit();
			V.HalfAcross = std::tan(0.5 * P.Lens * Pi / 180.0);
			V.HalfUp = V.HalfAcross * 9.0 / 16.0;
			V.PixelsPerRadian = 640.0 / V.HalfAcross;
			V.Sun = Vec(0.5, -0.55, 0.67).Unit();
			return V;
		};
		const double Dt = 1.0 / 60.0;
		double Now = 100.0;
		Fx.TrailStart(Now, 9, Engine, Carry, Kind, 31.6);
		bool bThen = false;
		for (double T = 0.0; T < ForS; T += Dt)
		{
			Now += Dt;
			Engine = Engine + Carry * Dt;
			if (Then && !bThen && T >= ThenAt)
			{
				bThen = true;
				Fx.TrailStart(Now, 9, Engine, Carry, Then, 31.6);
			}
			else Fx.TrailMove(Now, 9, Engine, Carry);
			Fx.Draw(Now, ViewFrom(CutS >= 0.0 && T < ForS - CutS ? Place{ Vec(0.0, -3000.0, 0.0), Vec(), 50.0 } : Places.front()));
		}
		std::vector<Seen> All;
		for (const Place& P : Places)
		{
			Seen S;
			const TheaterFx::Battle::View V = ViewFrom(P);
			S.Drawn = Fx.Draw(Now, V);
			double Tops = 0.0, Feet = 0.0, Points = 0.0;
			const size_t Per = static_cast<size_t>(Fx.PerPuff()), Ring = static_cast<size_t>(Fx.Ring());
			for (size_t E = 0; E < static_cast<size_t>(S.Drawn); ++E)
			{
				const Vec* At = &Fx.Points()[E * Per];
				const uint8_t* Col = &Fx.Colours()[E * Per * 4];
				Mix(S.Told, Col, Per * 4);
				int Thick = 0, Bright = 0;
				double Cx = 0.0, Cy = 0.0, Xx = 0.0, Yy = 0.0, Xy = 0.0, Ahead = -1.0e9, Middle = 0.0;
				for (size_t I = 0; I < Per; ++I)
				{
					const double Three[3] = { At[I].X, At[I].Y, At[I].Z };
					Mix(S.Told, Three, sizeof Three);
					S.bNumbers = S.bNumbers && std::isfinite(At[I].X) && std::isfinite(At[I].Y) && std::isfinite(At[I].Z);
					Thick = std::max(Thick, static_cast<int>(Col[I * 4 + 3]));
					Bright = std::max(Bright, static_cast<int>(Col[I * 4]));
					Ahead = std::max(Ahead, At[I].X - Engine.X);
				}
				Middle = At[0].X - Engine.X;
				double LongBy = 0.0, WideBy = 0.0;
				for (size_t I = 0; I < Per; ++I)
				{
					LongBy = std::max(LongBy, std::fabs(At[I].X - At[0].X));
					WideBy = std::max(WideBy, std::fabs(At[I].Y - At[0].Y));
				}
				const float Kind_ = Fx.HasFilm() ? Fx.Films()[E * TheaterFx::Battle::FilmTold] : 0.0f;
				if (Fx.HasFilm()) Mix(S.Told, &Fx.Films()[E * TheaterFx::Battle::FilmTold], sizeof(float) * TheaterFx::Battle::FilmTold);
				// (its outer ring on the screen, in pixels: how long and how wide)
				std::vector<int> Edges;
				for (size_t I = Per - Ring; I < Per; ++I)
				{
					Edges.push_back(Col[I * 4 + 3]);
					const Vec D = At[I] - V.Eye;
					const double Z = std::max(0.1, D.Dot(V.Forward)), X = D.Dot(V.Right) / Z * V.PixelsPerRadian, Y = D.Dot(V.Up) / Z * V.PixelsPerRadian, N = static_cast<double>(Ring);
					Cx += X / N; Cy += Y / N; Xx += X * X / N; Yy += Y * Y / N; Xy += X * Y / N;
				}
				Xx -= Cx * Cx; Yy -= Cy * Cy; Xy -= Cx * Cy;
				const double Half = 0.5 * (Xx + Yy), Off = std::sqrt(std::max(0.0, 0.25 * (Xx - Yy) * (Xx - Yy) + Xy * Xy));
				const double LongPx = std::sqrt(2.0 * (Half + Off)), WidePx = std::sqrt(2.0 * std::max(0.0, Half - Off));
				const bool bSeen = Thick >= 40 && LongPx >= 3.0 && std::fabs(Cx) < 640.0 && std::fabs(Cy) < 360.0;
				if (Kind_ > 3.5f)
				{
					++S.Flames;
					double Rest = 0.0, Corner = 0.0, Root = 0.0, RootHalf = 0.0, RestHalf = 0.0, Far = 0.0;
					std::vector<std::pair<double, double>> Edge; // (the body's side: how far back, and how far from the line it burns along)
					for (size_t I = 1; I < Per; ++I)
					{
						double U = 0.0, W = 0.0;
						Fx.FilmSpot(static_cast<int>(I), U, W);
						const double A = Col[I * 4 + 3], Aside = std::hypot(At[I].Y - Engine.Y, At[I].Z - Engine.Z);
						if (U > 0.2) Rest = std::max(Rest, A);
						if ((U < 0.01 && std::fabs(W - 2.0 / 3.0) < 0.01) || (U > 0.2 && U < 0.8 && std::fabs(W - 0.75) < 0.01)) Edge.push_back({ Engine.X - At[I].X, Aside });
						if (U > 0.2 && U < 0.3 && W > 0.2 && W < 0.8) RestHalf = std::max(RestHalf, Aside);
						if (U > 0.01) continue;
						if (std::fabs(2.0 * W - 1.0) > 0.99) Corner = std::max(Corner, A);
						else
						{
							Root = std::max(Root, A);
							RootHalf = std::max(RootHalf, Aside);
							Far = std::max(Far, std::fabs(At[I].X - Engine.X));
						}
					}
					if (Rest >= 40.0)
					{
						S.RootThick = std::max(S.RootThick, Root / Rest);
						S.CornerThick = std::max(S.CornerThick, Corner / Rest);
						S.RootWide = std::max(S.RootWide, RootHalf / std::max(0.01, RestHalf));
						S.RootOff = std::max(S.RootOff, Far);
						std::sort(Edge.begin(), Edge.end());
						for (size_t I = 1; I < Edge.size(); ++I)
						{
							const auto At_ = [&](double X) { return Edge[I - 1].second + (Edge[I].second - Edge[I - 1].second) * (X - Edge[I - 1].first) / std::max(0.01, Edge[I].first - Edge[I - 1].first); };
							if (Edge[I - 1].first <= 5.0 && Edge[I].first > 5.0) S.Wide5 = std::max(S.Wide5, 2.0 * At_(5.0));
							if (Edge[I - 1].first <= 20.0 && Edge[I].first > 20.0) S.Wide20 = std::max(S.Wide20, 2.0 * At_(20.0));
						}
					}
				}
				else if (Kind_ > 0.5f)
				{
					++S.Film;
					S.Billows.push_back({ -Middle, LongBy });
					S.Widths.push_back({ -Middle, WideBy });
					if (Thick >= 40) S.FilmFrom = std::max(S.FilmFrom, Ahead);
					if (Thick >= 40) S.Nose = std::max(S.Nose, Middle + 0.75 * (Ahead - Middle));
					const double Half_ = std::fabs((At[Per - 1] - At[0]).Dot(V.Up)) + std::fabs((At[Per - 1] - At[0]).Dot(V.Right));
					for (size_t I = 0; I < Per; ++I)
					{
						const double Up = (At[I] - At[0]).Dot(V.Up), Share = Col[I * 4 + 3], Ink = Col[I * 4];
						if (Up > 0.3 * Half_) { S.FilmTop += Share * Ink; Tops += Share; }
						if (Up < -0.3 * Half_) { S.FilmFoot += Share * Ink; Feet += Share; }
						S.FilmAll += Share * Ink;
						if (Share >= 40.0) S.Glare = std::max(S.Glare, Ink);
						Points += Share;
					}
				}
				else if (Soft(S, At, Col, Per, Engine), Thick >= 200 && LongPx > 128.0 && *std::min_element(Edges.begin(), Edges.end()) >= 200) ++S.Slabs;
				else if (bSeen)
				{
					S.Spikes += LongPx > 4.0 * WidePx ? 1 : 0;
					S.Balls += LongPx < 1.6 * WidePx && Middle < -30.0 ? 1 : 0;
					S.SoftNear += Middle < 0.0 && Middle > -25.0 ? 1 : 0;
					S.SootNear += Middle < 0.0 && Middle > -25.0 && Bright < 30 ? 1 : 0;
				}
			}
			S.FilmTop /= std::max(1.0, Tops);
			S.FilmFoot /= std::max(1.0, Feet);
			S.FilmAll /= std::max(1.0, Points);
			All.push_back(S);
		}
		return All;
	}

	void PartLooks(const JsonRecipe& Was, const JsonRecipe& Now)
	{
		// (from a little off dead ahead, near and far; from beside her; and from beside the smoke she left some 9 s ago)
		const std::vector<Place> From = {
			{ Vec(80.0, -12.0, 8.0), Vec(-220.0, 0.0, 0.0), 25.0 }, { Vec(80.0, -12.0, 8.0), Vec(-220.0, 0.0, 0.0), 6.0 },
			{ Vec(-10.0, -60.0, 10.0), Vec(-20.0, 0.0, 0.0), 50.0 }, { Vec(-900.0, -260.0, 60.0), Vec(-960.0, 0.0, 0.0), 40.0 } };
		struct Flight { const char* What; const char* Kind; double ForS; const char* Then; double ThenAt; bool bFlame; };
		const Flight Flights[] = {
			{ "a smoking engine", "smoke", 16.0, nullptr, 0.0, false }, { "an engine that leaks and burns oil", "oil", 16.0, nullptr, 0.0, false },
			{ "a dead engine", "oil", 16.0, "spent", 9.0, false }, { "a burning engine", "fire", 16.0, nullptr, 0.0, true }, { "burning fuel", "fuel", 16.0, nullptr, 0.0, true } };
		int MostWas = 0, MostNow = 0, SumWas = 0, SumNow = 0;
		bool bNumbers = true;
		for (const Flight& F : Flights)
		{
			std::printf("A to D. %s\n", F.What);
			const std::vector<Seen> A = Fly(Was, F.Kind, F.ForS, From, true, F.Then, F.ThenAt), B = Fly(Now, F.Kind, F.ForS, From, true, F.Then, F.ThenAt);
			const int SpikesWas = A[0].Spikes + A[1].Spikes, SpikesNow = B[0].Spikes + B[1].Spikes;
			Check(SpikesNow <= (F.bFlame ? 2 : 1) && (F.bFlame || SpikesWas >= 4), "from ahead, no comb of spikes", Said("%d, today %d", SpikesNow, SpikesWas));
			if (!F.bFlame)
			{
				Check(B[2].FilmFrom > -1.5 && B[2].FilmFrom < 6.0 && B[2].SoftNear == 0, "filmed from the engine on, with no soft strip there", Said("from %.1f m, %d soft; today %d soft", B[2].FilmFrom, B[2].SoftNear, A[2].SoftNear));
			}
			else
			{
				Check(B[2].Flames >= 2 && B[2].RootThick < 0.2 && B[2].CornerThick < 0.01 && B[2].RootWide < 0.75 && B[2].RootOff < 1.5, "the flame begins as a tongue at the engine",
					Said("%.2f of its strength there and %.2f at the corners, %.2f of its width, within %.1f m", B[2].RootThick, B[2].CornerThick, B[2].RootWide, B[2].RootOff));
				Check(A[2].RootThick > 0.99 && A[2].CornerThick > 0.99, "where today's begins with a straight edge", Said("%.2f and %.2f", A[2].RootThick, A[2].CornerThick));
				if (!std::strcmp(F.Kind, "fuel"))
				{
					Check(B[2].Wide20 > 2.0 && B[2].Wide5 < 0.7 * B[2].Wide20, "and widens on its way back, not a pipe", Said("%.1f m wide at 5 m, %.1f m at 20 m", B[2].Wide5, B[2].Wide20));
				}
				Check(B[2].SootNear == 0, "and no soft strip of smoke with a square end lies in it", Said("%d; today %d", B[2].SootNear, A[2].SootNear));
			}
			Check(B[3].Balls <= 1 && A[3].Balls >= 15 && B[3].Film > A[3].Film, "old smoke of filmed lumps, not a rope of soft balls", Said("%d balls and %d filmed, today %d and %d", B[3].Balls, B[3].Film, A[3].Balls, A[3].Film));
			for (size_t I = 0; I < From.size(); ++I)
			{
				bNumbers = bNumbers && B[I].bNumbers;
				MostWas = std::max(MostWas, A[I].Drawn);
				MostNow = std::max(MostNow, B[I].Drawn);
				SumWas += A[I].Drawn;
				SumNow += B[I].Drawn;
			}
		}
		// (a smoking engine's has more pieces, nearer together; a burning one's fewer. Over a raid it is no more than today)
		std::printf("E. what it takes to draw\n");
		Check(SumNow <= SumWas * 115 / 100 && MostNow <= MostWas * 110 / 100, "the five together about as many pieces as today", Said("%d, today %d; at most %d, today %d", SumNow, SumWas, MostNow, MostWas));
		Check(bNumbers, "every point a number", "all views");
	}

	/** Its light (item 193): round, where the films alone have none from behind the eye; and no slab beside an old trail. */
	void PartLight(const JsonRecipe& Now)
	{
		std::printf("F. its light, and an old trail beside the eye\n");
		JsonRecipe Flat = Now;
		Flat.Set("game.smoke_form", 0.0);
		const Vec Sun = Vec(0.5, -0.55, 0.67).Unit(), Mid(-40.0, 0.0, 0.0);
		// (with the sun behind the eye; level beside it; and from its shadow side)
		const std::vector<Place> From = { { Mid + Sun * 70.0, Mid, 50.0 }, { Mid + Vec(0.0, -70.0, 0.0), Mid, 50.0 }, { Mid - Sun * 70.0, Mid, 50.0 } };
		for (const char* Kind : { "smoke", "oil" })
		{
			const std::vector<Seen> A = Fly(Flat, Kind, 12.0, From), B = Fly(Now, Kind, 12.0, From);
			Check(B[0].FilmAll > 1.15 * B[2].FilmAll, Said("%s: brighter from the sun's side than from its own shadow's", Kind), Said("%.1f and %.1f; by the films alone %.1f and %.1f", B[0].FilmAll, B[2].FilmAll, A[0].FilmAll, A[2].FilmAll));
			Check(B[1].FilmTop > 1.25 * B[1].FilmFoot && A[1].FilmTop < 1.1 * A[1].FilmFoot, Said("%s: a lit top and a dark underside", Kind), Said("%.1f and %.1f; by the films alone %.1f and %.1f", B[1].FilmTop, B[1].FilmFoot, A[1].FilmTop, A[1].FilmFoot));
			Check(A[0].Drawn == B[0].Drawn && A[1].Drawn == B[1].Drawn && B[0].bNumbers && B[1].bNumbers && B[2].bNumbers, "of as many pieces", Said("%d and %d", B[0].Drawn, B[1].Drawn));
		}
		// (a long length's near end beside the eye is at nothing and its far end is in sight)
		int Slabs = 0, Looks = 0;
		std::vector<Place> Beside;
		for (int I = 0; I < 160; ++I)
		{
			const Vec At(-900.0 - 2.5 * I, -3.0 - 2.0 * (I % 8), 2.0 * (I % 3));
			Beside.push_back({ At, At + Vec(I % 2 ? 100.0 : -100.0, 12.0, 0.0), 60.0 });
		}
		for (const Seen& S : Fly(Now, "oil", 24.0, Beside)) { Slabs += S.Slabs; Looks += S.Drawn > 0; }
		Check(Slabs == 0 && Looks > 150, "beside an old trail no solid block from the eye out", Said("%d in %d looks", Slabs, Looks));
	}

	void PartOff(const JsonRecipe& Was, const JsonRecipe& Now)
	{
		std::printf("G, H. without filmed fires, and what it leaves alone\n");
		const std::vector<Place> From = { { Vec(80.0, -12.0, 8.0), Vec(-220.0, 0.0, 0.0), 25.0 }, { Vec(-300.0, -260.0, 60.0), Vec(-360.0, 0.0, 0.0), 50.0 } };
		for (const char* Kind : { "smoke", "oil", "spent", "fire", "fuel" })
		{
			const std::vector<Seen> B = Fly(Now, Kind, 12.0, From, false);
			Check(B[1].Drawn > 0 && B[0].Film + B[1].Film + B[0].Flames + B[1].Flames == 0 && B[0].bNumbers && B[1].bNumbers, Said("%s without filmed fires: soft pieces alone", Kind), Said("%d and %d pieces", B[0].Drawn, B[1].Drawn));
		}
		for (const char* Kind : { "glycol", "mist" })
		{
			const std::vector<Seen> A = Fly(Was, Kind, 12.0, From), B = Fly(Now, Kind, 12.0, From);
			Check(A[0].Told == B[0].Told && A[1].Told == B[1].Told && A[1].Drawn > 0, Said("%s: to the byte as today", Kind), Said("%d pieces", B[1].Drawn));
		}
	}

	/** How far a billow From to To metres behind her reaches along the trail, each way, by the way from one billow to the next. */
	double Reach(const Seen& S, double From, double To)
	{
		double Sum = 0.0, N = 0.0;
		for (const auto& B : S.Billows)
		{
			if (B.first >= From && B.first < To) { Sum += B.second; N += 1.0; }
		}
		return N < 5.0 ? 0.0 : Sum / N / ((To - From) / N);
	}

	/** By how much the row swells the smoke at its thickest and at its thinnest: its mean width over every 25 m, by that of the
	 * same billows without it (their dice are the same). The widest tenth of them by the narrowest. */
	double Heaves(const Seen& Was, const Seen& Is, double From, double To)
	{
		const auto Mean = [](const Seen& S, double X)
		{
			double Sum = 0.0, N = 0.0;
			for (const auto& W : S.Widths)
			{
				if (W.first >= X && W.first < X + 25.0) { Sum += W.second; N += 1.0; }
			}
			return N > 0.0 ? Sum / N : 0.0;
		};
		std::vector<double> By;
		for (double X = From; X < To; X += 25.0)
		{
			const double A = Mean(Was, X), B = Mean(Is, X);
			if (A > 0.0 && B > 0.0) By.push_back(B / A);
		}
		std::sort(By.begin(), By.end());
		return By.size() < 8 ? 0.0 : By[By.size() * 9 / 10] / std::max(0.01, By[By.size() / 10]);
	}

	void PartFine(const JsonRecipe& Now, const JsonRecipe& Fine)
	{
		std::printf("I. finer: no beads, thick and thin by turns, vapour from nothing\n");
		const std::vector<Place> From = { { Vec(-150.0, 0.0, -260.0), Vec(-150.0, 1.0, 0.0), 70.0 }, { Vec(-10.0, -60.0, 10.0), Vec(-20.0, 0.0, 0.0), 50.0 } };
		struct Flight { const char* What; const char* Kind; const char* Then; double Longer; };
		const Flight Flights[] = { { "a dead engine's last smoke", "oil", "spent", 1.3 }, { "a dead engine's streak", "oil", "streak", 1.3 }, { "a smoking engine", "smoke", nullptr, 1.2 }, { "a burning engine", "fire", nullptr, 0.0 } };
		for (const Flight& F : Flights)
		{
			const std::vector<Seen> A = Fly(Now, F.Kind, 14.0, From, true, F.Then, 9.0), B = Fly(Fine, F.Kind, 14.0, From, true, F.Then, 9.0);
			const double Was = Reach(A[0], 30.0, 230.0), Is = Reach(B[0], 30.0, 230.0), Turns = Heaves(A[0], B[0], 30.0, 330.0);
			if (F.Longer > 0.0) Check(Is > F.Longer * Was && Was > 0.0, Said("%s: each billow well into the next", F.What), Said("%.2f times the way to it, before %.2f", Is, Was));
			else Check(Is < 1.15 * Was, Said("%s: its billows no longer than they were, but for the thick ones", F.What), Said("%.2f times the way to the next, before %.2f", Is, Was));
			Check(Turns > 1.2 && Turns < 2.5, Said("%s: thick and thin by turns", F.What), Said("swollen %.2f times as much where it is thickest", Turns));
			Check(std::abs(A[0].Drawn - B[0].Drawn) <= 2 && std::abs(A[1].Drawn - B[1].Drawn) <= 2 && B[0].bNumbers && B[1].bNumbers, "of as many pieces", Said("%d and %d, before %d and %d", B[0].Drawn, B[1].Drawn, A[0].Drawn, A[1].Drawn));
		}
		// (and whatever moment of the way from one billow to the next it is: her smoke begins at her engine and goes back)
		for (const Flight& F : Flights)
		{
			double Was = -1.0e9, Is = -1.0e9, Least = 1.0e9;
			for (int Step = 0; Step < 6; ++Step)
			{
				const double ForS = 14.0 + Step / 60.0;
				Was = std::max(Was, Fly(Now, F.Kind, ForS, From, true, F.Then, 9.0)[1].Nose);
				const double Here = Fly(Fine, F.Kind, ForS, From, true, F.Then, 9.0)[1].Nose;
				Is = std::max(Is, Here);
				Least = std::min(Least, Here);
			}
			Check(Is < 1.0 && (F.Longer <= 0.0 || Least > -1.0), Said("%s: its smoke begins at the engine, none of it ahead of her", F.What), Said("from %.1f to %.1f m ahead; before up to %.1f", Least, Is, Was));
		}
		// (a camera that cuts to her from three kilometres off, on that picture and a moment after: her smoke is what it would be
		// had it been there all the while. It was the far form's soft strip for as long as that hung)
		for (const Flight& F : Flights)
		{
			const Seen All = Fly(Fine, F.Kind, 14.0, From, true, F.Then, 9.0)[1];
			const auto Hole = [](Seen S)
			{
				double Most = 0.0, Last = 0.0;
				std::sort(S.Billows.begin(), S.Billows.end());
				for (const auto& B : S.Billows)
				{
					if (B.first > 0.0 && B.first < 400.0) { Most = std::max(Most, B.first - Last); Last = B.first; }
				}
				return std::max(Most, 400.0 - Last);
			};
			for (const double CutS : { 0.0, 0.05, 0.4, 2.0 })
			{
				const Seen A = Fly(Now, F.Kind, 14.0, From, true, F.Then, 9.0, CutS)[1], B = Fly(Fine, F.Kind, 14.0, From, true, F.Then, 9.0, CutS)[1];
				const int Soft = B.Drawn - B.Film - B.Flames, SoftAll = All.Drawn - All.Film - All.Flames;
				// (on the very picture of the cut the last stretch to the engine, up to one far length, is still the strip's)
				Check(Hole(B) < (CutS > 0.0 ? 1.3 * Hole(All) : 60.0) && B.Drawn <= All.Drawn * 5 / 4 && B.bNumbers, Said("%s, %.2f s after a cut to her: billows all along, and no more pieces than had it been near", F.What, CutS),
					Said("%.0f m from one to the next at most and %d pieces; near all the while %.0f and %d, before %.0f and %d", Hole(B), B.Drawn, Hole(All), All.Drawn, Hole(A), A.Drawn));
				Check(Hole(A) > 2.0 * Hole(B) && Soft <= SoftAll, Said("%s, %.2f s after a cut to her: no strip left in their place", F.What, CutS), Said("%d soft pieces; near all the while %d", Soft, SoftAll));
			}
		}
		// (a radiator's white vapour that goes over to a dead engine's smoke: its first billows are a light grey, as a hit engine's own
		// smoke comes out, and not a few white rags; what goes over from dark smoke is what it was)
		JsonRecipe Glaring = Fine;
		Glaring.Set("game.smoke_pale", 0.0);
		for (const char* Then : { "spent", "streak" })
		{
			double Is = 0.0, Was = 0.0;
			for (const double ForS : { 9.3, 9.7, 10.2, 11.0 })
			{
				Is = std::max(Is, Fly(Fine, "glycol", ForS, From, true, Then, 9.0)[1].Glare);
				Was = std::max(Was, Fly(Glaring, "glycol", ForS, From, true, Then, 9.0)[1].Glare);
			}
			Check(Is > 0.0 && Is < 0.4 * Was && Is < 90.0, Said("glycol to %s: no white rags where the one smoke goes over to the other", Then), Said("their brightest %.0f of 255, before %.0f", Is, Was));
		}
		for (const char* Then : { "spent", "doused", "streak" })
		{
			const std::vector<Seen> A = Fly(Glaring, "fire", 10.0, From, true, Then, 9.0), B = Fly(Fine, "fire", 10.0, From, true, Then, 9.0);
			Check(A[0].Told == B[0].Told && A[1].Told == B[1].Told, Said("fire to %s: as it was to the byte", Then), Said("%d pieces", B[1].Drawn));
		}
		// (the strip alone: the spurt at the leak, a soft round of its own, is laid as it was)
		JsonRecipe Bare = Now, BareFine = Fine;
		for (JsonRecipe* R : { &Bare, &BareFine })
		{
			R->Set("air_trails.glycol.spurt_m.0", 0.0);
			R->Set("air_trails.glycol.spurt_m.1", 0.0);
		}
		const std::vector<Seen> A = Fly(Bare, "glycol", 12.0, From), B = Fly(BareFine, "glycol", 12.0, From);
		Check(B[1].VapourAt < 0.35 * B[1].VapourOn && A[1].VapourAt > 0.9 * A[1].VapourOn && B[1].VapourOn > 0.9 * A[1].VapourOn, "a radiator's vapour from next to nothing at the engine, and as thick as ever behind her",
			Said("%.0f at the engine and %.0f behind; before %.0f and %.0f", B[1].VapourAt, B[1].VapourOn, A[1].VapourAt, A[1].VapourOn));
		JsonRecipe Rest = Now;
		Rest.Set("game.smoke_heave", 0.0);
		Rest.Set("game.smoke_aft", 0.0);
		Rest.Set("game.smoke_near", 0.0);
		Rest.Set("game.smoke_pale", 0.0);
		Rest.Set("air_trails.glycol.young_s", 0.0);
		for (const char* Kind : { "glycol", "smoke", "fire" })
		{
			const std::vector<Seen> R0 = Fly(Now, Kind, 12.0, From), R1 = Fly(Rest, Kind, 12.0, From);
			Check(R0[0].Told == R1[0].Told && R0[1].Told == R1[1].Told, Said("%s: at rest to the byte as without them", Kind), Said("%d pieces", R1[0].Drawn));
		}
	}

	int Source(const std::string& Src)
	{
		std::printf("The scene's side, from its source\n");
		std::string Air;
		if (!ReadText(Src + "/Battle/AirBattle.cpp", Air)) { Check(false, "AirBattle.cpp to read", Src); return 1; }
		const size_t Film = Air.find("battle-fx-air-flakfilm.json"), Lay = Air.find("Kit.LayOver(TEXT(\"battle-fx-air-enginesmoke.json\"))"), Switch = Air.find("TEXT(\"TheaterAirOldEngineSmoke\")"), Laid = Air.find("LayRows(*Effects);");
		Check(Lay != std::string::npos && Film != std::string::npos && Film < Lay && Laid != std::string::npos && Lay < Laid, "its recipe is laid over the others, after the bursts'", Said("%d", static_cast<int>(Lay)));
		Check(Switch != std::string::npos && Switch < Lay && Lay - Switch < 200, "and not with -TheaterAirOldEngineSmoke", Said("%d", static_cast<int>(Switch)));
		const size_t Fine = Air.find("Kit.LayOver(TEXT(\"battle-fx-air-fine.json\"))"), Row = Air.find("if (S.Show.PassFire())\n\t\t{\n\t\t\tKit.LayOver"), Read = Air.find("PassFireRead(S.Show);");
		Check(Fine != std::string::npos && Lay < Fine && Fine < Laid && Row != std::string::npos && Row < Fine && Fine - Row < 80 && Read != std::string::npos && Read < Row, "the finer one last, and only with the row flyPassFire", Said("%d", static_cast<int>(Fine)));
		Check(Air.find("the smoke of hit engines and old smoke %s") != std::string::npos, "and the log says which", "UE_LOG");
		return Failures > 0 ? 1 : 0;
	}
}

int main(int ArgC, char** ArgV)
{
	if (ArgC == 3 && std::string(ArgV[1]) == "--source") return Source(ArgV[2]);
	if (ArgC != 2)
	{
		std::printf("usage: air_engine_smoke_test <Content/Effects> | --source <Source/TheaterCommand>\n");
		return 2;
	}
	const std::string Effects = ArgV[1];
	JsonRecipe Was, Now;
	bool bWas = true, bNow = true;
	for (const char* Name : { "battle-fx.json", "battle-fx-air-flak.json", "battle-fx-air-shipflak.json", "battle-fx-air-flakfilm.json" })
	{
		bWas = Was.Lay(Effects + "/" + Name) && bWas;
		bNow = Now.Lay(Effects + "/" + Name) && bNow;
	}
	bNow = Now.Lay(Effects + "/battle-fx-air-enginesmoke.json") && bNow;
	Check(bWas && bNow, "the recipes read", Effects);
	if (!bWas || !bNow) return 1;
	Check(Now.Has("air_trails.smoke.film_colour.0") && Now.Has("air_trails.oil.film_colour.0") && !Now.Has("air_trails.glycol.film_colour.0") && !Now.Has("air_trails.glycol.old_film"), "smoke and oil are filmed, a radiator's vapour is not", "air_trails");
	PartLooks(Was, Now);
	PartLight(Now);
	PartOff(Was, Now);
	JsonRecipe Tracers = Now, Fine = Now;
	const bool bFine = Tracers.Lay(Effects + "/battle-fx-air-tracers.json") && Fine.Lay(Effects + "/battle-fx-air-tracers.json") && Fine.Lay(Effects + "/battle-fx-air-fine.json");
	double Px = 0.0, WasPx = 0.0;
	Check(bFine && Fine.Find("air_guns.tracers.one_fan_px", Px) && Tracers.Find("air_guns.tracers.one_fan_px", WasPx) && Px < 0.7 * WasPx, "a far bullet is thinner", Said("%.1f pixels, before %.1f", Px, WasPx));
	if (bFine) PartFine(Now, Fine);
	std::printf("%s\n", Failures > 0 ? "FAILED" : "passed");
	return Failures > 0 ? 1 : 0;
}
