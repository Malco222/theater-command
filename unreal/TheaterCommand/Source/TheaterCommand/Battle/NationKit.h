#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <vector>

/**
 * The country's own machines (Brian, 24 December 2026, of the Greek tank and fighter on the BUILD screen's cards: "What are
 * these? They look old compared to our new onee"). Some fifty countries had no model of their own: the rules name their tanks
 * "LightTank" and their aircraft "Fighter:GRE" and "Bomber:GRE", and all of them were drawn as one invented light tank, one
 * invented fighter and one invented bomber in fifty colours. This is the one table of what each is drawn as instead: a type the
 * country flew or drove, or bought, or stood in line for, else the nearest that was sold in its part of the world.
 *
 * Looks only. The rules' names stay what they are, and with them every number of a fight (a "LightTank" fights as its nation's
 * tank of the rules' table, a "Fighter:GRE" flies as AirPerf's stand-in for Greece). Where the rules' tables name a type
 * for a nation (AirPerf's stand_ins: the I-16 for the Soviet Union and China, the C.200, the MS.406, the D.XXI; shells.ts's
 * tanks: the Matilda, the Char B1, the M13, the 7TP), this one draws that type.
 *
 * Reached is the year the nation's designers have reached by its own research (the campaign's design years), not the calendar;
 * a battle or a war without research goes by its own year. Plain C++, so that the campaign map, the battles on land and in the
 * air, the fight's own core and the cloud tests read one table. Which aircraft and tanks have files, their sheets and their
 * workshops: tools/battle-models/small-planes and tools/battle-models/land.
 */
namespace NationKit
{
	/** The years a nation has reached with its tanks, its fighters and its bombers, and the war's own year for the rest. */
	struct Reach
	{
		int Year = 1939;
		std::map<std::string, std::array<int, 3>> By;
		int Of(const std::string& Nation, int Branch) const
		{
			const auto Own = By.find(Nation);
			return Own == By.end() ? Year : Own->second[static_cast<size_t>(Branch)];
		}
	};

	namespace Inside
	{
		/** One nation's machines of a kind: the first, and the one it has from the year From on (none: the first for good). */
		struct Row
		{
			const char* Nation;
			const char* First;
			int From;
			const char* Later;
		};
		template <size_t N>
		const char* Pick(const Row (&Rows)[N], const std::string& Nation, int Reached, const char* Else)
		{
			for (const Row& Each : Rows)
			{
				if (Nation == Each.Nation) return Each.Later && Reached >= Each.From ? Each.Later : Each.First;
			}
			return Else;
		}
		/** The rules write some nations two ways. */
		inline std::string Plain(const std::string& Nation)
		{
			return Nation == "JPN" ? "JAP" : Nation == "HOL" ? "NED" : Nation == "CHI" ? "CHN" : Nation;
		}
	}

