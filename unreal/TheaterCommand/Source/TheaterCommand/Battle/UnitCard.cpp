#include "Battle/UnitCard.h"

#include "Battle/AirHullKinds.h"
#include "Battle/AirHullOwn.h"
#include "Battle/AirScrew.h"
#include "Battle/LandGear.h"

#include <algorithm>
#include <cmath>

namespace UnitCard
{
	namespace
	{
		/** A mesh of the vehicle kit's laid behind what is there, moved by its body's pivot. False where it is not whole. */
		bool AddKit(Surface& Into, const LandKit::Mesh& M, const LandKit::V3& Pivot, const LandArmour::Points& Places)
		{
			const size_t Points = M.Points.size() / 3;
			if (Points == 0)
			{
				return true;
			}
			bool bWhole = M.Normals.size() == M.Points.size() && M.Colours.size() == Points * 4;
			for (const std::vector<float>& Pair : Places.Pair)
			{
				bWhole = bWhole && Pair.size() == Points * 2;
			}
			for (const uint32_t C : M.Triangles)
			{
				bWhole = bWhole && C < Points;
			}
			if (!bWhole)
			{
				return false;
			}
			const uint32_t First = static_cast<uint32_t>(Into.Points());
			const float Off[3] = { static_cast<float>(Pivot.X), static_cast<float>(Pivot.Y), static_cast<float>(Pivot.Z) };
			for (size_t K = 0; K < M.Points.size(); ++K)
			{
				Into.At.push_back(M.Points[K] + Off[K % 3]);
			}
			Into.Out.insert(Into.Out.end(), M.Normals.begin(), M.Normals.end());
			for (size_t P = 0; P < 4; ++P)
			{
				Into.Uv[P].insert(Into.Uv[P].end(), Places.Pair[P].begin(), Places.Pair[P].end());
			}
			for (size_t K = 0; K < Points; ++K)
			{
				// (the alpha is how far she is from burnt through: whole)
				Into.Colour.insert(Into.Colour.end(), { M.Colours[K * 4], M.Colours[K * 4 + 1], M.Colours[K * 4 + 2], 255 });
			}
			for (const uint32_t C : M.Triangles)
			{
				Into.Corners.push_back(First + C);
			}
			return true;
		}

		/** One painted piece of an aircraft's hull laid behind what is there. */
		void AddPiece(Surface& Into, const AirHullPack::Piece& P, bool bGlass, double Half)
		{
			const uint32_t First = static_cast<uint32_t>(Into.Points());
			const size_t Points = P.Points();
			Into.At.insert(Into.At.end(), P.At.begin(), P.At.end());
			Into.Uv[0].insert(Into.Uv[0].end(), P.Uv.begin(), P.Uv.end());
			for (size_t K = 0; K < Points; ++K)
			{
				for (size_t A = 0; A < 3; ++A)
				{
					Into.Out.push_back(static_cast<float>(P.Out[K * 4 + A]) / 32767.0f);
				}
				for (size_t A = 0; A < 3; ++A)
				{
					Into.Along.push_back(static_cast<float>(P.Along[K * 4 + A]) / 32767.0f);
				}
				Into.Mirrored.push_back(P.Along[K * 4 + 3] < 0 ? 1 : 0);
				Into.Colour.insert(Into.Colour.end(), { P.Colour[K * 4], P.Colour[K * 4 + 1], P.Colour[K * 4 + 2],
					bGlass ? P.Colour[K * 4 + 3] : AirHullOwn::Across(P.At[K * 3], P.At[K * 3 + 1], Half) });
			}
			for (const uint32_t C : P.Corners)
			{
				Into.Corners.push_back(First + C);
			}
		}

