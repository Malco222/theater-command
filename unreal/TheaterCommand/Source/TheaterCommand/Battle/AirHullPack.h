#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

/**
 * An aircraft drawn close to with painted pictures on her skin (the row "flyB17New", AIR-SCENE.md item 120; Brian, 22
 * December 2026: "can you redo the b-17 bombers"), in plain C++ so the cloud test (Tools/air_show/air_hull_test.cpp)
 * reads what the game reads. Battle/AirHull makes the meshes of it, Battle/AirBattleHull.inl hangs them on her.
 *
 * Content/Models/Hull/<Name>.hull, written by tools/b17-next/game.py: her body and each part that moves (two bay doors,
 * the turrets, their guns, the hand guns), at three levels, each in three kinds: skin on her sheet A; skin on her sheet B,
 * and everything of one colour, which reads a square of that colour in the sheet's corner; and glass. Her axes are her
 * model file's: x ahead, y to starboard, z up, metres; corners run so that their cross faces out; a sheet's v runs down.
 *
 * The battle's own shape of her (Hull/<Name>.json, near and far) stays what every rule and mark reads. What the game
 * paints on that shape, her country's stars, her number and a group's earned colours, is laid here on the skin that is
 * seen: cut fine, set down on it, and given the sheet's own place there, so rivets and seams show through (LayInk).
 */
namespace AirHullPack
{
	constexpr int Levels = 3;
	constexpr int Kinds = 3; // sheet A, sheet B, glass
	constexpr int Glass = 2;

	struct Piece
	{
		std::vector<float> At, Uv;
		std::vector<int16_t> Out, Along; // four a point: the facing; the way the sheet's u runs, and the side of its v
		std::vector<uint8_t> Colour;     // four a point, as a picture file keeps them
		std::vector<uint32_t> Corners;
		size_t Points() const { return At.size() / 3; }
	};

	struct Group
	{
		std::string Name;
		float Pivot[3] = { 0.f, 0.f, 0.f }, Low[3] = { 0.f, 0.f, 0.f }, High[3] = { 0.f, 0.f, 0.f };
		Piece Of[Levels][Kinds];
		/** Half her longest slant, metres: the ball the engine measures her size on the screen by. */
		double Ball() const
		{
			double Sum = 0.0;
			for (int A = 0; A < 3; ++A) Sum += (High[A] - Low[A]) * static_cast<double>(High[A] - Low[A]);
			return std::sqrt(Sum) * 0.5;
		}
	};

	struct Hull
	{
		/** The points of the shapes she was written with (Hull/<Name>.json's near and far). */
		size_t NearPoints = 0, FarPoints = 0;
		/** The corner of sheet B that holds the squares of one colour, and a white one's middle. */
		float SquaresU = 0.f, SquaresV = 0.f, White[2] = { 0.f, 0.f };
		std::vector<Group> Groups;
		const Group* Find(const std::string& Name) const
		{
			for (const Group& G : Groups)
			{
				if (G.Name == Name) return &G;
			}
			return nullptr;
		}
	};

	/** Which of a list's points are the same to the last bit: for each its number, or that of the first one like it. Points
	 * lies as Count records of Each bytes with nothing between or inside them that nobody wrote. (What is cut from her, halved
	 * triangle by triangle, has three points of its own a triangle, most of them its neighbour's again: AirHull.cpp.) */
	inline std::vector<uint32_t> Alike(const void* Points, size_t Count, size_t Each)
	{
		const uint8_t* const Data = static_cast<const uint8_t*>(Points);
		size_t Room = 16;
		while (Room < Count * 2) Room *= 2;
		constexpr uint32_t None = 0xFFFFFFFFu;
		std::vector<uint32_t> First(Count), Held(Room, None);
		for (size_t I = 0; I < Count; ++I)
		{
			const uint8_t* const Mine = Data + I * Each;
			uint64_t Mixed = 0x9E3779B97F4A7C15ull;
			for (size_t At = 0; At < Each; At += 8)
			{
				uint64_t Word = 0;
				std::memcpy(&Word, Mine + At, std::min<size_t>(8, Each - At));
				Mixed = (Mixed ^ Word) * 0xBF58476D1CE4E5B9ull;
				Mixed ^= Mixed >> 29;
			}
			size_t Slot = static_cast<size_t>(Mixed ^ (Mixed >> 32)) & (Room - 1);
			while (Held[Slot] != None && std::memcmp(Data + Held[Slot] * Each, Mine, Each) != 0) Slot = (Slot + 1) & (Room - 1);
			if (Held[Slot] == None) Held[Slot] = static_cast<uint32_t>(I);
			First[I] = Held[Slot];
		}
		return First;
	}