	/** What a nation's "LightTank" is drawn as. */
	inline const char* LightTankOf(const std::string& Of, int Reached)
	{
		static const Inside::Row Rows[] = {
			// (the great powers' own light tanks, which the rules name so in their early years and beside their mediums after)
			{ "GER", "LT38", 0, nullptr },          // the PzKpfw 38(t)
			{ "SOV", "T26", 1941, "BT7" },
			{ "USA", "Stuart", 0, nullptr },
			{ "UK", "Matilda", 1942, "Stuart" }, { "CAN", "Matilda", 1942, "Stuart" }, { "NZL", "Matilda", 1942, "Stuart" }, { "SAF", "Matilda", 1942, "Stuart" },
			{ "IND", "Matilda", 1942, "Stuart" }, { "AUS", "Matilda", 0, nullptr },
			{ "FRA", "CharB1", 0, nullptr }, { "VIC", "CharB1", 0, nullptr }, { "FFR", "R35", 1943, "Stuart" },
			{ "ITA", "M13", 0, nullptr },
			{ "JAP", "HaGo", 0, nullptr },
			{ "POL", "7TP", 0, nullptr },
			// (Skoda's and CKD's light tanks: Hungary's 38(t)s, Slovakia's, Bulgaria's and Romania's, Sweden's own Strv m/41, the
			// Swiss Pz 39, Iran's TNH, Peru's LTP, and the LTL that Lithuania had ordered)
			{ "HUN", "LT38", 0, nullptr }, { "SVK", "LT38", 0, nullptr }, { "CZE", "LT38", 0, nullptr }, { "BUL", "LT38", 0, nullptr }, { "AUT", "LT38", 0, nullptr },
			{ "SWE", "LT38", 0, nullptr }, { "SUI", "LT38", 0, nullptr }, { "IRN", "LT38", 0, nullptr }, { "PER", "LT38", 0, nullptr }, { "LIT", "LT38", 0, nullptr },
			{ "IRL", "LT38", 0, nullptr },
			// (Renault's: 41 to Romania before the R-2 and the 38(t), some 50 to Yugoslavia, 100 to Turkey)
			{ "ROM", "R35", 1942, "LT38" }, { "YUG", "R35", 0, nullptr }, { "TUR", "R35", 0, nullptr }, { "BEL", "R35", 0, nullptr }, { "LUX", "R35", 0, nullptr },
			// (Japan's neighbours: Siam bought some fifty Type 95s)
			{ "THA", "HaGo", 0, nullptr }, { "MAN", "HaGo", 0, nullptr },
			{ "MGL", "BT7", 0, nullptr },
			// (America's light tank went to nearly every army south of her under Lend-Lease)
			{ "BRA", "Stuart", 0, nullptr }, { "MEX", "Stuart", 0, nullptr }, { "ARG", "Stuart", 0, nullptr }, { "CHL", "Stuart", 0, nullptr }, { "COL", "Stuart", 0, nullptr },
			{ "VEN", "Stuart", 0, nullptr }, { "ECU", "Stuart", 0, nullptr }, { "URU", "Stuart", 0, nullptr }, { "CUB", "Stuart", 0, nullptr }, { "DOM", "Stuart", 0, nullptr },
			{ "HAI", "Stuart", 0, nullptr }, { "GUA", "Stuart", 0, nullptr }, { "ELS", "Stuart", 0, nullptr }, { "HON", "Stuart", 0, nullptr }, { "NIC", "Stuart", 0, nullptr },
			{ "COS", "Stuart", 0, nullptr }, { "PAN", "Stuart", 0, nullptr }, { "LBR", "Stuart", 0, nullptr }, { "NEP", "Stuart", 0, nullptr },
		};
		// (every other: the Vickers six-ton tank, which Vickers sold to whoever would buy, and its Soviet child the T-26. Greece
		// had one of each of its two kinds; Finland, China, Turkey, Bolivia, Portugal and Spain had them in numbers)
		return Inside::Pick(Rows, Inside::Plain(Of), Reached, "T26");
	}

	/** What a nation's "MediumTank" is drawn as, on the campaign's map and its cards (no battle's rules name one). */
	inline const char* MediumTankOf(const std::string& Of, int /*Reached*/)
	{
		static const Inside::Row Rows[] = {
			// (Germany sold or gave the Panzer IV to those who fought beside her, and twenty to Spain)
			{ "HUN", "PanzerIV", 0, nullptr }, { "ROM", "PanzerIV", 0, nullptr }, { "BUL", "PanzerIV", 0, nullptr }, { "SVK", "PanzerIV", 0, nullptr }, { "FIN", "PanzerIV", 0, nullptr },
			{ "ESP", "PanzerIV", 0, nullptr }, { "AUT", "PanzerIV", 0, nullptr },
			{ "MGL", "T34", 0, nullptr },
			{ "MAN", "Type97", 0, nullptr }, { "THA", "Type97", 0, nullptr },
		};
		return Inside::Pick(Rows, Inside::Plain(Of), 0, "Sherman");
	}

