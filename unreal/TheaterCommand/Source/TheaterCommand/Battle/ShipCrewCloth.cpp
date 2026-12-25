#include "Battle/ShipCrewCloth.h"

#include <algorithm>
#include <set>
#include <tuple>

namespace ShipCrew
{
	namespace
	{
		uint32_t Stir(uint32_t X)
		{
			X ^= X >> 16;
			X *= 0x7FEB352Du;
			X ^= X >> 15;
			X *= 0x846CA68Bu;
			return X ^ (X >> 16);
		}
		/** One of a man's own numbers, 0 to 1 (Battle/ShipCrewFleet's, by numbers it does not use). */
		float Own(uint32_t Seed, uint32_t Which) { return static_cast<float>(Stir(Seed + Which * 0x9E3779B9u) >> 8) / 16777216.f; }
		/** About the middle more often than at the ends, -1 to 1. */
		float About(uint32_t Seed, uint32_t Which) { return Own(Seed, Which) + Own(Seed, Which + 100u) - 1.f; }
		constexpr int HelmetOfFile = 5; // (the army paints' helmet)
	}

	bool Clothed::Make(const LandMen::Soldier& S, const std::string& Text, std::string& OutError)
	{
		Count = static_cast<int>(S.Bones.size());
		if (Count <= 0 || Count > LandClothPack::MostBones)
		{
			OutError = "the sailor has more bones than a line of the picture holds";
			return false;
		}
		if (!LandMen::ReadSailorCloth(Text, S.Bones.size(), File, OutError)) return false;
		for (size_t K = 0; K < File.Kits.size(); ++K)
		{
			uint32_t* Piece = File.Kits[K] == "cap" ? &Cap : File.Kits[K] == "helmet" ? &Helmet : File.Kits[K] == "vest" ? &Vest : nullptr;
			if (Piece) *Piece = 1u << K;
		}
		if (!Cap || !Helmet || !Vest)
		{
			OutError = "the dressed sailor lacks a cap, a helmet or a life jacket";
			return false;
		}
		const int Poses = AllPoses();
		Bank.resize(static_cast<size_t>(Poses) * static_cast<size_t>(Count));
		Holding.resize(static_cast<size_t>(Poses));
		LandMen::Xform One[LandMen::MaxBones];
		for (int P = 0; P < Poses; ++P)
		{
			Holding[static_cast<size_t>(P)] = BonesOf(S, P, One) ? 1 : 0;
			std::copy(One, One + Count, Bank.begin() + static_cast<std::ptrdiff_t>(P) * Count);
		}
		return true;
	}

	uint32_t Clothed::PaintOf(const LookRow& Look, int Paint) const
	{
		if (Paint == HelmetOfFile && Look.Helmet != 0) return Look.Helmet;
		if (Paint >= 0 && Paint < 64 && Look.Colours.bSet[Paint]) return Look.Colours.Paint[Paint];
		const auto Known = File.Paints.find(Paint);
		return Known != File.Paints.end() ? Known->second : 0x808080u;
	}

	uint32_t Clothed::KitOf(const LookRow& Look) const
	{
		const SeaSailors::Dress& D = Look.Colours;
		const bool bJacket = !D.bSet[SeaSailors::Kapok] || !D.bSet[SeaSailors::Shirt] || D.Paint[SeaSailors::Kapok] != D.Paint[SeaSailors::Shirt];
		return (Look.Helmet != 0 ? Helmet : Cap) | (bJacket ? Vest : 0u);
	}

	void Clothed::Pose(const Stance& Man, LandMen::Xform* Out) const
	{
		const LandMen::Xform* A = Bank.data() + static_cast<size_t>(Man.A) * static_cast<size_t>(Count);
		const LandMen::Xform* B = Bank.data() + static_cast<size_t>(Man.B) * static_cast<size_t>(Count);
		for (int K = 0; K < Count; ++K)
		{
			// (point for point between the two, as the plain body's poses are mixed on the card: what he holds is drawn by those)
			for (int R = 0; R < 9; ++R) Out[K].R[R] = A[K].R[R] + (B[K].R[R] - A[K].R[R]) * Man.Share;
			for (int R = 0; R < 3; ++R) Out[K].T[R] = A[K].T[R] + (B[K].T[R] - A[K].T[R]) * Man.Share;
		}
	}

	void Clothed::Forget()
	{
		auto Let = [](LandMen::ClothLevel& L)
		{
			std::vector<float>().swap(L.At);
			std::vector<float>().swap(L.Facing);
			std::vector<float>().swap(L.Uv);
			std::vector<float>().swap(L.W2);
			std::vector<uint8_t>().swap(L.Part);
			std::vector<uint8_t>().swap(L.Part2);
			std::vector<uint8_t>().swap(L.Kit);
			std::vector<uint32_t>().swap(L.Triangles);
		};
		for (int L = 0; L < Levels; ++L)
		{
			Let(File.Body[L]);
			for (LandMen::ClothLevel& Head : File.Heads[L]) Let(Head);
		}
	}

