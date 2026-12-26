// What the stand-ins need once only: the command line and folders, colours, Perlin noise, files.
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
std::string GCommandLine, GContentDir, GProjectDir;
const FColor FColor::White(255, 255, 255), FColor::Black(0, 0, 0);
const FLinearColor FLinearColor::White(1, 1, 1), FLinearColor::Black(0, 0, 0), FLinearColor::Transparent(0, 0, 0, 0), FLinearColor::Red(1, 0, 0),
	FLinearColor::Gray(0.5f, 0.5f, 0.5f);
static float ToLin(uint8 V)
{
	float C = V / 255.0f;
	return C <= 0.04045f ? C / 12.92f : powf((C + 0.055f) / 1.055f, 2.4f);
}
FLinearColor::FLinearColor(const FColor& C) : R(ToLin(C.R)), G(ToLin(C.G)), B(ToLin(C.B)), A(C.A / 255.0f) {}
static uint8 Q(float V) { return (uint8)std::min(255, std::max(0, (int)floorf(V * 255.999f))); }
static float ToS(float V)
{
	V = std::min(1.0f, std::max(0.0f, V));
	return V <= 0.0031308f ? V * 12.92f : powf(V, 1 / 2.4f) * 1.055f - 0.055f;
}
FColor FLinearColor::ToFColor(bool S) const
{
	return S ? FColor(Q(ToS(R)), Q(ToS(G)), Q(ToS(B)), Q(std::min(1.0f, std::max(0.0f, A))))
			 : FColor(Q(std::min(1.0f, std::max(0.0f, R))), Q(std::min(1.0f, std::max(0.0f, G))), Q(std::min(1.0f, std::max(0.0f, B))),
					  Q(std::min(1.0f, std::max(0.0f, A))));
}
// Ken Perlin's reference table (Unreal keeps another order of the same numbers: the lumps fall elsewhere, their size and depth are the same)
static const int P0[256] = {151, 160, 137, 91,	90,	 15,  131, 13,	201, 95,  96,  53,	194, 233, 7,   225, 140, 36,  103, 30,	69,	 142, 8,   99,	37,	 240,
							21,	 10,  23,  190, 6,	 148, 247, 120, 234, 75,  0,   26,	197, 62,  94,  252, 219, 203, 117, 35,	11,	 32,  57,  177, 33,	 88,
							237, 149, 56,  87,	174, 20,  125, 136, 171, 168, 68,  175, 74,	 165, 71,  134, 139, 48,  27,  166, 77,	 146, 158, 231, 83,	 111,
							229, 122, 60,  211, 133, 230, 220, 105, 92,	 41,  55,  46,	245, 40,  244, 102, 143, 54,  65,  25,	63,	 161, 1,   216, 80,	 73,
							209, 76,  132, 187, 208, 89,  18,  169, 200, 196, 135, 130, 116, 188, 159, 86,	164, 100, 109, 198, 173, 186, 3,   64,	52,	 217,
							226, 250, 124, 123, 5,	 202, 38,  147, 118, 126, 255, 82,	85,	 212, 207, 206, 59,	 227, 47,  16,	58,	 17,  182, 189, 28,	 42,
							223, 183, 170, 213, 119, 248, 152, 2,	44,	 154, 163, 70,	221, 153, 101, 155, 167, 43,  172, 9,	129, 22,  39,  253, 19,	 98,
							108, 110, 79,  113, 224, 232, 178, 185, 112, 104, 218, 246, 97,	 228, 251, 34,	242, 193, 238, 210, 144, 12,  191, 179, 162, 241,
							81,	 51,  145, 235, 249, 14,  239, 107, 49,	 192, 214, 31,	181, 199, 106, 157, 184, 84,  204, 176, 115, 121, 50,  45,	127, 4,
							150, 254, 138, 236, 205, 93,  222, 114, 67,	 29,  24,  72,	243, 141, 128, 195, 78,	 66,  215, 61,	156, 180};
