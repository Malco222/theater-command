#pragma once

#include "Battle/LandJson.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <vector>

/**
 * The battles' deep sound (the ship list's row "deepsound", -TheaterDeepSound; Brian, 25 December 2026: "I want dramatic
 * and deep sounds"), decided in plain C++ so that the cloud test (Tools/deep_sound) hears what the game hears.
 *
 * The sound director's second mix, Content/Data/Sound/mix-deep.json, is laid over mix.json (LayOver) when the row is on.
 * It names, for a take of today's, the deeper recordings that play in its place, near ones and far ones (Choice, Swaps);
 * the guns by the class of the ship that fires and the hits by what strikes (Kit); the moments that press the sea's beds
 * down for a breath (Duck); and the loops of what burns in the picture (Blaze, NearestFires, FiresTogether). Real
 * recordings only: nothing here makes a sound, it only picks one.
 *
 * With the row off none of this is reached: Kit::bOn stays false and no list is filled. It rolls dice of its own (Picker),
 * never the battle's, so with the row on the battle's other sounds and its pictures keep the rolls they had.
 */
namespace DeepSound
{
	using LandJson::Json;

	// ---------------------------------------------------------------------------------------------------------------
	// One mix laid over the other.

	/** Text as JSON writes it, in its quotes. */
	inline void Quote(std::string& Out, const std::string& Text)
	{
		Out.push_back('"');
		for (const char C : Text)
		{
			switch (C)
			{
			case '"': Out += "\\\""; break;
			case '\\': Out += "\\\\"; break;
			case '\n': Out += "\\n"; break;
			case '\r': Out += "\\r"; break;
			case '\t': Out += "\\t"; break;
			default:
				if (static_cast<unsigned char>(C) < 0x20)
				{
					char Code[8];
					std::snprintf(Code, sizeof(Code), "\\u%04x", static_cast<unsigned>(static_cast<unsigned char>(C)));
					Out += Code;
				}
				else Out.push_back(C);
			}
		}
		Out.push_back('"');
	}

	/** A value written back as JSON, its fields in the order they stood; a number in the fewest digits that read as it. */
	inline void Write(std::string& Out, const Json& J)
	{
		switch (J.Kind)
		{
		case Json::Type::Null: Out += "null"; break;
		case Json::Type::Bool: Out += J.Flag ? "true" : "false"; break;
		case Json::Type::Number:
		{
			char Digits[40];
			for (const int Many : { 6, 9, 12, 15, 17 })
			{
				std::snprintf(Digits, sizeof(Digits), "%.*g", Many, J.Value);
				if (std::strtod(Digits, nullptr) == J.Value) break;
			}
			Out += Digits;
			break;
		}
		case Json::Type::String: Quote(Out, J.Text); break;
		case Json::Type::Array:
			Out.push_back('[');
			for (size_t K = 0; K < J.Items.size(); ++K)
			{
				if (K) Out.push_back(',');
				Write(Out, J.Items[K]);
			}
			Out.push_back(']');
			break;
		case Json::Type::Object:
			Out.push_back('{');
			for (size_t K = 0; K < J.Values.size(); ++K)
			{
				if (K) Out.push_back(',');
				Quote(Out, J.Keys[K]);
				Out.push_back(':');
				Write(Out, J.Values[K]);
			}
			Out.push_back('}');
			break;
		}
	}

	/** Over laid on Base: two objects field by field (a field Base has not is added at its end), anything else replaced. */
	inline void Lay(Json& Base, const Json& Over)
	{
		if (!Base.IsObject() || !Over.IsObject())
		{
			Base = Over;
			return;
		}
		for (size_t K = 0; K < Over.Values.size(); ++K)
		{
			bool bLaid = false;
			for (size_t I = 0; I < Base.Keys.size(); ++I)
			{
				if (Base.Keys[I] != Over.Keys[K]) continue;
				Lay(Base.Values[I], Over.Values[K]);
				bLaid = true;
			}
			if (bLaid) continue;
			Base.Keys.push_back(Over.Keys[K]);
			Base.Values.push_back(Over.Values[K]);
		}
	}

