// A finer ship drawn in the cloud with the worn steel's own ink (Battle/ShipGritInk.inl, the text the Mac's material holds):
// one sun with its shadow, an even sky, a plain sea. For looking at the steel, not at the scene.
//
//   look <Content/Models/Ships/Fine> <ship> <out.ppm> <strength, 0 to 1> <wide> <high> <samples a side> <eye x y z> <to x y z>
//        <lens, degrees across> [sun: bearing off the bow, height, degrees]          (metres: x to her bow, y to starboard, z up)
//        [burst x hand size] [side x z hand size] [fire x hand across] ...   (what hits left on her: Battle/ShipScarCore.h, put
//        [plates much] first of these: her plating (Battle/ShipPlateInk.inl) laid too, as much as said (0 to 1)
//        where Battle/ShipDecks finds her deck and her side, as the game puts them; hand 1 starboard, -1 port; size a row's name)
#include "chip.h"
#include "ship_file.h"

#include "Battle/ShipDecks.h"
#include "Battle/ShipPlateCore.h"
#include "Battle/ShipScarCore.h"

#include <array>
#include <cctype>
#include <cstdlib>
#include <thread>

using Chip::float3;

namespace
{
	float Dot(float3 A, float3 B) { return A.x * B.x + A.y * B.y + A.z * B.z; }
	float3 Cross(float3 A, float3 B) { return { A.y * B.z - A.z * B.y, A.z * B.x - A.x * B.z, A.x * B.y - A.y * B.x }; }
	float3 Unit(float3 A) { return A * (1.0f / std::max(std::sqrt(Dot(A, A)), 1e-12f)); }

	struct Seen
	{
		float Depth = 1e9f; // along the look
		uint32_t Triangle = 0;
		float A = 0, B = 0; // the point's share of the first two corners
	};

	/** The points of a picture of Wide by High that lie nearest, for corners already laid on it (x, y, and 1 / depth or depth). */
	template <typename TCorner, typename TKeep>
	void Fill(size_t Triangles, int Wide, int From, int To, const TCorner& Corner, const TKeep& Keep)
	{
		for (size_t K = 0; K < Triangles; ++K)
		{
			std::array<float3, 3> P;
			if (!Corner(K, P)) continue;
			const float Twice = (P[1].x - P[0].x) * (P[2].y - P[0].y) - (P[1].y - P[0].y) * (P[2].x - P[0].x);
			if (Twice == 0.0f) continue;
			const int Left = std::max(0, static_cast<int>(std::floor(std::min({ P[0].x, P[1].x, P[2].x }) - 0.5f))), Last = std::min(Wide - 1, static_cast<int>(std::ceil(std::max({ P[0].x, P[1].x, P[2].x }) - 0.5f)));
			const int Low = std::max(From, static_cast<int>(std::floor(std::min({ P[0].y, P[1].y, P[2].y }) - 0.5f))), Top = std::min(To - 1, static_cast<int>(std::ceil(std::max({ P[0].y, P[1].y, P[2].y }) - 0.5f)));
			for (int Y = Low; Y <= Top; ++Y)
			{
				for (int X = Left; X <= Last; ++X)
				{
					const float Px = static_cast<float>(X) + 0.5f, Py = static_cast<float>(Y) + 0.5f;
					const float A = ((P[1].x - Px) * (P[2].y - Py) - (P[1].y - Py) * (P[2].x - Px)) / Twice;
					const float B = ((P[2].x - Px) * (P[0].y - Py) - (P[2].y - Py) * (P[0].x - Px)) / Twice;
					if (A < 0.0f || B < 0.0f || A + B > 1.0f) continue;
					Keep(static_cast<size_t>(Y) * static_cast<size_t>(Wide) + static_cast<size_t>(X), K, A, B, P);
				}
			}
		}
	}

	template <typename TWork>
	void Shared(int Rows, const TWork& Work)
	{
		const int Hands = static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
		std::vector<std::thread> All;
		for (int H = 0; H < Hands; ++H)
		{
			All.emplace_back([&Work, Rows, Hands, H] { Work(Rows * H / Hands, Rows * (H + 1) / Hands); });
		}
		for (std::thread& Each : All) Each.join();
	}