	inline uint32_t Crc(const uint8_t* Data, size_t Size)
	{
		static const std::vector<uint32_t> Table = []()
		{
			std::vector<uint32_t> T(256);
			for (uint32_t K = 0; K < 256; ++K)
			{
				uint32_t C = K;
				for (int B = 0; B < 8; ++B) C = (C & 1u) ? 0xEDB88320u ^ (C >> 1) : C >> 1;
				T[K] = C;
			}
			return T;
		}();
		uint32_t C = 0xFFFFFFFFu;
		for (size_t K = 0; K < Size; ++K) C = Table[(C ^ Data[K]) & 0xFFu] ^ (C >> 8);
		return C ^ 0xFFFFFFFFu;
	}

	/** Read whole or not at all: any count past the file's end, a corner past its points or a wrong sum is a no, with Why. */
	inline bool Read(const uint8_t* Data, size_t Size, Hull& Into, std::string& Why)
	{
		Into = Hull();
		const auto No = [&Into, &Why](const char* Said)
		{
			Into = Hull();
			Why = Said;
			return false;
		};
		constexpr size_t HeadSize = 44, GroupSize = 60 + Levels * Kinds * 8;
		if (!Data || Size < HeadSize + 4) return No("too short");
		if (std::memcmp(Data, "TCHULL02", 8) != 0) return No("not a hull of this build's making");
		uint32_t Sum = 0;
		std::memcpy(&Sum, Data + Size - 4, 4);
		if (Crc(Data, Size - 4) != Sum) return No("damaged (its sum is wrong)");
		uint32_t Head[5];
		std::memcpy(Head, Data + 8, sizeof(Head));
		if (Head[1] != static_cast<uint32_t>(Levels) || Head[2] != static_cast<uint32_t>(Kinds) || Head[0] == 0 || Head[0] > 64) return No("its counts are not this build's");
		Into.NearPoints = Head[3];
		Into.FarPoints = Head[4];
		float Sheet[4];
		std::memcpy(Sheet, Data + 28, sizeof(Sheet));
		Into.SquaresU = Sheet[0];
		Into.SquaresV = Sheet[1];
		Into.White[0] = Sheet[2];
		Into.White[1] = Sheet[3];
		const size_t End = Size - 4;
		size_t At = HeadSize;
		if (End - At < Head[0] * GroupSize) return No("cut short");
		std::vector<uint32_t> Counts;
		Into.Groups.resize(Head[0]);
		for (Group& G : Into.Groups)
		{
			char Name[25] = {};
			std::memcpy(Name, Data + At, 24);
			G.Name = Name;
			std::memcpy(G.Pivot, Data + At + 24, 12);
			std::memcpy(G.Low, Data + At + 36, 12);
			std::memcpy(G.High, Data + At + 48, 12);
			At += 60;
			for (int K = 0; K < Levels * Kinds * 2; ++K, At += 4)
			{
				uint32_t N = 0;
				std::memcpy(&N, Data + At, 4);
				Counts.push_back(N);
			}
		}
		const auto Take = [Data, End, &At](auto& List, size_t Many)
		{
			const size_t Bytes = Many * sizeof(List[0]);
			if (End - At < Bytes) return false;
			List.resize(Many);
			if (Bytes > 0) std::memcpy(List.data(), Data + At, Bytes);
			At += Bytes;
			return true;
		};
		size_t Next = 0;
		for (Group& G : Into.Groups)
		{
			for (auto& Level : G.Of)
			{
				for (Piece& P : Level)
				{
					const size_t Points = Counts[Next], Corners = Counts[Next + 1];
					Next += 2;
					if (!Take(P.At, Points * 3) || !Take(P.Out, Points * 4) || !Take(P.Along, Points * 4) || !Take(P.Uv, Points * 2) || !Take(P.Colour, Points * 4) || !Take(P.Corners, Corners))
					{
						return No("cut short");
					}
					if (Corners % 3 != 0) return No("a triangle with a corner missing");
					for (const uint32_t C : P.Corners)
					{
						if (C >= Points) return No("a corner that is not one of its points");
					}
				}
			}
		}
		if (At != End) return No("longer than its counts say");
		if (!Into.Find("body")) return No("no body in it");
		return true;
	}

	struct V3
	{
		double X = 0.0, Y = 0.0, Z = 0.0;
		V3 operator+(const V3& O) const { return { X + O.X, Y + O.Y, Z + O.Z }; }
		V3 operator-(const V3& O) const { return { X - O.X, Y - O.Y, Z - O.Z }; }
		V3 operator*(double S) const { return { X * S, Y * S, Z * S }; }
		double Dot(const V3& O) const { return X * O.X + Y * O.Y + Z * O.Z; }
		V3 Cross(const V3& O) const { return { Y * O.Z - Z * O.Y, Z * O.X - X * O.Z, X * O.Y - Y * O.X }; }
		double Size() const { return std::sqrt(Dot(*this)); }
		V3 Unit(const V3& Else) const
		{
			const double S = Size();
			return S > 1e-12 ? *this * (1.0 / S) : Else;
		}
	};