	/** The two mixes' texts as one; false (and why) if either cannot be read, OutText then left as it was. */
	inline bool LayOver(const std::string& BaseText, const std::string& OverText, std::string& OutText, std::string& OutError)
	{
		Json Base, Over;
		if (!LandJson::Parse(BaseText, Base, OutError)) return false;
		if (!LandJson::Parse(OverText, Over, OutError)) return false;
		if (!Base.IsObject() || !Over.IsObject())
		{
			OutError = "a mix is not an object";
			return false;
		}
		Lay(Base, Over);
		std::string Both;
		Both.reserve(BaseText.size() + OverText.size());
		Write(Both, Base);
		OutText = std::move(Both);
		return true;
	}

	// ---------------------------------------------------------------------------------------------------------------
	// Which recording.

	/** What plays for one moment: the takes near and far (Far past FarFrom metres), how much louder than the caller asks,
	 * the distance family where it is not the caller's, whether it is a big moment (Within metres; 0: the duck's), and how
	 * long after the moment itself it begins (After, seconds: what a blow threw up comes down later). */
	struct Choice
	{
		std::vector<std::string> Takes, Far;
		double FarFrom = 1200.0, Db = 0.0, Within = 0.0, After = 0.0;
		std::string Family;
		bool bBig = false;
		/** Past FarFrom the row stands aside: today's take plays there, in its own family. */
		bool bFarToday = false;
		/** The two lists as one word each: entries with the same takes share their memory of the last ones played. */
		std::string NearId, FarId;
		bool Any() const { return !Takes.empty() || !Far.empty(); }
	};

	/** The names in a list (or one alone), leaving out empty ones. */
	inline std::vector<std::string> NamesOf(const Json& J)
	{
		std::vector<std::string> Out;
		if (J.IsString() && !J.Text.empty()) Out.push_back(J.Text);
		for (const Json& One : J.Items)
			if (One.IsString() && !One.Text.empty()) Out.push_back(One.Text);
		return Out;
	}

	inline Choice ReadChoice(const Json& J)
	{
		Choice Out;
		if (!J.IsObject()) return Out;
		Out.Takes = NamesOf(J["takes"]);
		Out.Far = NamesOf(J["far"]);
		Out.FarFrom = J["farFrom"].Num(Out.FarFrom);
		Out.Db = std::clamp(J["db"].Num(0.0), -60.0, 24.0);
		Out.Within = std::max(0.0, J["within"].Num(0.0));
		Out.After = std::clamp(J["after"].Num(0.0), 0.0, 20.0);
		Out.Family = J["family"].Str("");
		Out.bBig = J["big"].Truth(false);
		Out.bFarToday = J["farToday"].Truth(false);
		for (const std::string& Name : Out.Takes) Out.NearId += Name + "|";
		for (const std::string& Name : Out.Far) Out.FarId += Name + "|";
		return Out;
	}

	/** A choice's takes, near and far, put on a list of names. */
	inline void NamesInto(const Choice& Of, std::vector<std::string>& Out)
	{
		Out.insert(Out.end(), Of.Takes.begin(), Of.Takes.end());
		Out.insert(Out.end(), Of.Far.begin(), Of.Far.end());
	}

	/** An object of entries by name; a name begun with an underscore is a note. */
	inline std::map<std::string, Choice> ReadChoices(const Json& J)
	{
		std::map<std::string, Choice> Out;
		if (!J.IsObject()) return Out;
		for (size_t K = 0; K < J.Keys.size(); ++K)
		{
			if (J.Keys[K].empty() || J.Keys[K][0] == '_') continue;
			Choice One = ReadChoice(J.Values[K]);
			if (One.Any()) Out[J.Keys[K]] = std::move(One);
		}
		return Out;
	}

	/** Picks the take, on dice of its own. */
	class Picker
	{
	public:
		/** Whether the game has a take (the scene looks for its file); unset, it has them all. */
		std::function<bool(const std::string& Name)> Has;