		/** Marks laid on her skin, lifted off it by the coats that lie under them. */
		void AddLaid(Surface& Into, const AirHullPack::Ink::Laid& L)
		{
			for (size_t K = 0; K < L.At.size(); ++K)
			{
				const AirHullPack::V3 At = L.At[K] + L.Out[K] * AirHullPack::LiftOf(0, L.Over[K]);
				Into.At.insert(Into.At.end(), { static_cast<float>(At.X), static_cast<float>(At.Y), static_cast<float>(At.Z) });
				Into.Out.insert(Into.Out.end(), { static_cast<float>(L.Out[K].X), static_cast<float>(L.Out[K].Y), static_cast<float>(L.Out[K].Z) });
				Into.Along.insert(Into.Along.end(), { static_cast<float>(L.Along[K].X), static_cast<float>(L.Along[K].Y), static_cast<float>(L.Along[K].Z) });
				Into.Mirrored.push_back(L.Side[K] < 0.0f ? 1 : 0);
				Into.Colour.insert(Into.Colour.end(), { L.Colour[K * 3], L.Colour[K * 3 + 1], L.Colour[K * 3 + 2], 255 });
			}
			Into.Uv[0] = L.Uv;
			Into.Corners = L.Corners;
		}
	}

	size_t Picture::Points() const
	{
		size_t Sum = 0;
		for (const Surface& S : Of)
		{
			Sum += S.Points();
		}
		return Sum;
	}

	size_t Picture::Triangles() const
	{
		size_t Sum = 0;
		for (const Surface& S : Of)
		{
			Sum += S.Corners.size() / 3;
		}
		return Sum;
	}

	bool Vehicle(const std::string& ModelText, const std::string& SkinBytes, const LandKit::Dress& Dress, uint32_t Seed, bool bGear, Picture& Out, std::string& Why)
	{
		Out = Picture();
		LandKit::Model Model;
		if (!Model.Load(ModelText, Dress, Why, &SkinBytes))
		{
			return false;
		}
		if (!Model.bSkin)
		{
			Why = "her skin is not for this mesh";
			return false;
		}
		Out.Kind = Model.Kind;
		Surface Ink;
		Ink.Of = Paint::Armour;
		LandArmour::Points Places;
		for (const LandKit::Body& Body : Model.Bodies)
		{
			// (a machine gun's cradle that is on her roof only while a man stands behind it)
			if (LandKit::ShownWhileManned(Model, Body))
			{
				continue;
			}
			// (a road wheel drawn from an earlier one's mesh: its places on the sheet are that one's, its place on her its own)
			const bool bShares = Body.Near.Points.empty() && Body.SameAs >= 0 && static_cast<size_t>(Body.SameAs) < Model.Bodies.size();
			const LandKit::Mesh& Near = bShares ? Model.Bodies[static_cast<size_t>(Body.SameAs)].Near : Body.Near;
			LandArmour::PointsOf(Model, Body, Near, Places);
			if (!AddKit(Ink, Near, Body.Pivot, Places))
			{
				Why = "its body \"" + Body.Name + "\" is not whole";
				return false;
			}
		}
		if (bGear)
		{
			std::vector<LandGear::Load> Loads;
			LandGear::Rack(Model).Pack(Seed, Dress.Nation, Loads);
			for (const LandGear::Load& Load : Loads)
			{
				if (Load.Body < 0 || static_cast<size_t>(Load.Body) >= Model.Bodies.size())
				{
					continue;
				}
				const LandKit::Body& Body = Model.Bodies[static_cast<size_t>(Load.Body)];
				LandArmour::PointsOf(Body, Load.Mesh, Load.Stuff, Places);
				if (!AddKit(Ink, Load.Mesh, Body.Pivot, Places))
				{
					Why = "what is strapped on her is not whole";
					return false;
				}
			}
		}
		if (Ink.Corners.empty())
		{
			Why = "nothing to draw in it";
			return false;
		}
		Out.Of.push_back(std::move(Ink));
		return true;
	}

