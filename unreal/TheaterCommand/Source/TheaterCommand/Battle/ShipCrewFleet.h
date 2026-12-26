#pragma once

#include "Battle/ShipCrewCore.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

/**
 * The crews of all a scene's ships (the row "deckcrew", Battle/DECK-CREW.md): which ships are near enough to the eye to show
 * their men, how finely each man is drawn, and where he stands in the scene now and stood a frame ago.
 *
 * A crew is worked out only while she is near enough to see it. What happens to a ship meanwhile is kept with its time, so
 * that one who comes into sight ten minutes after she was struck shows the men of that moment: her crew is played on from
 * the first blow in short steps. The same where the scene's clock leaps or runs back.
 *
 * The scene (Battle/ShipCrew, on the stage the sea and the air battles share) says how each ship lies and draws what comes
 * out; Tools/ship_crew/run.sh checks this without it. Plain C++, no Unreal types. The scene's frame: metres, z up, its x and y as
 * they are there (a man's Ahead and Up are given in it, and his right hand is the scene's own affair).
 */
namespace ShipCrew
{
	/** How a ship, or one part of her, lies in the scene: where amidships at her waterline is, and her own ways there. */
	struct Frame
	{
		Place At;
		Place Ahead { 1.0, 0.0, 0.0 }, Starboard { 0.0, 1.0, 0.0 }, Up { 0.0, 0.0, 1.0 };
		Place Point(const Place& P) const;
		Place Way(const Place& W) const;
		/** The world's vertical in her own frame. */
		Place Vertical() const { return { Ahead.Z, Starboard.Z, Up.Z }; }
	};
	/** A turret's house, for the men who stand on it. */
	struct House
	{
		Place Pivot;       // in her own frame
		double Turn = 0.0; // radians from where it lies stowed, toward her right hand
	};
	struct Lying
	{
		Frame Rest, Fore;
		bool bBroken = false; // in two: what is ahead of CutAt lies as Fore
		double CutAt = 0.0;
		double SeaZ = 0.0;    // the sea's face, in the scene
		Place Goes;           // how fast she goes there, metres a second
		std::vector<House> Houses; // by number: the men of Group 1 + 2K stand on Houses[K]
		std::vector<Laid> Guns;    // her light guns that are laid now; one not named stands as built
		const Frame& Under(double X) const { return bBroken && X > CutAt ? Fore : Rest; }
	};

	/** A man at a light gun, for whoever films him: in her own frame, metres. */
	struct GunHand
	{
		Place Feet;
		double Facing = 0.0; // as Post::Facing
		double Head = 1.64;  // how high his eyes are over Feet
		bool bSits = false;
	};

	struct Eye
	{
		Place At, Ahead { 1.0, 0.0, 0.0 };
		double PerMetre = 1200.0; // the picture's points a metre takes a metre off
		double Wide = 0.7;        // half the picture's angle from corner to corner, radians
	};

	/** A man on his way to his post, for whoever films him: in her own frame. */
	struct Runner
	{
		Place Feet;
		double Facing = 0.0;
		double Left = 0.0;    // metres of his way still before him
		bool bLadder = false; // on one now
	};

	/** A steel door that her men come up by, for whoever hears it: the foot of it in her own frame, and how far it stands open
	 * (0 shut, 1 wide). */
	struct DoorNow
	{
		int Number = 0; // (Stations::Doors')
		Place Sill;
		double Open = 0.0;
	};

	/** A man as he will be some seconds from now, for whoever has to choose now where to film him from: in her own frame. */
	struct Foreseen
	{
		Place Feet;
		double Facing = 0.0;
		float High = 1.64f;   // his eyes over Feet, metres
		int Whose = 0;        // the same man, the same number
		int Gun = 0;          // the light gun he serves
		bool bRuns = false, bLadder = false; // on his way to his post, and on a ladder
		bool bThere = false;  // at his post
		bool bDucks = false;  // he hunches under a blow or under water that comes down
	};

	/** What a blow has done to a ship's deck, as her men have it, for whoever films them: in her own frame. */
	struct Hurt
	{
		bool bStruck = false; // a blow has burst on her, there, so many seconds ago
		Place Burst;
		double Ago = 0.0, Hard = 0.0; // (Hard: as Happening has it)
		/** Her fire parties: what each fights, where the man at the nozzle stands, the end of the clear deck behind him, how many they are,
		 * how many seconds from now its water plays (0: already; below 0: not in the time looked ahead) and until when it stays. */
		struct Party
		{
			Place Fire, Front, Back;
			int Hands = 0;
			double Plays = -1.0, Stays = 0.0;
		};
		std::vector<Party> Parties;
	};

