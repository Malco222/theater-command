// Guns that are hit stay silent (Field::bGunsOut; 26 December 2026, the owner: "if a gun is hit it is then out of commission
// and cant keep shooting"): the battles recorded with the rule on, played through the show, and the show asked of every ship and
// every salvo whether the picture keeps to it. No engine. Usage: sea_guns_test recording.json ... (run.sh hands it all of them;
// one whose field does not have the rule is only played far enough to see that nothing of this shows in it). And the rounds of the
// guns along the ships' sides (SideRound), which only miss. And the dye in the big guns' shells (Battle/SeaDye.h).
#include "Battle/NavyKin.h"
#include "Battle/SeaDye.h"
#include "Battle/SeaFeed.h"
#include "Battle/SeaShow.h"
#include "Battle/ShipTurrets.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int Passes = 0, Failures = 0;

	void Check(bool bIs, const std::string& What)
	{
		++(bIs ? Passes : Failures);
		if (!bIs) std::printf("  FAILED: %s\n", What.c_str());
	}

	std::string S(double V)
	{
		char Text[32];
		std::snprintf(Text, sizeof Text, "%.2f", V);
		return Text;
	}

	int Bits(unsigned Of)
	{
		int N = 0;
		for (; Of; Of &= Of - 1) ++N;
		return N;
	}

	/** A ship's turrets as a model of hers might have them: four on a line, two and two, B and X stepped up. */
	std::vector<SeaShow::GunMount> Four()
	{
		using M = SeaShow::GunMount;
		return { M{ 0.30, 0.0, 8.0, 0.0, -145.0, 145.0 }, M{ 0.20, 0.0, 11.0, 0.0, -145.0, 145.0 }, M{ -0.24, 0.0, 11.0, 180.0, -145.0, 145.0 }, M{ -0.34, 0.0, 8.0, 180.0, -145.0, 145.0 } };
	}

	void Play(const std::string& Path, bool bOwnModels)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream Text;
		Text << In.rdbuf();
		SeaFeed::Recording Rec;
		std::string Error;
		if (!SeaFeed::ReadRecording(Text.str(), Rec, Error) || Rec.Views.empty())
		{
			Check(false, Path + ": not read: " + Error);
			return;
		}
		const bool bOn = Rec.Board.bGunsOut;
		if (!bOn && bOwnModels) return;
		std::string Name = Path.substr(Path.find_last_of('/') + 1) + (bOwnModels ? " (four turrets each)" : "");
		SeaShow::Show Show(Rec.Seed ? Rec.Seed : 239);
		Show.SetField(Rec.Board);
		Show.SetMine(SeaFeed::SideOf(Rec.Views.front().Head.Me));
		Show.Eye = SeaShow::Vec(Rec.Board.Size * 0.5, Rec.Board.Size * 0.5 - 3000.0, 900.0);

		// By piece: the turrets the battle has said are out, over the whole fight, but for those of its last seconds, which may
		// still wait for their shell as the recording ends.
		std::map<int, int> ToldOf, Waits;
		const double Ends = Rec.Views.back().Head.T;
		for (const SeaFeed::Frame& F : Rec.Views)
			for (const SeaShow::Event& E : F.Events)
				if (E.What == "sea:turret") (E.T < Ends - 21.0 ? ToldOf : Waits)[E.Unit] += static_cast<int>(E.Turrets.Which.size());
		int Told = 0;
		for (const auto& Pair : ToldOf) Told += Pair.second;

		std::map<int, unsigned> Was;             // by ship: her turrets out a frame ago
		std::map<int, int> OutOf;                // by piece: turrets the picture has put out
		std::set<int> Knows;
		std::map<int, double> OutSince;          // by ship: when her last working turret went
		int Salvos = 0, FromNone = 0, Beyond = 0, Revived = 0, Unseen = 0, OnGun = 0, Apart = 0, Late = 0, Lame = 0, Partly = 0, Frames = 0;
		size_t Taken = 0;
		for (double T = Rec.Views.front().Head.T; T <= Rec.Views.back().Head.T + 1e-6 && (bOn || Frames < 400); T += 0.1, ++Frames)
		{
			while (Taken < Rec.Views.size() && (Taken < 2 || Rec.Views[Taken].Head.T <= T + 6.0))
			{
				const SeaFeed::Frame& F = Rec.Views[Taken++];
				Show.Take(F.Head.T, F.Pieces, F.Events, F.bZones ? &F.Zones : nullptr, F.Head.Contact);
			}
			Show.Effects.clear();
			Show.Advance(T);
			for (const SeaShow::ShipOut& Ship : Show.Ships())
			{
				if (bOwnModels && Ship.Class != "ss" && Ship.Class != "mv" && Knows.insert(Ship.Key).second) Show.SetTurrets(Ship.Key, Four());
			}
			std::map<int, std::vector<SeaShow::Vec>> Struck;
			for (const SeaShow::Fx& E : Show.Effects)
			{
				if (E.Kind == SeaShow::FxKind::ShellHit && E.bOnGun)
				{
					++OnGun;
					Struck[E.Key].push_back(E.At);
				}
			}
			std::map<int, int> Seen;
			for (const SeaShow::Fx& E : Show.Effects)
			{
				if (E.Kind != SeaShow::FxKind::GunOut) continue;
				++Seen[E.Key];
				++OutOf[E.Key / 64];
				if (E.What.empty()) { ++Late; continue; }
				double Near = 1e9;
				for (const SeaShow::Vec& At : Struck[E.Key]) Near = std::min(Near, (At - E.At).Length());
				// (the shell that did it lands on that turret, or, where one of the battle's stands for two of hers, on the other)
				Apart += Near > 0.01 && Seen[E.Key] == 1 ? 1 : 0;
			}
			for (const SeaShow::ShipOut& Ship : Show.Ships())
			{
				const unsigned Before = Was.count(Ship.Key) ? Was[Ship.Key] : 0u;
				Revived += (Before & ~Ship.GunsOut) != 0u ? 1 : 0;
				Unseen += Bits(Ship.GunsOut & ~Before) != (Seen.count(Ship.Key) ? Seen[Ship.Key] : 0) ? 1 : 0;
				Was[Ship.Key] = Ship.GunsOut;
				if (Bits(Ship.GunsOut) > 0 && Ship.Doing == SeaShow::Fate::Line) ++Partly;
			}
			for (const SeaShow::Fx& E : Show.Effects)
			{
				if (E.Kind != SeaShow::FxKind::Salvo) continue;
				const SeaShow::ShipOut* Ship = Show.Ship(E.Key);
				if (!Ship || Ship->Class == "ss" || Ship->Class == "mv" || Ship->Doing != SeaShow::Fate::Line) continue;
				++Salvos;
				if (!bOwnModels) continue;
				const SeaShow::ShipOut* At = Ship->Aim >= 0 ? Show.Ship(Ship->Aim) : nullptr;
				if (!At) continue;
				const double Off = std::atan2(At->At.X - Ship->At.X, At->At.Y - Ship->At.Y) * 180.0 / 3.14159265358979 - Ship->Heading;
				int Fires = 0, K = 0;
				for (const SeaShow::GunMount& M : Four())
				{
					bool bCan = false;
					// (the ship is drawn a little after she fired: two degrees either way)
					ShipTurrets::WantOf(ShipTurrets::Mount{ M.Rest, M.Least - 2.0, M.Most + 2.0 }, Off, 0.0, bCan);
					Fires += bCan && !(Ship->GunsOut >> K & 1u) ? 1 : 0;
					++K;
				}
				FromNone += Fires == 0 ? 1 : 0;
				Lame += Bits(Ship->GunsOut) > 0 ? 1 : 0;
			}
		}
		(void)Beyond;
		int Out = 0;
		for (const auto& Pair : OutOf) Out += Pair.second;
		if (!bOn)
		{
			Check(Out == 0 && OnGun == 0 && Told == 0, Name + ": without the rule no turret goes out");
			return;
		}
		std::printf("%s: %d turrets told, %d put out (%d by a shell that is seen, %d without), %d salvos, %d by ships with some of theirs gone\n",
			Name.c_str(), Told, Out, OnGun, Late, Salvos, Lame);
		Check(Told > 10, Name + ": the battle puts turrets out");
		// (on models with fewer of them than the battle counts, a turret may stand for two: then somewhat fewer)
		for (const auto& Pair : ToldOf)
			Check((bOwnModels ? OutOf[Pair.first] * 3 >= Pair.second * 2 : OutOf[Pair.first] >= Pair.second) && OutOf[Pair.first] <= Pair.second + Waits[Pair.first] + (bOwnModels ? 1 : 0),
				Name + ": piece " + S(Pair.first) + " has " + S(OutOf[Pair.first]) + " out for " + S(Pair.second) + " told");
		Check(Revived == 0, Name + ": a turret that is out works again, " + S(Revived) + " times");
		Check(Unseen == 0, Name + ": a turret went out without its GunOut, or the other way about, " + S(Unseen) + " times");
		Check(Apart == 0, Name + ": the shell that put it out landed elsewhere, " + S(Apart) + " times");
		Check(OnGun * 2 > Out, Name + ": at least half are put out by a shell that is seen to land there: " + S(OnGun) + " of " + S(Out));
		Check(FromNone == 0, Name + ": a ship fired with no turret that works and can point there, " + S(FromNone) + " times");
		Check(Partly > 0, Name + ": ships fight on with some of their guns gone");
		if (bOwnModels) Check(Lame > 0, Name + ": and fire with those that are left");
	}

	/** Which ship's shells are dyed, and that no two ships of a battle have one dye. */
	void Dyes()
	{
		for (const std::string Navy : { "USA", "UK", "FRA", "JAP" })
		{
			const std::vector<std::string>& Has = SeaDye::Of(Navy);
			Check(Has.size() == 6 && std::set<std::string>(Has.begin(), Has.end()).size() == 6, "dyes: six of its own, " + Navy);
		}
		SeaDye::Loads Loads;
		const std::string First = Loads.For(1, "bb", "UK", 381.0), Second = Loads.For(2, "bb", "UK", 381.0), Foe = Loads.For(3, "bb", "JAP", 410.0);
		Check(First == "red" && Second == "yellow", "dyes: each ship her own, " + First + " and " + Second);
		Check(Foe == "pink", "dyes: the enemy one that is not taken, " + Foe);
		Check(Loads.For(1, "bb", "UK", 381.0) == First && Loads.Has(1) == First && Loads.Has(9).empty(), "dyes: she keeps hers");
		Check(Loads.For(4, "bb", "GER", 380.0).empty() && Loads.For(5, "ca", "ITA", 203.0).empty() && Loads.For(6, "ca", "SOV", 180.0).empty(), "dyes: none in a German, Italian or Soviet shell");
		Check(Loads.For(7, "bb", "JAP", 460.0).empty() && Loads.For(8, "dd", "USA", 127.0).empty(), "dyes: none in a 46 cm shell or a destroyer's");
		int White = 0;
		for (int K = 10; K < 16; ++K) White += Loads.For(K, "ca", "USA", 203.0).empty() ? 1 : 0;
		Check(White == 3, "dyes: six ships' and no more, " + S(White));
	}

	/** The same in a battle as it is recorded: what falls in the sea says what it was loaded with. */
	void DyedFalls(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream Text;
		Text << In.rdbuf();
		SeaFeed::Recording Rec;
		std::string Error;
		if (!SeaFeed::ReadRecording(Text.str(), Rec, Error) || Rec.Views.empty()) return; // (Play has said so)
		SeaShow::Show Show;
		Show.SetField(Rec.Board);
		Show.SetMine(SeaFeed::SideOf(Rec.Views.front().Head.Me));
		const std::string Name = Path.substr(Path.find_last_of('/') + 1);
		std::map<int, std::pair<std::string, std::string>> Who; // (each ship: her class, her navy)
		for (const SeaFeed::Frame& F : Rec.Views)
		{
			for (const auto& P : F.Pieces) Who[P.Id] = { P.Class, NavyKin::ShipsOf(P.Nation) };
		}
		size_t Taken = 0;
		int Frames = 0, Falls = 0, Dyed = 0, Odd = 0;
		std::set<std::string> Seen;
		for (double T = Rec.Views.front().Head.T; T <= Rec.Views.back().Head.T + 1e-6 && Frames < 9000; T += 0.1, ++Frames)
		{
			for (; Taken < Rec.Views.size() && (Taken < 2 || Rec.Views[Taken].Head.T <= T + 6.0); ++Taken)
			{
				const SeaFeed::Frame& F = Rec.Views[Taken];
				Show.Take(F.Head.T, F.Pieces, F.Events, F.bZones ? &F.Zones : nullptr, F.Head.Contact);
			}
			Show.Eye = SeaShow::Vec(Rec.Board.Size * 0.5, Rec.Board.Size * 0.5 - 3000.0, 900.0);
			Show.Effects.clear();
			Show.Advance(T);
			for (const SeaShow::Fx& E : Show.Effects)
			{
				if (E.Kind != SeaShow::FxKind::Splash) continue;
				++Falls;
				if (E.Text.empty()) continue;
				++Dyed;
				Seen.insert(E.Text);
				Odd += SeaDye::Of("USA").end() == std::find(SeaDye::Of("USA").begin(), SeaDye::Of("USA").end(), E.Text) ? 1 : 0;
			}
		}
		size_t Loaded = 0;
		for (const auto& One : Who)
		{
			Loaded += (One.second.first == "bb" || One.second.first == "ca") && !SeaDye::Of(One.second.second).empty() ? 1 : 0;
		}
		Check(Odd == 0, Name + ": dyes: one that nobody has, " + S(Odd));
		Check(Seen.size() <= std::min<size_t>(6, Loaded), Name + ": dyes: more colours than ships that carry them, " + S(static_cast<double>(Seen.size())) + " of " + S(static_cast<double>(Loaded)));
		Check(Loaded || Dyed == 0, Name + ": dyes: coloured water, and no ship with a dye");
		std::printf("  %s: dyes: %zu ships that carry them, %d of %d columns, %zu colours\n", Name.c_str(), Loaded, Dyed, Falls, Seen.size());
	}

	/** The rounds of the guns along the ships' sides (Show::SideRound; row seasideguns): the battle twice, once with every ship
	 * that is laid on another firing at it so besides. All that they may do to the picture is to miss. bFilmed: with the room for
	 * columns that the game gives them where each is a film (ColumnRoom::Filmed). */
	void SideRounds(const std::string& Path, bool bFilmed)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream Text;
		Text << In.rdbuf();
		SeaFeed::Recording Rec;
		std::string Error;
		if (!SeaFeed::ReadRecording(Text.str(), Rec, Error) || Rec.Views.empty()) return; // (Play has said so)
		const std::string Name = Path.substr(Path.find_last_of('/') + 1) + (bFilmed ? " (filmed columns)" : "");
		SeaShow::Show With(239), Without(239);
		for (SeaShow::Show* Each : { &With, &Without })
		{
			Each->SetField(Rec.Board);
			Each->SetMine(SeaFeed::SideOf(Rec.Views.front().Head.Me));
			if (bFilmed) Each->Columns.Filmed();
		}
		size_t Taken = 0;
		int Frames = 0, Fired = 0, Differ = 0, OnShips = 0, Main = 0, MainLeft = 0;
		double Nearest = 1e9, Farthest = 0.0;
		for (double T = Rec.Views.front().Head.T; T <= Rec.Views.back().Head.T + 1e-6 && Frames < 9000; T += 0.1, ++Frames)
		{
			for (; Taken < Rec.Views.size() && (Taken < 2 || Rec.Views[Taken].Head.T <= T + 6.0); ++Taken)
			{
				const SeaFeed::Frame& F = Rec.Views[Taken];
				for (SeaShow::Show* Each : { &With, &Without }) Each->Take(F.Head.T, F.Pieces, F.Events, F.bZones ? &F.Zones : nullptr, F.Head.Contact);
			}
			for (SeaShow::Show* Each : { &With, &Without })
			{
				Each->Eye = SeaShow::Vec(Rec.Board.Size * 0.5, Rec.Board.Size * 0.5 - 3000.0, 900.0);
				Each->Effects.clear();
				Each->Advance(T);
			}
			// (all but the columns of water: the same, in the same order)
			std::vector<const SeaShow::Fx*> A, B;
			for (const SeaShow::Fx& E : With.Effects) if (E.Kind != SeaShow::FxKind::Splash) A.push_back(&E);
			for (const SeaShow::Fx& E : Without.Effects) if (E.Kind != SeaShow::FxKind::Splash) B.push_back(&E);
			bool bSame = A.size() == B.size() && With.Ships().size() == Without.Ships().size();
			for (size_t K = 0; bSame && K < A.size(); ++K) bSame = A[K]->Kind == B[K]->Kind && A[K]->Key == B[K]->Key && (A[K]->At - B[K]->At).Length() < 1e-9;
			for (size_t K = 0; bSame && K < With.Ships().size(); ++K)
			{
				const SeaShow::ShipOut &X = With.Ships()[K], &Y = Without.Ships()[K];
				bSame = X.Key == Y.Key && (X.At - Y.At).Length() < 1e-9 && X.Doing == Y.Doing && X.Aim == Y.Aim && X.GunsOut == Y.GunsOut && std::fabs(X.FiredAt - Y.FiredAt) < 1e-9;
			}
			Differ += bSame ? 0 : 1;
			std::set<std::pair<double, double>> Hers;
			for (const SeaShow::Fx& E : Without.Effects)
			{
				if (E.Kind == SeaShow::FxKind::Splash) Hers.insert({ E.At.X, E.At.Y });
			}
			Main += static_cast<int>(Hers.size());
			for (const SeaShow::Fx& E : With.Effects)
			{
				if (E.Kind != SeaShow::FxKind::Splash) continue;
				if (Hers.count({ E.At.X, E.At.Y })) { ++MainLeft; continue; }
				double Off = 1e9;
				for (const SeaShow::ShipOut& Ship : With.Ships())
				{
					const SeaShow::Vec By = E.At - Ship.At;
					const double Course = Ship.Heading * 3.14159265358979 / 180.0, Along = By.X * std::sin(Course) + By.Y * std::cos(Course), Across = By.X * std::cos(Course) - By.Y * std::sin(Course);
					OnShips += Ship.Doing != SeaShow::Fate::Gone && std::fabs(Along) < Ship.Long * 0.48 && std::fabs(Across) < Ship.Beam * 0.45 ? 1 : 0;
					Off = std::min(Off, std::hypot(By.X, By.Y));
				}
				Nearest = std::min(Nearest, Off);
				Farthest = std::max(Farthest, Off);
			}
			if (Frames % 20 == 0)
			{
				for (const SeaShow::ShipOut& Ship : With.Ships())
				{
					const SeaShow::ShipOut* On = Ship.Aim >= 0 ? With.Ship(Ship.Aim) : nullptr;
					if (!On || Ship.Class == "ss" || Ship.Class == "dd") continue;
					With.SideRound(Ship.Key, On->Key, Ship.Class == "bb" ? 150.0 : 100.0, std::hypot(On->At.X - Ship.At.X, On->At.Y - Ship.At.Y) / 560.0 + 0.4);
					++Fired;
				}
			}
		}
		const int Splashes = With.Checked().SideSplashes;
		std::printf("%s: %d rounds of the side guns, %d splashes of theirs, %.0f to %.0f m from the nearest ship; %d of the battle's own %d are left\n", Name.c_str(), Fired, Splashes, Nearest, Farthest, MainLeft, Main);
		if (Fired < 50) return;
		Check(Differ == 0, Name + ": the side guns change nothing of the battle but its splashes: " + S(Differ) + " frames differ");
		Check(Splashes > Fired / (bFilmed ? 10 : 100) && Splashes <= Fired, Name + ": their rounds throw up water, " + S(Splashes) + " for " + S(Fired));
		Check(OnShips == 0, Name + ": and none on a ship, " + S(OnShips));
		Check(Farthest < 900.0, Name + ": round the ship they are fired at, " + S(Farthest) + " m at the farthest");
		Check(MainLeft == Main, Name + ": the big guns' columns keep their room, " + S(MainLeft) + " of " + S(Main));
	}

	/** The battle's turrets on models that have more or fewer than it counts, and those the scene's own bursts strike. */
	void OnModels()
	{
		SeaShow::Field F;
		F.bGunsOut = true;
		F.Size = 24000.0;
		auto Piece = [](int Id, int Side, double Y) { SeaShow::Piece P; P.Id = Id; P.Side = Side; P.Class = "bb"; P.Nation = Side ? "GER" : "USA"; P.X = 12000.0; P.Y = Y; P.Ships0 = P.Ships = 1; P.Str = 1.0; P.State = "steady"; P.Speed = 10.0; P.Face = 1.5707963; return P; };
		using M = SeaShow::GunMount;
		// (as Arizona's file: two forward, two aft, where the battle counts two and one)
		const std::vector<M> Hers{ M{ -0.37, 0.0, 8.0, 180.0, -130.0, 130.0 }, M{ 0.31, 0.0, 8.0, 0.0, -135.0, 135.0 }, M{ 0.22, 0.0, 12.0, 0.0, -90.0, 90.0 }, M{ -0.27, 0.0, 11.0, 180.0, -145.0, 145.0 } };
		auto Told = [](int Unit, double T, std::vector<int> Which) { SeaShow::Event E; E.What = "sea:turret"; E.Unit = Unit; E.T = T; E.Turrets.Of = 3; E.Turrets.Fore = 2; E.Turrets.Which = std::move(Which); return E; };
		auto Fresh = [&](std::vector<SeaShow::Event> Events, int Struck, bool bModel) -> unsigned
		{
			SeaShow::Show Show(7);
			Show.SetField(F);
			const std::vector<SeaShow::Piece> Both{ Piece(1, 0, 6000.0), Piece(2, 1, 21000.0) };
			Show.Take(0.0, Both, {}, nullptr, -1.0);
			Show.Take(60.0, Both, Events, nullptr, -1.0);
			Show.Advance(0.1);
			if (bModel) Show.SetTurrets(64, Hers);
			if (Struck >= 0) Show.TurretStruck(64, Struck);
			for (double T = 0.2; T <= 60.0; T += 0.1) Show.Advance(T);
			if (!bModel) Show.SetTurrets(64, Hers);
			Show.Take(62.0, Both, {}, nullptr, -1.0);
			Show.Advance(60.5);
			const SeaShow::ShipOut* Ship = Show.Ship(64);
			return Ship ? Ship->GunsOut : ~0u;
		};
		Check(Fresh({}, -1, true) == 0u, "models: none out untold");
		Check(Fresh({ Told(1, 5.0, { 0 }) }, -1, true) == 0b0010u, "models: the battle's first forward turret is her foremost");
		Check(Fresh({ Told(1, 5.0, { 1 }) }, -1, true) == 0b0100u, "models: its second, the one behind");
		Check(Fresh({ Told(1, 5.0, { 2 }) }, -1, true) == 0b1001u, "models: its one aft turret stands for both of hers");
		Check(Fresh({ Told(1, 5.0, { 0, 1, 2 }) }, -1, true) == 0b1111u, "models: all of the battle's, all of hers");
		Check(Fresh({}, 1, true) == 0b0010u, "models: one the scene's burst struck is out");
		Check(Fresh({ Told(1, 5.0, { 1 }) }, 1, true) == 0b0010u, "models: and stands for the next the battle tells that looks the same way");
		Check(Fresh({ Told(1, 5.0, { 2 }) }, 1, true) == 0b1011u, "models: not for one that looks the other");
		Check(Fresh({ Told(1, 5.0, { 2 }) }, -1, false) == 0b1001u, "models: told to the show late, hers take over what was out at the usual places");
	}

	/** How one that is out stands: still from then on, a few degrees aside, within its limits, its guns low or stuck. */
	void Stands()
	{
		using namespace ShipTurrets;
		const std::vector<Mount> Mounts{ Mount{ 0.0, -145.0, 145.0 }, Mount{ 0.0, -145.0, 145.0 }, Mount{ 180.0, -145.0, 145.0 } };
		int Low = 0, Back = 0, Aside = 0, Moves = 0, Fires = 0, Dumb = 0;
		double Most = 0.0;
		constexpr int Ships = 400;
		for (int Key = 0; Key < Ships; ++Key)
		{
			Battery Hers;
			std::vector<Shot> Fired;
			Told In;
			In.bAim = true;
			In.Key = Key;
			double Rests = 0.0, Lift = 0.0;
			for (int K = 0; K < 1200; ++K)
			{
				In.T = 0.05 * K;
				In.Bearing = 70.0 + 20.0 * std::sin(0.05 * In.T);
				In.FiredAt = In.T >= 5.0 ? 5.0 + 20.0 * std::floor((In.T - 5.0) / 20.0) : -1.0;
				In.Out = In.T >= 22.0 ? 0b010u : 0u;
				const double WasAt = Hers.Turrets.size() == 3 ? Hers.Turrets[1].Off : 0.0;
				Step(Hers, Mounts, In, 4.0, 0.3, Fired);
				for (const Shot& One : Fired) if (In.T >= 22.0) { ++(One.Which == 1 ? Dumb : Fires); }
				if (In.T >= 22.0 && In.T < 22.04) Rests = WasAt;
				if (In.T > 23.0) Moves += std::fabs(Hers.Turrets[1].Off - WasAt) > 1e-9 ? 1 : 0;
			}
			const double By = std::fabs(Hers.Turrets[1].Off - Rests);
			Aside += By > 1.0 ? 1 : 0;
			Most = std::max(Most, By);
			Lift = LiftOf(Hers.Turrets[1], Key, 1, In.T, 12.0, -3.0);
			Low += Lift < -2.9 ? 1 : 0;
			Check(Lift >= -3.0 - 1e-9 && Lift <= 18.0, "stands: its guns within their lift, " + S(Lift));
			Back += BackOfOut(Hers.Turrets[1], Key, 1, In.T) > 0.5 ? 1 : 0;
		}
		Check(Dumb == 0, "stands: one that is out fires, " + S(Dumb) + " times");
		Check(Fires == Ships * 4, "stands: the two others fire on, " + S(Fires));
		Check(Moves == 0, "stands: it turns no more, " + S(Moves));
		Check(Aside == Ships && Most <= KnockedMost + 1e-9, "stands: knocked aside, at most " + S(Most));
		Check(Low > Ships * 0.6 && Low < Ships * 0.8, "stands: most hang low, " + S(Low));
		Check(Back > Ships * 0.25 && Back < Ships * 0.45, "stands: some stay run back, " + S(Back));

		// (every turret out: no flash at all, not even from the nearest)
		Battery Dead;
		std::vector<Shot> Fired;
		Told In;
		In.bAim = true;
		In.Out = 0b111u;
		int Any = 0;
		for (int K = 0; K < 400; ++K)
		{
			In.T = 0.05 * K;
			In.FiredAt = In.T >= 5.0 ? 5.0 : -1.0;
			Step(Dead, Mounts, In, 4.0, 0.3, Fired);
			Any += static_cast<int>(Fired.size());
		}
		Check(Any == 0, "stands: with all of them out none flashes");
	}
}

int main(int Argc, char** Argv)
{
	OnModels();
	Stands();
	Dyes();
	for (int K = 1; K < Argc; ++K)
	{
		Play(Argv[K], false);
		Play(Argv[K], true);
		SideRounds(Argv[K], false);
		SideRounds(Argv[K], true);
		DyedFalls(Argv[K]);
	}
	std::printf("%d checks: %d passed, %d failed\n", Passes + Failures, Passes, Failures);
	std::printf(Failures ? "SOME CHECKS FAILED\n" : "ALL CHECKS PASSED\n");
	return Failures ? 1 : 0;
}
