// The cloud's test of which bombers of a raid are drawn close to and whose own letters are laid next (Battle/AirNearest.h,
// AIR-SCENE.md item 136). Usage: air_nearest_test <Source/TheaterCommand>.
// N1 the nearest have the room, whoever came first; N2 no two change places back and forth; N3 the eye flies the length of a
// box of 48 and is never beside a plain one; N4 the order in which letters are laid, and that they are ready by the first cut;
// N5 a cut into the middle of a box: a few near shapes hung a frame, the nearest first; N6 the scene asks in these words (AirBattle.cpp, AirBattleHull.inl).

#include "Battle/AirNearest.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{
	int Checks = 0, Failed = 0;
	void Check(bool bGood, const std::string& What)
	{
		++Checks;
		if (!bGood)
		{
			++Failed;
			std::printf("FAIL: %s\n", What.c_str());
		}
	}

	std::vector<int> Taken(std::vector<AirNearest::Ask> Of, int Most)
	{
		std::vector<int> Keys;
		AirNearest::Take(Of, Most, Keys);
		std::sort(Keys.begin(), Keys.end());
		return Keys;
	}

	struct Ship
	{
		int Key;
		double X, Y, Z;
	};

	/** A box of 48 of about a raid's size: eight squadrons of six, lead, high and low, 30 m from wing to wing and 160 m from
	 * one squadron to the next. */
	std::vector<Ship> Box()
	{
		std::vector<Ship> Out;
		for (int K = 0; K < 48; ++K)
		{
			const int Squadron = K / 6, In = K % 6;
			Out.push_back(Ship{ 100 + K, -160.0 * (Squadron / 3) - 28.0 * (In / 3) - 14.0 * (In % 3), 110.0 * (Squadron % 3 - 1) + 30.0 * (In % 3 - 1), 45.0 * (Squadron % 3 - 1) + 8.0 * (In / 3) });
		}
		return Out;
	}

	std::string Text(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>());
	}

	int CountOf(const std::string& In, const std::string& What)
	{
		int Found = 0;
		for (size_t At = In.find(What); At != std::string::npos; At = In.find(What, At + What.size()))
		{
			++Found;
		}
		return Found;
	}
}

