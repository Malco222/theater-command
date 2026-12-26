// The cloud's own picture of the war under the sea (Tools/sea_under): the water of Battle/SeaUnderInk.inl (the shader's text,
// compiled as C++), told by Battle/SeaUnderFilm as the game tells it, over the game's own ship models; the battle's film at the
// end. No Unreal and no graphics chip. What it leaves out: the engine's own sharpening and the lens's flare.
//   look shot=stalk|fire|run|hit|charges out=PICTURE.ppm [wide=1280 high=720 super=2 t=SECONDS] [any number of a shot by its name]
#include "Battle/LandJson.h"
#include "Battle/SeaUnderFilm.h"
#include "Battle/ShipFineCore.h"
#include "Battle/ShipGritCore.h"
#include "Battle/ShipPlateCore.h"
#include "../fleet_sea/chip.h"
#include "../fleet_sea/scar_ink.h"

#include <zlib.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <string>
#include <thread>
#include <vector>

namespace Chip
{
	inline float atan(float x) { return std::atan(x); }
#include "Battle/SeaUnderInk.inl"
}
using Chip::float2;
using Chip::float3;
using Chip::float4;
using SeaUnderFilm::P3;

namespace
{
	constexpr double Pi = 3.14159265358979323846, Deg = Pi / 180.0;
	std::map<std::string, std::string> Given;
	double Of(const std::string& Name, double Else) { const auto It = Given.find(Name); return It == Given.end() ? Else : std::atof(It->second.c_str()); }
	std::string Word(const std::string& Name, const std::string& Else) { const auto It = Given.find(Name); return It == Given.end() ? Else : It->second; }
	float F(double V) { return static_cast<float>(V); }

	template <typename Fn>
	void Spread(int Count, const Fn& Do)
	{
		std::atomic<int> Next{ 0 };
		std::vector<std::thread> Hands;
		for (unsigned I = 0; I < std::max(1u, std::thread::hardware_concurrency()); ++I)
		{
			Hands.emplace_back([&]() { for (int K = Next++; K < Count; K = Next++) { Do(K); } });
		}
		for (std::thread& H : Hands) { H.join(); }
	}

	// ---- The battle's film (Tools/fleet_sea/look.cpp's: the engine's film curve and the sea battle's grade).
	double Curve(double C)
	{
		constexpr double Slope = 0.88, Toe = 0.55, Shoulder = 0.26, WhiteClip = 0.04;
		const double L = std::log10(std::max(C, 1e-9));
		constexpr double ToeScale = 1.0 - Toe, ShoulderScale = 1.0 + WhiteClip - Shoulder, Mid = 0.18;
		static const double Bt = Mid / ToeScale - 1.0;
		static const double ToeAt = std::log10(Mid) - 0.5 * std::log((1.0 + Bt) / (1.0 - Bt)) * (ToeScale / Slope);
		static const double StraightAt = (1.0 - Toe) / Slope - ToeAt, ShoulderAt = Shoulder / Slope - StraightAt;
		const double Straight = Slope * (L + StraightAt);
		const double T = L < ToeAt ? 2.0 * ToeScale / (1.0 + std::exp((-2.0 * Slope / ToeScale) * (L - ToeAt))) : Straight;
		const double S = L > ShoulderAt ? 1.0 + WhiteClip - 2.0 * ShoulderScale / (1.0 + std::exp((2.0 * Slope / ShoulderScale) * (L - ShoulderAt))) : Straight;
		double K = std::clamp((L - ToeAt) / (ShoulderAt - ToeAt), 0.0, 1.0);
		K = ShoulderAt < ToeAt ? 1.0 - K : K;
		K = (3.0 - 2.0 * K) * K * K;
		return T + (S - T) * K;
	}
	void Film(const float3& Light, uint8_t* Out)
	{
		static const double To[3][3] = { { 0.6131324224, 0.3395380158, 0.0474166960 }, { 0.0701243808, 0.9163940113, 0.0134515240 }, { 0.0205876575, 0.1095745716, 0.8697854040 } };
		static const double Back[3][3] = { { 1.70505, -0.62179, -0.08326 }, { -0.13026, 1.14080, -0.01055 }, { -0.02400, -0.12897, 1.15297 } };
		static const double Luma[3] = { 0.2722287168, 0.6740817658, 0.0536895174 };
		const double Hard = Of("hard", 1.22), Colour = Of("colour", 0.86);
		double C[3];
		for (int I = 0; I < 3; ++I) { C[I] = std::max(0.0, To[I][0] * Light.x + To[I][1] * Light.y + To[I][2] * Light.z); }
		const double Y = C[0] * Luma[0] + C[1] * Luma[1] + C[2] * Luma[2];
		double G[3];
		for (int I = 0; I < 3; ++I) { G[I] = Curve(std::pow(std::max(Y + (C[I] - Y) * Colour, 0.0) / 0.18, Hard) * 0.18); }
		const double Y1 = G[0] * Luma[0] + G[1] * Luma[1] + G[2] * Luma[2];
		for (double& V : G) { V = Y1 + (V - Y1) * 0.93; }
		for (int I = 0; I < 3; ++I)
		{
			const double V = std::clamp(Back[I][0] * G[0] + Back[I][1] * G[1] + Back[I][2] * G[2], 0.0, 1.0);
			Out[I] = static_cast<uint8_t>(255.0 * (V <= 0.0031308 ? 12.92 * V : 1.055 * std::pow(V, 1.0 / 2.4) - 0.055) + 0.5);
		}
	}

