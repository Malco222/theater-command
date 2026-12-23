#pragma once

#include "Battle/AirHullPack.h"

#include <array>
#include <functional>

/**
 * The new B-17 torn apart (the row "flyTornOff", AIR-SCENE.md item 123; Brian, 23 December 2026: "remember i want it to feel
 * like a movie and realistic with engines being show out an bombers being slowed"), in plain C++ so the cloud test
 * (Tools/air_show/air_hull_test.cpp, K9) cuts what the game cuts.
 *
 * Her body comes in six parts at five breaks: each wing between its engines and outside the outer one, and her tail behind
 * the waist guns. What is left of her is the parts not lost, what falls is the parts that are, each with its own paint and
 * marks, and both sides of a break show what a wing and a fuselage are inside: torn skin with bright edges, bare metal
 * going dark, ribs, spars and stringers broken off at odd lengths, cables hanging. A break runs ragged round her, by
 * plates and rivet lines as sheet metal parts, and the same on both sides, so what falls fits what is left.
 */
namespace AirHullTear
{
	using AirHullPack::Group;
	using AirHullPack::Hull;
	using AirHullPack::Ink;
	using AirHullPack::Kinds;
	using AirHullPack::Levels;
	using AirHullPack::Piece;
	using AirHullPack::V3;

	/** The breaks: port and starboard between the engines and outside the outer one, and her tail. */
	enum Break { PortIn, PortOut, StarIn, StarOut, TailOff, Breaks };
	/** Her parts: what always stays, each wing from one break to the next and from there to its tip, and her tail. */
	enum Part { Middle, PortMid, PortTip, StarMid, StarTip, Tail, Parts };

	/** Where the wings part, metres out, where her tail does, metres behind her origin, and where a wing ends behind: her
	 * tailplanes reach as far out as her inner breaks. */
	constexpr double WingIn = 4.55, WingOut = 7.7, TailAt = 7.0, WingEnds = -4.0;
	/** The most a break strays from its line, metres; how far in the skin's inside is drawn, and how thick it is taken. */
	constexpr double Stray = 0.42, Deep = 1.15, Thick = 0.004;
	/** How far from a tear her paint is burnt, metres. */
	constexpr double Burnt = 1.05;
	/** The longest edge a break is cut with at each level, metres. */
	constexpr double Fine[Levels] = { 0.07, 0.16, 0.4 };

	inline bool IsWing(int B) { return B != TailOff; }
	inline double Hand(int B) { return B == PortIn || B == PortOut ? -1.0 : 1.0; }
	inline double LineOf(int B) { return B == TailOff ? TailAt : B == PortOut || B == StarOut ? WingOut : WingIn; }
	/** The part a break takes off alone, and all it takes with it. */
	inline int First(int B) { return B == PortIn ? PortMid : B == PortOut ? PortTip : B == StarIn ? StarMid : B == StarOut ? StarTip : Tail; }
	inline bool Takes(int B, int P) { return P == First(B) || (B == PortIn && P == PortTip) || (B == StarIn && P == StarTip); }

	/** Her parts as bits, all of them, and an engine's part (from 1, port outer first). */
	constexpr int AllParts = (1 << Parts) - 1;
	inline int PartOfEngine(int Engine) { return Engine == 1 ? PortMid : Engine == 4 ? StarMid : Middle; }
	/** What goes with a wing or her tail: a wing that parted nearer in than this share of her span parts between its engines. */
	constexpr double InnerShare = 0.24;
	inline int Lost(bool bPort, bool bStarboard, bool bTail, double At)
	{
		const bool bIn = At < InnerShare;
		int Mask = bTail ? 1 << Tail : 0;
		if (bPort) Mask |= 1 << PortTip | (bIn ? 1 << PortMid : 0);
		if (bStarboard) Mask |= 1 << StarTip | (bIn ? 1 << StarMid : 0);
		return Mask;
	}
	/** Whether a break lies open on something made of these parts, and which side of it shows: 0 not, 1 what stays, 2 what
	 * goes. */
	inline int OpenOn(int B, int Mask)
	{
		const int Inner = B == PortOut ? PortMid : B == StarOut ? StarMid : Middle;
		const bool bInner = (Mask >> Inner & 1) != 0, bOuter = (Mask >> First(B) & 1) != 0;
		return bInner == bOuter ? 0 : bInner ? 1 : 2;
	}

	/** A number of 0 to 1 for a place on a break: the same in every battle. */
	inline double Chance(int A, int B, int C = 0)
	{
		uint32_t H = static_cast<uint32_t>(A) * 0x9E3779B1u ^ static_cast<uint32_t>(B) * 0x85EBCA77u ^ static_cast<uint32_t>(C) * 0xC2B2AE3Du;
		H ^= H >> 15;
		H *= 0x2C1B3C6Du;
		H ^= H >> 12;
		H *= 0x297A2D39u;
		H ^= H >> 15;
		return H / 4294967295.0;
	}

	/** Where on the way round a break a place lies, 0 to 1: along the top of a wing and back underneath, round her fuselage. */
	inline double Round(int B, const V3& P)
	{
		if (!IsWing(B))
		{
			// (up her fin's root it goes on as round her: both sides of it part at the same heights)
			const double A = std::atan2(P.Y, P.Z - 0.25) / 6.283185307179586 + 0.4 * std::max(0.0, P.Z - 1.2);
			return A - std::floor(A);
		}
		// (her wing's own middle here, near enough: it rises to its tip and tapers)
		const double Out = std::fabs(P.Y), Back = -1.62 + 0.045 * Out, Ahead = 3.6 - 0.11 * Out;
		const double Share = std::clamp((P.X - Back) / (Ahead - Back), 0.0, 1.0) * 0.5;
		return P.Z > -0.15 + 0.044 * Out ? Share : 1.0 - Share;
	}

	/** How far a break strays there from its line, metres: plates torn off along their rivets, a short slant from one to the next. */
	inline double Ragged(int B, double Way)
	{
		const int Many = IsWing(B) ? 46 : 30;
		const double At = Way * Many;
		const int K = static_cast<int>(std::floor(At));
		const auto Tooth = [B, Many](int N)
		{
			N = ((N % Many) + Many) % Many;
			const double Plate = Chance(B, N / 3, 1) * 2.0 - 1.0, Own = Chance(B, N, 2) * 2.0 - 1.0;
			return Stray * (0.55 * Plate + 0.45 * Own);
		};
		const double T = std::clamp((At - K - 0.3) / 0.4, 0.0, 1.0);
		return Tooth(K) + (Tooth(K + 1) - Tooth(K)) * T;
	}

	/** How far past a break a place lies, metres: over 0 it goes, under 0 it stays. */
	inline double Past(int B, const V3& P)
	{
		if (IsWing(B))
		{
			if (P.X < WingEnds) return -100.0;
			const double Out = Hand(B) * P.Y - LineOf(B);
			return std::fabs(Out) > Stray ? Out : Out - Ragged(B, Round(B, P));
		}
		const double Out = -P.X - LineOf(B);
		return std::fabs(Out) > Stray ? Out : Out - Ragged(B, Round(B, P));
	}

	/** The part of her a place is on. */
	inline int PartOf(const V3& P)
	{
		int Found = Middle;
		for (int B = 0; B < Breaks; ++B) Found = Past(B, P) > 0.0 ? First(B) : Found;
		return Found;
	}