static inline int Pm(int I) { return P0[I & 255]; }
static inline float Sm(float X) { return X * X * X * (X * (X * 6 - 15) + 10); }
static inline float L(float A, float B, float F) { return A + (B - A) * F; }
static inline float G2(int H, float X, float Y)
{
	switch (H & 7)
	{
	case 0:
		return X;
	case 1:
		return X + Y;
	case 2:
		return Y;
	case 3:
		return -X + Y;
	case 4:
		return -X;
	case 5:
		return -X - Y;
	case 6:
		return -Y;
	default:
		return X - Y;
	}
}
static inline float G3(int H, float X, float Y, float Z)
{
	switch (H & 15)
	{
	case 0:
		return X + Z;
	case 1:
		return X + Y;
	case 2:
		return Y + Z;
	case 3:
		return -X + Y;
	case 4:
		return -X + Z;
	case 5:
		return -X - Y;
	case 6:
		return -Y + Z;
	case 7:
		return X - Y;
	case 8:
		return X - Z;
	case 9:
		return Y - Z;
	case 10:
		return -X - Z;
	case 11:
		return -Y - Z;
	case 12:
		return X + Y;
	case 13:
		return -X + Y;
	case 14:
		return -Y + Z;
	default:
		return -Y - Z;
	}
}
float FMath::PerlinNoise1D(float X)
{
	float F = floorf(X);
	int I = (int)F;
	X -= F;
	auto G = [](int H, float V) { return (H & 1) ? V : -V; };
	return 2.0f * L(G(Pm(I), X), G(Pm(I + 1), X - 1), Sm(X));
}
float FMath::PerlinNoise2D(const FVector2D& P)
{
	float Fx = floorf((float)P.X), Fy = floorf((float)P.Y);
	int X = (int)Fx & 255, Y = (int)Fy & 255;
	float x = (float)P.X - Fx, y = (float)P.Y - Fy;
	int AA = Pm(X) + Y, AB = AA + 1, BA = Pm(X + 1) + Y, BB = BA + 1;
	float U = Sm(x), V = Sm(y);
	return L(L(G2(Pm(AA), x, y), G2(Pm(BA), x - 1, y), U), L(G2(Pm(AB), x, y - 1), G2(Pm(BB), x - 1, y - 1), U), V);
}
float FMath::PerlinNoise3D(const FVector& P)
{
	float Fx = (float)floor(P.X), Fy = (float)floor(P.Y), Fz = (float)floor(P.Z);
	int X = (int)Fx & 255, Y = (int)Fy & 255, Z = (int)Fz & 255;
	float x = (float)(P.X - Fx), y = (float)(P.Y - Fy), z = (float)(P.Z - Fz);
	int A = Pm(X) + Y, AA = Pm(A) + Z, AB = Pm(A + 1) + Z, B = Pm(X + 1) + Y, BA = Pm(B) + Z, BB = Pm(B + 1) + Z;
	float U = Sm(x), V = Sm(y), W = Sm(z);
	return 0.97f * L(L(L(G3(Pm(AA), x, y, z), G3(Pm(BA), x - 1, y, z), U), L(G3(Pm(AB), x, y - 1, z), G3(Pm(BB), x - 1, y - 1, z), U), V),
					 L(L(G3(Pm(AA + 1), x, y, z - 1), G3(Pm(BA + 1), x - 1, y, z - 1), U),
					   L(G3(Pm(AB + 1), x, y - 1, z - 1), G3(Pm(BB + 1), x - 1, y - 1, z - 1), U), V),
					 W);
}
// ---- JSON
struct PJ
{
	const char* C;
	void W()
	{
		while (*C == ' ' || *C == '\n' || *C == '\r' || *C == '\t') ++C;
	}
	std::string Str()
	{
		std::string O;
		++C;
		while (*C && *C != '"')
		{
			if (*C == '\\')
			{
				++C;
				switch (*C)
				{
				case 'n':
					O += '\n';
					break;
				case 't':
					O += '\t';
					break;
				case 'u':
				{
					unsigned V = (unsigned)strtoul(std::string(C + 1, 4).c_str(), nullptr, 16);
					C += 4;
					if (V < 0x80)
						O += (char)V;
					else if (V < 0x800)
					{
						O += (char)(0xC0 | V >> 6);
						O += (char)(0x80 | (V & 63));
					}
					else
					{
						O += (char)(0xE0 | V >> 12);
						O += (char)(0x80 | ((V >> 6) & 63));
						O += (char)(0x80 | (V & 63));
					}
					break;
				}
				default:
					O += *C;
				}
				++C;
			}
			else
				O += *C++;
		}
		++C;
		return O;
	}
	TSharedPtr<FJsonValue> Val()
	{
		W();
		auto V = MakeShared<FJsonValue>();
		if (*C == '{')
		{
			V->K = 5;
			V->Obj = MakeShared<FJsonObject>();
			++C;
			W();
			while (*C != '}')
			{
				std::string N = Str();
				W();
				++C;
				auto X = Val();
				V->Obj->Values.Add(FString(N), X);
				W();
				if (*C == ',')
				{
					++C;
					W();
				}
			}
			++C;
		}
		else if (*C == '[')
		{
			V->K = 4;
			++C;
			W();
			while (*C != ']')
			{
				V->Arr.Add(Val());
				W();
				if (*C == ',')
				{
					++C;
					W();
				}
			}
			++C;
		}
		else if (*C == '"')
		{
			V->K = 3;
			V->Str = FString(Str());
		}
		else if (*C == 't')
		{
			V->K = 2;
			V->B = true;
			C += 4;
		}
		else if (*C == 'f')
		{
			V->K = 2;
			C += 5;
		}
		else if (*C == 'n')
		{
			V->K = 0;
			C += 4;
		}
		else
		{
			char* E;
			V->K = 1;
			V->N = strtod(C, &E);
			C = E == C ? C + 1 : E;
		}
		return V;
	}
};
bool FJsonSerializer::Deserialize(const TSharedPtr<TJsonReader<>>& R, TSharedPtr<FJsonObject>& Out)
{
	PJ P{R->Text.S.c_str()};
	auto V = P.Val();
	Out = V->Obj;
	return Out.IsValid();
}