	/** What befell a ship, and when. */
	struct Happening
	{
		enum class Is : uint8_t { Strike, Lose, BlowUp, FiresOut, Stations, Water }; // (Stations: the gong, Crew::Call; Water: Crew::Water)
		Is What = Is::Strike;
		double At = 0.0;     // the scene's clock, seconds
		double Along = 0.0;  // as Crew::Strike's
		int Side = 0;
		double Hard = 1.0;
		bool bQuick = false;
		int Below = 0;       // (Lose) so many men still come up
		Place Foot {};       // (Water) as Crew::Water's; (Strike, with Roof) as Crew::StrikeRoof's
		int Roof = -1;       // (Strike) it burst on the roof of that main turret, and not where Along has it
		double High = 0.0, Falls = 0.0, Speed = 0.0;
	};
	/** A shell that missed, for a ship's men: its column High metres high went up Dx metres east and Dy north of her middle at At,
	 * as she lay at Heading (radians clockwise from north) and made Speed metres a second. */
	Happening Splashed(double At, double Dx, double Dy, double Heading, double Speed, double High);

	/** A man of a navy as he is drawn: her looks, and what of them each job wears. */
	struct Kind
	{
		std::string Nation, File, Helmet; // (ShipCrew::FileOf, HelmetOf)
		std::vector<LookRow> Looks;
		std::vector<int> Wears[6];        // by Job: the looks its men wear, each as often as its share
		int Swims = 0;                    // the look of a man in the water: his cap, no helmet
		std::vector<int> Capped;          // by look: the same with his cap in place of his helmet, -1 none (Fleet::bStations)
	};

	struct Stance
	{
		Place At, Ahead { 1.0, 0.0, 0.0 }, Up { 0.0, 0.0, 1.0 };
		float Tall = 1.f;
		int A = 0, B = 0; // the bank's poses he is between, and the second's share
		float Share = 0.f;
	};
	struct Drawn
	{
		Stance Now, Before;
		float Tone[3] = { 1.f, 1.f, 1.f }; // his face's
		uint32_t Seed = 0;    // who he is, from one frame to the next
		float Points = 0.f;   // how tall he stands in the picture
		bool bInCloth = false; // drawn by Battle/ShipCrewCloth instead
	};
	/** A straight piece of a hose, a rope or a stream, as thick as Thick from its middle. */
	struct Rod
	{
		Place From, To, WasFrom, WasTo;
		double Thick = 0.02;
	};
	/** The water of a hose that is near enough for its spray to be filmed (Fleet::bFilmWater), in the scene: a number that stays the
	 * same for that hose, the nozzle's mouth, how fast the water leaves it as the men see it, how fast it falls, how long it flies
	 * (all as FlightOf has it), and how far it is open, 0 to 1. */
	struct Spout
	{
		int Id = 0;
		Place At, Goes, Falls;
		double Lasts = 1.0, Flow = 0.0, Off = 0.0; // (Off: metres from the eye)
	};
	/** A door that opens for those who come up from below, or the dark behind it: a flat piece about its middle, the way it faces
	 * and its own up, now and a frame ago; how deep, wide and high it is. */
	struct Panel
	{
		Place At, Out, Up, WasAt, WasOut, WasUp;
		double Deep = 0.05, Wide = 0.7, High = 1.7;
		bool bDark = false;
	};
	/** All that is drawn of the crews in a frame. */
	struct Picture
	{
		struct Row
		{
			int Of = 0, Look = 0; // the kind, and which of its looks
			Size How = Size::Near;
			std::vector<Drawn> Men;
		};
		std::vector<Row> Rows;  // only those with men
		std::vector<Rod> Hoses, Ropes, Water, Ladders;
		std::vector<Spout> Spouts; // for the scene's effects kit, which lays the spray about the water and where it lands
		std::vector<Panel> Doors;
		std::vector<Place> Splashes; // where men of its own (Fleet::bOwnWater) have gone into the sea since the frame before, those
		                             // near enough for it to show (Fleet::ShowsSplash): the scene's effects kit throws the water up
		int Men = 0, Ships = 0, InWater = 0;
	};