		void Seed(uint64_t Of) { Dice = 0x9E3779B97F4A7C15ull ^ (Of * 0xD6E8FEB86659FD93ull); }

		/** One of the choice's takes for a sound Metres from the ear: a far one past its farFrom where it has any; never one
		 * of the last half of its list again (so of two, the other; of four, neither of the last two). Empty when the game
		 * has none of them, or past the farFrom of a row that keeps today's there (farToday): today's take plays. */
		std::string Pick(const Choice& Of, double Metres)
		{
			const bool bFar = Metres > Of.FarFrom;
			if (bFar && Of.bFarToday) return std::string();
			std::string Out = bFar ? PickOf(Of.Far, Of.FarId) : std::string();
			return Out.empty() ? PickOf(Of.Takes, Of.NearId) : Out;
		}

		/** A loop's take, by the loop's own number: the same one however often it is asked. */
		std::string Loop(const Choice& Of, long long Number) const
		{
			const std::vector<std::string> There = InGame(Of.Takes);
			if (There.empty()) return std::string();
			const long long Many = static_cast<long long>(There.size());
			return There[static_cast<size_t>(((Number % Many) + Many) % Many)];
		}

	private:
		uint64_t Dice = 0x9E3779B97F4A7C15ull;
		std::map<std::string, std::vector<std::string>> Lately;

		std::vector<std::string> InGame(const std::vector<std::string>& List) const
		{
			std::vector<std::string> Out;
			for (const std::string& Name : List)
				if (!Has || Has(Name)) Out.push_back(Name);
			return Out;
		}

		uint64_t Roll()
		{
			// (splitmix64)
			Dice += 0x9E3779B97F4A7C15ull;
			uint64_t Z = Dice;
			Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull;
			Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull;
			return Z ^ (Z >> 31);
		}

		std::string PickOf(const std::vector<std::string>& List, const std::string& Id)
		{
			const std::vector<std::string> There = InGame(List);
			if (There.empty()) return std::string();
			std::vector<std::string>& Last = Lately[Id];
			const size_t Kept = There.size() / 2;
			while (Last.size() > Kept) Last.erase(Last.begin());
			std::vector<std::string> Open;
			for (const std::string& Name : There)
				if (std::find(Last.begin(), Last.end(), Name) == Last.end()) Open.push_back(Name);
			const std::vector<std::string>& From = Open.empty() ? There : Open;
			const std::string Out = From[static_cast<size_t>(Roll() % From.size())];
			Last.push_back(Out);
			return Out;
		}
	};

	// ---------------------------------------------------------------------------------------------------------------
	// The moment that presses the beds down.

	/** How far the beds are down (dB, 0 or less) after a big moment: down over the attack, held, given back. A second moment
	 * takes them on from where they stand. */
	class Duck
	{
	public:
		double Within = 1500.0, BedDb = 0.0, Attack = 0.04, Hold = 0.9, Release = 1.8;

		void Read(const Json& J)
		{
			if (!J.IsObject()) return;
			Within = std::max(0.0, J["within"].Num(Within));
			BedDb = std::min(0.0, J["bedDb"].Num(-8.0));
			Attack = std::max(0.001, J["attackMs"].Num(40.0) * 0.001);
			Hold = std::max(0.0, J["holdMs"].Num(900.0) * 0.001);
			Release = std::max(0.001, J["releaseMs"].Num(1800.0) * 0.001);
		}

		void Moment(double Now)
		{
			if (BedDb >= 0.0) return;
			From = DbAt(Now);
			At = Now;
			bEver = true;
		}

		double DbAt(double Now) const
		{
			if (!bEver) return 0.0;
			const double T = Now - At;
			if (T < 0.0) return From;
			if (T < Attack) return From + (BedDb - From) * (T / Attack);
			if (T < Attack + Hold) return BedDb;
			if (T < Attack + Hold + Release) return BedDb * (1.0 - (T - Attack - Hold) / Release);
			return 0.0;
		}

	private:
		double At = 0.0, From = 0.0;
		bool bEver = false;
	};