	bool Plain(std::vector<float>&& At, std::vector<float>&& Facings, std::vector<uint8_t>&& Colours, const std::vector<bool>& Metal, std::vector<uint32_t>&& Corners, Picture& Out, std::string& Why)
	{
		Out = Picture();
		const size_t Points = At.size() / 3;
		const bool bCorners = std::all_of(Corners.begin(), Corners.end(), [Points](uint32_t C) { return C < Points; });
		if (Points == 0 || Corners.empty() || Facings.size() != At.size() || Colours.size() != Points * 4 || Metal.size() != Points || !bCorners)
		{
			Why = "her flat shape is not whole";
			return false;
		}
		Out.Kind = "tank";
		Surface Ink;
		Ink.Of = Paint::Armour;
		for (size_t K = 0; K < Points; ++K)
		{
			// (the sheet's own corner is the clean plain one that things strapped on a vehicle use too: LandArmour::PointsOf)
			Ink.Uv[0].insert(Ink.Uv[0].end(), { -1.0f, -1.0f });
			Ink.Uv[1].insert(Ink.Uv[1].end(), { At[K * 3], At[K * 3 + 1] });
			Ink.Uv[2].insert(Ink.Uv[2].end(), { At[K * 3 + 2], static_cast<float>(Metal[K] ? LandArmour::Coat : LandArmour::Plain) });
			Ink.Uv[3].insert(Ink.Uv[3].end(), { 0.0f, At[K * 3 + 2] });
			Colours[K * 4 + 3] = 255;
		}
		Ink.At = std::move(At);
		Ink.Out = std::move(Facings);
		Ink.Colour = std::move(Colours);
		Ink.Corners = std::move(Corners);
		Out.Of.push_back(std::move(Ink));
		return true;
	}

	bool Aircraft(const AirHullPack::Hull& Hull, const AirHullPack::Skin& Skin, std::vector<AirHullPack::Painted> Marks, Surface&& Blades, size_t Most, double Half, Picture& Out, std::string& Why)
	{
		Out = Picture();
		int Level = 0;
		for (; Level + 1 < AirHullPack::Levels; ++Level)
		{
			size_t Points = 0;
			for (const AirHullPack::Group& G : Hull.Groups)
			{
				for (const AirHullPack::Piece& P : G.Of[Level])
				{
					Points += P.Points();
				}
			}
			if (Points <= Most)
			{
				break;
			}
		}
		constexpr Paint PaintOf[AirHullPack::Kinds] = { Paint::SheetA, Paint::SheetB, Paint::Glass };
		for (int Kind = 0; Kind < AirHullPack::Kinds; ++Kind)
		{
			Surface S;
			S.Of = PaintOf[Kind];
			for (const AirHullPack::Group& G : Hull.Groups)
			{
				AddPiece(S, G.Of[Level][Kind], Kind == AirHullPack::Glass, Half);
			}
			if (!S.Corners.empty())
			{
				Out.Of.push_back(std::move(S));
			}
		}
		if (Out.Of.empty())
		{
			Why = "nothing to draw in her pack";
			return false;
		}
		if (!Marks.empty() && Skin.Has())
		{
			AirHullPack::WaysOf(Marks);
			const std::vector<uint8_t> Under = AirHullPack::CoatsUnder(Marks);
			AirHullPack::Ink Ink;
			AirHullPack::Layer Layer(Hull, Skin, Ink);
			for (size_t T = 0; T < Under.size(); ++T)
			{
				Layer.LayMark(Marks[T * 3], Marks[T * 3 + 1], Marks[T * 3 + 2], Under[T]);
			}
			for (int Kind = 0; Kind < AirHullPack::Glass; ++Kind)
			{
				Surface S;
				S.Of = Kind == 0 ? Paint::MarksA : Paint::MarksB;
				AddLaid(S, Ink.Of[Kind]);
				if (!S.Corners.empty())
				{
					Out.Of.push_back(std::move(S));
				}
			}
		}
		if (!Blades.Corners.empty())
		{
			Blades.Of = Paint::Plain;
			Out.Of.push_back(std::move(Blades));
		}
		return true;
	}