	/** What a nation's "HeavyTank" is drawn as: every country can raise a corps of them (quickbuild.ts), and beside its tanks on the
	 * BUILD screen it must be seen to be the heavier one. Always another type than LightTankOf's and MediumTankOf's, except where
	 * no heavier one of its make is modelled yet; for those nothing comes back, and the line tank stands: America (the Pershing
	 * is wanted), Britain and the dominions that go on to Shermans (the Churchill), France (whose line tank is the Char B1). */
	inline const char* HeavyTankOf(const std::string& Of, int Reached)
	{
		static const Inside::Row Rows[] = {
			{ "GER", "Tiger", 0, nullptr },
			{ "SOV", "KV1", 1942, "KV1Cast" }, { "MGL", "KV1", 1942, "KV1Cast" }, { "CHN", "KV1", 1942, "KV1Cast" },
			// (those Germany armed: Hungary fought in some ten of them in 1944, Italy's crews trained on them in 1943, and Japan bought
			// one that year which no ship could bring)
			{ "HUN", "Tiger", 0, nullptr }, { "ROM", "Tiger", 0, nullptr }, { "BUL", "Tiger", 0, nullptr }, { "SVK", "Tiger", 0, nullptr }, { "FIN", "Tiger", 0, nullptr },
			{ "ESP", "Tiger", 0, nullptr }, { "AUT", "Tiger", 0, nullptr }, { "ITA", "Tiger", 0, nullptr }, { "JAP", "Tiger", 0, nullptr },
			{ "MAN", "Tiger", 0, nullptr }, { "THA", "Tiger", 0, nullptr },
			// (the Sherman beside a line tank that is smaller: the Stuart until 1942, the Matilda until 1943; Australia keeps hers)
			{ "USA", "Sherman", 1942, "" }, { "UK", "Sherman", 1943, "" }, { "CAN", "Sherman", 1943, "" }, { "NZL", "Sherman", 1943, "" }, { "SAF", "Sherman", 1943, "" },
			{ "IND", "Sherman", 1943, "" }, { "AUS", "Sherman", 0, nullptr },
			{ "FRA", "", 0, nullptr }, { "VIC", "", 0, nullptr }, { "FFR", "", 0, nullptr },
		};
		// (every other: the Char B1, the one heavy tank that was in line in the West as the war began)
		return Inside::Pick(Rows, Inside::Plain(Of), Reached, "CharB1");
	}

	/** What a nation's plain fighter ("Fighter:GRE") is drawn as. */
	inline const char* FighterOf(const std::string& Of, int Reached)
	{
		static const Inside::Row Rows[] = {
			{ "SOV", "I16", 1942, "Yak" }, { "ITA", "C200", 1942, "C202" }, { "FRA", "MS406", 1940, "D520" }, { "VIC", "D520", 0, nullptr }, { "FFR", "D520", 1942, "Spitfire" },
			{ "GER", "Bf109", 0, nullptr }, { "USA", "Hawk75", 1941, "Warhawk" }, { "JAP", "Zero", 0, nullptr },
			{ "UK", "Hurricane", 1940, "Spitfire" }, { "CAN", "Hurricane", 1940, "Spitfire" }, { "AUS", "Hurricane", 1940, "Spitfire" }, { "NZL", "Hurricane", 1940, "Spitfire" },
			{ "SAF", "Hurricane", 1940, "Spitfire" }, { "IND", "Hurricane", 1940, "Spitfire" },
			// (Poland's gull wing, which Greece, Turkey, Romania and Bulgaria bought)
			{ "GRE", "P24", 1942, "Spitfire" }, { "POL", "P24", 1942, "Spitfire" }, { "ROM", "P24", 1942, "Bf109" }, { "BUL", "P24", 1942, "Bf109" }, { "TUR", "P24", 1942, "Fw190" },
			// (Fokker's: Finland's, the Netherlands' and Denmark's)
			{ "FIN", "D21", 1942, "Bf109" }, { "NED", "D21", 1942, "Spitfire" }, { "DEN", "D21", 1942, "Spitfire" },
			// (the last of the biplanes, all over the north and the Middle East)
			{ "NOR", "Gladiator", 1942, "Spitfire" }, { "SWE", "Gladiator", 1942, "Mustang" }, { "BEL", "Gladiator", 1942, "Spitfire" }, { "LUX", "Gladiator", 1942, "Spitfire" },
			{ "EST", "Gladiator", 1942, "Spitfire" }, { "LAT", "Gladiator", 1942, "Hurricane" }, { "LIT", "Gladiator", 1942, "Hurricane" }, { "IRL", "Gladiator", 1942, "Hurricane" },
			{ "POR", "Gladiator", 1942, "Spitfire" }, { "IRQ", "Gladiator", 1942, "Hurricane" }, { "EGY", "Gladiator", 1942, "Hurricane" }, { "AFG", "Gladiator", 1942, "Hurricane" },
			{ "SAU", "Gladiator", 1942, "Hurricane" }, { "YEM", "Gladiator", 1942, "Hurricane" }, { "NEP", "Gladiator", 1942, "Hurricane" }, { "TIB", "Gladiator", 1942, "Hurricane" },
			{ "YUG", "Hurricane", 1942, "Spitfire" },
			// (the Swiss built the Morane under licence)
			{ "SUI", "MS406", 1942, "Bf109" },
			{ "HUN", "C200", 1942, "Bf109" }, { "SVK", "Bf109", 0, nullptr }, { "CZE", "Bf109", 1942, "Spitfire" }, { "AUT", "Bf109", 0, nullptr },
			// (Polikarpov's, in Spain, China and Mongolia)
			{ "ESP", "I16", 1942, "Bf109" }, { "CHN", "I16", 1942, "Warhawk" }, { "MGL", "I16", 1942, "Yak" },
			{ "MAN", "Zero", 0, nullptr }, { "THA", "Hawk75", 1942, "Zero" }, { "IRN", "Hawk75", 1942, "Hurricane" },
			{ "ARG", "Hawk75", 1942, "Mustang" }, { "MEX", "Hawk75", 1942, "Mustang" },
		};
		// (every other, most of them the Americas': Curtiss's Hawk, and the Warhawk it grew into)
		return Inside::Pick(Rows, Inside::Plain(Of), Reached, Reached >= 1942 ? "Warhawk" : "Hawk75");
	}