	/** How far along each of a triangle's corners its nearest point to P lies (shares of A, B and C, one in all). */
	inline V3 NearestShares(const V3& P, const V3& A, const V3& B, const V3& C)
	{
		const V3 Ab = B - A, Ac = C - A, Ap = P - A;
		const double D1 = Ab.Dot(Ap), D2 = Ac.Dot(Ap);
		if (D1 <= 0.0 && D2 <= 0.0) return { 1.0, 0.0, 0.0 };
		const V3 Bp = P - B;
		const double D3 = Ab.Dot(Bp), D4 = Ac.Dot(Bp);
		if (D3 >= 0.0 && D4 <= D3) return { 0.0, 1.0, 0.0 };
		const double Vc = D1 * D4 - D3 * D2;
		if (Vc <= 0.0 && D1 >= 0.0 && D3 <= 0.0)
		{
			const double T = D1 / std::max(1e-30, D1 - D3);
			return { 1.0 - T, T, 0.0 };
		}
		const V3 Cp = P - C;
		const double D5 = Ab.Dot(Cp), D6 = Ac.Dot(Cp);
		if (D6 >= 0.0 && D5 <= D6) return { 0.0, 0.0, 1.0 };
		const double Vb = D5 * D2 - D1 * D6;
		if (Vb <= 0.0 && D2 >= 0.0 && D6 <= 0.0)
		{
			const double T = D2 / std::max(1e-30, D2 - D6);
			return { 1.0 - T, 0.0, T };
		}
		const double Va = D3 * D6 - D5 * D4;
		if (Va <= 0.0 && D4 - D3 >= 0.0 && D5 - D6 >= 0.0)
		{
			const double T = (D4 - D3) / std::max(1e-30, (D4 - D3) + (D5 - D6));
			return { 0.0, 1.0 - T, T };
		}
		const double Whole = std::max(1e-30, Va + Vb + Vc);
		return { Va / Whole, Vb / Whole, Vc / Whole };
	}

	/** Her painted skin as it is seen closest to (her body's first level, neither glass nor the plain fittings), to find
	 * where on it a place lies. */
	class Skin
	{
	public:
		struct Place
		{
			V3 At, Out, Along;
			/** The way the triangle itself faces; Out is smoothed across it. */
			V3 Face;
			double Side = 1.0, Uv[2] = { 0.0, 0.0 };
			int Kind = 0;
			/** How much sheet a metre of her takes here. */
			double Sheet = 0.0;
			double Away = 0.0;
		};

		void Make(const Hull& From)
		{
			Faces.clear();
			Start.clear();
			List.clear();
			const Group* Body = From.Find("body");
			if (!Body) return;
			Of = Body;
			for (int K = 0; K < Glass; ++K)
			{
				const Piece& P = Body->Of[0][K];
				for (size_t T = 0; T + 2 < P.Corners.size(); T += 3)
				{
					bool bPlain = K == 1;
					for (size_t C = 0; C < 3 && bPlain; ++C)
					{
						const size_t I = P.Corners[T + C];
						bPlain = P.Uv[I * 2] < From.SquaresU && P.Uv[I * 2 + 1] < From.SquaresV;
					}
					if (!bPlain) Faces.push_back({ static_cast<uint32_t>(T), K });
				}
			}
			for (int A = 0; A < 3; ++A)
			{
				Low[A] = Body->Low[A];
				Wide[A] = std::max(1, static_cast<int>((Body->High[A] - Body->Low[A]) / Cell) + 1);
			}
			// (each face in every box its own box meets: counted, then laid)
			const size_t Boxes = static_cast<size_t>(Wide[0]) * static_cast<size_t>(Wide[1]) * static_cast<size_t>(Wide[2]);
			Start.assign(Boxes + 1, 0);
			for (int Pass = 0; Pass < 2; ++Pass)
			{
				std::vector<uint32_t> Next(Pass == 1 ? Start.begin() : Start.end(), Start.end());
				for (size_t F = 0; F < Faces.size(); ++F)
				{
					V3 P[3];
					Three(Faces[F], P);
					int From3[3], To3[3];
					BoxOf({ std::min({ P[0].X, P[1].X, P[2].X }), std::min({ P[0].Y, P[1].Y, P[2].Y }), std::min({ P[0].Z, P[1].Z, P[2].Z }) }, From3);
					BoxOf({ std::max({ P[0].X, P[1].X, P[2].X }), std::max({ P[0].Y, P[1].Y, P[2].Y }), std::max({ P[0].Z, P[1].Z, P[2].Z }) }, To3);
					Each(From3, To3, [this, Pass, F, &Next](size_t Box)
					{
						if (Pass == 0) ++Start[Box + 1];
						else List[Next[Box]++] = static_cast<uint32_t>(F);
					});
				}
				if (Pass == 0)
				{
					for (size_t B = 0; B < Boxes; ++B) Start[B + 1] += Start[B];
					List.resize(Start[Boxes]);
				}
			}
		}
		bool Has() const { return !Faces.empty(); }
		size_t Count() const { return Faces.size(); }