	// ---------------------------------------------------------------------------------------------------------------
	// What burns.

	/** Loops on what burns: the take (or one of some, by the fire's own number), its family, at most so many at once. */
	struct Blaze
	{
		Choice Loops;
		std::string Family = "fire";
		int Most = 3;
		double FadeIn = 1.5, FadeOut = 2.5;
		/** Fires no farther apart than this burn as one (the cities'). */
		double Together = 400.0;
		bool Any() const { return !Loops.Takes.empty() && Most > 0; }
		/** How far off a fire is heard: as far as its family carries, or no farther than its own `within`. */
		double Reach(double Carries) const { return Loops.Within > 0.0 ? std::min(Carries, Loops.Within) : Carries; }
	};

	inline Blaze ReadBlaze(const Json& J)
	{
		Blaze Out;
		if (!J.IsObject()) return Out;
		Out.Loops = ReadChoice(J);
		if (Out.Loops.Takes.empty()) Out.Loops.Takes = NamesOf(J["take"]);
		if (!Out.Loops.Family.empty()) Out.Family = Out.Loops.Family;
		Out.Most = std::clamp(J["most"].Int(Out.Most), 0, 12);
		Out.FadeIn = std::max(0.05, J["fadeIn"].Num(Out.FadeIn));
		Out.FadeOut = std::max(0.05, J["fadeOut"].Num(Out.FadeOut));
		Out.Together = std::max(0.0, J["together"].Num(Out.Together));
		return Out;
	}

	/** A fire as the picture draws it: its number, where (metres), and how big (1: one fire). */
	struct Fire
	{
		long long Number = 0;
		double X = 0.0, Y = 0.0, Z = 0.0, Size = 1.0;
	};

	/** How much louder a bigger fire burns: 3 dB for each doubling, 6 at the most. */
	inline double LouderBy(double Size)
	{
		return std::clamp(3.0 * std::log2(std::max(1.0, Size)), 0.0, 6.0);
	}

	/** The fires that are heard: the nearest Most within Reach metres of the ear, by their place in All. One heard already
	 * (its number in Heard) keeps its loop till another is a fifth nearer, so that two ships side by side do not trade one
	 * loop back and forth; and is let go only a tenth past Reach. */
	inline std::vector<size_t> NearestFires(const std::vector<Fire>& All, double X, double Y, double Z, double Reach, int Most, const std::vector<long long>& Heard)
	{
		std::vector<std::pair<double, size_t>> Near;
		for (size_t K = 0; K < All.size(); ++K)
		{
			const Fire& F = All[K];
			const double Far = std::sqrt((F.X - X) * (F.X - X) + (F.Y - Y) * (F.Y - Y) + (F.Z - Z) * (F.Z - Z));
			const bool bHeard = std::find(Heard.begin(), Heard.end(), F.Number) != Heard.end();
			if (Far > (bHeard ? Reach * 1.1 : Reach)) continue;
			Near.push_back({ bHeard ? Far / 1.2 : Far, K });
		}
		std::stable_sort(Near.begin(), Near.end(), [](const std::pair<double, size_t>& A, const std::pair<double, size_t>& B) { return A.first < B.first; });
		std::vector<size_t> Out;
		for (size_t K = 0; K < Near.size() && static_cast<int>(Out.size()) < Most; ++K) Out.push_back(Near[K].second);
		return Out;
	}

	/** Fires near each other as one at their middle, as big as they are many: the first not yet in a group draws in all
	 * within Together metres of it and gives the group its number (given in the order they were lit, a group keeps its
	 * number as the fire spreads). */
	inline std::vector<Fire> FiresTogether(const std::vector<Fire>& All, double Together)
	{
		std::vector<Fire> Out;
		std::vector<char> In(All.size(), 0);
		for (size_t K = 0; K < All.size(); ++K)
		{
			if (In[K]) continue;
			Fire Group;
			Group.Number = All[K].Number;
			double Many = 0.0;
			for (size_t I = K; I < All.size(); ++I)
			{
				if (In[I] || std::hypot(All[I].X - All[K].X, All[I].Y - All[K].Y) > Together) continue;
				In[I] = 1;
				Many += 1.0;
				Group.X += All[I].X;
				Group.Y += All[I].Y;
				Group.Z += All[I].Z;
			}
			Group.X /= Many;
			Group.Y /= Many;
			Group.Z /= Many;
			Group.Size = Many;
			Out.push_back(Group);
		}
		return Out;
	}