	/** How something torn off her has turned by an age, in seconds, from how she stood as it parted, radians: about the
	 * upright (to starboard as it goes on), about her length (starboard side down) and about her span (nose up). A wing's
	 * own lift folds it up over her first; then it tumbles over and over about its span, going slowly round. Her tail
	 * flutters or tumbles; a fuselage with its wings gone drops its nose and rolls. Spin is the piece's own chance, 0 to 6. */
	struct Swing
	{
		double Round = 0.0, Roll = 0.0, Over = 0.0;
	};
	inline Swing SwingOf(int Mask, bool bFlutters, double Spin, double Age)
	{
		const double T = std::max(0.0, Age);
		const auto Gathering = [T](double Most, double In) { return Most * (T - In * (1.0 - std::exp(-T / In))); };
		Swing S;
		if (Mask >> Middle & 1)
		{
			S.Over = -1.15 * (1.0 - std::exp(-T / 1.7)) - Gathering(0.05 + 0.02 * Spin, 2.0);
			S.Roll = Gathering((Spin < 3.0 ? -1.0 : 1.0) * (0.35 + 0.08 * Spin), 1.2);
			S.Round = Gathering(Spin < 3.0 ? -0.25 : 0.25, 1.5);
			return S;
		}
		if (Mask >> Tail & 1)
		{
			S.Over = Gathering(bFlutters ? 0.8 + 0.12 * Spin : 1.7 + 0.3 * Spin, 0.5);
			S.Roll = Gathering((Spin < 3.0 ? -1.0 : 1.0) * (bFlutters ? 0.35 : 0.8), 0.6);
			S.Round = Gathering(Spin < 3.0 ? 0.4 : -0.4, 0.8);
			return S;
		}
		const double Side = (Mask >> StarTip & 1) || (Mask >> StarMid & 1) ? 1.0 : -1.0;
		S.Roll = -Side * (1.15 * (1.0 - std::exp(-T / 0.55)) + Gathering(0.3, 1.0));
		S.Over = Gathering(bFlutters ? 1.5 + 0.22 * Spin : 2.4 + 0.3 * Spin, 0.9);
		S.Round = Side * Gathering(0.5, 1.2);
		return S;
	}

	struct Corner
	{
		V3 At, Out, Along;
		double Uv[2] = { 0.0, 0.0 }, Side = 1.0, Colour[4] = { 255.0, 255.0, 255.0, 255.0 }, Over = 0.0;
		static Corner Between(const Corner& A, const Corner& B, double T)
		{
			Corner C;
			C.At = A.At + (B.At - A.At) * T;
			C.Out = (A.Out + (B.Out - A.Out) * T).Unit(A.Out);
			C.Along = (A.Along + (B.Along - A.Along) * T).Unit(A.Along);
			for (size_t K = 0; K < 2; ++K) C.Uv[K] = A.Uv[K] + (B.Uv[K] - A.Uv[K]) * T;
			for (size_t K = 0; K < 4; ++K) C.Colour[K] = A.Colour[K] + (B.Colour[K] - A.Colour[K]) * T;
			C.Side = A.Side;
			C.Over = A.Over;
			return C;
		}
	};
	using Three = std::array<Corner, 3>;

	/** One triangle given to the part it lies on, cut at every break that crosses it. Into(part, triangle); Edge(break, from,
	 * to), where a break's edge runs, one after the other as the triangle that stays turns. */
	template <typename TInto, typename TEdge>
	void Give(const Three& T, int Next, int Now, double Finest, const TInto& Into, const TEdge& Edge, int Depth = 0)
	{
		for (int B = Next; B < Breaks; ++B)
		{
			// (a wing's outer break asks only of what its inner one took)
			if ((B == PortOut && Now != PortMid) || (B == StarOut && Now != StarMid) || (B == StarIn && Now != Middle) || (B == TailOff && Now != Middle)) continue;
			double Low = 1e9, High = -1e9, Flat[3], Cut[3];
			for (size_t K = 0; K < 3; ++K)
			{
				const V3& P = T[K].At;
				Flat[K] = IsWing(B) ? (P.X < WingEnds ? -100.0 : Hand(B) * P.Y - LineOf(B)) : -P.X - LineOf(B);
				Cut[K] = Past(B, P);
				Low = std::min(Low, Flat[K]);
				High = std::max(High, Flat[K]);
			}
			if (High <= -Stray) continue;
			if (Low >= Stray)
			{
				Now = First(B);
				continue;
			}
			// (near the break: halved across the longest edge until it is as fine as the tearing)
			size_t Long = 0;
			double Most = 0.0;
			for (size_t K = 0; K < 3; ++K)
			{
				const double S = (T[(K + 1) % 3].At - T[K].At).Size();
				if (S > Most)
				{
					Most = S;
					Long = K;
				}
			}
			if (Most > Finest && Depth < 24)
			{
				const size_t A = Long, C = (Long + 1) % 3, D = (Long + 2) % 3;
				const Corner Half = Corner::Between(T[A], T[C], 0.5);
				Give(Three{ T[A], Half, T[D] }, B, Now, Finest, Into, Edge, Depth + 1);
				Give(Three{ Half, T[C], T[D] }, B, Now, Finest, Into, Edge, Depth + 1);
				return;
			}
			const int Over = (Cut[0] > 0.0) + (Cut[1] > 0.0) + (Cut[2] > 0.0);
			if (Over == 0) continue;
			if (Over == 3)
			{
				Now = First(B);
				continue;
			}
			// (one corner alone on its side of the break)
			size_t Lone = 0;
			for (size_t K = 0; K < 3; ++K)
			{
				if ((Cut[K] > 0.0) == (Over == 1)) Lone = K;
			}
			const size_t N1 = (Lone + 1) % 3, N2 = (Lone + 2) % 3;
			const Corner E1 = Corner::Between(T[Lone], T[N1], Cut[Lone] / (Cut[Lone] - Cut[N1])), E2 = Corner::Between(T[Lone], T[N2], Cut[Lone] / (Cut[Lone] - Cut[N2]));
			const bool bLoneGoes = Over == 1;
			Give(Three{ T[Lone], E1, E2 }, B + 1, bLoneGoes ? First(B) : Now, Finest, Into, Edge, Depth);
			Give(Three{ E1, T[N1], T[N2] }, B + 1, bLoneGoes ? Now : First(B), Finest, Into, Edge, Depth);
			Give(Three{ E1, T[N2], E2 }, B + 1, bLoneGoes ? Now : First(B), Finest, Into, Edge, Depth);
			if (bLoneGoes) Edge(B, E2, E1);
			else Edge(B, E1, E2);
			return;
		}
		Into(Now, T);
	}

	/** A triangle near a break halved until what is painted on it by its corners can follow the burning. */
	template <typename TDo>
	void Halve(const Three& T, double Finest, const TDo& Do, int Depth = 0)
	{
		size_t Long = 0;
		double Most = 0.0;
		bool bNear = false;
		double Low[2] = { 1e9, 1e9 }, High[2] = { -1e9, -1e9 };
		for (size_t K = 0; K < 3; ++K)
		{
			const V3& P = T[K].At;
			const double S = (T[(K + 1) % 3].At - P).Size(), Out[2] = { P.X < WingEnds ? 0.0 : std::fabs(P.Y), -P.X };
			if (S > Most)
			{
				Most = S;
				Long = K;
			}
			for (size_t A = 0; A < 2; ++A)
			{
				Low[A] = std::min(Low[A], Out[A]);
				High[A] = std::max(High[A], Out[A]);
			}
		}
		for (const double Line : { WingIn, WingOut }) bNear = bNear || (Low[0] < Line + Deep && High[0] > Line - Deep);
		bNear = bNear || (Low[1] < TailAt + Deep && High[1] > TailAt - Deep);
		if (!bNear || Most <= Finest || Depth >= 12)
		{
			Do(T);
			return;
		}
		const size_t A = Long, C = (Long + 1) % 3, D = (Long + 2) % 3;
		const Corner Half = Corner::Between(T[A], T[C], 0.5);
		Halve(Three{ T[A], Half, T[D] }, Finest, Do, Depth + 1);
		Halve(Three{ Half, T[C], T[D] }, Finest, Do, Depth + 1);
	}

	inline void Add(Piece& To, const Corner& C)
	{
		const auto Short = [](double V) { return static_cast<int16_t>(std::lround(std::clamp(V, -1.0, 1.0) * 32767.0)); };
		To.Corners.push_back(static_cast<uint32_t>(To.Points()));
		for (const double V : { C.At.X, C.At.Y, C.At.Z }) To.At.push_back(static_cast<float>(V));
		for (const double V : { C.Out.X, C.Out.Y, C.Out.Z, 0.0 }) To.Out.push_back(Short(V));
		for (const double V : { C.Along.X, C.Along.Y, C.Along.Z, C.Side < 0.0 ? -1.0 : 1.0 }) To.Along.push_back(Short(V));
		for (const double V : C.Uv) To.Uv.push_back(static_cast<float>(V));
		for (const double V : C.Colour) To.Colour.push_back(static_cast<uint8_t>(std::lround(std::clamp(V, 0.0, 255.0))));
	}