		/** Her skin's triangles that come within Reach metres of P on each axis or a little more, three corners each. */
		void Around(const V3& P, double Reach, std::vector<V3>& Into) const
		{
			if (Faces.empty()) return;
			int From3[3], To3[3];
			BoxOf(P - V3{ Reach, Reach, Reach }, From3);
			BoxOf(P + V3{ Reach, Reach, Reach }, To3);
			std::vector<uint32_t> Which;
			Each(From3, To3, [&, this](size_t Box) { Which.insert(Which.end(), List.begin() + Start[Box], List.begin() + Start[Box + 1]); });
			std::sort(Which.begin(), Which.end());
			Which.erase(std::unique(Which.begin(), Which.end()), Which.end());
			for (const uint32_t F : Which)
			{
				V3 C[3];
				Three(Faces[F], C);
				Into.insert(Into.end(), { C[0], C[1], C[2] });
			}
		}

		/** The nearest place on her within Reach metres whose skin faces the way Facing does (any, where Facing is nothing). */
		bool On(const V3& P, const V3& Facing, double Reach, Place& Found) const
		{
			if (Faces.empty()) return false;
			int From3[3], To3[3];
			BoxOf(P - V3{ Reach, Reach, Reach }, From3);
			BoxOf(P + V3{ Reach, Reach, Reach }, To3);
			double Best = Reach * Reach;
			const Face* Which = nullptr;
			V3 Shares;
			Each(From3, To3, [&, this](size_t Box)
			{
				for (uint32_t K = Start[Box]; K < Start[Box + 1]; ++K)
				{
					const Face& F = Faces[List[K]];
					V3 C[3];
					Three(F, C);
					if ((C[1] - C[0]).Cross(C[2] - C[0]).Unit({}).Dot(Facing) < 0.25 * Facing.Size()) continue;
					const V3 S = NearestShares(P, C[0], C[1], C[2]);
					const V3 Off = C[0] * S.X + C[1] * S.Y + C[2] * S.Z - P;
					const double D = Off.Dot(Off);
					if (D < Best)
					{
						Best = D;
						Which = &F;
						Shares = S;
					}
				}
			});
			if (!Which) return false;
			const Piece& From = Of->Of[0][Which->Kind];
			V3 C[3];
			Three(*Which, C);
			Found = Place();
			Found.Kind = Which->Kind;
			Found.Away = std::sqrt(Best);
			const double By[3] = { Shares.X, Shares.Y, Shares.Z };
			double Ways[3][2];
			for (size_t K = 0; K < 3; ++K)
			{
				const size_t I = From.Corners[Which->First + K];
				Found.At = Found.At + C[K] * By[K];
				Found.Out = Found.Out + V3{ From.Out[I * 4] / 32767.0, From.Out[I * 4 + 1] / 32767.0, From.Out[I * 4 + 2] / 32767.0 } * By[K];
				Found.Along = Found.Along + V3{ From.Along[I * 4] / 32767.0, From.Along[I * 4 + 1] / 32767.0, From.Along[I * 4 + 2] / 32767.0 } * By[K];
				for (size_t A = 0; A < 2; ++A)
				{
					Ways[K][A] = From.Uv[I * 2 + A];
					Found.Uv[A] += Ways[K][A] * By[K];
				}
				if (K == 0) Found.Side = From.Along[I * 4 + 3] < 0 ? -1.0 : 1.0;
			}
			const V3 Up = (C[1] - C[0]).Cross(C[2] - C[0]);
			Found.Face = Up.Unit({ 0.0, 0.0, 1.0 });
			Found.Out = Found.Out.Unit(Found.Face);
			Found.Along = (Found.Along - Found.Out * Found.Along.Dot(Found.Out)).Unit((C[1] - C[0]).Unit({ 1.0, 0.0, 0.0 }));
			const double Laid = std::fabs((Ways[1][0] - Ways[0][0]) * (Ways[2][1] - Ways[0][1]) - (Ways[1][1] - Ways[0][1]) * (Ways[2][0] - Ways[0][0]));
			Found.Sheet = std::sqrt(Laid / std::max(1e-12, Up.Size()));
			return true;
		}

	private:
		struct Face
		{
			uint32_t First = 0;
			int Kind = 0;
		};
		static constexpr double Cell = 0.2;
		const Group* Of = nullptr;
		std::vector<Face> Faces;
		std::vector<uint32_t> Start, List;
		double Low[3] = { 0.0, 0.0, 0.0 };
		int Wide[3] = { 1, 1, 1 };