	// ---- The models.
	struct Point { float3 At, Facing, Paint; int Kind = 0; int Piece = 0; };
	struct Model
	{
		std::vector<Point> Points;
		std::vector<uint32_t> Index;
		double Long = 67.0, Beam = 6.2, Draught = 4.7;
		std::string Name;
		bool bPlates = false;
		std::map<std::string, P3> Sockets;
	};
	std::vector<uint8_t> Bytes(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		return std::vector<uint8_t>((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
	}
	std::string Root;
	Model ReadShip(const std::string& Name, const std::string& Form)
	{
		Model Out;
		Out.Name = Name;
		const std::string Stem = Root + "/Content/Models/Ships/Fine/" + Name;
		const std::vector<uint8_t> Packed = Bytes(Stem + "." + Form + ".shp"), Told = Bytes(Stem + ".json");
		uint32_t Whole = 0;
		const size_t Head = Packed.empty() ? 0 : ShipFineCore::PackedHead(Packed.data(), Packed.size(), Whole);
		std::vector<uint8_t> Raw(Whole);
		uLongf Got = Whole;
		ShipFineCore::Mesh Mesh;
		if (Head == 0 || uncompress(Raw.data(), &Got, Packed.data() + Head, Packed.size() - Head) != Z_OK || !ShipFineCore::Read(Raw.data(), Raw.size(), Mesh)) { std::fprintf(stderr, "no model %s\n", Stem.c_str()); std::exit(2); }
		ShipFineCore::EvenShade(Mesh);
		LandJson::Json Json;
		std::string Error;
		if (!LandJson::Parse(std::string(Told.begin(), Told.end()), Json, Error)) { std::fprintf(stderr, "%s: %s\n", Stem.c_str(), Error.c_str()); std::exit(2); }
		ShipFineCore::Paints Paints;
		std::vector<std::string> Names;
		for (const LandJson::Json& C : Json["colours"].Items)
		{
			const long V = std::strtol(C.Str().c_str(), nullptr, 16);
			auto Lin = [](long B) { const double S = static_cast<double>(B) / 255.0; return static_cast<float>(S <= 0.04045 ? S / 12.92 : std::pow((S + 0.055) / 1.055, 2.4)); };
			ShipPaintCore::Linear L;
			L.R = Lin((V >> 16) & 255); L.G = Lin((V >> 8) & 255); L.B = Lin(V & 255);
			Paints.Colours.push_back(L);
		}
		for (const LandJson::Json& N : Json["paint_names"].Items) { Names.push_back(N.Str()); }
		Paints.Names(Names);
		std::vector<ShipFineCore::Coat> Coats;
		ShipPaintCore::Options As;
		As.bShade = true;
		ShipFineCore::PaintAll(Mesh, Paints, As, Coats);
		for (uint32_t I = 0; I < Mesh.Points; ++I)
		{
			Point P;
			P.At = float3(-Mesh.At[3 * I], -Mesh.At[3 * I + 1], Mesh.At[3 * I + 2]);
			P.Facing = float3(-static_cast<float>(Mesh.Facing[3 * I]) / 127.0f, -static_cast<float>(Mesh.Facing[3 * I + 1]) / 127.0f, static_cast<float>(Mesh.Facing[3 * I + 2]) / 127.0f);
			P.Paint = float3(Coats[I].Colour.R, Coats[I].Colour.G, Coats[I].Colour.B);
			P.Kind = Mesh.Paint[I] < Names.size() ? static_cast<int>(ShipGritCore::KindOf(Names[Mesh.Paint[I]])) : 0;
			Out.Points.push_back(P);
		}
		for (size_t G = 1; G < Mesh.Groups.size(); ++G)
		{
			for (uint32_t I = 0; I < Mesh.Groups[G].Indices; ++I) { Out.Points[Mesh.Index[Mesh.Groups[G].FirstIndex + I]].Piece = static_cast<int>(G + 1) / 2; }
		}
		// (nobody stands on a deck that is under water)
		for (size_t K = 0; K + 2 < Mesh.Index.size(); K += 3)
		{
			const std::string& Of1 = Names[Mesh.Paint[Mesh.Index[K]]];
			if (Name.rfind("Submarine", 0) == 0 && (Of1 == "suit" || Of1 == "shirt" || Of1 == "vest" || Of1 == "helmet" || Of1 == "skin")) { continue; }
			// (deep down her periscope is housed)
			const float* At1 = &Mesh.At[3 * Mesh.Index[K]];
			if (Name.rfind("Submarine", 0) == 0 && Of("deep", 0.0) > 15.0 && At1[2] > 6.6f && std::fabs(At1[0] - 0.2f) < 0.5f && std::fabs(At1[1]) < 0.5f) { continue; }
			Out.Index.insert(Out.Index.end(), { Mesh.Index[K], Mesh.Index[K + 1], Mesh.Index[K + 2] });
		}
		Out.Long = Json["length"].Num();
		Out.Beam = Json["beam"].Num();
		Out.Draught = Json["draught"].Num();
		Out.bPlates = true;
		for (const LandJson::Json& S : Json["sockets"].Items) { Out.Sockets[S["name"].Str()] = P3(S["at"].At(0).Num(), S["at"].At(1).Num(), S["at"].At(2).Num()); }
		return Out;
	}
	Model OfCorners(const std::vector<SeaUnderFilm::Corner>& Corners)
	{
		Model Out;
		for (const SeaUnderFilm::Corner& C : Corners)
		{
			Point P;
			P.At = float3(F(C.At.X), F(C.At.Y), F(C.At.Z));
			P.Facing = float3(F(C.Facing.X), F(C.Facing.Y), F(C.Facing.Z));
			P.Paint = float3(C.R, C.G, C.B);
			Out.Index.push_back(static_cast<uint32_t>(Out.Points.size()));
			Out.Points.push_back(P);
		}
		return Out;
	}

	/** A thing where it lies: its middle (a ship's at her waterline), heading, nose up and over to the right (degrees). */
	struct Laid
	{
		const Model* What = nullptr;
		P3 At;
		double Heading = 0.0, Pitch = 0.0, Roll = 0.0;
		float Gloss = 0.5f;
		double Size = 1.0;
		std::array<P3, 3> Ways() const
		{
			const double H = Heading * Deg, P = Pitch * Deg, R = Roll * Deg;
			const P3 Fore(std::sin(H) * std::cos(P), std::cos(H) * std::cos(P), std::sin(P)), Right0(std::cos(H), -std::sin(H), 0.0);
			const P3 Up0(Right0.Y * Fore.Z - Right0.Z * Fore.Y, Right0.Z * Fore.X - Right0.X * Fore.Z, Right0.X * Fore.Y - Right0.Y * Fore.X);
			auto Mix = [](const P3& A, double Ka, const P3& B, double Kb) { return P3(A.X * Ka + B.X * Kb, A.Y * Ka + B.Y * Kb, A.Z * Ka + B.Z * Kb); };
			return { Fore, Mix(Right0, std::cos(R), Up0, -std::sin(R)), Mix(Up0, std::cos(R), Right0, std::sin(R)) };
		}
		P3 Place(const P3& Own) const
		{
			const auto W = Ways();
			return P3(At.X + W[0].X * Own.X + W[1].X * Own.Y + W[2].X * Own.Z, At.Y + W[0].Y * Own.X + W[1].Y * Own.Y + W[2].Y * Own.Z, At.Z + W[0].Z * Own.X + W[1].Z * Own.Y + W[2].Z * Own.Z);
		}
	};

	struct Scene
	{
		std::vector<Laid> Things;
		std::vector<SeaUnderFilm::Hull> Hulls;
		std::vector<SeaUnderFilm::Blow> Blows;
		std::vector<SeaUnderFilm::Cloud> Clouds;
		SeaUnderFilm::Water Day;
		P3 Eye, Look;
		double Lens = 55.0, T = 0.0;
	};

	struct Seat { float Far = 1e9f; float3 Paint, Facing; float Gloss = 0.0f; };

	void Draw(const Scene& S, int Wide, int High, int Super, const std::string& Path)
	{
		const int W = Wide * Super, H = High * Super;
		const P3 Out0(S.Look.X - S.Eye.X, S.Look.Y - S.Eye.Y, S.Look.Z - S.Eye.Z);
		const double L = std::sqrt(Out0.X * Out0.X + Out0.Y * Out0.Y + Out0.Z * Out0.Z);
		const P3 Fore(Out0.X / L, Out0.Y / L, Out0.Z / L);
		const double Flat = std::max(std::hypot(Fore.X, Fore.Y), 1e-6);
		const P3 Right(Fore.Y / Flat, -Fore.X / Flat, 0.0), Up(Right.Y * Fore.Z - Right.Z * Fore.Y, Right.Z * Fore.X - Right.X * Fore.Z, Right.X * Fore.Y - Right.Y * Fore.X);
		const double Scale = 0.5 * W / std::tan(0.5 * S.Lens * Deg);
		std::vector<Seat> Seats(static_cast<size_t>(W) * static_cast<size_t>(H));
		for (const Laid& One : S.Things)
		{
			const auto Way = One.Ways();
			const Model& M = *One.What;
			struct Seen { double X, Y, Z; float3 Facing; };
			std::vector<Seen> Pts(M.Points.size());
			Spread(64, [&](int Part)
			{
				for (size_t I = M.Points.size() * static_cast<size_t>(Part) / 64; I < M.Points.size() * static_cast<size_t>(Part + 1) / 64; ++I)
				{
					const Point& P = M.Points[I];
					const P3 At = One.Place(P3(P.At.x * One.Size, P.At.y * One.Size, P.At.z * One.Size));
					const double Dx = At.X - S.Eye.X, Dy = At.Y - S.Eye.Y, Dz = At.Z - S.Eye.Z;
					Pts[I].X = Dx * Right.X + Dy * Right.Y + Dz * Right.Z;
					Pts[I].Y = Dx * Up.X + Dy * Up.Y + Dz * Up.Z;
					Pts[I].Z = Dx * Fore.X + Dy * Fore.Y + Dz * Fore.Z;
					Pts[I].Facing = float3(F(Way[0].X * P.Facing.x + Way[1].X * P.Facing.y + Way[2].X * P.Facing.z), F(Way[0].Y * P.Facing.x + Way[1].Y * P.Facing.y + Way[2].Y * P.Facing.z), F(Way[0].Z * P.Facing.x + Way[1].Z * P.Facing.y + Way[2].Z * P.Facing.z));
				}
			});
			ShipPlateCore::Four Plates{}, Strakes{};
			if (M.bPlates)
			{
				const ShipPlateCore::Laid& Laid2 = ShipPlateCore::Of(M.Name);
				Plates = ShipPlateCore::PlatesOf(Laid2, 1.0, M.Long);
				Strakes = ShipPlateCore::StrakesOf(Laid2);
			}
			const int Bands = 48;
			Spread(Bands, [&](int Band)
			{
				const int From = H * Band / Bands, To = H * (Band + 1) / Bands;
				for (size_t K = 0; K + 2 < M.Index.size(); K += 3)
				{
					// (cut at the eye's own plane: a hull may reach past the camera)
					struct End { double X, Y, Z, W[3]; };
					End Poly[4], In[3];
					for (int J = 0; J < 3; ++J)
					{
						const Seen& P = Pts[M.Index[K + static_cast<size_t>(J)]];
						In[J] = { P.X, P.Y, P.Z, { J == 0 ? 1.0 : 0.0, J == 1 ? 1.0 : 0.0, J == 2 ? 1.0 : 0.0 } };
					}
					int N = 0;
					constexpr double Near = 0.15;
					for (int J = 0; J < 3; ++J)
					{
						const End& A = In[J];
						const End& B = In[(J + 1) % 3];
						if (A.Z > Near) { Poly[N++] = A; }
						if ((A.Z > Near) != (B.Z > Near))
						{
							const double U = (Near - A.Z) / (B.Z - A.Z);
							End E;
							E.X = A.X + U * (B.X - A.X); E.Y = A.Y + U * (B.Y - A.Y); E.Z = Near;
							for (int Q = 0; Q < 3; ++Q) { E.W[Q] = A.W[Q] + U * (B.W[Q] - A.W[Q]); }
							Poly[N++] = E;
						}
					}
					for (int Fan = 1; Fan + 1 < N; ++Fan)
					{
						const End* V[3] = { &Poly[0], &Poly[Fan], &Poly[Fan + 1] };
						double Px[3], Py[3];
						for (int J = 0; J < 3; ++J) { Px[J] = 0.5 * W + V[J]->X / V[J]->Z * Scale; Py[J] = 0.5 * H - V[J]->Y / V[J]->Z * Scale; }
						const double Area = (Px[1] - Px[0]) * (Py[2] - Py[0]) - (Px[2] - Px[0]) * (Py[1] - Py[0]);
						if (std::fabs(Area) < 1e-9) { continue; }
						const int X0 = std::max(0, static_cast<int>(std::floor(std::min({ Px[0], Px[1], Px[2] }) - 0.5))), X1 = std::min(W - 1, static_cast<int>(std::ceil(std::max({ Px[0], Px[1], Px[2] }) - 0.5)));
						const int Y0 = std::max(From, static_cast<int>(std::floor(std::min({ Py[0], Py[1], Py[2] }) - 0.5))), Y1 = std::min(To - 1, static_cast<int>(std::ceil(std::max({ Py[0], Py[1], Py[2] }) - 0.5)));
						for (int Y = Y0; Y <= Y1; ++Y)
						{
							for (int X = X0; X <= X1; ++X)
							{
								auto Weigh = [&](double Sx, double Sy, double (&Out)[3])
								{
									const double A = ((Px[1] - Sx) * (Py[2] - Sy) - (Px[2] - Sx) * (Py[1] - Sy)) / Area, B = ((Px[2] - Sx) * (Py[0] - Sy) - (Px[0] - Sx) * (Py[2] - Sy)) / Area, C = 1.0 - A - B;
									const double Qa = A / V[0]->Z, Qb = B / V[1]->Z, Qc = C / V[2]->Z, Sum = Qa + Qb + Qc;
									for (int Q = 0; Q < 3; ++Q) { Out[Q] = (Qa * V[0]->W[Q] + Qb * V[1]->W[Q] + Qc * V[2]->W[Q]) / Sum; }
									return std::min({ A, B, C }) >= 0.0;
								};
								double B[3];
								if (!Weigh(X + 0.5, Y + 0.5, B)) { continue; }
								const Seen& Pa = Pts[M.Index[K]];
								const Seen& Pb = Pts[M.Index[K + 1]];
								const Seen& Pc = Pts[M.Index[K + 2]];
								const double Cx = Pa.X * B[0] + Pb.X * B[1] + Pc.X * B[2], Cy = Pa.Y * B[0] + Pb.Y * B[1] + Pc.Y * B[2], Cz = Pa.Z * B[0] + Pb.Z * B[1] + Pc.Z * B[2];
								const float Far = F(std::sqrt(Cx * Cx + Cy * Cy + Cz * Cz));
								Seat& To2 = Seats[static_cast<size_t>(Y) * static_cast<size_t>(W) + static_cast<size_t>(X)];
								if (Far >= To2.Far) { continue; }
								float3 Facing = Chip::normalize(Pa.Facing * F(B[0]) + Pb.Facing * F(B[1]) + Pc.Facing * F(B[2]));
								// (turned to the eye, as a plate seen from its other side is)
								const float3 View(F((Cx * Right.X + Cy * Up.X + Cz * Fore.X) / Far), F((Cx * Right.Y + Cy * Up.Y + Cz * Fore.Y) / Far), F((Cx * Right.Z + Cy * Up.Z + Cz * Fore.Z) / Far));
								if (Facing.x * View.x + Facing.y * View.y + Facing.z * View.z > 0.0f) { Facing = Facing * -1.0f; }
								const Point& Ma = M.Points[M.Index[K]];
								const Point& Mb = M.Points[M.Index[K + 1]];
								const Point& Mc = M.Points[M.Index[K + 2]];
								float3 Paint = Ma.Paint * F(B[0]) + Mb.Paint * F(B[1]) + Mc.Paint * F(B[2]);
								float Gloss = One.Gloss;
								if (M.bPlates)
								{
									auto Rest = [&](const double (&Q)[3]) { return Ma.At * F(Q[0]) + Mb.At * F(Q[1]) + Mc.At * F(Q[2]); };
									double Bx[3], By[3];
									Weigh(X + 1.5, Y + 0.5, Bx);
									Weigh(X + 0.5, Y + 1.5, By);
									const float3 R0 = Rest(B), Rx = Rest(Bx) - R0, Ry = Rest(By) - R0, Nr = Chip::normalize(Ma.Facing * F(B[0]) + Mb.Facing * F(B[1]) + Mc.Facing * F(B[2]));
									const float Foot[3] = { std::hypot(Rx.x, Ry.x) + 1e-4f, std::hypot(Rx.y, Ry.y) + 1e-4f, std::hypot(Rx.z, Ry.z) + 1e-4f };
									float Coat[3] = { Paint.x, Paint.y, Paint.z }, Finish[2] = { 0.6f, 0.4f }, Lean[3] = { 0.0f, 0.0f, 0.0f };
									ScarInk::Plate({ R0.x, R0.y, R0.z }, { Nr.x, Nr.y, Nr.z }, Foot, Coat, Finish, Lean, Ma.Kind, Ma.Piece, Plates, Strakes);
									Paint = float3(Coat[0], Coat[1], Coat[2]);
									Gloss = std::clamp(0.95f - Finish[0], 0.1f, 1.0f);
									Facing = Chip::normalize(Facing + float3(F(Way[0].X * Lean[0] + Way[1].X * Lean[1] + Way[2].X * Lean[2]), F(Way[0].Y * Lean[0] + Way[1].Y * Lean[1] + Way[2].Y * Lean[2]), F(Way[0].Z * Lean[0] + Way[1].Z * Lean[1] + Way[2].Z * Lean[2])));
								}
								To2.Far = Far;
								To2.Facing = Facing;
								To2.Paint = Paint;
								To2.Gloss = Gloss;
							}
						}
					}
				}
			});
		}

		// ---- The water, by the shader's own text.
		static Chip::Picture Nets, Fuzz;
		if (Nets.Side == 0)
		{
			auto Take = [](Chip::Picture& Into, int Side, int Levels, const std::vector<uint8_t>& From)
			{
				Into.Shape(Side, Levels, true);
				for (size_t I = 0; I < From.size(); ++I) { Into.At[I] = static_cast<float>(From[I]) / 255.0f; }
				Into.Shrink();
			};
			std::vector<uint8_t> Rgba;
			SeaUnderFilm::MakeNets(SeaUnderFilm::NetSide, Rgba);
			Take(Nets, SeaUnderFilm::NetSide, 10, Rgba);
			SeaUnderFilm::MakeFuzz(SeaUnderFilm::FuzzSide, Rgba);
			Take(Fuzz, SeaUnderFilm::FuzzSide, 9, Rgba);
			if (!Word("pictures", "").empty())
			{
				for (int Which = 0; Which < 2; ++Which)
				{
					const Chip::Picture& P = Which == 0 ? Nets : Fuzz;
					for (int C = 0; C < 4; ++C)
					{
						std::ofstream File(Word("pictures", "") + (Which == 0 ? "/nets" : "/fuzz") + std::to_string(C) + ".pgm", std::ios::binary);
						File << "P5\n" << P.Side << " " << P.Side << "\n255\n";
						for (int I = 0; I < P.Side * P.Side; ++I) { File.put(static_cast<char>(static_cast<uint8_t>(P.At[static_cast<size_t>(I) * 4 + static_cast<size_t>(C)] * 255.0f + 0.5f))); }
					}
				}
			}
		}
		SeaUnderFilm::Numbers Told;
		SeaUnderFilm::Tell(S.Eye, S.T, S.Day, S.Hulls, S.Blows, S.Clouds, Told);
		Chip::Picture Clouds;
		Clouds.Shape(SeaUnderFilm::CloudsMost, 1, false);
		std::memcpy(Clouds.At.data(), Told.Clouds.data(), Told.Clouds.size() * sizeof(SeaUnderFilm::Four));
		auto V4 = [](const SeaUnderFilm::Four& V) { return float4(V.X, V.Y, V.Z, V.W); };
		std::vector<float3> Lit(static_cast<size_t>(Wide) * static_cast<size_t>(High));
		const float Fine = F(Super / Scale);
		Spread(High, [&](int Y)
		{
			Chip::SeaUnderFns Ink;
			for (int X = 0; X < Wide; ++X)
			{
				float3 Sum(0.0f, 0.0f, 0.0f);
				for (int Sy = 0; Sy < Super; ++Sy)
				{
					for (int Sx = 0; Sx < Super; ++Sx)
					{
						const int Qx = X * Super + Sx, Qy = Y * Super + Sy;
						const Seat& At = Seats[static_cast<size_t>(Qy) * static_cast<size_t>(W) + static_cast<size_t>(Qx)];
						const double U = (Qx + 0.5 - 0.5 * W) / Scale, V = (0.5 * H - Qy - 0.5) / Scale;
						const float3 Way = Chip::normalize(float3(F(Fore.X + Right.X * U + Up.X * V), F(Fore.Y + Right.Y * U + Up.Y * V), F(Fore.Z + Right.Z * U + Up.Z * V)));
						// (interleaved numbers, as the shader makes them from the point's own place)
						const double Mix = 52.9829189 * std::fmod(0.06711056 * Qx + 0.00583715 * Qy, 1.0);
						const float3 Got = Ink.Seen(Way, At.Far, At.Paint, At.Facing, At.Gloss, Fine, F(Mix - std::floor(Mix)), V4(Told.Eye), V4(Told.Sun), V4(Told.Murk), V4(Told.Takes), V4(Told.Lain),
							V4(Told.HullA[0]), V4(Told.HullB[0]), V4(Told.HullA[1]), V4(Told.HullB[1]), V4(Told.HullA[2]), V4(Told.HullB[2]), V4(Told.HullA[3]), V4(Told.HullB[3]),
							V4(Told.Blows[0]), V4(Told.Blows[1]), V4(Told.Blows[2]), Nets, Fuzz, Clouds);
						Sum = Sum + Got;
					}
				}
				Lit[static_cast<size_t>(Y) * static_cast<size_t>(Wide) + static_cast<size_t>(X)] = Sum * (1.0f / static_cast<float>(Super * Super));
			}
		});

		// ---- Silt and small life in the water near the eye, as the game lays it (soft specks of light, out of the lens's
		// sharp reach when they are close).
		{
			uint64_t Seed = 0x5EA5EA5EAull;
			auto Unit = [&Seed]() { Seed += 0x9E3779B97F4A7C15ull; uint64_t Z = Seed; Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull; Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull; return static_cast<double>((Z ^ (Z >> 31)) >> 11) / 9007199254740992.0; };
			const double Box = 14.0;
			const int Specks = static_cast<int>(Of("silt", 1400));
			const float3 Day(Told.Murk.X * 2.2f + 0.02f, Told.Murk.Y * 1.7f + 0.02f, Told.Murk.Z * 1.7f + 0.02f);
			const double Deep = std::exp(-0.028 * Told.Eye.X);
			for (int I = 0; I < Specks; ++I)
			{
				const double Bx = Unit() * Box, By = Unit() * Box, Bz = Unit() * Box, Size = 0.0016 + 0.0045 * std::pow(Unit(), 4.0), Glint = 0.35 + 0.65 * Unit();
				auto Wrap = [Box](double V) { return V - Box * std::floor(V / Box + 0.5); };
				const double X = Wrap(Bx - S.Eye.X + 0.04 * std::sin(0.3 * S.T + I)), Y = Wrap(By - S.Eye.Y), Z = Wrap(Bz - S.Eye.Z - 0.02 * S.T);
				const double Cz = X * Fore.X + Y * Fore.Y + Z * Fore.Z;
				if (Cz < 0.35) { continue; }
				const double Cx = X * Right.X + Y * Right.Y + Z * Right.Z, Cy = X * Up.X + Y * Up.Y + Z * Up.Z, K = Scale / Super / Cz;
				const double Px = 0.5 * Wide + Cx * K, Py = 0.5 * High - Cy * K;
				const double Lens = 0.0032 * Wide * std::max(1.0 / Cz - 0.22, 0.0), R = std::max(Size * K, 0.35) + Lens; // (out of focus when near)
				const double Much = Glint * std::min(1.0, std::pow(std::max(Size * K, 0.12) / R, 2.0)) * std::exp(-Cz / 9.0);
				if (Px < -R || Py < -R || Px > Wide + R || Py > High + R) { continue; }
				const int Near = std::clamp(static_cast<int>(Px), 0, Wide - 1), Low = std::clamp(static_cast<int>(Py), 0, High - 1);
				const Seat& Behind = Seats[static_cast<size_t>(Low * Super) * static_cast<size_t>(W) + static_cast<size_t>(Near * Super)];
				if (Behind.Far < Cz) { continue; }
				for (int Yy = std::max(0, static_cast<int>(Py - R - 1)); Yy <= std::min(High - 1, static_cast<int>(Py + R + 1)); ++Yy)
				{
					for (int Xx = std::max(0, static_cast<int>(Px - R - 1)); Xx <= std::min(Wide - 1, static_cast<int>(Px + R + 1)); ++Xx)
					{
						const double Off = std::hypot(Xx + 0.5 - Px, Yy + 0.5 - Py), Cover = std::clamp(R + 0.5 - Off, 0.0, 1.0);
						float3& L2 = Lit[static_cast<size_t>(Yy) * static_cast<size_t>(Wide) + static_cast<size_t>(Xx)];
						L2 = L2 + Day * F(Cover * Much * Deep * 1.5);
					}
				}
			}
		}

		// ---- The lens: bright things glow a little, the edges go dark, a little grain; then the film.
		const float Glows = F(Of("bloom", 0.16));
		std::vector<float3> Soft = Lit;
		for (int Pass = 0; Pass < 3; ++Pass)
		{
			const int R = std::max(Wide / 90, 2);
			std::vector<float3> Next(Soft.size());
			Spread(High, [&](int Y)
			{
				float3 Run(0.0f, 0.0f, 0.0f);
				auto Get = [&](int X) { return Soft[static_cast<size_t>(Y) * static_cast<size_t>(Wide) + static_cast<size_t>(std::clamp(X, 0, Wide - 1))]; };
				for (int X = -R; X <= R; ++X) { Run = Run + Get(X); }
				for (int X = 0; X < Wide; ++X) { Next[static_cast<size_t>(Y) * static_cast<size_t>(Wide) + static_cast<size_t>(X)] = Run * (1.0f / static_cast<float>(2 * R + 1)); Run = Run + Get(X + R + 1) - Get(X - R); }
			});
			Spread(Wide, [&](int X)
			{
				float3 Run(0.0f, 0.0f, 0.0f);
				auto Get = [&](int Y) { return Next[static_cast<size_t>(std::clamp(Y, 0, High - 1)) * static_cast<size_t>(Wide) + static_cast<size_t>(X)]; };
				for (int Y = -R; Y <= R; ++Y) { Run = Run + Get(Y); }
				for (int Y = 0; Y < High; ++Y) { Soft[static_cast<size_t>(Y) * static_cast<size_t>(Wide) + static_cast<size_t>(X)] = Run * (1.0f / static_cast<float>(2 * R + 1)); Run = Run + Get(Y + R + 1) - Get(Y - R); }
			});
		}
		std::vector<uint8_t> Rgb(static_cast<size_t>(Wide) * static_cast<size_t>(High) * 3);
		const double Opens = Of("opens", 1.0), Dark = Of("edges", 0.42);
		Spread(High, [&](int Y)
		{
			for (int X = 0; X < Wide; ++X)
			{
				const size_t I = static_cast<size_t>(Y) * static_cast<size_t>(Wide) + static_cast<size_t>(X);
				const double U = (X + 0.5) / Wide * 2.0 - 1.0, V = (Y + 0.5) / High * 2.0 - 1.0, Edge = 1.0 - Dark * std::pow(0.5 * (U * U + V * V), 1.5);
				uint64_t Z = (static_cast<uint64_t>(I) + static_cast<uint64_t>(S.T * 1000.0) * 7919ull) * 0x9E3779B97F4A7C15ull;
				Z = (Z ^ (Z >> 29)) * 0xBF58476D1CE4E5B9ull;
				const double Grain = 1.0 + 0.035 * (static_cast<double>(Z >> 40) / 16777216.0 - 0.5);
				Film((Lit[I] * (1.0f - Glows) + Soft[I] * Glows) * F(Opens * Edge * Grain), &Rgb[I * 3]);
			}
		});
		std::ofstream File(Path, std::ios::binary);
		File << "P6\n" << Wide << " " << High << "\n255\n";
		File.write(reinterpret_cast<const char*>(Rgb.data()), static_cast<std::streamsize>(Rgb.size()));
	}

	void Lengthwise(Scene& S, const Laid& Ship, double Foam)
	{
		SeaUnderFilm::Hull H;
		H.Mid = Ship.Place(P3(0.0, 0.0, Foam > 0.0 ? -0.5 * Ship.What->Draught : -1.0));
		H.Heading = Ship.Heading;
		H.Long = Ship.What->Long;
		H.Beam = Ship.What->Beam;
		H.Foam = Foam;
		S.Hulls.push_back(H);
	}
}

#include "shots.h"
#include "battle.h"

namespace
{
	/** A window of a recorded battle, as the game would show it: film=N frames a second from its start to its end (or from= to=, or
	 * at= one moment), each to out with its number. The shades of a ship from the show's own look of her. */
	int Battle()
	{
		UnderNight Night;
		std::string Error;
		if (!Night.Read(Word("rec", ""), static_cast<int>(Of("mine", -1.0)), Error)) { std::fprintf(stderr, "%s\n", Error.c_str()); return 1; }
		Night.Daylight = Of("day", 1.0);
		Night.SunUp = Of("sunup", 42.0);
		Night.SunFrom = Of("sunfrom", 235.0);
		Night.Plan(Of("staged", 0.0) > 0.0);
		const SeaUnder::Window* W = nullptr;
		int Left = static_cast<int>(Of("window", 0.0));
		for (const SeaUnder::Window& Each : Night.Windows) { if (Each.Name == Word("name", Each.Name) && Left-- == 0) { W = &Each; break; } }
		if (!W) { std::fprintf(stderr, "no such window\n"); return 1; }
		const double Rate = Of("film", 0.0), Begins = W->When >= 0.0 ? W->When : W->From;
		const double From = Given.count("at") ? Begins + Of("at", 0.0) : Given.count("from") ? Begins + Of("from", 0.0) : W->From, To = Given.count("at") ? From : Given.count("to") ? Begins + Of("to", 0.0) : W->Until;
		const std::string Path = Word("out", "/tmp/under.ppm");
		Night.Begin();
		auto Named = [&Night](const SeaShow::ShipOut& Ship)
		{
			const std::string Of1 = Ship.Side == 0 ? Night.Rec.Board.AttNat : Night.Rec.Board.DefNat;
				return Ship.Class == "ss" ? "Submarine_" + (Of1 == "GER" || Of1 == "ITA" || Of1 == "JAP" || Of1 == "UK" || Of1 == "USA" || Of1 == "SOV" ? Of1 : std::string("GER")) : Ship.Class == "dd" ? "Destroyer_UK" : Ship.Class == "mv" ? "Freighter" : "Cruiser_UK";
		};
		// (each ship as long as her model is, as the stage tells the game)
		for (const SeaShow::ShipOut& Ship : Night.Live.Ships()) { Night.Stirs.Drawn(Ship.Key, Get(Named(Ship)).Long); }
		SeaUnderFilm::Stirred Stir;
		int Shown = 0;
		// (the game's frames, thirty a second; the pictures are taken from them)
		for (int K = 0; Night.BeginT + K / 30.0 <= To + 1.0 / 30.0 && (Rate > 0.0 || Shown == 0); ++K)
		{
			const double T = Night.BeginT + K / 30.0;
			Night.Go(T);
			if (T < From - 1e-6 || (Rate > 0.0 && static_cast<int>((T - From) * Rate + 1e-6) < Shown) || (Rate <= 0.0 && Shown > 0)) { continue; }
			SeaUnder::EyePose Pose;
			if (!Night.Eye(*W, Pose)) { std::fprintf(stderr, "no eye at %.2f\n", T); ++Shown; continue; }
			Scene S;
			S.T = T;
			S.Eye = P3(Pose.Eye.X, Pose.Eye.Y, Pose.Eye.Z);
			const SeaUnder::P3 Shake = Night.Sea.ShakeAt(T, Pose.Eye);
			S.Look = Pose.Look;
			S.Eye = S.Eye + Shake;
			S.Look = S.Look + Shake;
			S.Lens = Pose.Lens;
			S.Day = Night.Day();
			Night.Lay(W, S.Eye, Stir);
			S.Hulls = Stir.Hulls;
			S.Blows = Stir.Blows;
			S.Clouds = Stir.Clouds;
			for (const SeaShow::ShipOut& Ship : Night.Live.Ships())
			{
				if (Ship.Doing == SeaShow::Fate::Gone || !Ship.bShown || std::hypot(Ship.At.X - S.Eye.X, Ship.At.Y - S.Eye.Y) > 320.0) { continue; }
				const std::string Name = Named(Ship);
				Laid One{ &Get(Name), P3(Ship.At.X, Ship.At.Y, Ship.Class == "ss" ? -std::max(0.0, Ship.Dived) : -Ship.Under * 0.3 * Ship.Long), Ship.Heading, Ship.Pitch, Ship.Heel, 0.5f };
				S.Things.push_back(One);
			}
			std::vector<Model> Eels(Stir.Fishes.size());
			for (size_t F2 = 0; F2 < Stir.Fishes.size(); ++F2)
			{
				const SeaUnderFilm::Fish& Eel = Stir.Fishes[F2];
				std::vector<SeaUnderFilm::Corner> Corners;
				SeaUnderFilm::MakeFish(Eel.Turn, Corners);
				Eels[F2] = OfCorners(Corners);
				S.Things.push_back(Laid{ &Eels[F2], Eel.At, Eel.Heading, Eel.Pitch, 0.0, 0.7f });
			}
			for (const SeaUnder::Drum& D : Night.InWater.Drums) { S.Things.push_back(Laid{ &Drum(), D.At, D.Yaw, D.bBomb ? -90.0 : D.Tilt, 0.0, 0.5f }); }
			static Model Torn[3];
			for (int K2 = 0; K2 < 3 && Torn[2].Points.empty(); ++K2) { std::vector<SeaUnderFilm::Corner> Corners; SeaUnderFilm::MakeScrap(K2, Corners); Torn[K2] = OfCorners(Corners); }
			for (const SeaUnderFilm::Scrap& P : Stir.Scraps) { S.Things.push_back(Laid{ &Torn[P.Which], P.At, P.Heading, P.Pitch, 0.0, 0.4f, P.Size }); }
			std::string To2 = Path;
			if (Rate > 0.0)
			{
				char Number[16];
				std::snprintf(Number, sizeof Number, "-%04d", Shown);
				To2.insert(To2.rfind('.'), Number);
			}
			Draw(S, static_cast<int>(Of("wide", 1280)), static_cast<int>(Of("high", 720)), static_cast<int>(Of("super", 2)), To2);
			++Shown;
		}
		std::printf("%s: %d pictures of %s, %.1f to %.1f s\n", Night.Rec.Board.Title.c_str(), Shown, W->Name.c_str(), From, To);
		return 0;
	}
}

int main(int Argc, char** Argv)
{
	for (int I = 1; I < Argc; ++I)
	{
		const std::string A = Argv[I];
		const size_t At = A.find('=');
		if (At != std::string::npos) { Given[A.substr(0, At)] = A.substr(At + 1); }
	}
	Root = Word("root", ".");
	const auto Begun = std::chrono::steady_clock::now();
	if (Word("shot", "") == "battle") { return Battle(); }
	Scene S;
	if (!Shot(Word("shot", "stalk"), Of("t", 0.0), S)) { std::fprintf(stderr, "no such shot\n"); return 1; }
	Draw(S, static_cast<int>(Of("wide", 1280)), static_cast<int>(Of("high", 720)), static_cast<int>(Of("super", 2)), Word("out", "/tmp/under.ppm"));
	std::printf("%s in %.1f s\n", Word("shot", "stalk").c_str(), std::chrono::duration<double>(std::chrono::steady_clock::now() - Begun).count());
	return 0;
}