	inline Corner CornerOf(const Piece& From, uint32_t I)
	{
		const size_t K = I;
		Corner C;
		C.At = { From.At[K * 3], From.At[K * 3 + 1], From.At[K * 3 + 2] };
		C.Out = { From.Out[K * 4] / 32767.0, From.Out[K * 4 + 1] / 32767.0, From.Out[K * 4 + 2] / 32767.0 };
		C.Along = { From.Along[K * 4] / 32767.0, From.Along[K * 4 + 1] / 32767.0, From.Along[K * 4 + 2] / 32767.0 };
		C.Side = From.Along[K * 4 + 3] < 0 ? -1.0 : 1.0;
		C.Uv[0] = From.Uv[K * 2];
		C.Uv[1] = From.Uv[K * 2 + 1];
		for (size_t A = 0; A < 4; ++A) C.Colour[A] = From.Colour[K * 4 + A];
		return C;
	}

	/** Bare metal and what is under it, as a picture file keeps colours. */
	struct Rgb { double R, G, B; };
	constexpr Rgb Bright{ 142.0, 144.0, 139.0 }, Bare{ 96.0, 98.0, 92.0 }, Primer{ 92.0, 98.0, 58.0 }, Dark{ 15.0, 15.0, 14.0 }, Cable{ 34.0, 33.0, 31.0 }, Paint{ 57.0, 55.0, 40.0 };
	inline Rgb Shaded(const Rgb& C, double S) { return { C.R * S, C.G * S, C.B * S }; }

	/** What a break shows of her inside, built up of one colour's squares on sheet B: strips, tubes and plates. */
	class Smith
	{
	public:
		Smith(const Hull& From, Piece& Into) : White{ From.White[0], From.White[1] }, To(Into) {}

		/** A triangle facing the way it turns, or both ways. */
		void Face(const V3& A, const V3& B, const V3& C, const Rgb& Ca, const Rgb& Cb, const Rgb& Cc, bool bBoth = false)
		{
			const V3 Out = (B - A).Cross(C - A).Unit({ 0.0, 0.0, 1.0 });
			One(A, B, C, Out, Ca, Cb, Cc);
			if (bBoth) One(A, C, B, Out * -1.0, Ca, Cc, Cb);
		}
		void Four(const V3& A, const V3& B, const V3& C, const V3& D, const Rgb& Near, const Rgb& Far, bool bBoth = false)
		{
			Face(A, B, C, Near, Near, Far, bBoth);
			Face(A, C, D, Near, Far, Far, bBoth);
		}
		/** A bar of four sides from A to B, Wide by High about its line, open at its far end's torn tip. */
		void Bar(const V3& A, const V3& B, const V3& Up, double Wide, double High, const Rgb& Near, const Rgb& Far)
		{
			const V3 Way = (B - A).Unit({ 0.0, 1.0, 0.0 }), Aside = Way.Cross(Up).Unit({ 1.0, 0.0, 0.0 }), Over = Aside.Cross(Way);
			const double Dirt = 0.62 + 0.42 * Chance(static_cast<int>(std::lround(A.X * 97.0)), static_cast<int>(std::lround(A.Y * 89.0)), static_cast<int>(std::lround(A.Z * 101.0 + Wide * 1000.0)));
			const Rgb Here = Shaded(Near, Dirt), There = Shaded(Far, Dirt);
			const V3 S[4] = { Aside * (Wide * 0.5) + Over * (High * 0.5), Aside * (-Wide * 0.5) + Over * (High * 0.5), Aside * (-Wide * 0.5) - Over * (High * 0.5), Aside * (Wide * 0.5) - Over * (High * 0.5) };
			for (size_t K = 0; K < 4; ++K)
			{
				const size_t N = (K + 1) % 4;
				Out4(A + S[K], A + S[N], B + S[N], B + S[K], (S[K] + S[N]), Here, There);
			}
			Out4(B + S[0], B + S[1], B + S[2], B + S[3], Way, There, There);
		}
		/** Four corners facing Way, whichever way they were given round. */
		void Out4(const V3& A, const V3& B, const V3& C, const V3& D, const V3& Way, const Rgb& Near, const Rgb& Far)
		{
			if ((B - A).Cross(C - A).Dot(Way) >= 0.0) Four(A, B, C, D, Near, Far);
			else
			{
				Face(A, C, B, Near, Far, Near);
				Face(A, D, C, Near, Far, Far);
			}
		}

		/** A strip of her skin, painted on the side that faces Way and bare on the other. */
		void Sheet(const V3& A, const V3& B, const V3& C, const V3& D, const V3& Way, const Rgb& Outside, const Rgb& Inside)
		{
			const bool bOut = (B - A).Cross(C - A).Dot(Way) >= 0.0;
			Four(A, B, C, D, bOut ? Outside : Inside, bOut ? Outside : Inside);
			Face(A, C, B, bOut ? Inside : Outside, bOut ? Inside : Outside, bOut ? Inside : Outside);
			Face(A, D, C, bOut ? Inside : Outside, bOut ? Inside : Outside, bOut ? Inside : Outside);
		}

	private:
		double White[2];
		Piece& To;
		void One(const V3& A, const V3& B, const V3& C, const V3& Out, const Rgb& Ca, const Rgb& Cb, const Rgb& Cc)
		{
			const V3 Along = (B - A).Unit({ 1.0, 0.0, 0.0 });
			const V3* At[3] = { &A, &B, &C };
			const Rgb* Of[3] = { &Ca, &Cb, &Cc };
			for (size_t K = 0; K < 3; ++K)
			{
				Corner N;
				N.At = *At[K];
				N.Out = Out;
				N.Along = Along;
				N.Uv[0] = White[0];
				N.Uv[1] = White[1];
				N.Colour[0] = Of[K]->R;
				N.Colour[1] = Of[K]->G;
				N.Colour[2] = Of[K]->B;
				Add(To, N);
			}
		}
	};

	/** Her body in its parts, and what each break shows: [break][0] on what stays, [break][1] on what goes. */
	struct Torn
	{
		Group Of[Parts];
		Group Shows[Breaks][2];
		size_t Edges[Levels][Breaks] = {};
	};

	/** Her outline where a plane crosses her, as a wing's top and underside by how far back, or a fuselage's reach by how far
	 * round. */
	struct Section
	{
		static constexpr int Many = 48;
		double At[Many + 1] = {}, High[Many + 1] = {}, Low[Many + 1] = {};
		double From = 0.0, To = 0.0;
		bool bHas = false;
	};

	/** A section's own number at a place along it, straight between its samples. */
	inline double AlongIt(const Section& S, const double* Of, double At)
	{
		const double T = std::clamp((At - S.At[0]) / std::max(1e-9, S.At[Section::Many] - S.At[0]), 0.0, 1.0) * Section::Many;
		const int K = std::min(Section::Many - 1, static_cast<int>(T));
		return Of[K] + (Of[K + 1] - Of[K]) * (T - K);
	}