	/** What a nation's plain bomber ("Bomber:GRE") is drawn as: never one of any number of engines but two, which the rules give it. */
	inline const char* BomberOf(const std::string& Of, int Reached)
	{
		static const Inside::Row Rows[] = {
			{ "SOV", "Pe2", 0, nullptr }, { "FRA", "LeO451", 0, nullptr }, { "VIC", "LeO451", 0, nullptr }, { "FFR", "LeO451", 1942, "Wellington" },
			{ "GER", "He111", 0, nullptr }, { "JAP", "Nell", 1941, "Betty" },
			{ "POL", "Wellington", 0, nullptr }, { "CZE", "Wellington", 0, nullptr },
			{ "ESP", "He111", 0, nullptr }, { "HUN", "He111", 0, nullptr }, { "BUL", "He111", 0, nullptr }, { "SVK", "He111", 0, nullptr }, { "AUT", "He111", 0, nullptr },
			{ "ROM", "He111", 0, nullptr }, { "SWE", "He111", 0, nullptr }, { "SUI", "He111", 0, nullptr },
			{ "THA", "Nell", 0, nullptr }, { "MAN", "Nell", 1942, "Betty" }, { "MGL", "Pe2", 0, nullptr }, { "CHN", "Pe2", 0, nullptr },
		};
		// (every other: Bristol's Blenheim, which Greece, Finland, Yugoslavia, Turkey, Romania and Portugal flew)
		return Inside::Pick(Rows, Inside::Plain(Of), Reached, "Blenheim");
	}

	/** A name the rules give, "Fighter:GRE", "Bomber:GRE", "BomberFine:GRE", "LightTank:GRE", "MediumTank:GRE" or "HeavyTank:GRE" (or the kind with
	 * its nation apart), as the machine it is drawn as, without its nation; empty for any other name. */
	inline std::string KindFor(const std::string& Name, const std::string& Nation, const Reach& R)
	{
		const size_t Colon = Name.find(':');
		const std::string Kind = Name.substr(0, Colon);
		// ("Fighter:GRE:GRE" too: the air battle puts the nation after a name that has it already)
		const std::string Nat = !Nation.empty() ? Nation : Colon == std::string::npos ? std::string() : Name.substr(Colon + 1, Name.find(':', Colon + 1) - Colon - 1);
		if (Nat.empty()) return std::string();
		if (Kind == "Fighter") return FighterOf(Nat, R.Of(Nat, 1));
		if (Kind == "Bomber" || Kind == "BomberFine") return BomberOf(Nat, R.Of(Nat, 2));
		if (Kind == "LightTank") return LightTankOf(Nat, R.Of(Nat, 0));
		if (Kind == "MediumTank") return MediumTankOf(Nat, R.Of(Nat, 0));
		if (Kind == "HeavyTank") return HeavyTankOf(Nat, R.Of(Nat, 0));
		return std::string();
	}