		void Three(const Face& F, V3* Into) const
		{
			const Piece& P = Of->Of[0][F.Kind];
			for (size_t K = 0; K < 3; ++K)
			{
				const float* From = &P.At[static_cast<size_t>(P.Corners[F.First + K]) * 3];
				Into[K] = { From[0], From[1], From[2] };
			}
		}
		void BoxOf(const V3& P, int* Into) const
		{
			const double Given[3] = { P.X, P.Y, P.Z };
			for (int A = 0; A < 3; ++A) Into[A] = std::clamp(static_cast<int>(std::floor((Given[A] - Low[A]) / Cell)), 0, Wide[A] - 1);
		}
		template <typename TDo>
		void Each(const int* From, const int* To, const TDo& Do) const
		{
			for (int Z = From[2]; Z <= To[2]; ++Z)
			{
				for (int Y = From[1]; Y <= To[1]; ++Y)
				{
					for (int X = From[0]; X <= To[0]; ++X)
					{
						Do((static_cast<size_t>(Z) * static_cast<size_t>(Wide[1]) + static_cast<size_t>(Y)) * static_cast<size_t>(Wide[0]) + static_cast<size_t>(X));
					}
				}
			}
		}
	};

	/** Paint laid over her: a corner's place on her skin and the way it is lifted off it, by sheet. */
	struct Ink
	{
		struct Laid
		{
			std::vector<V3> At, Out, Along;
			std::vector<V3> Up; // the way her triangle faces under each, only on a skin cut coarser (Layer's InMore)
			std::vector<float> Uv, Side;
			std::vector<uint8_t> Colour; // three a point
			std::vector<uint8_t> Over;   // how many coats lie under it: a star's white on its blue
			std::vector<uint32_t> Corners;
		};
		Laid Of[2];
		/** Triangles set down on her skin, and those with none within reach (a propeller's boss), left where they were. */
		size_t OnSkin = 0, Off = 0;
		size_t Triangles() const { return (Of[0].Corners.size() + Of[1].Corners.size()) / 3; }
	};

	struct Painted
	{
		V3 At, Out;
		uint8_t Rgb[3] = { 255, 255, 255 };
		V3 Way = {}; // (a marking's: the way it is set down on her there, WaysOf; nothing for Out)
	};

	/** The longest edge paint is laid with, metres; how far an edge may cut across her curve, and the shortest cut for it; how far the battle's shape may lie off
	 * the skin that is seen, and how far off it a marking may stand; how far paint is lifted off it at each level, more than that level strays from the
	 * first; and how much more for each coat under it, more than two coats cut unlike each other may bend apart. */
	constexpr double InkEdge = 0.12, InkBend = 0.0008, InkLeast = 0.012, InkReach = 0.08, MarkReach = 0.2;
	constexpr double InkLift[Levels] = { 0.0025, 0.009, 0.026 };
	constexpr double InkCoat = 0.002;
	constexpr int MostCoats = 6;
	/** The same for the levels after the first, for which paint is laid again, coarser: a quarter of the triangles or fewer. It may cut further across her
	 * curve, so it is lifted off her by so much more, and each coat off the one under it. */
	constexpr double FarInkEdge = 0.5, FarInkBend = 0.003, FarInkCoat = 0.0035;
	inline double LiftOf(int Level, int Over) { return Level == 0 ? InkLift[0] + InkCoat * Over : InkLift[Level] + FarInkBend + FarInkCoat * Over; }

	/** One coat of a list of markings, its triangles from First up to End and the room it takes: a run of touching triangles of
	 * one colour. */
	struct CoatRun
	{
		size_t First = 0, End = 0;
		V3 Low, High;
		int Over = 0;
		bool Meets(const CoatRun& O, double Near) const
		{
			return Low.X < O.High.X + Near && O.Low.X < High.X + Near && Low.Y < O.High.Y + Near && O.Low.Y < High.Y + Near && Low.Z < O.High.Z + Near && O.Low.Z < High.Z + Near;
		}
		void Add(const V3& P)
		{
			Low = { std::min(Low.X, P.X), std::min(Low.Y, P.Y), std::min(Low.Z, P.Z) };
			High = { std::max(High.X, P.X), std::max(High.Y, P.Y), std::max(High.Z, P.Z) };
		}
	};
	inline std::vector<CoatRun> CoatsOf(const std::vector<Painted>& Corners)
	{
		std::vector<CoatRun> All;
		const size_t Triangles = Corners.size() / 3;
		for (size_t T = 0; T < Triangles;)
		{
			CoatRun Coat;
			Coat.First = T;
			Coat.Low = Coat.High = Corners[T * 3].At;
			for (; T < Triangles && std::memcmp(Corners[T * 3].Rgb, Corners[Coat.First * 3].Rgb, 3) == 0; ++T)
			{
				CoatRun One;
				One.Low = One.High = Corners[T * 3].At;
				One.Add(Corners[T * 3 + 1].At);
				One.Add(Corners[T * 3 + 2].At);
				if (!One.Meets(Coat, 0.03)) break;
				Coat.Add(One.Low);
				Coat.Add(One.High);
			}
			Coat.End = T;
			All.push_back(Coat);
		}
		return All;
	}