	// ---------------------------------------------------------------------------------------------------------------
	// Trees coming down.

	/** What is heard of a tree a vehicle knocks down, as it strikes the ground: a light one or a heavy one, near the ear, and
	 * no two closer together than Gap seconds. */
	struct Timber
	{
		Choice Light, Heavy;
		double Within = 250.0, Gap = 0.35, HeavyFrom = 0.6;
		bool Any() const { return Light.Any() || Heavy.Any(); }

		void Read(const Json& J)
		{
			*this = Timber();
			if (!J.IsObject()) return;
			Light = ReadChoice(J);
			Heavy = Light;
			Heavy.Far.clear();
			Heavy.FarId.clear();
			Heavy.Takes = NamesOf(J["heavy"]);
			Heavy.NearId.clear();
			for (const std::string& Name : Heavy.Takes) Heavy.NearId += Name + "|";
			Within = std::max(0.0, J["within"].Num(Within));
			Gap = std::max(0.0, J["gap"].Num(Gap));
			HeavyFrom = J["heavyFrom"].Num(HeavyFrom);
		}

		/** The row for one of Weight (0 a bush, 1 the heaviest tree) striking the ground Metres from the ear at Now; null for a
		 * bush, one too far off, or one too soon after the last. */
		const Choice* Due(double Weight, double Metres, double Now)
		{
			if (Weight <= 0.0 || Metres > Within || Now - LastAt < Gap) return nullptr;
			const Choice* Row = Weight >= HeavyFrom && Heavy.Any() ? &Heavy : Light.Any() ? &Light : nullptr;
			if (Row) LastAt = Now;
			return Row;
		}

		/** How much softer a lighter one is than the row's own level, dB. */
		static double Softer(double Weight) { return -6.0 * (1.0 - std::clamp(Weight, 0.0, 1.0)); }

	private:
		double LastAt = -1e9;
	};

	// ---------------------------------------------------------------------------------------------------------------
	// A battle's own rows.

	/** The guns' row for the class a salvo carries: a boat's deck gun and a merchant's gun are "gun". */
	inline std::string GunRow(const std::string& Class)
	{
		return Class.empty() || Class == "ss" || Class == "mv" ? std::string("gun") : Class;
	}

	/** The hits' row for a shell by its calibre, millimetres. */
	inline const char* ShellRow(double Calibre)
	{
		return Calibre >= 280.0 ? "heavy" : Calibre >= 150.0 ? "medium" : "light";
	}

	/** The hits' row for what an aircraft dropped, by its weight in kilograms (0: not known): a torpedo strikes as the
	 * heaviest bomb does. */
	inline const char* BombRow(const std::string& What, double Weight)
	{
		return What == "torpedo" || Weight >= 400.0 ? "heavy" : "bomb";
	}

	/** One battle's rows of the deep mix (its "sea" or its "air" block); empty, and bOn false, with the row off. */
	struct Kit
	{
		bool bOn = false;
		std::map<std::string, Choice> Swap, Guns, Hits;
		/** What a blow tears off a ship, heard as it falls in the sea beside her: by the hits' rows, and "blowUp". */
		std::map<std::string, Choice> Debris;
		Choice BlowUp;
		/** The ways down a ship's end is heard as a blast: those the picture shows as one. */
		std::vector<std::string> BlowUpWays{ "explode", "break" };
		Duck Dip;
		Blaze ShipFires, CityFires;
		/** The sea's third bed, another fight beyond this one (FarBed below): played or not, its level as the mix's own row
		 * of sea.beds gives it, and how much lower once this battle's own bed is up. */
		bool bFarBed = false;
		double FarBedDb = -8.0, FarBedBattleDb = -6.0;
		Picker Dice;