	class Fleet
	{
	public:
		/** The most men drawn at once, and of them with all their detail; the nearest ships' first. */
		int MenMost = 640, NearMost = 150;
		/** How tall a man stands in the picture, in its points, before he is drawn as well as that; under the last not at all. */
		double NearFrom = 44.0, FarFrom = 15.0, SpeckFrom = 4.6;
		/** And how tall he would stand where he goes into the sea before that shows. */
		double SplashFrom = 7.0;
		/** Her men jump of themselves and swim, where the scene has nobody else to say who does (the air battles). */
		bool bOwnWater = false;
		/** The scene's effects kit can film the hoses' water (TheaterFx::Battle::HoseWater), and does for those within SpoutsTo metres. */
		bool bFilmWater = false;
		double SpoutsTo = 260.0;
		/** Battle stations (Battle/ShipCrewStations): the ships laid from here on have only the watch at its posts until the gong
		 * rings (Happening::Is::Stations), where their stations are known. */
		bool bStations = false;

		/** The number of the kind of men a navy's ship has, made the first time. */
		int KindOf(const std::string& Nation, bool bCarrier, bool bWhites);
		const std::vector<Kind>& Kinds() const { return All; }

		/** A ship with a crew. Laid again under the same Id: her men begin afresh. */
		void Lay(int Id, const std::shared_ptr<const Plan>& Her, int Of, uint32_t Seed);
		bool Has(int Id) const { return Ships.count(Id) != 0; }
		/** How many men she has on deck, at their posts and on their beats. */
		int Hands(int Id) const;
		void Take(int Id) { Ships.erase(Id); }
		void Clear();
		void Tell(int Id, const Happening& What);
		/** Whether she has been told she is lost. */
		bool Lost(int Id) const;
		/** Where she was struck hard enough to burn, metres ahead of amidships: her men keep away from there (Crew::Lose). */
		void Burns(int Id, std::vector<double>& Out) const;
		/** Where her men stand at her rail on Side (+1 starboard) now, metres ahead of amidships. False: not known, she has not
		 * been seen yet. */
		bool AtRail(int Id, int Side, std::vector<double>& Out) const;
		/** Her light guns fire, or not. */
		void Fights(int Id, bool bFires);
		/** Her light gun Gun (N of her model's socket "aa.N") fires for the next Seconds. From the first such word on only the men
		 * at a gun that fires serve it, and the others stand ready with a round in hand; of a ship never told so, all of them
		 * work while she Fights. */
		void GunFires(int Id, int Gun, double Seconds);
		/** How many living men stand at her light gun Gun: 0 where nobody ever did, or they are hit, at a fire or leaving her. */
		int Serves(int Id, int Gun) const;
		/** Her men who are on their way to their posts now, up on deck. False: not known, she has not been seen yet. */
		bool Running(int Id, std::vector<Runner>& Out) const;
		/** Her steel doors that open for them, as they stand now. False: not known, or she has none. */
		bool DoorsOf(int Id, std::vector<DoorNow>& Out) const;
		/** Where her men on deck will be, now and every Every seconds from now on, Many times more, if nothing befalls her; GongIn: she
		 * is called to her stations so many seconds from now, if she has not been yet (below 0: she is not). Played on a copy of
		 * them, so it is true but for what they decide by chance on the way. False: she has no crew here, or is lost.
		 * OutHurt: where she was struck last, and where her fire parties will stand in that time. */
		bool Foresee(int Id, double Every, int Many, double GongIn, std::vector<std::vector<Foreseen>>& Out, Hurt* OutHurt = nullptr);
		/** The same as it is now, nothing played ahead: Plays is 0 where the water plays, else below 0. */
		bool HurtNow(int Id, Hurt& Out) const;
		/** Where they stand now: only the living who are at their posts there, and those walking round after her. False: not known,
		 * she has not been seen yet. */
		bool AtGun(int Id, int Gun, std::vector<GunHand>& Out) const;

		/** A frame: its clock and where it is seen from; then, for each ship Sees answers true to, how she lies; then what of it
		 * all is drawn. */
		void Begin(double Now, const Eye& From);
		bool Sees(int Id, const Place& Middle);
		void Lies(int Id, const Lying& How);
		void End(Picture& Out);