	inline Section SectionAt(const Hull& From, int B, double Line)
	{
		Section S;
		const Group* Body = From.Find("body");
		if (!Body) return S;
		std::vector<std::array<V3, 2>> Cuts;
		for (int Kind = 0; Kind < AirHullPack::Glass; ++Kind)
		{
			const Piece& P = Body->Of[1][Kind];
			for (size_t T = 0; T + 2 < P.Corners.size(); T += 3)
			{
				V3 Q[3], Hit[2];
				double D[3];
				bool bPlain = Kind == 1, bHere = true;
				for (size_t K = 0; K < 3; ++K)
				{
					const size_t I = P.Corners[T + K];
					Q[K] = { P.At[I * 3], P.At[I * 3 + 1], P.At[I * 3 + 2] };
					D[K] = IsWing(B) ? Hand(B) * Q[K].Y - Line : -Q[K].X - Line;
					bPlain = bPlain && P.Uv[I * 2] < From.SquaresU && P.Uv[I * 2 + 1] < From.SquaresV;
					bHere = bHere && (!IsWing(B) || Q[K].X > WingEnds);
				}
				if (bPlain || !bHere) continue; // (the skin alone: no fitting of one colour)
				size_t N = 0;
				for (size_t K = 0; K < 3 && N < 2; ++K)
				{
					const size_t J = (K + 1) % 3;
					if ((D[K] < 0.0) != (D[J] < 0.0)) Hit[N++] = Q[K] + (Q[J] - Q[K]) * (D[K] / (D[K] - D[J]));
				}
				if (N == 2) Cuts.push_back({ Hit[0], Hit[1] });
			}
		}
		if (Cuts.empty()) return S;
		S.bHas = true;
		if (IsWing(B))
		{
			S.From = 1e9;
			S.To = -1e9;
			for (const auto& C : Cuts)
			{
				S.From = std::min({ S.From, C[0].X, C[1].X });
				S.To = std::max({ S.To, C[0].X, C[1].X });
			}
			for (int K = 0; K <= Section::Many; ++K)
			{
				const double X = S.From + (S.To - S.From) * std::clamp(K / static_cast<double>(Section::Many), 0.004, 0.996);
				S.At[K] = X;
				S.High[K] = -1e9;
				S.Low[K] = 1e9;
				for (const auto& C : Cuts)
				{
					if ((C[0].X < X) == (C[1].X < X)) continue;
					const double Z = C[0].Z + (C[1].Z - C[0].Z) * (X - C[0].X) / (C[1].X - C[0].X);
					S.High[K] = std::max(S.High[K], Z);
					S.Low[K] = std::min(S.Low[K], Z);
				}
				if (S.High[K] < S.Low[K]) S.High[K] = S.Low[K] = K > 0 ? 0.5 * (S.High[K - 1] + S.Low[K - 1]) : 0.0;
			}
			return S;
		}
		// (round her: how far out her skin lies from the middle of her tunnel; High that, Low unused)
		for (int K = 0; K <= Section::Many; ++K)
		{
			const double A = 6.283185307179586 * K / Section::Many, Sy = std::sin(A), Cz = std::cos(A);
			S.At[K] = A;
			S.High[K] = 0.0;
			for (const auto& C : Cuts)
			{
				const double Y0 = C[0].Y, Z0 = C[0].Z - 0.25, Dy = C[1].Y - Y0, Dz = C[1].Z - 0.25 - Z0, Det = Sy * -Dz + Cz * Dy;
				if (std::fabs(Det) < 1e-12) continue;
				const double R = (Y0 * -Dz + Z0 * Dy) / Det, U = (Sy * Z0 - Cz * Y0) / Det;
				if (U >= -1e-6 && U <= 1.0 + 1e-6 && R > S.High[K]) S.High[K] = R;
			}
		}
		return S;
	}

