#include "Battle/ShipFineCore.h"

#include "Battle/NavyKin.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ShipFineCore
{
	namespace
	{
		/** Little-endian numbers off a run of bytes, never past its end. */
		struct Reader
		{
			const uint8_t* At = nullptr;
			size_t Left = 0;
			bool bGood = true;

			const uint8_t* Take(size_t Many)
			{
				if (!bGood || Many > Left)
				{
					bGood = false;
					return nullptr;
				}
				const uint8_t* Here = At;
				At += Many;
				Left -= Many;
				return Here;
			}
			uint32_t Whole()
			{
				const uint8_t* B = Take(4);
				return B ? static_cast<uint32_t>(B[0]) | static_cast<uint32_t>(B[1]) << 8 | static_cast<uint32_t>(B[2]) << 16 | static_cast<uint32_t>(B[3]) << 24 : 0u;
			}
			float Real()
			{
				const uint32_t Bits = Whole();
				float Out = 0.0f;
				std::memcpy(&Out, &Bits, sizeof(Out));
				return Out;
			}
		};

		/** More points or triangles than any ship has: a file that says so is broken. */
		constexpr uint32_t Most = 4000000u;
		constexpr uint32_t MostGroups = 64u;

		uint64_t Mix(uint64_t X)
		{
			X ^= X >> 33;
			X *= 0xff51afd7ed558ccdull;
			X ^= X >> 33;
			X *= 0xc4ceb9fe1a85ec53ull;
			X ^= X >> 33;
			return X;
		}
	}

	const char* NameOf(Form Which)
	{
		return Which == Form::Near ? "near" : Which == Form::Mid ? "mid" : "far";
	}

	Range Mesh::Between(int First, int Last) const
	{
		Range Out;
		bool bAny = false;
		for (int K = std::max(First, 0); K <= Last && K < static_cast<int>(Groups.size()); ++K)
		{
			const Range& One = Groups[static_cast<size_t>(K)];
			if (One.Indices == 0)
			{
				continue;
			}
			if (!bAny)
			{
				Out = One;
				bAny = true;
				continue;
			}
			Out.Indices = One.FirstIndex + One.Indices - Out.FirstIndex;
			Out.LeastPoint = std::min(Out.LeastPoint, One.LeastPoint);
			Out.MostPoint = std::max(Out.MostPoint, One.MostPoint);
		}
		return Out;
	}

	uint32_t LeaveOut(Mesh& Of, const std::vector<std::pair<uint32_t, uint32_t>>& Runs)
	{
		std::vector<uint8_t> Out(Of.Points, 0);
		for (const std::pair<uint32_t, uint32_t>& Run : Runs)
		{
			const size_t From = std::min<size_t>(Run.first, Out.size()), To = std::min<size_t>(From + Run.second, Out.size());
			std::fill(Out.begin() + static_cast<std::ptrdiff_t>(From), Out.begin() + static_cast<std::ptrdiff_t>(To), static_cast<uint8_t>(1));
		}
		// (the groups lie one after another in Index, and still do after)
		size_t Kept = 0;
		for (Range& Group : Of.Groups)
		{
			const size_t From = Group.FirstIndex, To = From + Group.Indices;
			Group.FirstIndex = static_cast<uint32_t>(Kept);
			for (size_t K = From; K + 2 < To; K += 3)
			{
				if (Out[Of.Index[K]] && Out[Of.Index[K + 1]] && Out[Of.Index[K + 2]])
				{
					continue;
				}
				for (size_t C = 0; C < 3; ++C)
				{
					Of.Index[Kept++] = Of.Index[K + C];
				}
			}
			Group.Indices = static_cast<uint32_t>(Kept) - Group.FirstIndex;
		}
		const uint32_t Gone = static_cast<uint32_t>((Of.Index.size() - Kept) / 3);
		Of.Index.resize(Kept);
		Of.Triangles -= std::min(Of.Triangles, Gone);
		return Gone;
	}

	uint32_t EvenShade(Mesh& Of)
	{
		const size_t Count = Of.Points;
		if (Of.Shade.size() != Count || Of.At.size() != Count * 3 || Of.Facing.size() != Count * 3)
		{
			return 0;
		}
		auto Apart2 = [&](uint32_t A, uint32_t B)
		{
			double Sum = 0.0;
			for (size_t K = 0; K < 3; ++K)
			{
				const double D = static_cast<double>(Of.At[A * size_t(3) + K]) - static_cast<double>(Of.At[B * size_t(3) + K]);
				Sum += D * D;
			}
			return Sum;
		};
		auto OnePlate = [&](uint32_t A, uint32_t B)
		{
			int Dot = 0;
			for (size_t K = 0; K < 3; ++K)
			{
				Dot += static_cast<int>(Of.Facing[A * size_t(3) + K]) * static_cast<int>(Of.Facing[B * size_t(3) + K]);
			}
			return Dot > 15322; // (0.95 of 127 by 127)
		};
		// Every side of a triangle that is long and lies in one plate, from both its ends.
		auto EachSide = [&](auto&& Do)
		{
			for (size_t T = 0; T + 2 < Of.Index.size(); T += 3)
			{
				for (size_t C = 0; C < 3; ++C)
				{
					const uint32_t A = Of.Index[T + C], B = Of.Index[T + (C + 1) % 3];
					if (Apart2(A, B) > ShadeFar * ShadeFar && OnePlate(A, B))
					{
						Do(A, B);
						Do(B, A);
					}
				}
			}
		};
		std::vector<uint32_t> First(Count + 1, 0);
		EachSide([&](uint32_t A, uint32_t) { ++First[A + size_t(1)]; });
		for (size_t K = 0; K < Count; ++K)
		{
			First[K + 1] += First[K];
		}
		std::vector<uint32_t> FarOnes(First[Count]), Next(First.begin(), First.end() - 1);
		EachSide([&](uint32_t A, uint32_t B) { FarOnes[Next[A]++] = B; });
		std::vector<uint8_t> Evened = Of.Shade, Theirs;
		uint32_t Lifted = 0;
		for (uint32_t K = 0; K < Of.Points; ++K)
		{
			const size_t Many = First[K + size_t(1)] - First[K];
			if (Many < 2)
			{
				continue;
			}
			Theirs.clear();
			double Long = 0.0;
			for (size_t N = 0; N < Many; ++N)
			{
				const uint32_t There = FarOnes[First[K] + N];
				Theirs.push_back(Of.Shade[There]);
				Long += std::sqrt(Apart2(K, There));
			}
			// (the lower quarter of them, so that a dark edge that runs on past this point counts as one)
			const size_t Quarter = (Many - 1) / 4;
			std::nth_element(Theirs.begin(), Theirs.begin() + static_cast<std::ptrdiff_t>(Quarter), Theirs.end());
			const double Around = Theirs[Quarter], Own = Of.Shade[K];
			if (Around - Own < ShadeLeast * 255.0)
			{
				continue;
			}
			Evened[K] = static_cast<uint8_t>(std::lround(Around - (Around - Own) * std::min(1.0, ShadeReach * static_cast<double>(Many) / Long)));
			++Lifted;
		}
		Of.Shade.swap(Evened);
		return Lifted;
	}

	std::vector<Range> SetApart(Mesh& Of, const std::vector<std::vector<std::pair<uint32_t, uint32_t>>>& Pieces)
	{
		std::vector<Range> Out(Pieces.size());
		if (Of.Groups.empty() || Pieces.empty())
		{
			return Out;
		}
		std::vector<int32_t> PieceOf(Of.Points, -1);
		for (size_t P = 0; P < Pieces.size(); ++P)
		{
			for (const std::pair<uint32_t, uint32_t>& Run : Pieces[P])
			{
				const size_t From = std::min<size_t>(Run.first, PieceOf.size()), To = std::min<size_t>(From + Run.second, PieceOf.size());
				std::fill(PieceOf.begin() + static_cast<std::ptrdiff_t>(From), PieceOf.begin() + static_cast<std::ptrdiff_t>(To), static_cast<int32_t>(P));
			}
		}
		const Range& Hull = Of.Groups[0];
		const size_t From = Hull.FirstIndex, To = std::min<size_t>(From + Hull.Indices, Of.Index.size());
		std::vector<std::vector<uint32_t>> Apart(Pieces.size());
		size_t Kept = From;
		for (size_t K = From; K + 2 < To; K += 3)
		{
			const uint32_t A = Of.Index[K], B = Of.Index[K + 1], C = Of.Index[K + 2];
			const int32_t P = PieceOf[A];
			if (P >= 0 && PieceOf[B] == P && PieceOf[C] == P)
			{
				Apart[static_cast<size_t>(P)].insert(Apart[static_cast<size_t>(P)].end(), { A, B, C });
				continue;
			}
			Of.Index[Kept] = A;
			Of.Index[Kept + 1] = B;
			Of.Index[Kept + 2] = C;
			Kept += 3;
		}
		for (size_t P = 0; P < Apart.size(); ++P)
		{
			if (Apart[P].empty())
			{
				continue;
			}
			Out[P].FirstIndex = static_cast<uint32_t>(Kept);
			Out[P].Indices = static_cast<uint32_t>(Apart[P].size());
			const auto Ends = std::minmax_element(Apart[P].begin(), Apart[P].end());
			Out[P].LeastPoint = *Ends.first;
			Out[P].MostPoint = *Ends.second;
			std::copy(Apart[P].begin(), Apart[P].end(), Of.Index.begin() + static_cast<std::ptrdiff_t>(Kept));
			Kept += Apart[P].size();
		}
		return Out;
	}

	std::vector<Range> Without(const Range& Hull, const std::vector<Range>& Apart, const std::vector<int>& Out)
	{
		std::vector<Range> Gone;
		for (const int K : Out)
		{
			if (K >= 0 && K < static_cast<int>(Apart.size()) && Apart[static_cast<size_t>(K)].Indices > 0)
			{
				Gone.push_back(Apart[static_cast<size_t>(K)]);
			}
		}
		std::sort(Gone.begin(), Gone.end(), [](const Range& A, const Range& B) { return A.FirstIndex < B.FirstIndex; });
		std::vector<Range> Left;
		uint32_t At = Hull.FirstIndex;
		const uint32_t End = Hull.FirstIndex + Hull.Indices;
		auto Take = [&Left, &Hull](uint32_t First, uint32_t Past)
		{
			if (Past > First)
			{
				Range& Run = Left.emplace_back(Hull);
				Run.FirstIndex = First;
				Run.Indices = Past - First;
			}
		};
		for (const Range& One : Gone)
		{
			Take(At, std::min(One.FirstIndex, End));
			At = std::max(At, One.FirstIndex + One.Indices);
		}
		Take(At, End);
		return Left;
	}

	size_t PackedHead(const uint8_t* File, size_t Bytes, uint32_t& OutUnpacked)
	{
		OutUnpacked = 0;
		if (!File || Bytes < 10 || std::memcmp(File, "SHP1", 4) != 0)
		{
			return 0;
		}
		OutUnpacked = static_cast<uint32_t>(File[4]) | static_cast<uint32_t>(File[5]) << 8 | static_cast<uint32_t>(File[6]) << 16 | static_cast<uint32_t>(File[7]) << 24;
		// (36 bytes of head and at most 18 a point and 15 a triangle: a length past that is not one of these)
		return OutUnpacked >= 36u && OutUnpacked <= 36u + Most * 33u ? 8 : 0;
	}

	bool Read(const uint8_t* Raw, size_t Many, Mesh& Out)
	{
		Out = Mesh();
		Mesh Made;
		Reader In{ Raw, Raw ? Many : 0 };
		Made.Points = In.Whole();
		Made.Triangles = In.Whole();
		const uint32_t Groups = In.Whole();
		float Least[3], Size[3];
		for (float& Each : Least) Each = In.Real();
		for (float& Each : Size) Each = In.Real();
		if (!In.bGood || Made.Points == 0 || Made.Triangles == 0 || Made.Points > Most || Made.Triangles > Most || Groups == 0 || Groups > MostGroups)
		{
			return false;
		}
		for (int Axis = 0; Axis < 3; ++Axis)
		{
			if (!std::isfinite(Least[Axis]) || !std::isfinite(Size[Axis]) || Size[Axis] < 0.0f)
			{
				return false;
			}
		}
		const size_t N = Made.Points;
		Made.At.resize(N * 3);
		for (int Axis = 0; Axis < 3; ++Axis)
		{
			const uint8_t* From = In.Take(N * 2);
			if (!From)
			{
				return false;
			}
			// (the file has x forward and y to the right; the game's models have the bow toward -X and the right hand at -Y)
			const double Turn = Axis < 2 ? -1.0 : 1.0;
			uint16_t Sum = 0;
			for (size_t K = 0; K < N; ++K)
			{
				Sum = static_cast<uint16_t>(Sum + static_cast<uint16_t>(From[K * 2] | From[K * 2 + 1] << 8));
				Made.At[K * 3 + static_cast<size_t>(Axis)] = static_cast<float>(Turn * (Least[Axis] + static_cast<double>(Size[Axis]) * Sum / 65535.0));
			}
		}
		Made.Facing.resize(N * 3);
		for (int Axis = 0; Axis < 3; ++Axis)
		{
			const uint8_t* From = In.Take(N);
			if (!From)
			{
				return false;
			}
			uint8_t Sum = 0;
			for (size_t K = 0; K < N; ++K)
			{
				Sum = static_cast<uint8_t>(Sum + From[K]);
				const int Said = Sum < 128 ? Sum : static_cast<int>(Sum) - 256;
				Made.Facing[K * 3 + static_cast<size_t>(Axis)] = static_cast<int8_t>(Axis < 2 ? -std::max(Said, -127) : std::max(Said, -127));
			}
		}
		for (std::vector<uint8_t>* Into : { &Made.Paint, &Made.Wear, &Made.Soot, &Made.Salt, &Made.Shade })
		{
			const uint8_t* From = In.Take(N);
			if (!From)
			{
				return false;
			}
			Into->assign(From, From + N);
		}
		const uint8_t* Group = In.Take(N);
		if (!Group)
		{
			return false;
		}
		Made.Index.resize(static_cast<size_t>(Made.Triangles) * 3);
		uint32_t Next = 0; // (the highest corner seen yet, plus one)
		for (uint32_t& Corner : Made.Index)
		{
			uint32_t Code = 0;
			for (int Shift = 0;; Shift += 7)
			{
				const uint8_t* B = In.Take(1);
				if (!B || Shift > 28)
				{
					return false;
				}
				Code |= static_cast<uint32_t>(*B & 127u) << Shift;
				if (!(*B & 128u))
				{
					break;
				}
			}
			if (Code > Next)
			{
				return false;
			}
			Corner = Next - Code;
			if (Corner >= Made.Points)
			{
				return false;
			}
			Next = std::max(Next, Corner + 1);
		}
		if (In.Left != 0)
		{
			return false;
		}
		// Each group's triangles: one run after another, in the groups' order, no triangle across two.
		Made.Groups.assign(Groups, Range());
		uint32_t Last = 0;
		for (uint32_t T = 0; T < Made.Triangles; ++T)
		{
			const uint32_t* Corner = &Made.Index[static_cast<size_t>(T) * 3];
			const uint32_t Of = Group[Corner[0]];
			if (Of >= Groups || Of != Group[Corner[1]] || Of != Group[Corner[2]] || Of < Last)
			{
				return false;
			}
			Last = Of;
			Range& Run = Made.Groups[Of];
			if (Run.Indices == 0)
			{
				Run.FirstIndex = T * 3;
				Run.LeastPoint = Corner[0];
			}
			Run.Indices += 3;
			for (int K = 0; K < 3; ++K)
			{
				Run.LeastPoint = std::min(Run.LeastPoint, Corner[K]);
				Run.MostPoint = std::max(Run.MostPoint, Corner[K]);
			}
		}
		for (int Axis = 0; Axis < 3; ++Axis)
		{
			Made.Least[Axis] = Axis < 2 ? -(Least[Axis] + Size[Axis]) : Least[Axis];
			Made.Most[Axis] = Axis < 2 ? -Least[Axis] : Least[Axis] + Size[Axis];
		}
		Out = std::move(Made);
		return true;
	}

	void Paints::Names(const std::vector<std::string>& PaintNames)
	{
		static const std::vector<std::string> Steel = { "hull", "upper", "deck", "flight", "boot", "antifoul", "steel", "black", "boat", "roof", "torn", "brass",
			"line", "red", "white", "door", "seam", "upper.on", "hull.on", "helmet", "plane" };
		static const std::vector<std::string> Coated = { "hull", "upper", "deck", "roof", "door", "seam", "upper.on", "hull.on" };
		auto In = [](const std::vector<std::string>& List, const std::string& Name) { return std::find(List.begin(), List.end(), Name) != List.end(); };
		Metal.clear();
		Coat.clear();
		Planks.clear();
		for (const std::string& Name : PaintNames)
		{
			Metal.push_back(In(Steel, Name));
			Coat.push_back(In(Coated, Name));
			Planks.push_back(Name == "planks");
		}
	}

	void Paints::ForTheAir(const std::vector<std::string>& PaintNames)
	{
		constexpr float Darkest = 0.09f, Palest = 0.125f; // (how bright a deck may be: left alone below the first, never above the second)
		constexpr float Hue = 0.65f, Marks = 0.5f;  // (how much of the wood's colour is kept, and of the red's and the white's light)
		for (size_t K = 0; K < Colours.size() && K < PaintNames.size(); ++K)
		{
			ShipPaintCore::Linear& Of = Colours[K];
			const std::string& Name = PaintNames[K];
			if (Name == "red" || Name == "white" || Name == "line")
			{
				Of.R *= Marks;
				Of.G *= Marks;
				Of.B *= Marks;
				continue;
			}
			const float Bright = 0.2126f * Of.R + 0.7152f * Of.G + 0.0722f * Of.B;
			if ((Name != "planks" && Name != "flight") || Bright <= Darkest)
			{
				continue;
			}
			const float Now = Darkest + (Palest - Darkest) * (1.0f - std::exp((Darkest - Bright) / (Palest - Darkest)));
			for (float* Part : { &Of.R, &Of.G, &Of.B })
			{
				*Part = Now * (1.0f + Hue * (*Part / Bright - 1.0f));
			}
		}
	}

	void PaintAll(const Mesh& Of, const Paints& With, const ShipPaintCore::Options& Options, std::vector<Coat>& Out)
	{
		Out.assign(Of.Points, Coat());
		if (With.Colours.empty())
		{
			return;
		}
		auto Flag = [](const std::vector<bool>& List, size_t K) { return K < List.size() && List[K]; };
		const size_t Last = With.Colours.size() - 1;
		// (under the skin only, as the older models' reader has it: which stained points lie at the foot of a run)
		std::vector<uint8_t> Marks;
		if (Options.bRustRamp)
		{
			std::vector<ShipPaintCore::RunPoint> Runs(Of.Points);
			for (size_t K = 0; K < Runs.size(); ++K)
			{
				ShipPaintCore::RunPoint& Run = Runs[K];
				Run.X = Of.At[K * 3];
				Run.Y = Of.At[K * 3 + 1];
				Run.Z = Of.At[K * 3 + 2];
				Run.FX = Of.Facing[K * 3] / 127.0;
				Run.FY = Of.Facing[K * 3 + 1] / 127.0;
				Run.FZ = Of.Facing[K * 3 + 2] / 127.0;
				Run.Wear = std::min<int32_t>(Of.Wear[K], 100);
				Run.Salt = Of.Salt[K];
				Run.bPainted = Flag(With.Coat, std::min<size_t>(Of.Paint[K], Last));
			}
			std::vector<int32_t> Corners(Of.Index.begin(), Of.Index.end());
			Marks = ShipPaintCore::BodyAbove(Runs, Corners.data(), Corners.size());
		}
		for (size_t K = 0; K < Of.Points; ++K)
		{
			const size_t Kind = std::min<size_t>(Of.Paint[K], Last);
			ShipPaintCore::Point At;
			At.Paint = With.Colours[Kind];
			At.bPainted = Flag(With.Coat, Kind);
			At.Wear = std::min<int32_t>(Of.Wear[K], 100);
			At.Salt = Of.Salt[K];
			At.Soot = Of.Soot[K];
			At.Shade = static_cast<float>(Of.Shade[K]) / 255.0f;
			At.X = Of.At[K * 3];
			At.Y = Of.At[K * 3 + 1];
			At.Z = Of.At[K * 3 + 2];
			At.bDeckWood = Flag(With.Planks, Kind);
			const uint8_t Mark = K < Marks.size() ? Marks[K] : 0;
			At.bBodyAbove = (Mark & ShipPaintCore::FootMark) != 0;
			At.bBesideSalt = (Mark & ShipPaintCore::SaltMark) != 0;
			At.bFootLine = (Mark & ShipPaintCore::FootLineMark) != 0;
			Out[K].Colour = ShipPaintCore::Paint(At, With.Palette, Options);
			Out[K].Finish = Flag(With.Metal, Kind) ? ShipPaintCore::SteelFinish(At, Options) : 255;
		}
	}

	std::string NameFor(const std::string& Class, const std::string& Nation, int Id, const std::string& OldName, const std::function<bool(const std::string&)>& Has)
	{
		const bool bBattle = Class == "bb" || Class == "bc" || Class == "ag";
		const bool bCarrier = Class == "cv" || Class == "cvl" || Class == "cve";
		const bool bDestroyer = Class == "dd" || Class == "de" || Class == "tb";
		const std::string Navy = NavyKin::ShipsOf(Nation);
		// (a ship's number is her piece's times 64 plus her place in it: SeaShow's ShipOut::Key)
		const int Piece = Id / 64, Place = Id % 64;
		std::vector<std::string> Wanted;
		if (bBattle && Navy == "USA")
		{
			// (one division in three is of the older ships)
			Wanted = { Mix(static_cast<uint64_t>(Piece) + 17u) % 3u == 0u ? "Arizona" : "Iowa", "Iowa" };
		}
		else if (bBattle && Navy == "JAP")
		{
			Wanted = { "Yamato" };
		}
		else if (bCarrier && Navy == "USA")
		{
			Wanted = { Mix(static_cast<uint64_t>(Piece) + 29u) % 2u == 0u ? "Essex" : "Yorktown", "Essex" };
		}
		else if (bCarrier && Navy == "JAP")
		{
			// (Japan's carriers were no two alike: each ship of a division her own)
			static const char* const Hers[5] = { "Shokaku", "Akagi", "Kaga", "Soryu", "Hiryu" };
			Wanted = { Hers[(Mix(static_cast<uint64_t>(Piece) + 41u) + static_cast<uint64_t>(Place < 0 ? 0 : Place)) % 5u], "Shokaku" };
		}
		if (Class == "ss" || Class == "mv")
		{
			// (a navy whose older boat is the plain one has a finer one of its own where the file is there: it stands on the
			// plain boat's hull, so that every place the battle measured off that one is hers too)
			if (Class == "ss" && OldName == "Submarine")
			{
				Wanted.push_back(OldName + "_" + Navy);
			}
			Wanted.push_back(OldName);
		}
		else
		{
			const std::string Kind = bBattle ? "Battleship" : bCarrier ? "Carrier" : bDestroyer ? "Destroyer" : "Cruiser";
			Wanted.push_back(Kind + "_" + Navy);
			Wanted.push_back(Kind);
		}
		for (const std::string& Name : Wanted)
		{
			if (!Name.empty() && Has(Name))
			{
				return Name;
			}
		}
		return std::string();
	}

	bool FitsHer(double Long, double Beam, double ModelLong, double ModelBeam)
	{
		return Long > 0.0 && Beam > 0.0 && std::fabs(ModelLong / Long - 1.0) <= 0.05 && std::fabs(ModelBeam / Beam - 1.0) <= 0.12;
	}

	std::string NameForNamed(const std::string& Name, const std::string& Class, const std::string& Nation, int Id, const std::string& OldName, double Long, double Beam,
		const std::function<bool(const std::string&)>& Has, const std::function<std::pair<double, double>(const std::string&)>& SizeOf)
	{
		std::string Own; // (a file's name has letters and figures only)
		for (const char C : Name)
		{
			if ((C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') || (C >= '0' && C <= '9'))
			{
				Own += C;
			}
		}
		if (!Own.empty() && Has(Own))
		{
			return Own;
		}
		const std::string Navy = NavyKin::ShipsOf(Nation);
		std::vector<std::string> Wanted;
		if (Navy == "USA" && (Class == "bb" || Class == "bc" || Class == "ag"))
		{
			Wanted.push_back("Arizona");
		}
		else if (Navy == "USA" && Class == "cv")
		{
			Wanted.push_back("Yorktown");
		}
		// (her class's own choice, and then with the ships named above struck off it: her navy's and her kind's)
		Wanted.push_back(NameFor(Class, Nation, Id, OldName, Has));
		Wanted.push_back(NameFor(Class, Nation, Id, OldName, [&Has](const std::string& Asked)
		{
			return Asked.find('_') != std::string::npos && Has(Asked);
		}));
		for (const std::string& Kin : Wanted)
		{
			if (!Kin.empty() && Has(Kin))
			{
				const std::pair<double, double> Size = SizeOf(Kin);
				if (FitsHer(Long, Beam, Size.first, Size.second))
				{
					return Kin;
				}
			}
		}
		return std::string();
	}

	void Choose(std::vector<Seen>& Ships, const Limits& By)
	{
		std::vector<Seen*> Close;
		for (Seen& Her : Ships)
		{
			const bool bMid = Her.Pixels >= (Her.Now == Form::Far ? By.MidFrom : By.MidKeep);
			Her.Want = bMid ? Form::Mid : Form::Far;
			Her.bFetch = false;
			if (By.NearMost > 0 && Her.Pixels >= std::min(By.NearFetch, By.NearKeep))
			{
				Close.push_back(&Her);
			}
		}
		// (the longest in the picture first; one already near stands a little ahead, so that two alike do not take turns)
		auto Weight = [](const Seen* Her) { return Her->Pixels * (Her->Now == Form::Near ? 1.2 : 1.0); };
		std::sort(Close.begin(), Close.end(), [&Weight](const Seen* A, const Seen* B)
		{
			const double WA = Weight(A), WB = Weight(B);
			return WA != WB ? WA > WB : A->Key < B->Key;
		});
		int Given = 0;
		for (Seen* Her : Close)
		{
			if (Given >= By.NearMost)
			{
				break;
			}
			++Given;
			Her->bFetch = true;
			if (Her->bNearReady && Her->Pixels >= (Her->Now == Form::Near ? By.NearKeep : By.NearFrom))
			{
				Her->Want = Form::Near;
			}
		}
	}

	double PixelsLong(double Long, double Away, double Wide, double Lens)
	{
		const double Half = std::tan(std::clamp(Lens, 1.0, 170.0) * (3.14159265358979323846 / 360.0));
		// (never nearer than half her own length, so that the eye alongside her does not make her endless)
		return Long / std::max(Away, Long * 0.25) * (Wide * 0.5 / Half);
	}
}