	/** Every machine the tables draw: for a test that each has its files, and the list the content is warmed by. */
	inline std::vector<std::string> Aircraft()
	{
		return { "P24", "Gladiator", "D21", "MS406", "I16", "Hawk75", "C200", "Blenheim", "Bf109", "Fw190", "Spitfire", "Hurricane", "Warhawk", "Mustang", "Zero", "Yak", "D520", "C202",
			"He111", "Wellington", "Nell", "Betty", "Pe2", "LeO451" };
	}
	inline std::vector<std::string> Tanks()
	{
		return { "T26", "LT38", "R35", "Stuart", "BT7", "7TP", "HaGo", "M13", "CharB1", "Matilda" };
	}

	/** The eight aircraft made for the countries that had none (24 December 2026): each comes in one coat for all of them, baked with
	 * its dirt, which Tint turns toward the paint of the one that flies it. */
	inline bool ForMany(const std::string& Kind)
	{
		for (const char* Each : { "P24", "Gladiator", "D21", "MS406", "I16", "Hawk75", "C200", "Blenheim" })
		{
			if (Kind == Each) return true;
		}
		return false;
	}
	/** What a coat's three colours (linear light) are multiplied by to come out in a country's paint: its hue whole, but its
	 * lightness only part of the way, so that a coat stays as dark and dirty as it was painted: the desert's sand on an olive
	 * drab machine makes a dusty tan one, not a pale one. And never more red and more blue than green at once by over a
	 * twentieth, or by over a quarter for the bluer: the sheet's greys and its pale blue belly take the tint too, and a khaki's
	 * turned them lilac. */
	inline std::array<double, 3> Tint(const std::array<double, 3>& Coat, const std::array<double, 3>& Country)
	{
		const auto Light = [](const std::array<double, 3>& C) { return std::max(0.002, 0.2126 * C[0] + 0.7152 * C[1] + 0.0722 * C[2]); };
		const double Lighter = Light(Country) / Light(Coat), Kept = std::min(1.35, std::max(0.85, std::pow(Lighter, 0.4)));
		std::array<double, 3> Out{};
		for (size_t K = 0; K < 3; ++K) Out[K] = Kept * std::min(1.6, std::max(0.6, Country[K] / std::max(0.002, Coat[K]) / Lighter));
		const double Lilac = std::min(Out[0], Out[2]) / Out[1];
		for (const size_t K : { size_t{ 0 }, size_t{ 2 } }) Out[K] = std::min(1.25 * Out[1], Lilac > 1.05 ? Out[K] * 1.05 / Lilac : Out[K]);
		return Out;
	}

	/** Whether a mark that a type's maker painted on it ("GER", "UK-A1", "FRA-FIN", "JAP-PLAIN") gives way to its owner's own: a Greek
	 * Spitfire flies in Greece's roundels, an Australian one, and a French one of Vichy's, in the marks it left the works with.
	 * Never for a mark that is nobody's ("*" and "*FIN", the owner's already; "#", its number). */
	inline bool Borrowed(const std::string& Mark, const std::string& Nation)
	{
		const std::string Maker = Mark.substr(0, Mark.find('-')), N = Inside::Plain(Nation);
		if (N.empty() || Maker == N) return false;
		if (Maker == "UK") return N != "CAN" && N != "AUS" && N != "NZL" && N != "SAF" && N != "IND";
		if (Maker == "FRA") return N != "VIC" && N != "FFR";
		return Maker == "GER" || Maker == "USA" || Maker == "SOV" || Maker == "ITA" || Maker == "JAP";
	}
	/** Whether such a mark is the maker's stripes, or cross, on the rudder. */
	inline bool OnRudder(const std::string& Mark) { return Mark == "ITA-CROSS" || (Mark.size() > 4 && Mark.compare(Mark.size() - 4, 4, "-FIN") == 0); }
	/** Whether it is a unit's own badge of the maker's air force, which nobody else wears at all. */
	inline bool OfAUnit(const std::string& Mark) { return Mark == "USA-GROUP"; }