	/** How many coats lie under each triangle of a list of markings, given the bottom coat first as they are painted: a coat
	 * lies on the coats before it that it meets. One a triangle. */
	inline std::vector<uint8_t> CoatsUnder(const std::vector<Painted>& Corners)
	{
		std::vector<uint8_t> Each(Corners.size() / 3, 0);
		std::vector<CoatRun> Coats = CoatsOf(Corners);
		for (size_t C = 0; C < Coats.size(); ++C)
		{
			CoatRun& Coat = Coats[C];
			for (size_t Old = 0; Old < C; ++Old)
			{
				if (Coats[Old].Meets(Coat, 0.01)) Coat.Over = std::max(Coat.Over, Coats[Old].Over + 1);
			}
			std::fill(Each.begin() + static_cast<std::ptrdiff_t>(Coat.First), Each.begin() + static_cast<std::ptrdiff_t>(Coat.End), static_cast<uint8_t>(std::min(Coat.Over, MostCoats)));
		}
		return Each;
	}

	/** The way each coat of a list of markings is set down on her: the middle of the ways its triangles face, one for the whole
	 * coat, so that two triangles set their shared edge down in one place. (A slab's inner face goes the other way; its rim,
	 * square to both, is little and evens out.) */
	inline void WaysOf(std::vector<Painted>& Corners)
	{
		for (const CoatRun& Coat : CoatsOf(Corners))
		{
			const V3 First = Corners[Coat.First * 3].Out;
			V3 Sum;
			for (size_t T = Coat.First; T < Coat.End; ++T)
			{
				const Painted* C = &Corners[T * 3];
				const double Wide = (C[1].At - C[0].At).Cross(C[2].At - C[0].At).Size();
				Sum = Sum + C[0].Out * (C[0].Out.Dot(First) < 0.0 ? -Wide : Wide);
			}
			const V3 Way = Sum.Unit(First);
			for (size_t K = Coat.First * 3; K < Coat.End * 3; ++K) Corners[K].Way = Way * (Corners[K].Out.Dot(Way) < 0.0 ? -1.0 : 1.0);
		}
	}

	/** One triangle more of paint. */
	class Layer
	{
	public:
		/** InBend: how far an edge may cut across her curve (less than the paint is lifted off her, or it sinks in); InEdge: how long one may be.
		 * InMore: how much farther than close to the skin may lie from where the paint was (a skin cut coarser: AirFar.h); no piece is cut shorter than that. */
		Layer(const Hull& InHull, const Skin& InSkin, Ink& InInto, double InBend = InkBend, double InEdge = InkEdge, double InMore = 0.0) : From(InHull), On(InSkin), Into(InInto), Bend(InBend), Edge(InEdge), More(InMore), Least(std::max(InkLeast, InMore)) {}

		void Lay(const Painted& A, const Painted& B, const Painted& C)
		{
			Over = 0;
			bMark = false;
			Cut(Spotted(A), Spotted(B), Spotted(C), 0);
		}

		/** One triangle of a marking, with so many coats under it. A marking is made of thin slabs: only what faces the way
		 * her skin does is laid, their undersides and rims are left out, so Out must be the way the triangle itself faces. */
		void LayMark(const Painted& A, const Painted& B, const Painted& C, int Coats)
		{
			Over = static_cast<uint8_t>(std::clamp(Coats, 0, MostCoats));
			bMark = true;
			const Spot Sa = Spotted(A), Sb = Spotted(B), Sc = Spotted(C);
			if (Sa.bOn || Sb.bOn || Sc.bOn) Cut(Sa, Sb, Sc, 0);
		}

	private:
		struct Key
		{
			int32_t N[13];
			bool operator==(const Key& O) const { return std::memcmp(N, O.N, sizeof(N)) == 0; }
		};
		struct Mix
		{
			size_t operator()(const Key& K) const
			{
				uint64_t H = 1469598103934665603ull;
				for (const int32_t V : K.N) H = (H ^ static_cast<uint32_t>(V)) * 1099511628211ull;
				return static_cast<size_t>(H);
			}
		};
		const Hull& From;
		const Skin& On;
		Ink& Into;
		const double Bend, Edge, More, Least;
		std::unordered_map<Key, uint32_t, Mix> Known[2];
		uint8_t Over = 0;
		bool bMark = false;

		/** A corner and where on her skin it lies: her nearest skin, and where it is set down (a marking's: Straight). */
		struct Spot
		{
			Painted Is;
			Skin::Place On, In;
			bool bOn = false;
		};

		Spot Spotted(const Painted& P) const
		{
			Spot S;
			S.Is = P;
			S.bOn = On.On(P.At, P.Out, (bMark ? MarkReach : InkReach) + More, S.On);
			S.In = S.On;
			if (bMark && S.bOn) Straight(P.At, P.Out, WayOf(P), S.In);
			return S;
		}