	/** What a break shows inside a wing or her fuselage, on one side of it. Way +1 looks out of what stays, -1 out of what goes. */
	inline void Bones(const Hull& From, int B, double Way, Piece& Into)
	{
		Smith Make(From, Into);
		const double Line = LineOf(B);
		const int Seed = B * 2 + (Way > 0.0 ? 0 : 1);
		if (IsWing(B))
		{
			const double H = Hand(B);
			// (each wing's places: how far out, along its chord and how high)
			const auto At = [H](double X, double Out, double Z) { return V3{ X, H * Out, Z }; };
			const double Rib[2] = { Line - Way * 0.52, Line - Way * (Deep - 0.05) };
			for (int R = 0; R < 2; ++R)
			{
				const Section S = SectionAt(From, B, Rib[R]);
				if (!S.bHas) continue;
				const auto Lerp = [&S](const double* Of, double X) { return AlongIt(S, Of, X); };
				// (what runs along her is laid from her skin where it starts to her skin at the break: she tapers)
				const Section Last = SectionAt(From, B, Line - Way * (Deep - 0.06)), Mouth = SectionAt(From, B, Line);
				if (!Last.bHas || !Mouth.bHas) continue;
				const auto Under = [&](double X, double Out, bool bTop, double In)
				{
					const double T = (Way * (Out - Line) + Deep - 0.06) / (Deep - 0.06);
					const double Z0 = bTop ? AlongIt(Last, Last.High, X) - In : AlongIt(Last, Last.Low, X) + In, Z1 = bTop ? AlongIt(Mouth, Mouth.High, X) - In : AlongIt(Mouth, Mouth.Low, X) + In;
					return Z0 + (Z1 - Z0) * T;
				};
				const V3 Out{ 0.0, H * Way, 0.0 };
				if (R == 1)
				{
					// (the last of what can be seen: closed and dark)
					for (int K = 0; K < Section::Many; ++K)
					{
						Make.Out4(At(S.At[K], Rib[R], S.Low[K]), At(S.At[K + 1], Rib[R], S.Low[K + 1]), At(S.At[K + 1], Rib[R], S.High[K + 1]), At(S.At[K], Rib[R], S.High[K]), Out, Dark, Dark);
					}
					continue;
				}
				// A rib of hers: two caps and the tubes that brace them, as the B-17's were.
				const double In = 0.012, Cap = 0.05;
				for (int K = 1; K + 1 < Section::Many; ++K)
				{
					const double T0 = S.High[K] - In, T1 = S.High[K + 1] - In, B0 = S.Low[K] + In, B1 = S.Low[K + 1] + In;
					if (T0 - B0 < 2.5 * Cap || T1 - B1 < 2.5 * Cap)
					{
						if (T0 > B0 && T1 > B1) Make.Four(At(S.At[K], Rib[R], B0), At(S.At[K + 1], Rib[R], B1), At(S.At[K + 1], Rib[R], T1), At(S.At[K], Rib[R], T0), Shaded(Bare, 0.5), Shaded(Bare, 0.6), true);
						continue;
					}
					Make.Four(At(S.At[K], Rib[R], T0 - Cap), At(S.At[K + 1], Rib[R], T1 - Cap), At(S.At[K + 1], Rib[R], T1), At(S.At[K], Rib[R], T0), Shaded(Bare, 0.62), Shaded(Bare, 0.62), true);
					Make.Four(At(S.At[K], Rib[R], B0), At(S.At[K + 1], Rib[R], B1), At(S.At[K + 1], Rib[R], B1 + Cap), At(S.At[K], Rib[R], B0 + Cap), Shaded(Bare, 0.62), Shaded(Bare, 0.62), true);
				}
				const int Bays = 9;
				for (int K = 0; K < Bays; ++K)
				{
					const double X0 = S.From + (S.To - S.From) * (0.14 + 0.78 * K / Bays), X1 = S.From + (S.To - S.From) * (0.14 + 0.78 * (K + 1) / Bays);
					const double Zt0 = Lerp(S.High, X0) - 0.05, Zb0 = Lerp(S.Low, X0) + 0.05, Zt1 = Lerp(S.High, X1) - 0.05, Zb1 = Lerp(S.Low, X1) + 0.05;
					if (Zt0 - Zb0 < 0.08 || Zt1 - Zb1 < 0.08) continue;
					const double Knock = (Chance(Seed, K, 40) - 0.5) * 0.09;
					if (Chance(Seed, K, 41) > 0.2) Make.Bar(At(X0, Rib[R], Zb0), At(X0 + Knock, Rib[R] + 0.5 * Knock, Zt0), { 1.0, 0.0, 0.0 }, 0.028, 0.028, Shaded(Bare, 0.6), Shaded(Bare, 0.6));
					if (Chance(Seed, K, 42) < 0.22) continue; // (shot away)
					if (K % 2 == 0) Make.Bar(At(X0, Rib[R], Zb0), At(X1, Rib[R], Zt1), { 0.0, 1.0, 0.0 }, 0.024, 0.024, Shaded(Bare, 0.55), Shaded(Bare, 0.55));
					else Make.Bar(At(X0, Rib[R], Zt0), At(X1, Rib[R], Zb1), { 0.0, 1.0, 0.0 }, 0.024, 0.024, Shaded(Bare, 0.55), Shaded(Bare, 0.55));
				}
				// Her two spars, a heavy tube at the top and one at the bottom of each, snapped at odd lengths past the skin and
				// bent, and the braces between them; and the light stringers under the skin.
				const double Root = Line - Way * (Deep - 0.06);
				for (int Spar = 0; Spar < 2; ++Spar)
				{
					const double X = S.From + (S.To - S.From) * (Spar == 0 ? 0.80 : 0.36);
					for (int Top = 0; Top < 2; ++Top)
					{
						const double Reach = 0.10 + 0.55 * Chance(Seed, Spar, Top + 3), Bend = (Chance(Seed, Spar, Top + 7) - 0.5) * 0.34;
						const double Z = Under(X, Line + Way * (Reach * 0.45), Top == 1, 0.06);
						const V3 A = At(X, Root, Under(X, Root, Top == 1, 0.06)), M = At(X, Line + Way * (Reach * 0.45), Z), E = At(X - 0.05 * Reach, Line + Way * Reach, Z + Bend * Reach);
						Make.Bar(A, M, { 0.0, 0.0, 1.0 }, 0.075, 0.062, Shaded(Bare, 0.2), Bare);
						Make.Bar(M, E, { 0.0, 0.0, 1.0 }, 0.075, 0.058, Bare, Bright);
					}
					const double Zt = Lerp(S.High, X) - 0.08, Zb = Lerp(S.Low, X) + 0.08;
					for (int K = 0; K < 3; ++K)
					{
						const double O0 = Line - Way * (0.95 - 0.36 * K), O1 = Line - Way * (0.95 - 0.36 * (K + 1));
						Make.Bar(At(X, O0, K % 2 ? Zt : Zb), At(X, O1, K % 2 ? Zb : Zt), { 1.0, 0.0, 0.0 }, 0.034, 0.034, Shaded(Bare, 0.25 + 0.2 * K), Shaded(Bare, 0.45 + 0.2 * K));
					}
				}
				for (int K = 0; K < 22; ++K)
				{
					const bool bTop = K % 2 == 0;
					const double X = S.From + (S.To - S.From) * (0.15 + 0.70 * (K / 2) / 10.0);
					const V3 Edge = At(X, Line, Under(X, Line, bTop, 0.03));
					const double Tears = Way * Ragged(B, Round(B, Edge + V3{ 0.0, 0.0, bTop ? 0.1 : -0.1 })), Whole = Tears - 0.05, Reach = Whole + 0.05 + 0.3 * std::pow(Chance(Seed, K, 5), 2.0), Curl = (Chance(Seed, K, 6) - 0.45) * 0.9 * (Reach - Whole) * (bTop ? 1.0 : -1.0);
					const V3 Snap = At(X, Line + Way * Whole, Under(X, Line + Way * Whole, bTop, 0.03));
					Make.Bar(At(X, Root, Under(X, Root, bTop, 0.03)), Snap, { 0.0, 0.0, 1.0 }, 0.02, 0.03, Shaded(Bare, 0.2), Bare);
					Make.Bar(Snap, At(X + 0.3 * (Chance(Seed, K, 8) - 0.5) * (Reach - Whole), Line + Way * Reach, Snap.Z + Curl), { 0.0, 0.0, 1.0 }, 0.018, 0.026, Bare, Bright);
				}
				// (sheets of her skin peeled back, still hanging by a row of rivets)
				for (int K = 0; K < 9; ++K)
				{
					const bool bTop = Chance(Seed, K, 50) > 0.45;
					const double X = S.From + (S.To - S.From) * (0.1 + 0.8 * (K + Chance(Seed, K, 51) * 0.8) / 9.0), Wide = 0.12 + 0.22 * Chance(Seed, K, 52), Long = 0.14 + 0.4 * std::pow(Chance(Seed, K, 53), 1.6), Up = bTop ? 1.0 : -1.0;
					V3 Was[2];
					const int Steps = 5;
					for (int N = 0; N <= Steps; ++N)
					{
						const double T = N / static_cast<double>(Steps), Turn = T * (1.0 + 1.6 * Chance(Seed, K, 54));
						V3 Is[2];
						for (int E = 0; E < 2; ++E)
						{
							const double Xe = X + Wide * (E ? 0.5 : -0.5) * (1.0 - 0.45 * T * Chance(Seed, K, 55 + E)), Tear = Way * Ragged(B, Round(B, At(Xe, Line, Under(Xe, Line, bTop, -0.1)))) - 0.03;
							const double Far = Line + Way * (Tear + Long * std::sin(Turn) / 1.6);
							Is[E] = At(Xe - 0.12 * T * Long, Far, Under(Xe, Line + Way * Tear, bTop, 0.0) + Up * (0.004 + Long * (1.0 - std::cos(Turn)) / 1.6));
						}
						if (N > 0)
						{
							const V3 Facing{ 0.0, 0.0, Up };
							const Rgb In0 = Shaded(Bare, 0.75 + 0.25 * T);
							Make.Sheet(Was[0], Was[1], Is[1], Is[0], Facing + V3{ 0.0, -H * Way * T * 2.0, 0.0 }, Paint, In0);
						}
						Was[0] = Is[0];
						Was[1] = Is[1];
					}
				}
				// (control cables and a fuel line, whipped loose)
				for (int K = 0; K < 4; ++K)
				{
					const double X = S.From + (S.To - S.From) * (0.25 + 0.17 * K);
					V3 Was = At(X, Root, 0.5 * (Lerp(S.High, X) + Lerp(S.Low, X)));
					const double Long = 0.5 + 0.7 * Chance(Seed, K, 9);
					for (int N = 1; N <= 5; ++N)
					{
						const double T = N / 5.0;
						const V3 Is = At(X - 0.35 * T * T * Long, Line + Way * (-0.9 + (0.9 + Long * 0.8) * T), Was.Z - 0.09 * T * T * Long + 0.04 * (Chance(Seed, K, 20 + N) - 0.5));
						Make.Bar(Was, Is, { 0.0, 0.0, 1.0 }, K == 0 ? 0.03 : 0.011, K == 0 ? 0.03 : 0.011, Cable, Cable);
						Was = Is;
					}
				}
			}
			return;
		}
		// Her fuselage: round frames, stringers, the walkway, and past that the dark.
		const auto At = [](double Back, double A, double R) { return V3{ -Back, std::sin(A) * R, 0.25 + std::cos(A) * R }; };
		const double Wall = 0.74, Root = Line - Way * (Wall - 0.02); // (a bulkhead just abaft the waist windows)
		const double Frames[3] = { Line - Way * 0.26, Line - Way * 0.5, Line - Way * Wall };
		const Section Mouth = SectionAt(From, B, Line), Last = SectionAt(From, B, Root);
		const auto Skin = [&](double Back, double A)
		{
			const double T = (Way * (Back - Line) + Wall - 0.02) / (Wall - 0.02), R0 = AlongIt(Last, Last.High, A), R1 = AlongIt(Mouth, Mouth.High, A);
			return R0 + (R1 - R0) * T;
		};
		for (int R = 0; R < 3; ++R)
		{
			const Section S = SectionAt(From, B, Frames[R]);
			if (!S.bHas) continue;
			for (int K = 0; K < Section::Many; ++K)
			{
				const double R0 = S.High[K] - 0.008, R1 = S.High[K + 1] - 0.008, A0 = S.At[K], A1 = S.At[K + 1], X = Frames[R];
				if (R0 < 0.2 || R1 < 0.2) continue;
				if (R == 2)
				{
					Make.Out4(At(X, A0, 0.0), At(X, A0, R0), At(X, A1, R1), At(X, A1, 0.0), { -Way, 0.0, 0.0 }, Dark, Dark);
					continue;
				}
				const double Shade = R == 0 ? 0.66 : 0.34;
				Make.Four(At(X, A0, R0 - 0.075), At(X, A0, R0), At(X, A1, R1), At(X, A1, R1 - 0.075), Shaded(Bare, Shade), Shaded(Bare, Shade), true);
				Make.Out4(At(X, A0, R0 - 0.075), At(X, A1, R1 - 0.075), At(X + 0.03 * Way, A1, R1 - 0.075), At(X + 0.03 * Way, A0, R0 - 0.075), At(0.0, 0.5 * (A0 + A1), -1.0) - At(0.0, 0.0, 0.0), Shaded(Bare, Shade), Shaded(Bare, Shade));
			}
		}
		if (!Mouth.bHas || !Last.bHas) return;
		for (int K = 0; K < Section::Many; K += 2)
		{
			const double A = Mouth.At[K];
			if (Mouth.High[K] < 0.2 || Last.High[K] < 0.2) continue;
			const double Whole = Way * Ragged(B, Round(B, At(Line, A, Mouth.High[K]))) - 0.05, Reach = Whole + 0.05 + 0.3 * std::pow(Chance(Seed, K, 5), 2.0), Curl = (Chance(Seed, K, 6) - 0.45) * 0.9 * (Reach - Whole);
			const V3 Up = At(0.0, A, 1.0) - At(0.0, A, 0.0), Snap = At(Line + Way * Whole, A, Skin(Line + Way * Whole, A) - 0.03);
			Make.Bar(At(Root, A, Skin(Root, A) - 0.03), Snap, Up, 0.022, 0.032, Shaded(Bare, 0.2), Bare);
			Make.Bar(Snap, At(Line + Way * Reach, A + 0.2 * (Chance(Seed, K, 8) - 0.5) * (Reach - Whole), Skin(Line + Way * Whole, A) - 0.03 + Curl), Up, 0.02, 0.028, Bare, Bright);
		}
		for (int K = 0; K < 8; ++K)
		{
			const double A = 6.283185307179586 * (K + 0.7 * Chance(Seed, K, 51)) / 8.0, Wide = 0.14 + 0.24 * Chance(Seed, K, 52), Long = 0.14 + 0.4 * std::pow(Chance(Seed, K, 53), 1.6);
			const V3 Up = At(0.0, A, 1.0) - At(0.0, A, 0.0);
			V3 Was[2];
			for (int N = 0; N <= 5; ++N)
			{
				const double T = N / 5.0, Turn = T * (0.8 + 1.6 * Chance(Seed, K, 54));
				V3 Is[2];
				for (int E = 0; E < 2; ++E)
				{
					const double Ae = A + Wide * (E ? 0.5 : -0.5) * (1.0 - 0.45 * T * Chance(Seed, K, 55 + E)), Tear = Way * Ragged(B, Round(B, At(Line, Ae, 1.0))) - 0.03;
					Is[E] = At(Line + Way * (Tear + Long * std::sin(Turn) / 1.6), Ae, Skin(Line + Way * Tear, Ae) + 0.004 + Long * (1.0 - std::cos(Turn)) / 1.6);
				}
				if (N > 0) Make.Sheet(Was[0], Was[1], Is[1], Is[0], Up + V3{ Way * T * 2.0, 0.0, 0.0 }, Paint, Shaded(Bare, 0.7 + 0.25 * T));
				Was[0] = Is[0];
				Was[1] = Is[1];
			}
		}
		for (const double Y : { -0.2, 0.2 })
		{
			const double Reach = 0.05 + 0.4 * Chance(Seed, Y > 0.0 ? 1 : 2, 11);
			Make.Bar({ -Root, Y, -0.52 }, { -(Line + Way * Reach), Y, -0.54 }, { 0.0, 0.0, 1.0 }, 0.36, 0.03, Shaded(Primer, 0.2), Shaded(Primer, 0.9));
		}
		for (int K = 0; K < 5; ++K)
		{
			const double Y = -0.45 + 0.22 * K, Long = 0.5 + 0.8 * Chance(Seed, K, 9);
			V3 Was{ -Root, Y, 0.95 - 0.1 * std::fabs(Y) };
			for (int N = 1; N <= 5; ++N)
			{
				const double T = N / 5.0;
				const V3 Is{ -(Line + Way * (0.02 - Wall + (Wall + Long * 0.7) * T)), Y + 0.12 * T * (Chance(Seed, K, 30 + N) - 0.5), 0.95 - 0.1 * std::fabs(Y) - 0.55 * T * T * Long };
				Make.Bar(Was, Is, { 0.0, 0.0, 1.0 }, 0.011, 0.011, Cable, Cable);
				Was = Is;
			}
		}
	}

