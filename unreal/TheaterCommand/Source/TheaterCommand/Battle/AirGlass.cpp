#include "Battle/AirGlass.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>
#include <utility>

namespace AirGlass
{
	namespace
	{
		/** The words of a list of strings in a file's text ("paint_names":["upper",...]); none where there is no such list. */
		std::vector<std::string> WordsOf(const std::string& FileText, const char* Name)
		{
			std::vector<std::string> Out;
			const size_t Key = FileText.find(std::string("\"") + Name + "\"");
			const size_t Open = Key == std::string::npos ? std::string::npos : FileText.find('[', Key);
			const size_t Close = Open == std::string::npos ? std::string::npos : FileText.find(']', Open);
			if (Close == std::string::npos)
			{
				return Out;
			}
			size_t At = Open + 1;
			while (At < Close)
			{
				const size_t Begin = FileText.find('"', At);
				if (Begin == std::string::npos || Begin >= Close)
				{
					break;
				}
				const size_t End = FileText.find('"', Begin + 1);
				if (End == std::string::npos || End > Close)
				{
					break;
				}
				Out.push_back(FileText.substr(Begin + 1, End - Begin - 1));
				At = End + 1;
			}
			return Out;
		}

		Sort SortOf(const std::string& Name)
		{
			static const std::set<std::string> Glass = { "glass", "glint" };
			static const std::set<std::string> Men = { "skin", "suit", "vest", "leather", "goggles", "boot", "head" };
			static const std::set<std::string> Walls = { "upper", "upper2", "under", "nose", "glare", "frame", "patch", "inside", "room" };
			return Glass.count(Name) ? Sort::Pane : Men.count(Name) ? Sort::Man : Walls.count(Name) ? Sort::Wall : Sort::Other;
		}

		double GlassSat(double V)
		{
			return std::min(std::max(V, 0.0), 1.0);
		}

		double GlassDot(const AirSheen::Vec3& A, const AirSheen::Vec3& B)
		{
			return A.X * B.X + A.Y * B.Y + A.Z * B.Z;
		}

		double GlassMix(double A, double B, double T)
		{
			return A + (B - A) * T;
		}

		/** A triangle's middle, and the way it faces (a unit; none for one with no area). */
		struct Tile
		{
			double Mid[3] = { 0.0, 0.0, 0.0 };
			double Out[3] = { 0.0, 0.0, 0.0 };
			bool bFlat = true;
		};
	}

	Paints PaintsOf(const std::string& FileText)
	{
		Paints Are;
		const std::vector<std::string> Names = WordsOf(FileText, "paint_names");
		const std::vector<std::string> Colours = WordsOf(FileText, "colours");
		int Best = -1;
		for (size_t K = 0; K < Names.size(); ++K)
		{
			const bool bInside = Names[K] == "inside", bRoom = Names[K] == "room";
			Are.Of.push_back(SortOf(Names[K]));
			Are.Within.push_back(bInside || bRoom);
			if (Names[K] == "lens")
			{
				Are.Lens = static_cast<int>(K);
			}
			else if (Names[K] == "goggles")
			{
				Are.Goggles = static_cast<int>(K);
			}
			if (bInside || (bRoom && Best < 0))
			{
				Best = static_cast<int>(K);
			}
		}
		if (Best >= 0 && static_cast<size_t>(Best) < Colours.size())
		{
			std::string Hex = Colours[static_cast<size_t>(Best)];
			if (!Hex.empty() && Hex[0] == '#')
			{
				Hex = Hex.substr(1);
			}
			char* End = nullptr;
			const unsigned long Value = Hex.size() == 6 ? std::strtoul(Hex.c_str(), &End, 16) : 0;
			if (End && *End == '\0')
			{
				for (int C = 0; C < 3; ++C)
				{
					Are.Lining[C] = static_cast<unsigned char>(std::lround(static_cast<double>((Value >> (16 - 8 * C)) & 0xFF) * LiningKept));
				}
			}
		}
		return Are;
	}