		static V3 WayOf(const Painted& P) { return P.Way.Unit(P.Out); }

		/** Where a marking's point comes down on her: straight in from where it stands off her, not at her nearest skin (Found,
		 * as On has it), for beside a raised rib that is the rib's edge, and a line of skin there stayed bare. Found.Away stays
		 * the nearest's. */
		void Straight(const V3& P, const V3& Out, const V3& Way, Skin::Place& Found) const
		{
			const double Away = Found.Away;
			for (int Look = 0; Look < 2; ++Look)
			{
				const double In = (P - Found.At).Dot(Way);
				if (In <= 0.0) break;
				const V3 Down = P - Way * In;
				const double Aside = (Found.At - Down).Size();
				if (Aside < 0.001 || !On.On(Down, Out, Aside, Found)) break;
			}
			Found.Away = Away;
		}

		void Cut(const Spot& A, const Spot& B, const Spot& C, int Deep)
		{
			// (cut by the edges alone, each at its middle, so two neighbours cut their shared edge alike: one too long, or
			// whose middle lies off the straight between its ends once all three are set down on her)
			const Spot* P[3] = { &A, &B, &C };
			Spot M[3];
			bool bCut[3];
			int Many = 0;
			for (int K = 0; K < 3; ++K)
			{
				const Spot& From0 = *P[K];
				const Spot& To0 = *P[(K + 1) % 3];
				const double Long = (To0.Is.At - From0.Is.At).Size();
				Painted Mid;
				Mid.At = (From0.Is.At + To0.Is.At) * 0.5;
				Mid.Out = (From0.Is.Out + To0.Is.Out).Unit(From0.Is.Out);
				Mid.Way = (WayOf(From0.Is) + WayOf(To0.Is)).Unit(From0.Is.Out);
				for (int R = 0; R < 3; ++R) Mid.Rgb[R] = static_cast<uint8_t>((From0.Is.Rgb[R] + To0.Is.Rgb[R] + 1) / 2);
				M[K] = Spotted(Mid);
				const auto Off = [&](const Skin::Place& At, const Skin::Place& From1, const Skin::Place& To1) { return (At.At - (From1.At + To1.At) * 0.5).Size() > Bend; };
				bCut[K] = Long > Edge || (Long > Least && From0.bOn && To0.bOn && M[K].bOn && (Off(M[K].On, From0.On, To0.On) || (bMark && Off(M[K].In, From0.In, To0.In))));
				Many += bCut[K] ? 1 : 0;
			}
			if (Many == 0 || Deep >= 8)
			{
				Set(P);
				return;
			}
			if (Many == 3)
			{
				Cut(A, M[0], M[2], Deep + 1);
				Cut(M[0], B, M[1], Deep + 1);
				Cut(M[2], M[1], C, Deep + 1);
				Cut(M[0], M[1], M[2], Deep + 1);
				return;
			}
			for (int K = 0; K < 3; ++K)
			{
				const int L = (K + 1) % 3, N = (K + 2) % 3;
				if (Many == 1 && bCut[K])
				{
					Cut(*P[K], M[K], *P[N], Deep + 1);
					Cut(M[K], *P[L], *P[N], Deep + 1);
					return;
				}
				if (Many == 2 && !bCut[K])
				{
					// (the whole edge K to L; the corner N across from it cut off, and the four-sided rest in two)
					Cut(*P[N], M[N], M[L], Deep + 1);
					Cut(M[N], *P[K], *P[L], Deep + 1);
					Cut(M[N], *P[L], M[L], Deep + 1);
					return;
				}
			}
		}