	/** The box and pivot of a group's points, at every level. */
	inline void Measure(Group& G)
	{
		for (int A = 0; A < 3; ++A)
		{
			G.Low[A] = 1e9f;
			G.High[A] = -1e9f;
		}
		for (const auto& Level : G.Of)
		{
			for (const Piece& P : Level)
			{
				for (size_t K = 0; K < P.At.size(); ++K)
				{
					G.Low[K % 3] = std::min(G.Low[K % 3], P.At[K]);
					G.High[K % 3] = std::max(G.High[K % 3], P.At[K]);
				}
			}
		}
		for (int A = 0; A < 3; ++A) G.Pivot[A] = G.High[A] >= G.Low[A] ? 0.5f * (G.High[A] + G.Low[A]) : 0.0f;
	}

	/** One of her levels cut into its parts, with the skin's inside and its bright edges on both sides of each break: each level
	 * apart, so that the game's threads may take one each. */
	inline void TearLevel(const Hull& From, int L, Torn& Into)
	{
		const Group* Body = From.Find("body");
		if (!Body) return;
		for (int Kind = 0; Kind < Kinds; ++Kind)
		{
			const Piece& P = Body->Of[L][Kind];
			// (each part keeps the points its whole triangles share)
			std::vector<uint32_t> Held[Parts];
			for (int K = 0; K < Parts; ++K) Held[K].assign(P.Points(), 0xFFFFFFFFu);
			for (size_t T = 0; T + 2 < P.Corners.size(); T += 3)
			{
				const uint32_t* I = &P.Corners[T];
				const Three Whole{ CornerOf(P, I[0]), CornerOf(P, I[1]), CornerOf(P, I[2]) };
				bool bPlain = Kind == 1;
				for (size_t K = 0; K < 3 && bPlain; ++K) bPlain = Whole[K].Uv[0] < From.SquaresU && Whole[K].Uv[1] < From.SquaresV;
				int Given = 0, Last = 0;
				const auto Lay = [&](int To, const Three& One)
				{
					++Given;
					Last = To;
					// (a break's inside: the skin again from behind, bare, going dark the farther in it is)
					if (Kind == AirHullPack::Glass || bPlain || L == 2) return;
					for (int B = 0; B < Breaks; ++B)
					{
						const bool bGoes = To == First(B), bStays = IsWing(B) ? (B == PortOut ? To == PortMid : B == StarOut ? To == StarMid : To == Middle) : To == Middle;
						if (!bGoes && !bStays) continue;
						double In[3], Nearest = 1e9;
						for (size_t K = 0; K < 3; ++K)
						{
							const V3& Q = One[K].At;
							In[K] = IsWing(B) ? (Q.X < WingEnds ? 100.0 : std::fabs(Hand(B) * Q.Y - LineOf(B))) : std::fabs(-Q.X - LineOf(B));
							Nearest = std::min(Nearest, In[K]);
						}
						if (Nearest > Deep) continue;
						Piece& Inside = Into.Shows[B][bGoes ? 1 : 0].Of[L][1];
						// (and its outside again as it is painted, burnt and sooty toward the tear, laid a hair over her own: where
						// it is not burnt the two are the same to the eye)
						if (Nearest < Burnt)
						{
							Piece& Skin = Into.Shows[B][bGoes ? 1 : 0].Of[L][Kind];
							for (size_t K = 0; K < 3; ++K)
							{
								Corner C = One[K];
								C.At = C.At + C.Out * (L == 0 ? 0.0012 : 0.005);
								const double Far = std::clamp(In[K] / (Burnt * (0.55 + 0.45 * Chance(B, static_cast<int>(Round(B, C.At) * 34.0), 60))), 0.0, 1.0), Left = 0.22 + 0.78 * Far * Far * (3.0 - 2.0 * Far);
								for (size_t A = 0; A < 3; ++A) C.Colour[A] *= Left;
								Add(Skin, C);
							}
						}
						for (const size_t K : { size_t(0), size_t(2), size_t(1) })
						{
							Corner C = One[K];
							C.At = C.At - C.Out * Thick;
							C.Out = C.Out * -1.0;
							C.Uv[0] = From.White[0];
							C.Uv[1] = From.White[1];
							const double Lit = 0.10 + 0.62 * std::pow(std::clamp(1.0 - In[K] / Deep, 0.0, 1.0), 1.4);
							const Rgb Shade = Shaded(Bare, Lit);
							C.Colour[0] = Shade.R;
							C.Colour[1] = Shade.G;
							C.Colour[2] = Shade.B;
							C.Colour[3] = 255.0;
							Add(Inside, C);
						}
					}
				};
				const auto Lip = [&](int B, const Corner& A, const Corner& C)
				{
					if (Kind == AirHullPack::Glass || bPlain || L == 2) return;
					++Into.Edges[L][B];
					// (sheet metal parts bright and curls: a narrow lip along the tear, out on one side, in on the other)
					const V3 Off = IsWing(B) ? V3{ 0.0, Hand(B), 0.0 } : V3{ -1.0, 0.0, 0.0 };
					for (int Goes = 0; Goes < 2; ++Goes)
					{
						Smith Make(From, Into.Shows[B][Goes].Of[L][1]);
						const auto Curl = [&](const Corner& E)
						{
							const int Spot = static_cast<int>(Round(B, E.At) * (IsWing(B) ? 92.0 : 60.0));
							const double Bent = (Chance(B, Spot, 12 + Goes) - 0.3) * 0.075, Reach = 0.015 + 0.05 * Chance(B, Spot, 14 + Goes);
							return E.At + Off * (Goes ? -Reach : Reach) + E.Out * Bent;
						};
						Make.Four(A.At, C.At, Curl(C), Curl(A), Shaded(Bare, 0.9), Bright, true);
					}
				};
				// (whole triangles far from any break go as they are, their points shared)
				bool bNear = false;
				for (int B = 0; B < Breaks && !bNear; ++B)
				{
					double Low = 1e9, High = -1e9;
					for (const Corner& C : Whole)
					{
						const double D = IsWing(B) ? (C.At.X < WingEnds ? -100.0 : Hand(B) * C.At.Y - LineOf(B)) : -C.At.X - LineOf(B);
						Low = std::min(Low, D);
						High = std::max(High, D);
					}
					bNear = Low < Deep && High > -Deep;
				}
				if (bNear)
				{
					Halve(Whole, Fine[L] * 3.5, [&](const Three& Bit)
					{
						Give(Bit, 0, Middle, Fine[L], [&](int To, const Three& One)
						{
							if ((One[1].At - One[0].At).Cross(One[2].At - One[0].At).Size() < 1e-9) return;
							for (const Corner& C : One) Add(Into.Of[To].Of[L][Kind], C);
							Lay(To, One);
						}, Lip);
					});
					continue;
				}
				Give(Whole, 0, Middle, Fine[L], Lay, Lip);
				if (Given != 1) continue;
				Piece& To = Into.Of[Last].Of[L][Kind];
				for (size_t K = 0; K < 3; ++K)
				{
					uint32_t& Has = Held[Last][I[K]];
					if (Has == 0xFFFFFFFFu)
					{
						Has = static_cast<uint32_t>(To.Points());
						Add(To, Whole[K]);
						continue;
					}
					To.Corners.push_back(Has);
				}
			}
		}
		if (L < 2)
		{
			for (int B = 0; B < Breaks; ++B)
			{
				Bones(From, B, 1.0, Into.Shows[B][0].Of[L][1]);
				Bones(From, B, -1.0, Into.Shows[B][1].Of[L][1]);
			}
		}
	}