	/** One piece of a country's own mark, in a square from -1 to 1, Up toward its top: a disc or a ring, a star, a triangle or a
	 * bar (the same layers as UnitTable::FInsigniaLayer, colours as 8-bit sRGB). */
	struct Layer
	{
		enum class Shape { Ring, Triangle, Star, Bar } Of = Shape::Ring;
		unsigned Colour = 0xFFFFFF;
		double Inner = 0.0, Outer = 1.0, Turn = 0.0;
		int Points = 5;
		double Across0 = 0.0, Across1 = 0.0, Up0 = 0.0, Up1 = 0.0;
	};
	using Emblem = std::vector<Layer>;

	/** Whether a layer covers a place of the mark's square. */
	inline bool Covers(const Layer& L, double Across, double Up)
	{
		constexpr double Full = 6.283185307179586;
		const double Out = std::hypot(Across, Up);
		// (the angle from straight up, clockwise)
		const double Turned = std::atan2(Across, Up);
		auto Straight = [Out](double Angle, double Inner, double Outer, int Points)
		{
			// (between a point and the notch beside it the edge is the straight line from the one to the other)
			const double Each = Full / Points;
			double Off = std::fabs(std::remainder(Angle, Each));
			const double Half = 0.5 * Each;
			const double Edge = Outer * Inner * std::sin(Half) / (Outer * std::sin(Off) + Inner * std::sin(Half - Off));
			return Out <= Edge;
		};
		switch (L.Of)
		{
		case Layer::Shape::Ring: return Out >= L.Inner && Out <= L.Outer;
		case Layer::Shape::Triangle: return Straight(Turned - L.Turn * Full / 360.0, 0.5 * L.Outer, L.Outer, 3);
		case Layer::Shape::Star: return Straight(Turned, L.Inner * L.Outer, L.Outer, std::max(3, L.Points));
		case Layer::Shape::Bar: return Across >= std::min(L.Across0, L.Across1) && Across <= std::max(L.Across0, L.Across1) && Up >= std::min(L.Up0, L.Up1) && Up <= std::max(L.Up0, L.Up1);
		}
		return false;
	}

	/** Which coat of paint each layer is, 0 the first: one over whatever it covers of another colour, and side by side or in one
	 * colour the same (a mark of many small pieces, each a hair above the last, stood off the skin seen from the side). */
	inline std::vector<int> Coats(const Emblem& Mark)
	{
		std::vector<int> Out(Mark.size(), 0);
		constexpr int Fine = 40;
		for (size_t K = 1; K < Mark.size(); ++K)
		{
			for (size_t Under = 0; Under < K; ++Under)
			{
				int Shared = 0;
				for (int I = 0; I < Fine * Fine; ++I)
				{
					const double X = (2.0 * (I % Fine) + 1.0) / Fine - 1.0, Y = (2.0 * (I / Fine) + 1.0) / Fine - 1.0;
					Shared += Covers(Mark[K], X, Y) && Covers(Mark[Under], X, Y) ? 1 : 0;
				}
				if (Shared > 0) Out[K] = std::max(Out[K], Out[Under] + (Mark[K].Colour == Mark[Under].Colour ? 0 : 1));
			}
		}
		return Out;
	}