	double Part(size_t K) { return std::fmod(0.31 + 0.618034 * static_cast<double>(K), 1.0); }

	float3 SkyAt(float3 Way)
	{
		const float Up = std::max(Way.z, 0.0f), Low = std::exp(-6.0f * Up);
		return float3(0.30f, 0.38f, 0.48f) * (1.0f - Low) + float3(0.62f, 0.66f, 0.68f) * Low;
	}
}

int main(int Count, char** Said)
{
	// (what is said of hits is read once she is)
	std::vector<std::string> Hits;
	for (int K = 15; K < Count; ++K)
	{
		if (std::isalpha(static_cast<unsigned char>(Said[K][0])))
		{
			Hits.assign(Said + K, Said + Count);
			Count = K;
		}
	}
	float Plates = 0.0f;
	if (Hits.size() > 1 && Hits[0] == "plates")
	{
		Plates = static_cast<float>(std::atof(Hits[1].c_str()));
		Hits.erase(Hits.begin(), Hits.begin() + 2);
	}
	if (Count < 15)
	{
		std::fprintf(stderr, "look <folder> <ship> <out.ppm> <strength> <wide> <high> <samples> <eye x y z> <to x y z> <lens> [sun bearing, height]\n");
		return 2;
	}
	auto Number = [&](int K) { return static_cast<float>(std::atof(Said[K])); };
	ShipFile Ship;
	if (!Ship.Read(Said[1], Said[2], ShipFineCore::Form::Near))
	{
		std::fprintf(stderr, "%s does not read\n", Said[2]);
		return 1;
	}
	const float Strong = Number(4);
	const int Out[2] = { std::atoi(Said[5]), std::atoi(Said[6]) }, Samples = std::atoi(Said[7]);
	const int Wide = Out[0] * Samples, High = Out[1] * Samples;
	const float3 Eye(Number(8), Number(9), Number(10)), To(Number(11), Number(12), Number(13));
	const float Lens = Number(14) * 0.0174533f, SunWay = (Count > 15 ? Number(15) : -50.0f) * 0.0174533f, SunHigh = (Count > 16 ? Number(16) : 32.0f) * 0.0174533f;
	const float3 Sun(std::cos(SunHigh) * std::cos(SunWay), std::cos(SunHigh) * std::sin(SunWay), std::sin(SunHigh));
	const float3 Look = Unit(To - Eye), Right = Unit(Cross(Look, float3(0, 0, 1))), Upward = Cross(Right, Look);
	const float Scale = 0.5f * static_cast<float>(Wide) / std::tan(0.5f * Lens);
	const ShipFineCore::Mesh& Mesh = Ship.Mesh;
	const size_t Triangles = Mesh.Index.size() / 3;

	std::vector<ShipScarCore::Four> Scars;
	{
		const ShipDecks::Grid Decks = ShipDecks::Of(Mesh.At.data(), Mesh.Points, Mesh.Index.data(), Mesh.Index.size());
		const double Long = Mesh.Most[0] - Mesh.Least[0];
		for (size_t K = 0; K + 3 < Hits.size();)
		{
			const std::string& What = Hits[K];
			auto Is = [&](size_t N) { return std::atof(Hits[K + N].c_str()); };
			ShipDecks::Place Place;
			ShipScarCore::Size Size;
			bool bFound = false;
			const double Chance = Part(K);
			if (What == "side" && K + 4 < Hits.size())
			{
				bFound = ShipDecks::Plating(Decks, -Is(1), Is(2), -Is(3), Place);
				Place.Y -= ShipScarCore::SideIn * (Is(3) > 0.0 ? -1.0 : 1.0);
				Place.Z = Hits[K + 4] == "torpedo" ? -static_cast<double>(ShipScarCore::TorpedoDeep) : Place.Z;
				Size = Hits[K + 4] == "torpedo" ? ShipScarCore::TorpedoOf(Chance) : ShipScarCore::EntryOf(ShipScarCore::BurstOf(Hits[K + 4], false, Chance));
				K += 5;
			}
			else
			{
				bFound = ShipDecks::For(Decks, What == "fire" ? ShipDecks::Look::Fire : ShipDecks::Look::OnDeck, -Is(1), What == "fire" ? Is(3) : 2.0, 0.04 * Long, -Is(2), Place);
				Size = What == "fire" ? ShipScarCore::FireOf(Is(3)) : ShipScarCore::BurstOf(Hits[K + 3], false, Chance);
				K += 4;
			}
			std::printf("%s at %.1f %.1f %.1f: a hole of %.2f m, soot to %.1f m%s\n", What.c_str(), -Place.X, -Place.Y, Place.Z, Size.Hole, Size.Soot, bFound ? "" : " (not on her)");
			if (bFound)
			{
				const float At3[3] = { static_cast<float>(-Place.X), static_cast<float>(-Place.Y), static_cast<float>(Place.Z) };
				auto Add = [&](int Piece, const ShipScarCore::Size& Of) { Scars.push_back({ At3[0], At3[1], At3[2], ShipScarCore::Packed(Piece, Of.Hole, Of.Soot) }); };
				int Piece = 0;
				for (int Turret = 0; What != "side" && ShipScarCore::HouseOf(Turret) < static_cast<int>(Mesh.Groups.size()); ++Turret)
				{
					const ShipFineCore::Range& Run = Mesh.Groups[static_cast<size_t>(ShipScarCore::HouseOf(Turret))];
					float Low[3] = { 1e9f, 1e9f, 1e9f }, Most[3] = { -1e9f, -1e9f, -1e9f };
					for (uint32_t I = Run.FirstIndex; I < Run.FirstIndex + Run.Indices; ++I)
					{
						for (size_t Axis = 0; Axis < 3; ++Axis)
						{
							const float V = Mesh.At[Mesh.Index[I] * 3 + Axis] * (Axis < 2 ? -1.0f : 1.0f);
							Low[Axis] = std::min(Low[Axis], V);
							Most[Axis] = std::max(Most[Axis], V);
						}
					}
					Piece = ShipScarCore::OnHouse(At3[0], At3[1], At3[2], Low, Most) ? ShipScarCore::HouseOf(Turret) : Piece;
				}
				Add(Piece, Size);
				if (Piece != 0)
				{
					Add(0, ShipScarCore::RoundOf(Size));
				}
			}
		}
	}

	// (her points in her own frame: the file's in the game's, turned half round)
	std::vector<float3> At(Mesh.Points), Face(Mesh.Points);
	for (size_t K = 0; K < At.size(); ++K)
	{
		At[K] = float3(-Mesh.At[K * 3], -Mesh.At[K * 3 + 1], Mesh.At[K * 3 + 2]);
		Face[K] = Unit(float3(static_cast<float>(-Mesh.Facing[K * 3]), static_cast<float>(-Mesh.Facing[K * 3 + 1]), static_cast<float>(Mesh.Facing[K * 3 + 2])));
	}

	// The sun's own picture of her, for the shadows.
	constexpr int Side = 6144;
	const float3 SunRight = Unit(Cross(Sun, float3(0, 0, 1))), SunUp = Cross(SunRight, Sun);
	const float Reach = 0.55f * (Mesh.Most[0] - Mesh.Least[0]), Fine = static_cast<float>(Side) / (2.0f * Reach);
	auto InSun = [&](float3 P) { return float3((Dot(P, SunRight) + Reach) * Fine, (Dot(P, SunUp) + Reach) * Fine, Dot(P, Sun)); };
	std::vector<float> Lit(static_cast<size_t>(Side) * Side, -1e9f);
	Shared(Side, [&](int First, int Past)
	{
		Fill(Triangles, Side, First, Past, [&](size_t K, std::array<float3, 3>& P)
		{
			for (size_t C = 0; C < 3; ++C) P[C] = InSun(At[Mesh.Index[K * 3 + C]]);
			return true;
		}, [&](size_t Here, size_t, float A, float B, const std::array<float3, 3>& P)
		{
			Lit[Here] = std::max(Lit[Here], A * P[0].z + B * P[1].z + (1.0f - A - B) * P[2].z);
		});
	});
	auto Sunlit = [&](float3 P)
	{
		const float3 S = InSun(P);
		float Sum = 0.0f;
		for (int Dy = -1; Dy <= 1; ++Dy)
		{
			for (int Dx = -1; Dx <= 1; ++Dx)
			{
				const int X = static_cast<int>(S.x) + Dx, Y = static_cast<int>(S.y) + Dy;
				Sum += X < 0 || Y < 0 || X >= Side || Y >= Side || Lit[static_cast<size_t>(Y) * Side + static_cast<size_t>(X)] < S.z + 0.12f ? 1.0f : 0.0f;
			}
		}
		return Sum / 9.0f;
	};

	// What lies nearest on each point of the picture, drawn from its face alone as the game draws it.
	std::vector<Seen> Front(static_cast<size_t>(Wide) * static_cast<size_t>(High));
	Shared(High, [&](int First, int Past)
	{
		Fill(Triangles, Wide, First, Past, [&](size_t K, std::array<float3, 3>& P)
		{
			std::array<float3, 3> Own;
			for (size_t C = 0; C < 3; ++C)
			{
				Own[C] = At[Mesh.Index[K * 3 + C]];
				const float3 Rel = Own[C] - Eye;
				const float Far = Dot(Rel, Look);
				if (Far < 0.3f) return false;
				P[C] = float3(0.5f * static_cast<float>(Wide) + Scale * Dot(Rel, Right) / Far, 0.5f * static_cast<float>(High) - Scale * Dot(Rel, Upward) / Far, 1.0f / Far);
			}
			return Dot(Cross(Own[1] - Own[0], Own[2] - Own[0]), Own[0] - Eye) < 0.0f;
		}, [&](size_t Here, size_t K, float A, float B, const std::array<float3, 3>& P)
		{
			const float Near = A * P[0].z + B * P[1].z + (1.0f - A - B) * P[2].z, Far = 1.0f / Near;
			if (Far < Front[Here].Depth) Front[Here] = { Far, static_cast<uint32_t>(K), A * P[0].z * Far, B * P[1].z * Far };
		});
	});

	// (each point's piece, which a scar is on one of: her hull, a turret or its guns, as the game's mesh has them)
	std::vector<int> Whose(Mesh.Points, 0);
	for (size_t Group = 0; Group < Mesh.Groups.size(); ++Group)
	{
		const ShipFineCore::Range& Run = Mesh.Groups[Group];
		for (uint32_t K = Run.FirstIndex; K < Run.FirstIndex + Run.Indices; ++K)
		{
			Whose[Mesh.Index[K]] = static_cast<int>(Group);
		}
	}

	const ShipPlateCore::Laid& Hers = ShipPlateCore::Of(Said[2]);
	const ShipPlateCore::Four Hull = ShipPlateCore::PlatesOf(Hers, Plates, Mesh.Most[0] - Mesh.Least[0]), Strakes = ShipPlateCore::StrakesOf(Hers);
	std::vector<float3> Light(Front.size());
	const float3 SunLight(3.1f, 2.85f, 2.5f);
	Shared(High, [&](int First, int Past)
	{
		Chip::ShipGritFns Ink;
		Chip::ShipPlateFns Plating;
		for (int Y = First; Y < Past; ++Y)
		{
			for (int X = 0; X < Wide; ++X)
			{
				const size_t Here = static_cast<size_t>(Y) * static_cast<size_t>(Wide) + static_cast<size_t>(X);
				const float3 Ray = Unit(Look * Scale + Right * (static_cast<float>(X) + 0.5f - 0.5f * static_cast<float>(Wide)) + Upward * (0.5f * static_cast<float>(High) - static_cast<float>(Y) - 0.5f));
				const Seen& It = Front[Here];
				const float ToSea = Ray.z < 0.0f ? -Eye.z / Ray.z : 1e9f;
				const float Away = It.Depth / std::max(Dot(Ray, Look), 1e-3f);
				if (Away >= ToSea || It.Depth > 1e8f)
				{
					if (ToSea > 1e8f)
					{
						Light[Here] = SkyAt(Ray);
						continue;
					}
					const float3 P = Eye + Ray * ToSea;
					const float Calm = 1.0f / (1.0f + ToSea * 0.004f);
					const float3 N = Unit(float3(0.16f * Calm * (Ink.Noise(P.x * 0.45f, P.y * 0.9f, 1.0f) + 0.6f * Ink.Noise(P.x * 1.7f, P.y * 2.3f, 2.0f) - 0.8f), 0.16f * Calm * (Ink.Noise(P.x * 0.5f, P.y * 0.8f, 3.0f) + 0.6f * Ink.Noise(P.x * 1.9f, P.y * 2.1f, 4.0f) - 0.8f), 1.0f));
					const float Fresnel = 0.02f + 0.98f * std::pow(1.0f - std::min(std::max(-Dot(N, Ray), 0.0f), 1.0f), 5.0f);
					float3 Back = Ray - N * (2.0f * Dot(N, Ray));
					Back.z = std::fabs(Back.z);
					Light[Here] = float3(0.018f, 0.034f, 0.044f) * (0.4f + 0.6f * Sunlit(P)) + SkyAt(Back) * std::min(Fresnel, 0.75f) * 0.8f;
					continue;
				}
				const float C = 1.0f - It.A - It.B;
				const uint32_t* I = &Mesh.Index[static_cast<size_t>(It.Triangle) * 3];
				auto Between = [&](const std::vector<float3>& Of) { return Of[I[0]] * It.A + Of[I[1]] * It.B + Of[I[2]] * C; };
				const float3 P = Between(At), N = Unit(Between(Face));
				// (her paint as the mesh stores it, sRGB, eased between the corners, then the material's power)
				auto Stored = [&](float ShipPaintCore::Linear::*Of)
				{
					auto One = [](float V) { V = std::min(std::max(V, 0.0f), 1.0f); return V <= 0.0031308f ? V * 12.92f : 1.055f * std::pow(V, 1.0f / 2.4f) - 0.055f; };
					return std::pow(One(Ship.Coats[I[0]].Colour.*Of) * It.A + One(Ship.Coats[I[1]].Colour.*Of) * It.B + One(Ship.Coats[I[2]].Colour.*Of) * C, 2.2f);
				};
				const float3 Paint(Stored(&ShipPaintCore::Linear::R), Stored(&ShipPaintCore::Linear::G), Stored(&ShipPaintCore::Linear::B));
				const float Slant = std::max(std::fabs(Dot(N, Ray)), 0.08f), Pixel = Away * static_cast<float>(Samples) / Scale / Slant;
				float3 Worn, Finish, Lean;
				float3 Clean = Ink.Steel(P, N, Paint, static_cast<float>(Ship.KindAt(I[0])), Pixel, 0.37f, Strong, Worn, Lean);
				if (Plates > 0.0f)
				{
					// (how much of her a point covers along each of her three ways: where the next points' rays meet her plate)
					const float3 Raw = Look * Scale + Right * (static_cast<float>(X) + 0.5f - 0.5f * static_cast<float>(Wide)) + Upward * (0.5f * static_cast<float>(High) - static_cast<float>(Y) - 0.5f);
					const float3 Flat = Cross(At[I[1]] - At[I[0]], At[I[2]] - At[I[0]]);
					const float3 Here3 = Eye + Raw * (Dot(Flat, At[I[0]] - Eye) / Dot(Flat, Raw));
					auto Step = [&](float3 By) { const float3 Next = Raw + By * static_cast<float>(Samples); return Eye + Next * (Dot(Flat, At[I[0]] - Eye) / Dot(Flat, Next)) - Here3; };
					const float3 Dx = Step(Right), Dy = Step(Upward * -1.0f);
					auto Size = [Pixel](float A, float B) { return std::max(std::sqrt(A * A + B * B), 0.1f * std::min(Pixel, 1e3f)); };
					Clean = Plating.Plated(P + float3(static_cast<float>(Whose[I[0]]) * 5.3f, 0.0f, 0.0f), N, float3(Size(Dx.x, Dy.x), Size(Dx.y, Dy.y), Size(Dx.z, Dy.z)), Clean, static_cast<float>(Ship.KindAt(I[0])), static_cast<float>(Whose[I[0]]), 0.37f, Hull.X, Hull.Y, Hull.Z, Hull.W, Strakes.X, Strakes.Y, Strakes.Z, Strakes.W, Worn, Lean);
				}
				float3 Met(0.0f, 0.0f, 1000.0f);
				for (const ShipScarCore::Four& Scar : Scars)
				{
					Met = Ink.Struck(P, N, static_cast<float>(Whose[I[0]]), float3(Scar.X, Scar.Y, Scar.Z), Scar.W, Met);
				}
				const float3 Base = Ink.Scarred(P, N, Clean, static_cast<float>(Ship.KindAt(I[0])), Pixel, Met, Worn, Finish);
				const float3 Bent = Unit(N + Lean);
				const float ToSun = std::max(Dot(Bent, Sun), 0.0f), Shade = ToSun > 0.0f && Dot(N, Sun) > 0.0f ? Sunlit(P + N * 0.05f) : 0.0f;
				const float3 Sky = float3(0.40f, 0.47f, 0.56f) * (0.5f + 0.5f * Bent.z) + float3(0.07f, 0.09f, 0.10f) * (0.5f - 0.5f * Bent.z);
				float3 Sum = Ink.By(Base, SunLight * (ToSun * Shade / 3.14159f) + Sky);
				// (the engine's own shine: GGX with the specular's 0.08 share)
				const float3 Half = Unit(Sun - Ray);
				const float A2 = std::pow(Finish.x, 4.0f), Nh = std::max(Dot(Bent, Half), 0.0f), Nv = std::max(-Dot(Bent, Ray), 0.05f), Vh = std::max(-Dot(Half, Ray), 0.0f);
				const float D = A2 / (3.14159f * std::pow(Nh * Nh * (A2 - 1.0f) + 1.0f, 2.0f)), K2 = std::pow(Finish.x + 1.0f, 2.0f) / 8.0f;
				const float F0 = 0.08f * Finish.y, F = F0 + (1.0f - F0) * std::pow(1.0f - Vh, 5.0f);
				const float G = 1.0f / ((Nv * (1.0f - K2) + K2) * (ToSun * (1.0f - K2) + K2));
				Sum = Sum + SunLight * (D * F * G * 0.25f * ToSun * Shade);
				const float3 Mirror = Ray - Bent * (2.0f * Dot(Bent, Ray));
				const float Gloss = (1.0f - Finish.x) * (1.0f - Finish.x), Fv = F0 + (1.0f - F0) * std::pow(1.0f - Nv, 5.0f);
				Sum = Sum + SkyAt(Mirror) * (Fv * (0.25f + 0.75f * Gloss) * (Mirror.z > 0.0f ? 1.0f : 0.25f));
				const float Haze = 1.0f - std::exp(-Away / 2600.0f);
				Light[Here] = Sum * (1.0f - Haze) + float3(0.55f, 0.60f, 0.64f) * Haze;
			}
		}
	});

	std::FILE* File = std::fopen(Said[3], "wb");
	if (!File)
	{
		std::fprintf(stderr, "%s cannot be written\n", Said[3]);
		return 1;
	}
	std::fprintf(File, "P6\n%d %d\n255\n", Out[0], Out[1]);
	std::vector<unsigned char> Row(static_cast<size_t>(Out[0]) * 3);
	for (int Y = 0; Y < Out[1]; ++Y)
	{
		for (int X = 0; X < Out[0]; ++X)
		{
			float3 Sum;
			for (int S = 0; S < Samples * Samples; ++S)
			{
				const float3 L = Light[static_cast<size_t>(Y * Samples + S / Samples) * static_cast<size_t>(Wide) + static_cast<size_t>(X * Samples + S % Samples)] * 0.85f;
				auto Film = [](float V) { return V * (2.51f * V + 0.03f) / (V * (2.43f * V + 0.59f) + 0.14f); }; // (a film's curve)
				Sum = Sum + float3(Film(L.x), Film(L.y), Film(L.z));
			}
			const float3 Mean = Sum * (1.0f / static_cast<float>(Samples * Samples));
			auto Level = [](float V) { return static_cast<unsigned char>(std::lround(255.0f * std::pow(std::min(std::max(V, 0.0f), 1.0f), 1.0f / 2.2f))); };
			Row[static_cast<size_t>(X) * 3] = Level(Mean.x);
			Row[static_cast<size_t>(X) * 3 + 1] = Level(Mean.y);
			Row[static_cast<size_t>(X) * 3 + 2] = Level(Mean.z);
		}
		std::fwrite(Row.data(), 1, Row.size(), File);
	}
	std::fclose(File);
	return 0;
}