	void Wardrobe::Choose(Picture& Shown, const std::vector<const Clothed*>& Navies, const May& Can, std::vector<InCloth>& Out, std::vector<Want>& OutWanted) const
	{
		Out.clear();
		OutWanted.clear();
		for (Picture::Row& Row : Shown.Rows)
		{
			const Clothed* Navy = Row.Of < static_cast<int>(Navies.size()) ? Navies[static_cast<size_t>(Row.Of)] : nullptr;
			for (Drawn& Man : Row.Men)
			{
				Man.bInCloth = false;
				if (!Navy || Row.How != Size::Near) continue;
				InCloth One;
				One.Man = &Man;
				One.Of = Row.Of;
				One.Look = Row.Look;
				Out.push_back(One);
			}
		}
		std::sort(Out.begin(), Out.end(), [](const InCloth& A, const InCloth& B)
		{
			return A.Man->Points != B.Man->Points ? A.Man->Points > B.Man->Points : A.Man->Seed < B.Man->Seed;
		});
		int Has[Clothed::Levels] = {};
		std::set<uint32_t> Here;
		std::set<std::tuple<int, int, int, int>> Asked;
		size_t Stay = 0;
		for (InCloth One : Out)
		{
			const auto Was = Known.find(One.Man->Seed);
			const Clothed& Navy = *Navies[static_cast<size_t>(One.Of)];
			auto FaceAt = [&Navy, &One](int Level) { return Navy.Faces(Level) > 0 ? static_cast<int>(Stir(One.Man->Seed ^ 0xFACEu) % static_cast<uint32_t>(Navy.Faces(Level))) : 0; };
			int Level = LandClothPack::LevelOf(One.Man->Points, Was != Known.end() ? Was->second.Level : -1);
			while (Level < Clothed::Levels && Has[Level] >= Most[Level]) ++Level;
			if (Level >= Clothed::Levels || !Here.insert(One.Man->Seed).second) continue;
			int Given = -1;
			for (const int Try : { Level, Level + 1, Level + 2, Level - 1, Level - 2 })
			{
				if (Try < 0 || Try >= Clothed::Levels) continue;
				if (Can(One.Of, One.Look, Try, FaceAt(Try)))
				{
					Given = Try;
					break;
				}
				if (Try == Level && Asked.insert({ One.Of, One.Look, Level, FaceAt(Level) }).second) OutWanted.push_back({ One.Of, One.Look, Level, FaceAt(Level) });
			}
			if (Given < 0) continue;
			++Has[Level];
			One.Level = Given;
			One.Face = FaceAt(Given);
			One.bHolds = Navy.Holds(One.Man->Now);
			One.Man->bInCloth = true;
			Out[Stay++] = One;
		}
		Out.resize(Stay);
	}

	void Wardrobe::Dress(const std::vector<const Clothed*>& Navies, const std::vector<Kind>& Kinds, std::vector<InCloth>& Men)
	{
		constexpr size_t LineFloats = static_cast<size_t>(LandClothPack::Wide) * 4;
		if (Texels.empty())
		{
			Texels.assign(LineFloats * Lines, 0.f);
			New.assign(Lines, 0);
			Clear();
		}
		++Frame;
		// (the lines of men who are no longer here first, for those who have just come)
		std::set<uint32_t> Here;
		for (const InCloth& One : Men) Here.insert(One.Man->Seed);
		for (auto It = Known.begin(); It != Known.end();)
		{
			if (Here.count(It->first) != 0)
			{
				++It;
				continue;
			}
			Free.push_back(It->second.Line);
			It = Known.erase(It);
		}
		size_t Stay = 0;
		for (InCloth One : Men)
		{
			Drawn& Man = *One.Man;
			auto Found = Known.find(Man.Seed);
			if (Found == Known.end())
			{
				if (Free.empty())
				{
					Man.bInCloth = false;
					continue;
				}
				Kept Fresh;
				Fresh.Line = Free.back();
				Free.pop_back();
				Found = Known.emplace(Man.Seed, Fresh).first;
			}
			Kept& K = Found->second;
			K.Level = One.Level;
			One.Line = K.Line;
			const Clothed& Navy = *Navies[static_cast<size_t>(One.Of)];
			const LookRow& Look = Kinds[static_cast<size_t>(One.Of)].Looks[static_cast<size_t>(One.Look)];
			LandMen::Xform Bones[LandMen::MaxBones];
			Navy.Pose(Man.Now, Bones);
			float* Line = Texels.data() + LineFloats * static_cast<size_t>(K.Line);
			// (posed afresh every frame: he goes to this frame's pose at once, and the one of the frame before is kept for the
			// anti-aliasing)
			LandClothPack::Step(K.Gone, Bones, Navy.Bones(), Frame, 1, Line);
			New[static_cast<size_t>(K.Line)] = 1;
			// (each his own: washed out or nearly new, oiled at his work, his cloth from one bale or another, his face paler or
			// browner. A sailor's clothes are clean beside a soldier's.)
			const uint32_t Who = Man.Seed;
			const bool bWorks = Look.For == Job::Gunner || Look.For == Job::Fire || Look.For == Job::Deck;
			const float Bleach = std::clamp(0.42f + 0.40f * About(Who, 41), 0.04f, 0.9f);
			const float Dirt = std::clamp((bWorks ? 0.22f : 0.12f) + 0.16f * About(Who, 42), 0.03f, 0.40f);
			const float Light = 1.f + 0.13f * About(Who, 43), Warm = 0.035f * About(Who, 44);
			const float Cloth[3] = { Light * (1.f + Warm), Light, Light * (1.f - Warm) };
			const float Pale = 0.96f + 0.13f * About(Who, 45), Ruddy = 0.030f * About(Who, 46);
			const float Skin[3] = { Pale * (1.f + Ruddy), Pale, Pale * (1.f - Ruddy) };
			const float Tell[LandClothPack::Numbers] = { static_cast<float>(K.Line * 2 + K.Gone.Half), K.Gone.W, K.Gone.Before, static_cast<float>(Navy.KitOf(Look)),
				Bleach, Dirt, LandClothPack::PackTone(Cloth), LandClothPack::PackTone(Skin) };
			std::copy(Tell, Tell + LandClothPack::Numbers, One.Numbers);
			Men[Stay++] = One;
		}
		Men.resize(Stay);
	}

	void Wardrobe::Clear()
	{
		Known.clear();
		Free.clear();
		for (int L = Lines - 1; L >= 0; --L) Free.push_back(L);
	}
}