	Screws ScrewsOf(const std::string& FileText, const std::vector<float>& At, const std::vector<uint32_t>& Corners)
	{
		Screws Out;
		const std::vector<int> Paints = AirScrew::NearPaints(FileText);
		const AirScrew::PaintsAre Are = AirScrew::PaintKinds(FileText);
		const size_t Points = At.size() / 3;
		if (Paints.empty() || Paints.size() > Points)
		{
			return Out;
		}
		Out.FilePoints = Paints.size();
		const size_t Triangles = Corners.size() / 3;
		Out.Blade.assign(Triangles, false);
		Out.Blur.assign(Triangles, false);
		std::vector<AirScrew::Vec3> Places(Points);
		std::vector<bool> Blade(Points, false);
		for (size_t K = 0; K < Points; ++K)
		{
			Places[K] = { At[K * 3], At[K * 3 + 1], At[K * 3 + 2] };
			Blade[K] = K < Paints.size() && Are.IsBlade(Paints[K]);
		}
		std::vector<int> Numbers(Corners.begin(), Corners.end());
		const auto All = [&Corners, &Paints](size_t T, const auto& Is)
		{
			for (size_t C = 0; C < 3; ++C)
			{
				const size_t K = Corners[T * 3 + C];
				if (K >= Paints.size() || !Is(Paints[K]))
				{
					return false;
				}
			}
			return true;
		};
		for (size_t T = 0; T < Triangles; ++T)
		{
			Out.Blade[T] = All(T, [&Are](int Paint) { return Are.IsBlade(Paint); });
			Out.Blur[T] = All(T, [&Are](int Paint) { return Are.IsBlur(Paint); });
		}
		// (the makers' marks on the blades, which stand by the hubs the blades themselves give)
		const std::vector<bool> Marked = AirScrew::BladeDecals(Places, Paints, Are, Numbers, AirScrew::Find(Places, Blade, Numbers).Screws);
		for (size_t T = 0; T < Marked.size() && T < Triangles; ++T)
		{
			Out.Blade[T] = Out.Blade[T] || Marked[T];
		}
		return Out;
	}

	bool TakeFlat(const std::string& FileText, const Flat& Shape, size_t PackPoints, std::vector<AirHullPack::Painted>& Marks, Surface& Blades, std::string& Why)
	{
		Marks.clear();
		Blades = Surface();
		const size_t Points = Shape.At.size() / 3;
		if (Points == 0 || Shape.Out.size() != Shape.At.size() || Shape.Colour.size() != Points * 4 || std::any_of(Shape.Corners.begin(), Shape.Corners.end(), [Points](uint32_t C) { return C >= Points; }))
		{
			Why = "its flat shape is not whole";
			return false;
		}
		const Screws Screw = ScrewsOf(FileText, Shape.At, Shape.Corners);
		if (Screw.FilePoints == 0 || Screw.FilePoints != PackPoints)
		{
			Why = "its pack was made from a model file of " + std::to_string(PackPoints) + " points and today's has " + std::to_string(Screw.FilePoints) + " (make the pack again)";
			return false;
		}
		const auto At = [&Shape](uint32_t K) { return AirHullPack::V3{ Shape.At[K * 3], Shape.At[K * 3 + 1], Shape.At[K * 3 + 2] }; };
		std::vector<uint32_t> Now(Points, UINT32_MAX);
		for (size_t T = 0; T + 2 < Shape.Corners.size(); T += 3)
		{
			const uint32_t* C = &Shape.Corners[T];
			if (Screw.Blade[T / 3])
			{
				for (size_t K = 0; K < 3; ++K)
				{
					uint32_t& New = Now[C[K]];
					if (New == UINT32_MAX)
					{
						New = static_cast<uint32_t>(Blades.Points());
						Blades.At.insert(Blades.At.end(), &Shape.At[C[K] * 3], &Shape.At[C[K] * 3] + 3);
						Blades.Out.insert(Blades.Out.end(), &Shape.Out[C[K] * 3], &Shape.Out[C[K] * 3] + 3);
						Blades.Colour.insert(Blades.Colour.end(), &Shape.Colour[C[K] * 4], &Shape.Colour[C[K] * 4] + 4);
					}
					Blades.Corners.push_back(New);
				}
			}
			else if (C[0] >= PackPoints && C[1] >= PackPoints && C[2] >= PackPoints)
			{
				// (a mark's slabs are told their undersides and rims by the way each triangle faces: AirBattleHull.inl's HullPaintOf)
				const AirHullPack::V3 Facing = (At(C[1]) - At(C[0])).Cross(At(C[2]) - At(C[0]));
				if (Facing.Size() < 1e-12)
				{
					continue;
				}
				for (size_t K = 0; K < 3; ++K)
				{
					AirHullPack::Painted P;
					P.At = At(C[K]);
					P.Out = Facing.Unit({});
					std::copy(&Shape.Colour[C[K] * 4], &Shape.Colour[C[K] * 4] + 3, P.Rgb);
					Marks.push_back(P);
				}
			}
		}
		return true;
	}