	inline void Finish(Torn& Into)
	{
		static const char* const Names[Parts] = { "middle", "port.mid", "port.tip", "starboard.mid", "starboard.tip", "tail" };
		for (int K = 0; K < Parts; ++K)
		{
			Into.Of[K].Name = Names[K];
			Measure(Into.Of[K]);
		}
		for (int B = 0; B < Breaks; ++B)
		{
			for (int Goes = 0; Goes < 2; ++Goes)
			{
				Group& G = Into.Shows[B][Goes];
				// (a level with nothing in it is none to the engine: farthest off the nearer one's is kept)
				G.Of[2][1] = G.Of[1][1];
				G.Name = std::string(Goes ? "gone." : "left.") + Names[First(B)];
				Measure(G);
			}
		}
	}

	/** Where the weight of something made of these parts lies: her fuselage by far the heaviest, then a wing's stretch with
	 * its engine. */
	inline V3 Heart(const Torn& From, int Mask)
	{
		constexpr double Weighs[Parts] = { 10.0, 4.0, 1.0, 4.0, 1.0, 1.5 };
		V3 Sum;
		double All = 0.0;
		for (int K = 0; K < Parts; ++K)
		{
			if (!(Mask >> K & 1)) continue;
			const float* const P = From.Of[K].Pivot;
			Sum = Sum + V3{ P[0], P[1], P[2] } * Weighs[K];
			All += Weighs[K];
		}
		return All > 0.0 ? Sum * (1.0 / All) : V3{};
	}

	inline void Tear(const Hull& From, Torn& Into)
	{
		Into = Torn();
		for (int L = 0; L < Levels; ++L) TearLevel(From, L, Into);
		Finish(Into);
	}

	/** Her engines, from 1 as her file names them: the middle of each one's front. */
	constexpr double EngineAt[4][3] = { { 4.62, -6.08, 0.05 }, { 5.08, -3.06, -0.1 }, { 5.08, 3.06, -0.1 }, { 4.62, 6.08, 0.05 } };

	/** How much of her own colour is left at a place behind an engine that has burnt, 1 all of it: its cowling scorched in
	 * patches, and soot and oil streaked back over its nacelle and the wing to the trailing edge. Share is how long it has
	 * been building, 0 to 1. */
	inline double Left(int Engine, const V3& P, double Share)
	{
		const double* const E = EngineAt[Engine - 1];
		const double Back = E[0] - P.X, Aside = P.Y - E[1];
		if (Back < -0.4 || Back > 7.0 || std::fabs(Aside) > 1.5 || std::fabs(P.Z - E[2]) > 1.3) return 1.0;
		const auto Noise = [Engine](double A, double B, int Salt)
		{
			const int X = static_cast<int>(std::floor(A)), Y = static_cast<int>(std::floor(B));
			const double U = A - X, V = B - Y, Su = U * U * (3.0 - 2.0 * U), Sv = V * V * (3.0 - 2.0 * V);
			const auto At = [Engine, Salt](int I, int J) { return Chance(I + Engine * 131, J, Salt); };
			const double Low = At(X, Y) + (At(X + 1, Y) - At(X, Y)) * Su, High = At(X, Y + 1) + (At(X + 1, Y + 1) - At(X, Y + 1)) * Su;
			return Low + (High - Low) * Sv;
		};
		const double Side = P.Z > E[2] ? 0.0 : 40.0; // (over and under: not the same streaks)
		const double Cowl = std::clamp((1.35 - Back) / 0.25, 0.0, 1.0) * std::clamp((0.95 - std::hypot(Aside, P.Z - E[2])) / 0.15, 0.0, 1.0);
		const double Burn = Cowl * std::clamp(1.9 * Noise(Aside * 5.0 + Side, Back * 3.4 + 9.0, 70) + 0.6 * Noise(Aside * 17.0 + Side, Back * 11.0, 75) - 0.45 + 0.35 * Back, 0.0, 1.0) * 0.82;
		const double Drift = 0.10 * (Noise(Back * 0.8, Side, 71) - 0.5) * Back, Wide = 0.52 + 0.07 * Back;
		const double Edge = std::clamp(1.25 - std::fabs(Aside + Drift) / Wide - 0.45 * Noise(Aside * 9.0 + Side, Back * 0.7, 72), 0.0, 1.0);
		const double Streak = 0.55 + 0.45 * Noise(Aside * 15.0 + Side, Back * 0.45, 73) + 0.25 * Noise(Aside * 5.0 + Side, Back * 1.7, 74);
		const double Reach = 1.5 + 6.5 * Share, Fade = std::clamp(1.15 - std::max(0.0, Back - 1.0) / Reach, 0.0, 1.0);
		const double Tail = std::clamp((Back - 0.85) / 0.5, 0.0, 1.0) * std::clamp(Edge * 1.6, 0.0, 1.0) * std::clamp(Streak, 0.0, 1.0) * Fade * 0.93;
		// (none of it over a break: what goes with a wing takes its engine's with it whole)
		const double Out = std::fabs(P.Y), Clear = Stray + 0.12;
		const bool bInner = Engine == 2 || Engine == 3;
		const double Room = bInner ? WingIn - Clear - Out : std::min(Out - WingIn, WingOut - Out) - Clear;
		return 1.0 - std::max(Burn, Tail) * (0.45 + 0.55 * Share) * std::clamp(Room / 0.25, 0.0, 1.0);
	}