		void Set(const Spot* const* P)
		{
			const V3 Mid = (P[0]->Is.At + P[1]->Is.At + P[2]->Is.At) * (1.0 / 3.0);
			const V3 Out = (P[0]->Is.Out + P[1]->Is.Out + P[2]->Is.Out).Unit({});
			Skin::Place Here;
			const bool bOn = On.On(Mid, Out, (bMark ? MarkReach : InkReach) + More, Here);
			if (bMark && bOn) Straight(Mid, Out, (WayOf(P[0]->Is) + WayOf(P[1]->Is) + WayOf(P[2]->Is)).Unit(Out), Here);
			// (which way her skin faces there: on one cut coarser, by its triangle, for one smoothed over half a wing's depth leans far from it)
			const V3 Skinward = More > 0.0 ? Here.Face : Here.Out;
			if (bMark && (!bOn || Skinward.Dot(Out) < 0.5)) return;
			// (a marking is a slab, its inner face and its rim turned away from the skin it lies on: within MarkReach they find
			// the far side of a thin wing or fin, its edge, or a dive brake under it, and the marking showed there too. So it is
			// left out where the nearest of her skin is turned from it; and what lies under the skin it found, where that is not
			// the nearest or it is past that skin's edge. A ledge beside it, a tailplane's root by a number, is square to it)
			if (bMark)
			{
				const V3 To = Here.At - Mid;
				const bool bUnder = To.Dot(Out) > 0.0;
				Skin::Place Nearer;
				if (bUnder && (To - Skinward * To.Dot(Skinward)).Size() > 0.01) return;
				if (On.On(Mid, {}, Here.Away, Nearer) && (More > 0.0 ? Nearer.Face : Nearer.Out).Dot(Out) < (bUnder ? 0.5 : -0.5)) return;
			}
			const int Kind = bOn ? Here.Kind : 1;
			uint32_t Corner[3];
			V3 At[3];
			for (int K = 0; K < 3; ++K)
			{
				const Painted& Is = P[K]->Is;
				Skin::Place Own = P[K]->In;
				if (!bOn)
				{
					// (nothing of her skin here: it stays where it is, on the sheet's white)
					Own = Skin::Place();
					Own.At = Is.At;
					Own.Out = Is.Out;
					Own.Along = Is.Out.Cross(std::fabs(Is.Out.Z) < 0.9 ? V3{ 0.0, 0.0, 1.0 } : V3{ 1.0, 0.0, 0.0 }).Unit({ 1.0, 0.0, 0.0 });
					Own.Uv[0] = From.White[0];
					Own.Uv[1] = From.White[1];
				}
				else if (!P[K]->bOn || !Beside(Own, Here))
				{
					// (its own nearest skin is on another patch of the sheet: read on past this patch's edge)
					const V3 Step = Is.At - Mid;
					const V3 Flat = Step - Here.Out * Step.Dot(Here.Out);
					const V3 Down = Here.Out.Cross(Here.Along) * Here.Side;
					Own = Here;
					Own.At = Here.At + Flat;
					// (never off the sheet: a mark at its very edge would read the far side's paint)
					Own.Uv[0] = std::clamp(Own.Uv[0] + Flat.Dot(Here.Along) * Here.Sheet, 0.0, 1.0);
					Own.Uv[1] = std::clamp(Own.Uv[1] + Flat.Dot(Down) * Here.Sheet, 0.0, 1.0);
				}
				At[K] = Own.At;
				Corner[K] = Point(Kind, Own, Is.Rgb);
			}
			if (Corner[0] == Corner[1] || Corner[1] == Corner[2] || Corner[2] == Corner[0]) return;
			(bOn ? Into.OnSkin : Into.Off) += 1;
			Ink::Laid& L = Into.Of[Kind];
			// (set down on her they face the way her skin does, whichever way they were given)
			const V3 Facing = bOn ? Here.Out : Out;
			const bool bTurned = (At[1] - At[0]).Cross(At[2] - At[0]).Dot(Facing) < 0.0;
			L.Corners.insert(L.Corners.end(), { Corner[0], Corner[bTurned ? 2 : 1], Corner[bTurned ? 1 : 2] });
		}

		/** Whether two places on her lie on one patch of a sheet: as far apart on it as they are on her. */
		static bool Beside(const Skin::Place& A, const Skin::Place& B)
		{
			const double Apart = std::hypot(A.Uv[0] - B.Uv[0], A.Uv[1] - B.Uv[1]);
			return A.Kind == B.Kind && Apart <= ((A.At - B.At).Size() * 1.6 + 0.004) * std::max(A.Sheet, B.Sheet);
		}

		uint32_t Point(int Kind, const Skin::Place& At, const uint8_t* Rgb)
		{
			const auto Whole = [](double V, double By) { return static_cast<int32_t>(std::lround(V * By)); };
			const Key K = { { Whole(At.At.X, 2e4), Whole(At.At.Y, 2e4), Whole(At.At.Z, 2e4), Whole(At.Out.X, 256), Whole(At.Out.Y, 256), Whole(At.Out.Z, 256),
				Whole(At.Uv[0], 65536), Whole(At.Uv[1], 65536), Whole(At.Side, 1), Rgb[0], Rgb[1], Rgb[2], Over } };
			Ink::Laid& L = Into.Of[Kind];
			const auto Added = Known[Kind].emplace(K, static_cast<uint32_t>(L.At.size()));
			if (Added.second)
			{
				L.At.push_back(At.At);
				L.Out.push_back(At.Out);
				L.Along.push_back(At.Along);
				if (More > 0.0) L.Up.push_back(At.Face.Unit(At.Out));
				L.Side.push_back(static_cast<float>(At.Side));
				L.Uv.push_back(static_cast<float>(At.Uv[0]));
				L.Uv.push_back(static_cast<float>(At.Uv[1]));
				L.Colour.insert(L.Colour.end(), Rgb, Rgb + 3);
				L.Over.push_back(Over);
			}
			return Added.first->second;
		}
	};
}