	/** The marks the campaign draws by hand, not from the art director's table (FMiniatureMesh::WingMarking), as layers: the same
	 * colours and sizes. Empty for any other nation. */
	inline Emblem HandDrawn(const std::string& Of)
	{
		constexpr unsigned White = 0xF2F0E8, Red = 0xC8102E, Blue = 0x1F3A93, Black = 0x141414, Yellow = 0xF2C200, Green = 0x1E8A44, Orange = 0xF47B20;
		auto Disc = [](double Size, unsigned Colour) { Layer L; L.Outer = Size; L.Colour = Colour; return L; };
		auto Ring = [](double Inner, double Outer, unsigned Colour) { Layer L; L.Inner = Inner; L.Outer = Outer; L.Colour = Colour; return L; };
		auto Bar = [](double X0, double Y0, double X1, double Y1, unsigned Colour) { Layer L; L.Of = Layer::Shape::Bar; L.Across0 = X0; L.Up0 = Y0; L.Across1 = X1; L.Up1 = Y1; L.Colour = Colour; return L; };
		// (rings side by side, not discs one on another: nothing under a colour to show through it where a plate steps)
		auto Rings = [&](unsigned Outer, unsigned Middle, unsigned Centre) { return Emblem{ Ring(0.66, 1.0, Outer), Ring(0.33, 0.66, Middle), Disc(0.33, Centre) }; };
		const std::string N = Inside::Plain(Of);
		if (N == "GRE") return Rings(0x0D5EAF, White, 0x0D5EAF);
		if (N == "BEL") return Rings(Red, Yellow, Black);
		if (N == "NED") return { Ring(0.66, 1.0, Red), Ring(0.33, 0.66, White), Ring(0.16, 0.33, Blue), Disc(0.16, Orange) };
		if (N == "ROM") return Rings(Red, Yellow, Blue);
		if (N == "YUG") return Rings(Blue, White, Red);
		if (N == "ESP") return Rings(Red, Yellow, Red);
		if (N == "HUN") return Rings(Red, White, Green);
		if (N == "BUL") return Rings(Red, Green, White);
		if (N == "NOR") return Rings(Red, White, Blue);
		if (N == "DEN") return Rings(Red, White, Red);
		if (N == "IRL") return Rings(Green, White, Orange);
		if (N == "SWE") return { Ring(0.82, 1.0, Yellow), Disc(0.82, 0x006AA7) };
		if (N == "FIN") return { Ring(0.7, 1.0, White), Ring(0.4, 0.7, 0x003580), Disc(0.4, White) };
		if (N == "TUR") return { Ring(0.8, 1.0, White), Disc(0.8, 0xE30A17) };
		if (N == "POL") return { Bar(-1.0, 0.0, 0.0, 1.0, White), Bar(0.0, 0.0, 1.0, 1.0, Red), Bar(-1.0, -1.0, 0.0, 0.0, Red), Bar(0.0, -1.0, 1.0, 0.0, White) };
		if (N == "SUI") return { Disc(1.0, 0xDA291C), Bar(-0.19, -0.62, 0.19, 0.62, White), Bar(-0.62, -0.19, -0.19, 0.19, White), Bar(0.19, -0.19, 0.62, 0.19, White) };
		if (N == "POR") return { Disc(1.0, White), Bar(-0.2, -0.8, 0.2, 0.8, Red), Bar(-0.8, -0.2, -0.2, 0.2, Red), Bar(0.2, -0.2, 0.8, 0.2, Red) };
		if (N == "CHN")
		{
			Layer Star;
			Star.Of = Layer::Shape::Star;
			Star.Points = 12;
			Star.Inner = 0.6;
			Star.Outer = 0.82;
			Star.Colour = White;
			return { Disc(1.0, 0x0A1C8C), Star };
		}
		return Emblem();
	}

	/** A country's own coat and mark in a land battle, for one that the battle's own coats and marks do not know: the paint of
	 * its vehicles, the second colour of its camouflage (none: the first), and its mark. */
	struct Coat
	{
		unsigned Paint = 0, Second = 0;
		bool bPaint = false, bSecond = false;
		Emblem Mark;
	};
	/** The powers whose vehicles have coats and marks of the battle's own (LandKit's NationCoat, MarkWorn and the coats in their
	 * files): they keep them. */
	inline bool HasOwnDress(const std::string& Of)
	{
		for (const char* Each : { "GER", "SOV", "USA", "UK", "CAN", "AUS", "NZL", "SAF", "IND", "FRA", "VIC", "FFR", "ITA", "JAP" })
		{
			if (Inside::Plain(Of) == Each) return true;
		}
		return false;
	}
	inline std::string Hex(unsigned Colour)
	{
		static const char Digit[] = "0123456789ABCDEF";
		std::string Out;
		for (int K = 5; K >= 0; --K) Out += Digit[(Colour >> (K * 4)) & 15u];
		return Out;
	}
	inline unsigned Darker(unsigned Colour, double By)
	{
		unsigned Out = 0;
		for (int K = 2; K >= 0; --K) Out = (Out << 8) | static_cast<unsigned>(static_cast<double>((Colour >> (K * 8)) & 255u) * By + 0.5);
		return Out;
	}
}