	/** One triangle of hers under an engine's soot, halved until its corners can carry the streaks. */
	inline void SootOn(const Three& T, int Engine, double Share, int L, Piece& Into, int Depth = 0)
	{
		constexpr double Finest[Levels] = { 0.15, 0.3, 0.7 }, Off[Levels] = { 0.0012, 0.005, 0.016 };
		size_t Long = 0;
		double Most = 0.0;
		for (size_t K = 0; K < 3; ++K)
		{
			const double S = (T[(K + 1) % 3].At - T[K].At).Size();
			if (S > Most)
			{
				Most = S;
				Long = K;
			}
		}
		const V3 Middle3 = (T[0].At + T[1].At + T[2].At) * (1.0 / 3.0);
		const double* const E = EngineAt[Engine - 1];
		// (none of it within reach: no need to look closer)
		if (Middle3.X - Most > E[0] + 0.4 || Middle3.X + Most < E[0] - 7.0 || std::fabs(Middle3.Y - E[1]) - Most > 1.5) return;
		if (Most > Finest[L] && Depth < 14)
		{
			const size_t A = Long, C = (Long + 1) % 3, D = (Long + 2) % 3;
			const Corner Half = Corner::Between(T[A], T[C], 0.5);
			SootOn(Three{ T[A], Half, T[D] }, Engine, Share, L, Into, Depth + 1);
			SootOn(Three{ Half, T[C], T[D] }, Engine, Share, L, Into, Depth + 1);
			return;
		}
		double Kept[3];
		for (size_t K = 0; K < 3; ++K) Kept[K] = Left(Engine, T[K].At, Share);
		if (std::min({ Kept[0], Kept[1], Kept[2] }) > 0.985) return;
		for (const Corner& C : T)
		{
			if (PartOf(C.At) != PartOfEngine(Engine)) return;
		}
		for (size_t K = 0; K < 3; ++K)
		{
			Corner C = T[K];
			C.At = C.At + C.Out * Off[L];
			for (size_t A = 0; A < 3; ++A) C.Colour[A] *= Kept[K];
			Add(Into, C);
		}
	}

	/** An engine's burning over her own skin there: the same places on the same sheets, darker, a hair off her. */
	inline void Soot(const Hull& From, int Engine, double Share, Group& Into)
	{
		Into = Group();
		Into.Name = "soot";
		const Group* Body = From.Find("body");
		if (!Body || Engine < 1 || Engine > 4) return;
		const double* const E = EngineAt[Engine - 1];
		for (int L = 0; L < Levels; ++L)
		{
			for (int Kind = 0; Kind < AirHullPack::Glass; ++Kind)
			{
				const Piece& P = Body->Of[L][Kind];
				for (size_t T = 0; T + 2 < P.Corners.size(); T += 3)
				{
					Three Whole;
					double Low[2] = { 1e9, 1e9 }, High[2] = { -1e9, -1e9 };
					for (size_t K = 0; K < 3; ++K)
					{
						const size_t I = static_cast<size_t>(P.Corners[T + K]) * 3;
						for (size_t A = 0; A < 2; ++A)
						{
							Low[A] = std::min(Low[A], static_cast<double>(P.At[I + A]));
							High[A] = std::max(High[A], static_cast<double>(P.At[I + A]));
						}
					}
					if (High[0] < E[0] - 7.0 || Low[0] > E[0] + 0.4 || High[1] < E[1] - 1.5 || Low[1] > E[1] + 1.5) continue;
					for (size_t K = 0; K < 3; ++K) Whole[K] = CornerOf(P, P.Corners[T + K]);
					// (the engine itself and its pipes are dark as it is)
					if (Kind == 1 && Whole[0].Uv[0] < From.SquaresU && Whole[0].Uv[1] < From.SquaresV) continue;
					SootOn(Whole, Engine, Share, L, Into.Of[L][Kind]);
				}
			}
		}
		Measure(Into);
	}

	/** One part's paint added to another's. */
	inline void Join(Ink& To, const Ink& From)
	{
		for (size_t Sheet = 0; Sheet < 2; ++Sheet)
		{
			Ink::Laid& A = To.Of[Sheet];
			const Ink::Laid& B = From.Of[Sheet];
			const uint32_t First = static_cast<uint32_t>(A.At.size());
			A.At.insert(A.At.end(), B.At.begin(), B.At.end());
			A.Out.insert(A.Out.end(), B.Out.begin(), B.Out.end());
			A.Along.insert(A.Along.end(), B.Along.begin(), B.Along.end());
			A.Uv.insert(A.Uv.end(), B.Uv.begin(), B.Uv.end());
			A.Side.insert(A.Side.end(), B.Side.begin(), B.Side.end());
			A.Colour.insert(A.Colour.end(), B.Colour.begin(), B.Colour.end());
			A.Over.insert(A.Over.end(), B.Over.begin(), B.Over.end());
			for (const uint32_t I : B.Corners) A.Corners.push_back(First + I);
		}
	}

	/** Paint laid on her cut as she is: each part's own (Into: one a part). */
	inline void TearInk(const Ink& From, Ink* Into)
	{
		for (int K = 0; K < Parts; ++K) Into[K] = Ink();
		for (size_t Sheet = 0; Sheet < 2; ++Sheet)
		{
			const Ink::Laid& P = From.Of[Sheet];
			for (size_t T = 0; T + 2 < P.Corners.size(); T += 3)
			{
				Three Whole;
				for (size_t K = 0; K < 3; ++K)
				{
					const size_t I = P.Corners[T + K];
					Corner& C = Whole[K];
					C.At = P.At[I];
					C.Out = P.Out[I];
					C.Along = P.Along[I];
					C.Uv[0] = P.Uv[I * 2];
					C.Uv[1] = P.Uv[I * 2 + 1];
					C.Side = P.Side[I];
					for (size_t A = 0; A < 3; ++A) C.Colour[A] = P.Colour[I * 3 + A];
					C.Over = P.Over[I];
				}
				Give(Whole, 0, Middle, Fine[0], [Into, Sheet](int To, const Three& One)
				{
					Ink::Laid& L = Into[To].Of[Sheet];
					for (const Corner& C : One)
					{
						L.Corners.push_back(static_cast<uint32_t>(L.At.size()));
						L.At.push_back(C.At);
						L.Out.push_back(C.Out);
						L.Along.push_back(C.Along);
						L.Uv.push_back(static_cast<float>(C.Uv[0]));
						L.Uv.push_back(static_cast<float>(C.Uv[1]));
						L.Side.push_back(static_cast<float>(C.Side));
						for (size_t A = 0; A < 3; ++A) L.Colour.push_back(static_cast<uint8_t>(std::lround(std::clamp(C.Colour[A], 0.0, 255.0))));
						L.Over.push_back(static_cast<uint8_t>(std::lround(C.Over)));
					}
				}, [](int, const Corner&, const Corner&) {});
			}
		}
	}
}