		/** One of ship Id's men goes over the side now (Crew::TakeOver): where he stood, in the scene. False where nobody of hers
		 * is at that rail within Reach metres of Along (metres ahead of amidships), or her men are not being shown.
		 * OutSlides: he does not leap, he climbs over the rail and slides down her side, drawn here until he is in the sea (Slides). */
		bool GoesOver(int Id, double Along, int Side, double Reach, Place& OutAt, uint32_t& OutSeed, bool& OutSlides);
		/** Such a man of ship Id's: where he is now, in the scene, on her side still or as he went into the sea; Nowhere: neither (her men
		 * have not been shown since). */
		enum class Slide : uint8_t { Nowhere, OnHer, InSea };
		Slide Slides(int Id, uint32_t Whose, Place& OutAt) const;
		/** Whether a man's splash there is near enough to the eye to be seen. */
		bool ShowsSplash(const Place& At) const;

	private:
		struct Aboard
		{
			std::shared_ptr<const Plan> Her;
			int Id = -1, Of = 0;
			uint32_t Seed = 1;
			Crew Men;
			double Clock = 0.0;
			std::vector<Happening> Told; // in the order of their times
			size_t Played = 0;
			std::vector<double> Guns;    // until when each light gun fires, by its number; empty: never told
			bool bCruises = false;       // only the watch at its posts until she is told Stations
			bool bFires = false, bShown = false, bSeen = false, bLies = false;
			double Off = 0.0;            // metres from the eye
			Lying How, Was;
			bool bWas = false;
			struct Kept
			{
				uint32_t Whose = 0;  // who this was a frame ago; 0 nobody
				Stance Last;         // as he was drawn
				Place Mine;          // where that was on her, turned with his turret
				int Group = 0;
				Place Off;           // how far from his place he is still shown, as he steps off a turret that has turned or onto it
				double OffLeft = 0.0; // and for how long, seconds
			};
			std::vector<Kept> Last;      // by man
			struct Wet { uint32_t Whose = 0; Place At; };
			std::vector<Wet> InSea;      // who came down her side and goes on as the scene's own man, and where he went in
			double NextOver = 0.0;
		};
		/** A man off his ship: in the air or in the water. */
		struct Loose
		{
			int Of = 0;
			uint32_t Seed = 0;
			float Tall = 1.f;
			Job For = Job::Hand; // (what he wears until he comes up again: Man::For, Man::bCap)
			bool bCap = false;
			Place At, Goes;
			double Facing = 0.0, Bearing = 0.0, SeaZ = 0.0;
			Move Does = Move::Drop, Did = Move::Drop;
			double Since = 0.0, Over = 1.0, DidSince = 0.0, Until = 0.0;
			Stance Last;
			bool bLast = false;
			// (off the end of a slide down a ship's side: how he lay on it, for the first moment, and whose scene goes on with him
			// once he is in the sea, -1 none)
			Place Lay, Feet;
			double Rights = 0.0;
			int Scene = -1;
			// (he is in the sea and going under as he went in; that man was the scene's, whose own comes up; he comes up himself,
			// SeaSailors::StillUnder)
			bool bGoes = false, bScenes = false, bUnder = false;
		};
		struct Tally
		{
			std::map<int, size_t> RowOf;
			int Near = 0;
		};

		std::vector<Kind> All;
		std::map<int, Aboard> Ships;
		std::vector<Loose> Water;
		std::vector<Place> Splashes; // since the last End
		double Clock = 0.0, Before = 0.0;
		bool bBegun = false;
		Eye Seen;
		uint32_t Dice = 7;

		double Roll();
		void Play(Aboard& Her, double Now);
		static void HurtOf(const Aboard& Her, Hurt& Out);
		void Overboard(Aboard& Her, double Now);
		void Swim(double Dt);
		void Put(Picture& Out, Tally& Count, int Of, Job For, uint32_t Seed, bool bSwims, bool bCap, const Stance& Now, const Stance* Was) const;
		void Runs(const Aboard& Her, Picture& Out) const;
		/** The ladders her model has not, and the doors that stand open. */
		void Fits(const Aboard& Her, Picture& Out) const;
		void Drop(const Aboard& Her, const Place& At, const Frame& On, uint32_t Seed, float Tall, const Place& Out, bool bJumps);
	};
}