int main(int Argc, char** Argv)
{
	const std::string Source = Argc > 1 ? Argv[1] : ".";
	using AirNearest::Ask;

	// N1: the nearest, whoever came first
	{
		std::vector<Ask> Of;
		for (int K = 0; K < 48; ++K)
		{
			Of.push_back(Ask{ K, 290.0 - 6.0 * K, false }); // (the last keys are the nearest: by keys, as it was, they had none)
		}
		const std::vector<int> Keys = Taken(Of, 24);
		Check(Keys.size() == 24 && Keys.front() == 24 && Keys.back() == 47, "N1: 48 ask, 24 have room: the 24 nearest");
		Check(Taken(Of, 100).size() == 48, "N1: with room for all, all");
		Check(Taken(Of, 0).empty() && Taken(Of, -3).empty() && Taken({}, 24).empty(), "N1: none with no room, and none of none");
		std::vector<Ask> Back(Of.rbegin(), Of.rend());
		Check(Taken(Back, 24) == Keys, "N1: whatever order they are asked in");
		std::vector<Ask> Same;
		for (int K = 0; K < 30; ++K)
		{
			Same.push_back(Ask{ 29 - K, 120.0, false });
		}
		const std::vector<int> Even = Taken(Same, 24);
		Check(Even.size() == 24 && Even.front() == 0 && Even.back() == 23, "N1: all as far: by key, the same every frame");
		std::vector<int> Two = { 7 };
		AirNearest::Take(Of, 2, Two);
		Check(Two.size() == 3 && Two[0] == 7, "N1: a second lot is added to the first");
	}

	// N2: two as far as each other do not change places
	{
		std::set<int> Near = { 0 };
		int Changes = 0;
		for (int Frame = 0; Frame < 600; ++Frame)
		{
			const double Sway = 6.0 * std::sin(Frame * 0.21);
			const std::vector<int> Keys = Taken({ Ask{ 0, 100.0 + Sway, Near.count(0) > 0 }, Ask{ 1, 100.0 - Sway, Near.count(1) > 0 } }, 1);
			const std::set<int> Now(Keys.begin(), Keys.end());
			Changes += Now != Near ? 1 : 0;
			Near = Now;
		}
		Check(Changes == 0, "N2: two 100 m off that sway by 6 m never change places");
		Check(Taken({ Ask{ 0, 100.0, true }, Ask{ 1, 80.0, false } }, 1) == std::vector<int>{ 1 }, "N2: one clearly nearer takes the place");
		Check(Taken({ Ask{ 0, 100.0, true }, Ask{ 1, 90.0, false } }, 1) == std::vector<int>{ 0 }, "N2: one a little nearer does not");
		Check(!AirNearest::Wanted(false, false, 320.0) && AirNearest::Wanted(true, false, 320.0), "N2: from 300 m, and until 450 m once she is");
		Check(!AirNearest::Wanted(true, false, 460.0) && AirNearest::Wanted(true, true, 460.0) && !AirNearest::Wanted(false, true, 460.0), "N2: held with her bay open, and not begun for it");
	}

	// N3: along the whole box, 12 m over the right wing tips, at 60 pictures a second
	{
		const std::vector<Ship> Raid = Box();
		std::map<int, bool> Near;
		std::set<int> Ever, EverOld; // (those drawn near at some time; and by the rule before: the first 24 to be, for good)
		int Most = 0, MostChanged = 0, PlainBeside = 0, PlainBesideOld = 0, PlainNearer = 0, Flips = 0;
		std::map<int, int> Turned;
		for (int Frame = 0; Frame <= 1800; ++Frame)
		{
			const double X = 140.0 - 0.4 * Frame, Y = 60.0, Z = 30.0;
			std::vector<Ask> Of;
			std::map<int, double> AwayOf;
			for (const Ship& S : Raid)
			{
				const double Away = std::hypot(std::hypot(S.X - X, S.Y - Y), S.Z - Z);
				AwayOf[S.Key] = Away;
				if (AirNearest::Wanted(Near[S.Key], false, Away))
				{
					Of.push_back(Ask{ S.Key, Away, Near[S.Key] });
					if (EverOld.size() < 24)
					{
						EverOld.insert(S.Key);
					}
				}
			}
			const std::vector<int> Keys = Taken(Of, 24);
			double Furthest = 0.0;
			for (const int Key : Keys)
			{
				Furthest = std::max(Furthest, AwayOf[Key]);
			}
			int Changed = 0;
			for (const Ship& S : Raid)
			{
				const bool bNow = std::binary_search(Keys.begin(), Keys.end(), S.Key);
				Changed += bNow && !Near[S.Key] ? 1 : 0;
				Turned[S.Key] += Frame > 0 && bNow != Near[S.Key] ? 1 : 0;
				Near[S.Key] = bNow;
				if (bNow)
				{
					Ever.insert(S.Key);
				}
				PlainNearer += Keys.size() == 24 && !bNow && AwayOf[S.Key] < Furthest * AirNearest::Hold ? 1 : 0;
				PlainBeside += AwayOf[S.Key] < 90.0 && !bNow ? 1 : 0;
				PlainBesideOld += AwayOf[S.Key] < 90.0 && EverOld.count(S.Key) == 0 ? 1 : 0;
			}
			Most = std::max(Most, static_cast<int>(Keys.size()));
			MostChanged = Frame > 0 ? std::max(MostChanged, Changed) : MostChanged;
		}
		for (const auto& Each : Turned)
		{
			Flips = std::max(Flips, Each.second);
		}
		std::printf("N3: along a box of 48: at most %d drawn close to at once, %d of 48 at some time; none plain within 90 m (%d pictures of a bomber), before %d; at most %d taken up in one picture and %d changes of one bomber\n",
			Most, static_cast<int>(Ever.size()), PlainBeside, PlainBesideOld, MostChanged, Flips);
		Check(Most == 24, "N3: the room is used, and never more of it");
		Check(PlainBeside == 0, "N3: none within 90 m of the eye is on her plain shape");
		Check(PlainBesideOld > 1000, "N3: by the rule before there were many (or this flight tells nothing)");
		Check(PlainNearer == 0, "N3: none on her plain shape is clearly nearer than one that is drawn close to");
		Check(Ever.size() > 40, "N3: nearly the whole box is drawn close to at some time (the far side of its middle never is among the 24 nearest)");
		Check(MostChanged <= 3, "N3: they are taken up a few at a time");
		Check(Flips <= 2, "N3: each comes near once and leaves once");
	}

	// N4: whose letters first, and when they are there
	{
		using AirNearest::Before;
		using AirNearest::MayBegin;
		Check(Before(false, 200.0, true, 10.0) && !Before(true, 10.0, false, 200.0), "N4: one drawn close to before any laid ahead");
		Check(Before(false, 10.0, false, 20.0) && !Before(false, 20.0, false, 10.0) && Before(true, 10.0, true, 20.0) && !Before(true, 20.0, true, 10.0), "N4: of the same kind the nearer");
		Check(!Before(false, 10.0, false, 10.0), "N4: an order (none before its own like)");
		Check(MayBegin(false, 0, 2) && MayBegin(false, 1, 2) && !MayBegin(false, 2, 2), "N4: two at once for those close to");
		Check(MayBegin(true, 0, 2) && !MayBegin(true, 1, 2), "N4: one at a time ahead of need");
		// (a raid of 48, none of them near: each laid in 0.15 s on one thread, the longest of the Mac's logs of 24 December 2026,
		// and a mesh every fourth picture at 60 a second)
		double At = 0.0, MeshAt = 0.0;
		for (int K = 0; K < 48; ++K)
		{
			At += 0.15;
			MeshAt = std::max(MeshAt + 4.0 / 60.0, At);
		}
		std::printf("N4: a raid of 48 has all its letters %.1f s after the first is begun\n", MeshAt);
		Check(MeshAt < 8.0, "N4: a raid's letters are all laid within 8 s, one at a time");
	}

	// N5: a cut into the middle of a box
	{
		const std::vector<Ship> Raid = Box();
		std::map<int, bool> Near, Made;
		int Frames = 0, MostHung = 0;
		std::vector<int> First;
		for (size_t Got = 0; Got < 24 && Frames < 20; ++Frames)
		{
			std::vector<Ask> Of;
			for (const Ship& S : Raid)
			{
				Of.push_back(Ask{ S.Key, std::hypot(std::hypot(S.X + 100.0, S.Y - 10.0), S.Z), Near[S.Key], Made[S.Key] });
			}
			const std::vector<Ask> Asked = Of;
			const std::vector<int> Keys = Taken(Of, 24);
			int Hung = 0;
			for (const Ship& S : Raid)
			{
				Near[S.Key] = std::binary_search(Keys.begin(), Keys.end(), S.Key);
				Hung += Near[S.Key] && !Made[S.Key] ? 1 : 0;
				Made[S.Key] = Made[S.Key] || Near[S.Key];
			}
			MostHung = std::max(MostHung, Hung);
			Got = Keys.size();
			if (Frames == 0)
			{
				First = Keys;
				std::vector<Ask> All = Asked;
				for (Ask& Each : All)
				{
					Each.bMade = true;
				}
				Check(First == Taken(All, AirNearest::HungAtOnce), "N5: the first picture has the nearest of them");
			}
		}
		std::printf("N5: a cut into a box: %d hung a picture at most, all 24 near by picture %d\n", MostHung, Frames);
		Check(MostHung == AirNearest::HungAtOnce && Frames == 4, "N5: six a picture, two dozen within four");
	}

	// N6: the scene's side
	{
		const std::string Scene = Text(Source + "/Battle/AirBattle.cpp"), Hull = Text(Source + "/Battle/AirBattleHull.inl");
		Check(!Scene.empty() && !Hull.empty(), "N6: the scene's source is read");
		const size_t Room = Scene.find("NearRoomFor(Drawn, EyeAt);"), Loop = Scene.find("for (const AirShow::PlaneOut& P : Drawn)", Room);
		Check(Room != std::string::npos && Loop != std::string::npos && Loop - Room < 260, "N6: the room is given out just before the frame's aircraft are drawn");
		Check(CountOf(Scene, "NearRoomFor(") == 1 && CountOf(Hull, "NearRoomFor(") == 1, "N6: once a frame");
		Check(Scene.find("(bRidden || (AirNearest::Wanted(Lit->bNear || FarStruck(*Lit, P.Key), Lit->bBay && P.Bay > 0.0, NearAway(*Lit, Away)) && B17FineNearRoom(*Lit, P.Key)))") != std::string::npos, "N6: the ridden one always, the others by Wanted and the room");
		Check(Hull.find("std::sort(NearKeys.begin(), NearKeys.end());") != std::string::npos && Scene.find("std::binary_search(NearKeys.begin(), NearKeys.end(), Key)") != std::string::npos, "N6: the keys are in order where they are looked up");
		Check(CountOf(Hull, "AirNearest::Before(") == 1 && CountOf(Hull, "AirNearest::MayBegin(") == 1, "N6: letters begun in this order");
		Check(Hull.find("State->bWarming || LandPainting.IsValid() || HomePainting.IsValid()") != std::string::npos, "N6: none ahead while the opening's pictures are painted");
	}

	// N7: through a film shot's long lens she is near by how near she looks
	{
		const double Half = std::acos(-1.0) / 360.0;
		const auto Enlarged = [Half](double Lens) { return std::tan(55.0 * Half) / std::tan(Lens * Half); };
		const auto Near = [&Enlarged](bool bNear, double Away, double Lens) { return AirNearest::Wanted(bNear, false, AirNearest::Seen(Away, Enlarged(Lens))); };
		std::printf("N7: drawn close to from %.0f m at 55 degrees, %.0f m at 34, %.0f m at 18\n", AirNearest::FromM,
			AirNearest::FromM * AirNearest::FromM / AirNearest::Seen(AirNearest::FromM, Enlarged(34.0)), AirNearest::FromM * AirNearest::FromM / AirNearest::Seen(AirNearest::FromM, Enlarged(18.0)));
		Check(Near(false, 299.0, 55.0) && !Near(false, 301.0, 55.0) && Near(true, 449.0, 55.0) && !Near(true, 451.0, 55.0), "N7: the battle's own lens: as before");
		Check(!Near(false, 301.0, 90.0) && Near(false, 299.0, 90.0), "N7: a wider lens takes nothing away");
		Check(Near(false, 320.0, 34.0) && Near(false, 500.0, 34.0) && !Near(false, 520.0, 34.0), "N7: the look back's lens as it opens: the bomber 320 m off has her letter");
		Check(Near(false, 599.0, 18.0) && !Near(false, 601.0, 18.0) && !Near(false, 601.0, 5.0), "N7: and no farther than twice as far, however long the lens");
		const std::string Scene = Text(Source + "/Battle/AirBattle.cpp"), Hull = Text(Source + "/Battle/AirBattleHull.inl");
		const size_t Lens = Scene.find("NearLens = bNearByLens ? Enlarged : 1.0;"), Room = Scene.find("NearRoomFor(Drawn, EyeAt);");
		Check(Lens != std::string::npos && Room != std::string::npos && Lens < Room, "N7: this frame's lens is known before the room is given out");
		Check(Hull.find("Made->bBay && P.Bay > 0.0, NearAway(*Made, Away)) && NearShared(*Made))") != std::string::npos, "N7: the room and the drawing ask with one distance");
	}

	std::printf("air_nearest_test: %d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