	bool PlainInInk(const std::string& Kind)
	{
		for (const char* Each : { "25pdr", "KV1", "KV1Cast", "T34-85", "MediumTank" })
		{
			if (Kind == Each)
			{
				return true;
			}
		}
		return false;
	}

	std::vector<float> Farthest(const std::vector<float>& At)
	{
		// (as evenly about as a sunflower's seeds: from any side, no point is left out by more than a two hundredth of the whole)
		constexpr int Ways = 400;
		std::vector<size_t> Kept;
		for (int W = 0; W < Ways && !At.empty(); ++W)
		{
			const double Up = 1.0 - 2.0 * (W + 0.5) / Ways, Flat2 = std::sqrt(std::max(0.0, 1.0 - Up * Up)), Turn = W * 2.39996322972865332;
			const float X = static_cast<float>(Flat2 * std::cos(Turn)), Y = static_cast<float>(Flat2 * std::sin(Turn)), Z = static_cast<float>(Up);
			size_t Best = 0;
			float Most = -1e30f;
			for (size_t K = 0; K + 2 < At.size(); K += 3)
			{
				const float Out = At[K] * X + At[K + 1] * Y + At[K + 2] * Z;
				if (Out > Most)
				{
					Most = Out;
					Best = K;
				}
			}
			Kept.push_back(Best);
		}
		std::sort(Kept.begin(), Kept.end());
		Kept.erase(std::unique(Kept.begin(), Kept.end()), Kept.end());
		std::vector<float> Out;
		for (const size_t K : Kept)
		{
			Out.insert(Out.end(), At.begin() + static_cast<std::ptrdiff_t>(K), At.begin() + static_cast<std::ptrdiff_t>(K) + 3);
		}
		return Out;
	}

	Frame FrameOf(const Picture& P, bool bAircraft)
	{
		Frame Out;
		std::vector<float> At;
		At.reserve(P.Points() * 3);
		for (const Surface& Each : P.Of) { At.insert(At.end(), Each.At.begin(), Each.At.end()); }
		const size_t Points = At.size() / 3;
		if (Points == 0)
		{
			return Out;
		}
		double Slant = 0.0;
		for (size_t Axis = 0; Axis < 3; ++Axis)
		{
			std::vector<float> Along(Points);
			for (size_t K = 0; K < Points; ++K) { Along[K] = At[K * 3 + Axis]; }
			std::sort(Along.begin(), Along.end());
			const double Low = Along.front(), High = Axis == 2 && !bAircraft ? Along[Points - 1 - Points / 200] : Along.back();
			Out.Middle[Axis] = 0.5 * (Low + High);
			Slant += 0.25 * (High - Low) * (High - Low);
			Out.Half[Axis] = std::max(std::fabs(Along[Points / 100] - Out.Middle[Axis]), std::fabs(Along[Points - 1 - Points / 100] - Out.Middle[Axis]));
		}
		Out.Radius = std::sqrt(Slant);
		Out.Outermost = Farthest(At);
		for (size_t K = 0; K < Out.Outermost.size(); ++K) { Out.Outermost[K] -= static_cast<float>(Out.Middle[K % 3]); }
		return Out;
	}
}