		void Read(const Json& Battle, bool bSea)
		{
			Swap = ReadChoices(Battle["swap"]);
			Guns = ReadChoices(Battle["guns"]);
			Hits = ReadChoices(Battle[bSea ? "hits" : "shipHits"]);
			Debris = ReadChoices(Battle["debris"]);
			DebrisGap = std::max(0.0, Battle["debris"]["_gap"].Num(DebrisGap));
			BlowUp = ReadChoice(Battle["blowUp"]);
			if (Battle["blowUp"].Has("ways")) BlowUpWays = NamesOf(Battle["blowUp"]["ways"]);
			Dip.Read(Battle["duck"]);
			ShipFires = ReadBlaze(Battle[bSea ? "fires" : "shipFires"]);
			CityFires = ReadBlaze(Battle["cityFires"]);
			bFarBed = Battle["farBed"].Truth(false);
			for (const Json& Bed : Battle["beds"].Items)
				if (Bed["name"].Str("") == FarBed()) FarBedDb = Bed["gainDb"].Num(FarBedDb);
			FarBedBattleDb = Battle["farBedBattleDb"].Num(FarBedBattleDb);
			bOn = true;
		}

		/** Every take the rows name, once each: loaded as the battle opens, so that none is fetched from the disk in it. */
		std::vector<std::string> Names() const
		{
			std::vector<std::string> Out;
			for (const auto* Table : { &Swap, &Guns, &Hits, &Debris })
				for (const auto& Pair : *Table) NamesInto(Pair.second, Out);
			for (const Choice* One : { &BlowUp, &ShipFires.Loops, &CityFires.Loops }) NamesInto(*One, Out);
			std::sort(Out.begin(), Out.end());
			Out.erase(std::unique(Out.begin(), Out.end()), Out.end());
			return Out;
		}

		static const char* FarBed() { return "naval_guns_far_loop"; }

		/** The row of a table by its name; null with the row off or none there. */
		const Choice* Of(const std::map<std::string, Choice>& Table, const std::string& Name) const
		{
			if (!bOn) return nullptr;
			const auto Found = Table.find(Name);
			return Found == Table.end() ? nullptr : &Found->second;
		}

		/** What plays for a blow an aircraft lands on a ship (BombRow); a torpedo's own row where the mix gives one. */
		const Choice* Struck(const std::string& What, double Weight) const
		{
			const Choice* Own = What == "torpedo" ? Of(Hits, What) : nullptr;
			return Own ? Own : Of(Hits, BombRow(What, Weight));
		}

		/** What plays when a ship goes down this way; null where her end is not heard as a blast. */
		const Choice* BlowUpFor(const std::string& Way) const
		{
			return bOn && BlowUp.Any() && std::find(BlowUpWays.begin(), BlowUpWays.end(), Way) != BlowUpWays.end() ? &BlowUp : nullptr;
		}

		/** What is heard falling into the sea after a blow of this row ("torpedo", "heavy", "bomb"; "blowUp" for a ship that
		 * goes up) at Now: one shower at a time, no two begun within DebrisGap seconds, but a blown up ship's always. Null
		 * where the mix has none, and with the row off. */
		const Choice* Shed(const std::string& Blow, double Now)
		{
			const Choice* Row = Of(Debris, Blow);
			if (!Row || (Blow != "blowUp" && Now - ShedAt < DebrisGap)) return nullptr;
			ShedAt = Now;
			return Row;
		}

		/** The debris row of what an aircraft dropped, as Struck picks the blow's own. */
		static std::string ShedBy(const std::string& What, double Weight) { return What == "torpedo" ? What : std::string(BombRow(What, Weight)); }

		/** How near a moment of this row counts as a big one, metres; 0 for a row that is none. */
		double BigWithin(const Choice& Row) const { return !Row.bBig ? 0.0 : Row.Within > 0.0 ? Row.Within : Dip.Within; }

	private:
		double DebrisGap = 2.5, ShedAt = -1e9;
	};
}