	Opened Open(const Paints& Are, const std::vector<int>& PointPaints, const std::vector<double>& Points, const std::vector<double>& Facings, const std::vector<int>& Triangles)
	{
		Opened Found;
		const size_t Known = PointPaints.size();
		if (Are.Of.empty() || Known == 0 || Points.size() < Known * 3 || Facings.size() < Known * 3)
		{
			return Found;
		}
		for (const int Paint : PointPaints)
		{
			Found.Men += Are.At(Paint) == Sort::Man ? 1 : 0;
			Found.Inside += Are.IsWithin(Paint) ? 1 : 0;
		}
		if (Found.Men == 0 || Found.Inside == 0)
		{
			return Found;
		}
		// (what all three corners of a triangle are; Other where they differ, or one is not the file's)
		auto SortAt = [&](size_t T)
		{
			Sort Is = Sort::Other;
			for (size_t C = 0; C < 3; ++C)
			{
				const int Point = Triangles[T * 3 + C];
				if (Point < 0 || static_cast<size_t>(Point) >= Known)
				{
					return Sort::Other;
				}
				const Sort Here = Are.At(PointPaints[static_cast<size_t>(Point)]);
				if (C > 0 && Here != Is)
				{
					return Sort::Other;
				}
				Is = Here;
			}
			return Is;
		};
		auto TileAt = [&](size_t T)
		{
			Tile Made;
			double P[3][3], Way[3] = { 0.0, 0.0, 0.0 };
			for (size_t C = 0; C < 3; ++C)
			{
				const size_t Point = static_cast<size_t>(Triangles[T * 3 + C]) * 3;
				for (size_t A = 0; A < 3; ++A)
				{
					P[C][A] = Points[Point + A];
					Made.Mid[A] += P[C][A] / 3.0;
					Way[A] += Facings[Point + A];
				}
			}
			double U[3], V[3];
			for (size_t A = 0; A < 3; ++A)
			{
				U[A] = P[1][A] - P[0][A];
				V[A] = P[2][A] - P[0][A];
			}
			const double N[3] = { U[1] * V[2] - U[2] * V[1], U[2] * V[0] - U[0] * V[2], U[0] * V[1] - U[1] * V[0] };
			const double Long = std::sqrt(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]);
			if (Long > 1.0e-12)
			{
				const double Turn = (N[0] * Way[0] + N[1] * Way[1] + N[2] * Way[2] < 0.0 ? -1.0 : 1.0) / Long;
				for (size_t A = 0; A < 3; ++A)
				{
					Made.Out[A] = N[A] * Turn;
				}
				Made.bFlat = false;
			}
			return Made;
		};
		const size_t Count = Triangles.size() / 3;
		std::vector<int> Walls;
		// (the panes' middles and ways out, one of each 12 cm and each half turn or so: a turret's dome is hundreds of small
		// tiles that all see the same wall; kept by the cube of LinedWithinM they lie in)
		using Cell = std::array<int, 3>;
		std::map<Cell, std::vector<Tile>> Near;
		std::set<std::array<int, 6>> Had;
		auto CellOf = [](const double At[3])
		{
			return Cell{ static_cast<int>(std::floor(At[0] / LinedWithinM)), static_cast<int>(std::floor(At[1] / LinedWithinM)), static_cast<int>(std::floor(At[2] / LinedWithinM)) };
		};
		for (size_t T = 0; T < Count; ++T)
		{
			const Sort Is = SortAt(T);
			if (Is == Sort::Wall)
			{
				Walls.push_back(static_cast<int>(T));
			}
			else if (Is == Sort::Pane)
			{
				Found.Panes.push_back(static_cast<int>(T));
				const Tile Made = TileAt(T);
				std::array<int, 6> Mark{};
				for (size_t A = 0; A < 3; ++A)
				{
					Mark[A] = static_cast<int>(std::lround(Made.Mid[A] / 0.12));
					Mark[A + 3] = static_cast<int>(std::lround(Made.Out[A] * 2.0));
				}
				if (!Made.bFlat && Had.insert(Mark).second)
				{
					Near[CellOf(Made.Mid)].push_back(Made);
				}
			}
		}
		if (Found.Panes.empty())
		{
			return Found;
		}
		Found.bOpen = true;
		// (the men's pieces laid inside out: their triangles joined by the places their corners share, paint by paint)
		std::vector<int> MenHere;
		for (size_t T = 0; T < Count; ++T)
		{
			if (SortAt(T) == Sort::Man && PointPaints[static_cast<size_t>(Triangles[T * 3])] == PointPaints[static_cast<size_t>(Triangles[T * 3 + 1])]
				&& PointPaints[static_cast<size_t>(Triangles[T * 3])] == PointPaints[static_cast<size_t>(Triangles[T * 3 + 2])])
			{
				MenHere.push_back(static_cast<int>(T));
			}
		}
		std::map<std::array<long, 4>, int> Places;
		std::vector<int> Joined;
		auto PlaceOf = [&](int Point)
		{
			const size_t At = static_cast<size_t>(Point) * 3;
			const std::array<long, 4> Mark{ std::lround(Points[At] * 1.0e4), std::lround(Points[At + 1] * 1.0e4), std::lround(Points[At + 2] * 1.0e4), static_cast<long>(PointPaints[static_cast<size_t>(Point)]) };
			const auto Put = Places.emplace(Mark, static_cast<int>(Joined.size()));
			if (Put.second)
			{
				Joined.push_back(static_cast<int>(Joined.size()));
			}
			return Put.first->second;
		};
		auto RootOf = [&Joined](int Place)
		{
			while (Joined[static_cast<size_t>(Place)] != Place)
			{
				Joined[static_cast<size_t>(Place)] = Joined[static_cast<size_t>(Joined[static_cast<size_t>(Place)])];
				Place = Joined[static_cast<size_t>(Place)];
			}
			return Place;
		};
		std::vector<std::array<int, 3>> MenPlaces;
		for (const int T : MenHere)
		{
			std::array<int, 3> Three{};
			for (size_t C = 0; C < 3; ++C)
			{
				Three[C] = PlaceOf(Triangles[static_cast<size_t>(T) * 3 + C]);
			}
			MenPlaces.push_back(Three);
			Joined[static_cast<size_t>(RootOf(Three[1]))] = RootOf(Three[0]);
			Joined[static_cast<size_t>(RootOf(Three[2]))] = RootOf(Three[0]);
		}
		std::map<int, std::vector<size_t>> Pieces;
		for (size_t K = 0; K < MenHere.size(); ++K)
		{
			Pieces[RootOf(MenPlaces[K][0])].push_back(K);
		}
		std::set<int> About;
		for (const auto& Piece : Pieces)
		{
			if (Piece.second.size() < static_cast<size_t>(TurnedLeast))
			{
				continue;
			}
			double Mid[3] = { 0.0, 0.0, 0.0 };
			std::map<std::pair<int, int>, int> Edges;
			for (const size_t K : Piece.second)
			{
				const Tile Made = TileAt(static_cast<size_t>(MenHere[K]));
				for (size_t A = 0; A < 3; ++A)
				{
					Mid[A] += Made.Mid[A] / static_cast<double>(Piece.second.size());
					const int From = MenPlaces[K][A], To = MenPlaces[K][(A + 1) % 3];
					if (From != To)
					{
						++Edges[{ std::min(From, To), std::max(From, To) }];
					}
				}
			}
			size_t Shared = 0;
			for (const auto& Edge : Edges)
			{
				Shared += Edge.second == 2 ? 1 : 0;
			}
			if (Shared * 5 < Edges.size() * 4)
			{
				continue;
			}
			// (its volume: each triangle's area by how far out its own facing carries it from the piece's middle)
			double Volume = 0.0;
			for (const size_t K : Piece.second)
			{
				const size_t T = static_cast<size_t>(MenHere[K]);
				const Tile Made = TileAt(T);
				const size_t P0 = static_cast<size_t>(Triangles[T * 3]) * 3, P1 = static_cast<size_t>(Triangles[T * 3 + 1]) * 3, P2 = static_cast<size_t>(Triangles[T * 3 + 2]) * 3;
				double U[3], V[3], Out = 0.0;
				for (size_t A = 0; A < 3; ++A)
				{
					U[A] = Points[P1 + A] - Points[P0 + A];
					V[A] = Points[P2 + A] - Points[P0 + A];
					Out += (Made.Mid[A] - Mid[A]) * Made.Out[A];
				}
				const double N[3] = { U[1] * V[2] - U[2] * V[1], U[2] * V[0] - U[0] * V[2], U[0] * V[1] - U[1] * V[0] };
				Volume += Out * std::sqrt(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]) / 6.0;
			}
			if (Volume < 0.0)
			{
				for (const size_t K : Piece.second)
				{
					Found.Turned.push_back(MenHere[K]);
					for (size_t C = 0; C < 3; ++C)
					{
						About.insert(Triangles[static_cast<size_t>(MenHere[K]) * 3 + C]);
					}
				}
			}
		}
		std::sort(Found.Turned.begin(), Found.Turned.end());
		Found.TurnedPoints.assign(About.begin(), About.end());
		// (the glasses of their goggles: the small pieces of `lens` that have a cup about them)
		if (Are.Lens >= 0 && Are.Goggles >= 0)
		{
			std::vector<size_t> Cups;
			for (size_t K = 0; K < Known; ++K)
			{
				if (PointPaints[K] == Are.Goggles)
				{
					Cups.push_back(K * 3);
				}
			}
			std::map<int, std::vector<int>> Glasses; // (their triangles, by the piece's root)
			std::vector<std::pair<int, int>> OfLens;
			for (size_t T = 0; T < Count; ++T)
			{
				const int* Three = &Triangles[T * 3];
				if (std::all_of(Three, Three + 3, [&](int P) { return P >= 0 && static_cast<size_t>(P) < Known && PointPaints[static_cast<size_t>(P)] == Are.Lens; }))
				{
					const int First = PlaceOf(Three[0]), Second = PlaceOf(Three[1]), Third = PlaceOf(Three[2]);
					Joined[static_cast<size_t>(RootOf(Second))] = RootOf(First);
					Joined[static_cast<size_t>(RootOf(Third))] = RootOf(First);
					OfLens.push_back({ static_cast<int>(T), First });
				}
			}
			for (const auto& One : OfLens)
			{
				Glasses[RootOf(One.second)].push_back(One.first);
			}
			for (const auto& Glass : Glasses)
			{
				std::set<int> Its;
				double Low[3] = { 1.0e9, 1.0e9, 1.0e9 }, High[3] = { -1.0e9, -1.0e9, -1.0e9 };
				for (const int T : Glass.second)
				{
					Its.insert(&Triangles[static_cast<size_t>(T) * 3], &Triangles[static_cast<size_t>(T) * 3] + 3);
				}
				for (const int P : Its)
				{
					for (size_t A = 0; A < 3; ++A)
					{
						Low[A] = std::min(Low[A], Points[static_cast<size_t>(P) * 3 + A]);
						High[A] = std::max(High[A], Points[static_cast<size_t>(P) * 3 + A]);
					}
				}
				const auto Within = [&](size_t At, double Reach)
				{
					double Square = 0.0;
					for (size_t A = 0; A < 3; ++A)
					{
						const double Off = Points[At + A] - (Low[A] + High[A]) * 0.5;
						Square += Off * Off;
					}
					return Square < Reach * Reach;
				};
				if (Glass.second.size() <= static_cast<size_t>(LensMost) && std::all_of(Its.begin(), Its.end(), [&](int P) { return Within(static_cast<size_t>(P) * 3, LensRimM); })
					&& std::any_of(Cups.begin(), Cups.end(), [&](size_t At) { return Within(At, LensCupM); }))
				{
					Found.Lenses.insert(Found.Lenses.end(), Its.begin(), Its.end());
				}
			}
			std::sort(Found.Lenses.begin(), Found.Lenses.end());
		}
		for (const int T : Walls)
		{
			const Tile Wall = TileAt(static_cast<size_t>(T));
			if (Wall.bFlat)
			{
				continue;
			}
			const Cell Own = CellOf(Wall.Mid);
			bool bLined = false;
			for (int X = -1; X <= 1 && !bLined; ++X)
			{
				for (int Y = -1; Y <= 1 && !bLined; ++Y)
				{
					for (int Z = -1; Z <= 1 && !bLined; ++Z)
					{
						const auto Here = Near.find(Cell{ Own[0] + X, Own[1] + Y, Own[2] + Z });
						if (Here == Near.end())
						{
							continue;
						}
						for (const Tile& Pane : Here->second)
						{
							double Square = 0.0, Back = 0.0, Behind = 0.0;
							for (size_t A = 0; A < 3; ++A)
							{
								const double Off = Wall.Mid[A] - Pane.Mid[A];
								Square += Off * Off;
								Back += Off * Wall.Out[A];
								Behind += Off * Pane.Out[A];
							}
							// (near it, turned away from it, and on the inner side of it)
							if (Square < LinedWithinM * LinedWithinM && Back > 0.02 && Behind < -0.01)
							{
								bLined = true;
								break;
							}
						}
					}
				}
			}
			if (bLined)
			{
				Found.Lining.push_back(T);
			}
		}
		return Found;
	}

	bool StaysPainted(const std::string& Shape, const std::string& Asked)
	{
		const std::string File = Shape.substr(0, Shape.find(':'));
		if (File.empty())
		{
			return false;
		}
		for (const std::string& Names : { std::string(StillPainted), Asked })
		{
			for (size_t Start = 0; Start <= Names.size();)
			{
				const size_t Comma = std::min(Names.find(',', Start), Names.size());
				const size_t First = Names.find_first_not_of(' ', Start);
				if (First < Comma && Names.substr(First, Names.find_last_not_of(' ', Comma - 1) + 1 - First) == File)
				{
					return true;
				}
				Start = Comma + 1;
			}
		}
		return false;
	}

	bool ParseLook(const std::string& Words, Tune& T, std::string& Why)
	{
		const char* Names[5] = { "veil", "face", "rim", "glint", "far" };
		const double Most[5] = { 1.0, 1.0, 1.0, 4.0, 1.0 };
		double* Into[5] = { &T.Veil, &T.Face, &T.Rim, &T.Glint, &T.Far };
		Why.clear();
		auto Say = [&Why](const std::string& What) { Why += (Why.empty() ? "" : "; ") + What; };
		size_t Start = 0;
		for (size_t Index = 0; Start <= Words.size(); ++Index)
		{
			const size_t Comma = std::min(Words.find(',', Start), Words.size());
			const std::string Word = Words.substr(Start, Comma - Start);
			Start = Comma + 1;
			if (Index >= 5)
			{
				Say("more than five numbers: the rest ignored");
				break;
			}
			if (Word.find_first_not_of(' ') == std::string::npos)
			{
				continue;
			}
			char* End = nullptr;
			const double Asked = std::strtod(Word.c_str(), &End);
			if (End == Word.c_str() || *End != '\0' || !std::isfinite(Asked))
			{
				Say(std::string(Names[Index]) + " \"" + Word + "\" is not a number: kept");
				continue;
			}
			*Into[Index] = std::min(std::max(Asked, 0.0), Most[Index]);
			if (*Into[Index] != Asked)
			{
				Say(std::string(Names[Index]) + " " + Word + " clamped");
			}
		}
		return Why.empty();
	}

	Seen Look(const AirSheen::Rgb& Albedo, const AirSheen::Vec3& N, const AirSheen::Vec3& E, const AirSheen::Vec3& S, double Sun, const AirSheen::Rgb& Sky, const AirSheen::Rgb& Below, const Tune& T, double AwayM)
	{
		// (how much it mirrors: little looked at squarely, nearly all along its face, as the fifth power of the slant)
		const double Toward = GlassDot(N, E);
		const double Slant = 1.0 - GlassSat(Toward);
		const double Slant2 = Slant * Slant;
		const double Mirrors = GlassMix(T.Face, T.Rim, Slant2 * Slant2 * Slant);
		// (what it mirrors: the eye's way turned about its facing, and the half of the world that meets)
		const AirSheen::Vec3 R{ N.X * (Toward * 2.0) - E.X, N.Y * (Toward * 2.0) - E.Y, N.Z * (Toward * 2.0) - E.Z };
		const double Half = GlassSat(R.Z * 0.5 + 0.5);
		// (its own tint, lit by the half of the world it faces)
		const double FaceHalf = N.Z * 0.5 + 0.5;
		// (the sun in it: a spot some 8 degrees across, by eight squarings)
		double Spot = GlassSat(GlassDot(R, S));
		for (int K = 0; K < 8; ++K)
		{
			Spot *= Spot;
		}
		const double Lit = Spot * Sun;
		// (its tint from afar: the veil it has close up within VeilFromM, evenly more to Far)
		const double Veil = GlassMix(T.Veil, T.Far, GlassSat((AwayM + VeilFromM * -1.0) * VeilPerM));
		const double Tint = (1.0 - Mirrors) * Veil;
		Seen Out;
		Out.Share = GlassSat(Mirrors + Tint + Spot * GlassSat(Sun));
		const double Over = std::max(Out.Share, 0.01);
		auto Sum = [&](double Own, double Above, double Under)
		{
			return (Own * GlassMix(Under, Above, FaceHalf) * Tint + GlassMix(Under, Above, Half) * Mirrors + Lit) / Over;
		};
		Out.Light = AirSheen::Rgb{ Sum(Albedo.R, Sky.R, Below.R), Sum(Albedo.G, Sky.G, Below.G), Sum(Albedo.B, Sky.B, Below.B) };
		return Out;
	}
}
