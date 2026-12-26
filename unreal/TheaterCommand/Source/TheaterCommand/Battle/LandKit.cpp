#include "Battle/LandKit.h"

#include "Battle/Fates.h"
#include "Battle/LandDay.h"
#include "Battle/WorldClimate.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <tuple>
#include <unordered_map>

namespace LandKit
{
	namespace
	{
		constexpr double Pi = 3.14159265358979323846;
		constexpr double Rad = Pi / 180.0;

		double Clamp(double X, double Lo, double Hi) { return X < Lo ? Lo : X > Hi ? Hi : X; }
		double Lerp(double A, double B, double T) { return A + (B - A) * T; }
		double Smooth(double E0, double E1, double X)
		{
			const double T = Clamp((X - E0) / (E1 - E0), 0.0, 1.0);
			return T * T * (3.0 - 2.0 * T);
		}
		/** An angle the short way round, in (-pi, pi]. */
		double Wrap(double A)
		{
			A = std::fmod(A + Pi, 2.0 * Pi);
			if (A < 0.0)
			{
				A += 2.0 * Pi;
			}
			return A - Pi;
		}
		double WrapDeg(double A) { return Wrap(A * Rad) / Rad; }

		/** A fixed number from a few whole numbers: the same on every machine (looks only, never the battle's luck). */
		uint64_t Mix(uint64_t A, uint64_t B = 0, uint64_t C = 0)
		{
			uint64_t H = 0x9E3779B97F4A7C15ull ^ (A * 0xBF58476D1CE4E5B9ull);
			H ^= B + 0x94D049BB133111EBull + (H << 6) + (H >> 2);
			H ^= C + 0x2545F4914F6CDD1Dull + (H << 6) + (H >> 2);
			H ^= H >> 31;
			H *= 0xD6E8FEB86659FD93ull;
			H ^= H >> 32;
			return H;
		}
		double Unit01(uint64_t H) { return static_cast<double>(H >> 11) * (1.0 / 9007199254740992.0); }

		/** The near triangles boxed together for a round's cast (Body::Runs). */
		constexpr size_t TriangleRun = 64;
	}

	// ---------------------------------------------------------------------------------------------------------------
	// Small maths.

	double V3::Length() const { return std::sqrt(X * X + Y * Y + Z * Z); }

	V3 V3::Unit(const V3& Otherwise) const
	{
		const double L = Length();
		return L > 1e-12 ? V3(X / L, Y / L, Z / L) : Otherwise;
	}

	Quat Quat::Axis(const V3& A, double Radians)
	{
		const double S = std::sin(Radians * 0.5);
		return Quat(std::cos(Radians * 0.5), A.X * S, A.Y * S, A.Z * S);
	}

	Quat Quat::operator*(const Quat& O) const
	{
		return Quat(
			W * O.W - X * O.X - Y * O.Y - Z * O.Z,
			W * O.X + X * O.W + Y * O.Z - Z * O.Y,
			W * O.Y - X * O.Z + Y * O.W + Z * O.X,
			W * O.Z + X * O.Y - Y * O.X + Z * O.W);
	}

	V3 Quat::Rotate(const V3& P) const
	{
		// p + 2w (q x p) + 2 q x (q x p), for a unit q: the same as q p q*.
		const V3 Q(X, Y, Z);
		const V3 T = Q.Cross(P) * 2.0;
		return P + T * W + Q.Cross(T);
	}

	Quat Quat::Unit() const
	{
		const double L = std::sqrt(W * W + X * X + Y * Y + Z * Z);
		return L > 1e-12 ? Quat(W / L, X / L, Y / L, Z / L) : Quat();
	}

	Quat Quat::Scaled(double Share) const
	{
		if (Share >= 1.0)
		{
			return *this;
		}
		if (Share <= 0.0)
		{
			return Quat();
		}
		// Along the short way from no turn (the clips' turns are small but for a thrown turret: slerp it).
		Quat Q = W < 0.0 ? Quat(-W, -X, -Y, -Z) : *this;
		const double Half = std::acos(Clamp(Q.W, -1.0, 1.0));
		const double S = std::sin(Half);
		if (S < 1e-9)
		{
			return Quat();
		}
		const V3 A(Q.X / S, Q.Y / S, Q.Z / S);
		return Quat::Axis(A, 2.0 * Half * Share);
	}

	Xf Xf::operator*(const Xf& Child) const
	{
		Xf Out;
		Out.Q = (Q * Child.Q).Unit();
		Out.T = Q.Rotate(Child.T) + T;
		return Out;
	}

	V3 Place::Point(const V3& Local) const { return At + Swap(Q.Rotate(Local)); }
	V3 Place::Way(const V3& Local) const { return Swap(Q.Rotate(Local)); }

	// ---------------------------------------------------------------------------------------------------------------
	// JSON.

	struct Reader
	{
		Json& D;
		const char* P = nullptr;
		const char* E = nullptr;
		std::string Error;
		std::vector<uint32_t> Stack;
		int Depth = 0;

		explicit Reader(Json& InD) : D(InD) {}

		void Space()
		{
			while (P < E && (*P == ' ' || *P == '\n' || *P == '\r' || *P == '\t'))
			{
				++P;
			}
		}
		bool Fail(const char* Why)
		{
			if (Error.empty())
			{
				Error = Why;
			}
			return false;
		}
		static bool Digit(char C) { return C >= '0' && C <= '9'; }

		uint32_t Add(Json::Type Kind)
		{
			Json::Node N;
			N.Kind = Kind;
			D.Nodes.push_back(N);
			return static_cast<uint32_t>(D.Nodes.size() - 1);
		}

		static double Ten(int N)
		{
			static const double Exact[] = { 1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15,
				1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22 };
			return N <= 22 ? Exact[N] : std::pow(10.0, N);
		}

		/** A number as JSON writes one. The digits are gathered whole and scaled once: exact for the files' few
		 * significant figures, and several times quicker than strtod. */
		bool Number(double& Out)
		{
			bool bNegative = false;
			if (P < E && *P == '-')
			{
				bNegative = true;
				++P;
			}
			if (P >= E || !Digit(*P))
			{
				return Fail("a number expected");
			}
			uint64_t Mantissa = 0;
			int Kept = 0, Scale = 0;
			while (P < E && Digit(*P))
			{
				if (Kept < 19)
				{
					Mantissa = Mantissa * 10 + static_cast<uint64_t>(*P - '0');
					if (Mantissa)
					{
						++Kept;
					}
				}
				else
				{
					++Scale;
				}
				++P;
			}
			if (P < E && *P == '.')
			{
				++P;
				if (P >= E || !Digit(*P))
				{
					return Fail("a digit expected after the point");
				}
				while (P < E && Digit(*P))
				{
					if (Kept < 19)
					{
						Mantissa = Mantissa * 10 + static_cast<uint64_t>(*P - '0');
						if (Mantissa)
						{
							++Kept;
						}
						--Scale;
					}
					++P;
				}
			}
			if (P < E && (*P == 'e' || *P == 'E'))
			{
				++P;
				int Sign = 1;
				if (P < E && (*P == '+' || *P == '-'))
				{
					Sign = *P == '-' ? -1 : 1;
					++P;
				}
				if (P >= E || !Digit(*P))
				{
					return Fail("a digit expected in the exponent");
				}
				int Exp = 0;
				while (P < E && Digit(*P))
				{
					Exp = std::min(Exp * 10 + (*P - '0'), 4000);
					++P;
				}
				Scale += Sign * Exp;
			}
			double V = static_cast<double>(Mantissa);
			if (Scale > 0)
			{
				V *= Ten(Scale);
			}
			else if (Scale < 0)
			{
				V /= Ten(-Scale);
			}
			Out = bNegative ? -V : V;
			return true;
		}

		static void PutUtf8(std::string& S, uint32_t C)
		{
			if (C < 0x80)
			{
				S.push_back(static_cast<char>(C));
			}
			else if (C < 0x800)
			{
				S.push_back(static_cast<char>(0xC0 | (C >> 6)));
				S.push_back(static_cast<char>(0x80 | (C & 0x3F)));
			}
			else if (C < 0x10000)
			{
				S.push_back(static_cast<char>(0xE0 | (C >> 12)));
				S.push_back(static_cast<char>(0x80 | ((C >> 6) & 0x3F)));
				S.push_back(static_cast<char>(0x80 | (C & 0x3F)));
			}
			else
			{
				S.push_back(static_cast<char>(0xF0 | (C >> 18)));
				S.push_back(static_cast<char>(0x80 | ((C >> 12) & 0x3F)));
				S.push_back(static_cast<char>(0x80 | ((C >> 6) & 0x3F)));
				S.push_back(static_cast<char>(0x80 | (C & 0x3F)));
			}
		}

		bool Hex4(uint32_t& Out)
		{
			if (E - P < 4)
			{
				return Fail("a short \\u escape");
			}
			Out = 0;
			for (int I = 0; I < 4; ++I)
			{
				const char C = *P++;
				Out <<= 4;
				if (C >= '0' && C <= '9') Out |= static_cast<uint32_t>(C - '0');
				else if (C >= 'a' && C <= 'f') Out |= static_cast<uint32_t>(C - 'a' + 10);
				else if (C >= 'A' && C <= 'F') Out |= static_cast<uint32_t>(C - 'A' + 10);
				else return Fail("a bad \\u escape");
			}
			return true;
		}

		bool Text(uint32_t& OutFirst, uint32_t& OutLength)
		{
			++P; // the opening quote
			std::string& S = D.Strings;
			const size_t First = S.size();
			for (;;)
			{
				const char* Run = P;
				while (P < E && *P != '"' && *P != '\\')
				{
					++P;
				}
				S.append(Run, static_cast<size_t>(P - Run));
				if (P >= E)
				{
					return Fail("a string not closed");
				}
				if (*P == '"')
				{
					++P;
					break;
				}
				++P; // the backslash
				if (P >= E)
				{
					return Fail("a string not closed");
				}
				const char C = *P++;
				switch (C)
				{
				case '"': S.push_back('"'); break;
				case '\\': S.push_back('\\'); break;
				case '/': S.push_back('/'); break;
				case 'b': S.push_back('\b'); break;
				case 'f': S.push_back('\f'); break;
				case 'n': S.push_back('\n'); break;
				case 'r': S.push_back('\r'); break;
				case 't': S.push_back('\t'); break;
				case 'u':
				{
					uint32_t Code = 0;
					if (!Hex4(Code))
					{
						return false;
					}
					if (Code >= 0xD800 && Code < 0xDC00 && E - P >= 6 && P[0] == '\\' && P[1] == 'u')
					{
						P += 2;
						uint32_t Low = 0;
						if (!Hex4(Low))
						{
							return false;
						}
						Code = 0x10000 + ((Code - 0xD800) << 10) + (Low - 0xDC00);
					}
					PutUtf8(S, Code);
					break;
				}
				default: return Fail("a bad escape");
				}
			}
			OutFirst = static_cast<uint32_t>(First);
			OutLength = static_cast<uint32_t>(S.size() - First);
			return true;
		}

		bool Literal(const char* Word)
		{
			const size_t L = std::strlen(Word);
			if (static_cast<size_t>(E - P) < L || std::memcmp(P, Word, L) != 0)
			{
				return Fail("an unknown word");
			}
			P += L;
			return true;
		}

		bool Value(uint32_t& Out)
		{
			Space();
			if (P >= E)
			{
				return Fail("the text ends early");
			}
			const char C = *P;
			if (C == '{' || C == '[')
			{
				if (++Depth > 200)
				{
					return Fail("nested too deep");
				}
				const bool bOk = C == '{' ? Object(Out) : List(Out);
				--Depth;
				return bOk;
			}
			if (C == '"')
			{
				Out = Add(Json::Type::String);
				uint32_t A = 0, B = 0;
				if (!Text(A, B))
				{
					return false;
				}
				D.Nodes[Out].A = A;
				D.Nodes[Out].B = B;
				return true;
			}
			if (C == 't' || C == 'f')
			{
				Out = Add(Json::Type::Bool);
				D.Nodes[Out].Flag = C == 't';
				return Literal(C == 't' ? "true" : "false");
			}
			if (C == 'n')
			{
				Out = Add(Json::Type::Null);
				return Literal("null");
			}
			double V = 0.0;
			if (!Number(V))
			{
				return false;
			}
			Out = Add(Json::Type::Number);
			D.Nodes[Out].Number = V;
			return true;
		}

		bool List(uint32_t& Out)
		{
			++P;
			Out = Add(Json::Type::Array);
			Space();
			if (P < E && *P == ']')
			{
				++P;
				return true;
			}
			// A list of plain numbers (the meshes' points, normals, paints and triangles; the tracks' kept points) is
			// read straight into the number list; one that turns out to hold anything else is read again the long way.
			if (P < E && (*P == '-' || Digit(*P)))
			{
				const char* Back = P;
				const size_t First = D.NumberList.size();
				bool bAll = false;
				for (;;)
				{
					double V = 0.0;
					if (!Number(V))
					{
						break;
					}
					D.NumberList.push_back(V);
					Space();
					if (P < E && *P == ',')
					{
						++P;
						Space();
						if (P < E && (*P == '-' || Digit(*P)))
						{
							continue;
						}
						break;
					}
					if (P < E && *P == ']')
					{
						++P;
						bAll = true;
					}
					break;
				}
				if (bAll)
				{
					D.Nodes[Out].bNumbers = true;
					D.Nodes[Out].A = static_cast<uint32_t>(First);
					D.Nodes[Out].B = static_cast<uint32_t>(D.NumberList.size() - First);
					return true;
				}
				D.NumberList.resize(First);
				P = Back;
				Error.clear();
			}
			const size_t Base = Stack.size();
			for (;;)
			{
				uint32_t Child = 0;
				if (!Value(Child))
				{
					return false;
				}
				Stack.push_back(Child);
				Space();
				if (P < E && *P == ',')
				{
					++P;
					continue;
				}
				if (P < E && *P == ']')
				{
					++P;
					break;
				}
				return Fail("a list not closed");
			}
			D.Nodes[Out].A = static_cast<uint32_t>(D.Kids.size());
			D.Nodes[Out].B = static_cast<uint32_t>(Stack.size() - Base);
			D.Kids.insert(D.Kids.end(), Stack.begin() + static_cast<std::ptrdiff_t>(Base), Stack.end());
			Stack.resize(Base);
			return true;
		}

		bool Object(uint32_t& Out)
		{
			++P;
			Out = Add(Json::Type::Object);
			Space();
			if (P < E && *P == '}')
			{
				++P;
				return true;
			}
			const size_t Base = Stack.size();
			for (;;)
			{
				Space();
				if (P >= E || *P != '"')
				{
					return Fail("a field name expected");
				}
				const uint32_t Key = Add(Json::Type::String);
				uint32_t A = 0, B = 0;
				if (!Text(A, B))
				{
					return false;
				}
				D.Nodes[Key].A = A;
				D.Nodes[Key].B = B;
				Space();
				if (P >= E || *P != ':')
				{
					return Fail("a colon expected");
				}
				++P;
				uint32_t Child = 0;
				if (!Value(Child))
				{
					return false;
				}
				Stack.push_back(Key);
				Stack.push_back(Child);
				Space();
				if (P < E && *P == ',')
				{
					++P;
					continue;
				}
				if (P < E && *P == '}')
				{
					++P;
					break;
				}
				return Fail("an object not closed");
			}
			D.Nodes[Out].A = static_cast<uint32_t>(D.Kids.size());
			D.Nodes[Out].B = static_cast<uint32_t>((Stack.size() - Base) / 2);
			D.Kids.insert(D.Kids.end(), Stack.begin() + static_cast<std::ptrdiff_t>(Base), Stack.end());
			Stack.resize(Base);
			return true;
		}
	};

	bool Json::Parse(const std::string& Source, std::string& OutError)
	{
		Nodes.clear();
		Kids.clear();
		NumberList.clear();
		Strings.clear();
		Nodes.reserve(Source.size() / 16 + 16);
		NumberList.reserve(Source.size() / 6 + 16);
		Reader R(*this);
		R.P = Source.data();
		R.E = Source.data() + Source.size();
		uint32_t Top = 0;
		if (!R.Value(Top))
		{
			char Where[64];
			std::snprintf(Where, sizeof(Where), " (at byte %lld)", static_cast<long long>(R.P - Source.data()));
			OutError = R.Error + Where;
			Nodes.clear();
			return false;
		}
		return true;
	}

	Json::Value Json::Root() const
	{
		Value V;
		V.Doc = this;
		V.Node = 0;
		if (Nodes.empty())
		{
			V.Doc = nullptr;
		}
		return V;
	}

	Json::Type Json::Value::Kind() const
	{
		if (!Doc)
		{
			return Type::Null;
		}
		return Sub >= 0 ? Type::Number : Doc->Nodes[Node].Kind;
	}

	double Json::Value::Num(double Default) const
	{
		if (!Doc)
		{
			return Default;
		}
		const Json::Node& N = Doc->Nodes[Node];
		if (Sub >= 0)
		{
			return Doc->NumberList[N.A + static_cast<size_t>(Sub)];
		}
		return N.Kind == Type::Number ? N.Number : N.Kind == Type::Bool ? (N.Flag ? 1.0 : 0.0) : Default;
	}

	int Json::Value::Int(int Default) const
	{
		const Type K = Kind();
		return K == Type::Number || K == Type::Bool ? static_cast<int>(std::lround(Num())) : Default;
	}

	bool Json::Value::Truth(bool Default) const
	{
		const Type K = Kind();
		return K == Type::Bool || K == Type::Number ? Num() != 0.0 : Default;
	}

	std::string Json::Value::Str(const char* Default) const
	{
		if (Kind() != Type::String)
		{
			return Default;
		}
		const Json::Node& N = Doc->Nodes[Node];
		return Doc->Strings.substr(N.A, N.B);
	}

	bool Json::Value::Is(const char* Text) const
	{
		if (Kind() != Type::String)
		{
			return false;
		}
		const Json::Node& N = Doc->Nodes[Node];
		return std::strlen(Text) == N.B && std::memcmp(Doc->Strings.data() + N.A, Text, N.B) == 0;
	}

	size_t Json::Value::Count() const
	{
		const Type K = Kind();
		return K == Type::Array || K == Type::Object ? Doc->Nodes[Node].B : 0;
	}

	Json::Value Json::Value::operator[](const char* Key) const
	{
		Value Out;
		if (Kind() != Type::Object)
		{
			return Out;
		}
		const Json::Node& N = Doc->Nodes[Node];
		const size_t L = std::strlen(Key);
		for (uint32_t I = 0; I < N.B; ++I)
		{
			const Json::Node& Name = Doc->Nodes[Doc->Kids[N.A + 2 * I]];
			if (Name.B == L && std::memcmp(Doc->Strings.data() + Name.A, Key, L) == 0)
			{
				Out.Doc = Doc;
				Out.Node = Doc->Kids[N.A + 2 * I + 1];
				return Out;
			}
		}
		return Out;
	}

	Json::Value Json::Value::At(size_t Index) const
	{
		Value Out;
		const Type K = Kind();
		if (K != Type::Array && K != Type::Object)
		{
			return Out;
		}
		const Json::Node& N = Doc->Nodes[Node];
		if (Index >= N.B)
		{
			return Out;
		}
		Out.Doc = Doc;
		if (N.bNumbers)
		{
			Out.Node = Node;
			Out.Sub = static_cast<int64_t>(Index);
		}
		else
		{
			Out.Node = Doc->Kids[N.A + (K == Type::Object ? 2 * Index + 1 : Index)];
		}
		return Out;
	}

	std::string Json::Value::Name(size_t Index) const
	{
		if (Kind() != Type::Object || Index >= Count())
		{
			return std::string();
		}
		const Json::Node& N = Doc->Nodes[Node];
		const Json::Node& Key = Doc->Nodes[Doc->Kids[N.A + 2 * Index]];
		return Doc->Strings.substr(Key.A, Key.B);
	}

	namespace
	{
		template <typename T>
		bool NumbersOf(const Json::Value& V, std::vector<T>& Out)
		{
			Out.clear();
			if (!V.IsArray())
			{
				return false;
			}
			const size_t N = V.Count();
			Out.reserve(N);
			for (size_t I = 0; I < N; ++I)
			{
				const Json::Value Item = V.At(I);
				if (!Item.IsNumber())
				{
					Out.clear();
					return false;
				}
				Out.push_back(static_cast<T>(Item.Num()));
			}
			return true;
		}
	}

	bool Json::Value::Numbers(std::vector<double>& Out) const
	{
		if (Kind() == Type::Array && Doc->Nodes[Node].bNumbers)
		{
			const Json::Node& N = Doc->Nodes[Node];
			Out.assign(Doc->NumberList.begin() + N.A, Doc->NumberList.begin() + N.A + N.B);
			return true;
		}
		return NumbersOf(*this, Out);
	}

	bool Json::Value::Numbers(std::vector<float>& Out) const
	{
		if (Kind() == Type::Array && Doc->Nodes[Node].bNumbers)
		{
			const Json::Node& N = Doc->Nodes[Node];
			Out.resize(N.B);
			for (uint32_t I = 0; I < N.B; ++I)
			{
				Out[I] = static_cast<float>(Doc->NumberList[N.A + I]);
			}
			return true;
		}
		return NumbersOf(*this, Out);
	}

	bool Json::Value::Numbers(std::vector<int>& Out) const
	{
		if (Kind() == Type::Array && Doc->Nodes[Node].bNumbers)
		{
			const Json::Node& N = Doc->Nodes[Node];
			Out.resize(N.B);
			for (uint32_t I = 0; I < N.B; ++I)
			{
				Out[I] = static_cast<int>(std::lround(Doc->NumberList[N.A + I]));
			}
			return true;
		}
		return NumbersOf(*this, Out);
	}

	// ---------------------------------------------------------------------------------------------------------------
	// The battle model.

	namespace
	{
		struct Lin
		{
			double R = 0.0, G = 0.0, B = 0.0;
			Lin() = default;
			Lin(double InR, double InG, double InB) : R(InR), G(InG), B(InB) {}
			Lin operator*(double S) const { return Lin(R * S, G * S, B * S); }
			Lin operator+(const Lin& O) const { return Lin(R + O.R, G + O.G, B + O.B); }
		};
		Lin Mix(const Lin& A, const Lin& B, double T) { return Lin(Lerp(A.R, B.R, T), Lerp(A.G, B.G, T), Lerp(A.B, B.B, T)); }
		double ToLinear(double C255)
		{
			const double C = C255 / 255.0;
			return C <= 0.04045 ? C / 12.92 : std::pow((C + 0.055) / 1.055, 2.4);
		}
		uint8_t ToPicture(double L)
		{
			L = Clamp(L, 0.0, 1.0);
			const double C = L <= 0.0031308 ? L * 12.92 : 1.055 * std::pow(L, 1.0 / 2.4) - 0.055;
			return static_cast<uint8_t>(std::lround(Clamp(C * 255.0, 0.0, 255.0)));
		}
		Lin FromPicture(double R, double G, double B) { return Lin(ToLinear(R), ToLinear(G), ToLinear(B)); }
		Lin FromHex(const std::string& Hex)
		{
			unsigned V = 0x808080;
			if (Hex.size() >= 6)
			{
				V = static_cast<unsigned>(std::strtoul(Hex.substr(Hex.size() - 6).c_str(), nullptr, 16));
			}
			return FromPicture((V >> 16) & 255, (V >> 8) & 255, V & 255);
		}
		V3 ReadV3(const Json::Value& V, const V3& Otherwise = V3())
		{
			return V.IsArray() && V.Count() >= 3 ? V3(V.At(0).Num(), V.At(1).Num(), V.At(2).Num()) : Otherwise;
		}

		/** A smooth noise in space (value noise on a lattice), 0 to 1: the camouflage's blotches, chipped paint, soot. */
		double Lattice(int64_t X, int64_t Y, int64_t Z, uint64_t Seed)
		{
			return Unit01(Mix(static_cast<uint64_t>(X) * 73856093ull, static_cast<uint64_t>(Y) * 19349663ull,
				(static_cast<uint64_t>(Z) * 83492791ull) ^ Seed));
		}
		double Noise(const V3& P, uint64_t Seed)
		{
			const double FX = std::floor(P.X), FY = std::floor(P.Y), FZ = std::floor(P.Z);
			const int64_t X = static_cast<int64_t>(FX), Y = static_cast<int64_t>(FY), Z = static_cast<int64_t>(FZ);
			const double U = Smooth(0.0, 1.0, P.X - FX), V = Smooth(0.0, 1.0, P.Y - FY), W = Smooth(0.0, 1.0, P.Z - FZ);
			double C[2][2][2];
			for (int I = 0; I < 2; ++I)
			{
				for (int J = 0; J < 2; ++J)
				{
					for (int K = 0; K < 2; ++K)
					{
						C[I][J][K] = Lattice(X + I, Y + J, Z + K, Seed);
					}
				}
			}
			const double X00 = Lerp(C[0][0][0], C[1][0][0], U), X10 = Lerp(C[0][1][0], C[1][1][0], U);
			const double X01 = Lerp(C[0][0][1], C[1][0][1], U), X11 = Lerp(C[0][1][1], C[1][1][1], U);
			return Lerp(Lerp(X00, X10, V), Lerp(X01, X11, V), W);
		}
		/** Two octaves, a little stretched along the hull (sprayed blotches run more along a vehicle than up it), each
		 * blotch about half a metre across: big enough to break up her outline at a few hundred metres. */
		double Blotch(const V3& P, uint64_t Seed)
		{
			const V3 Q(P.X * 0.75, P.Y * 1.0, P.Z * 1.15);
			return 0.68 * Noise(Q * 1.8, Seed) + 0.32 * Noise(Q * 4.2, Seed + 7);
		}

		bool IsLinkName(const std::string& N)
		{
			if (N.size() < 9 || N.compare(0, 6, "track_") != 0 || (N[6] != 'l' && N[6] != 'r') || N[7] != '.')
			{
				return false;
			}
			for (size_t I = 8; I < N.size(); ++I)
			{
				if (N[I] < '0' || N[I] > '9')
				{
					return false;
				}
			}
			return true;
		}
		bool IsTrackName(const std::string& N) { return N == "track_l" || N == "track_r"; }

		PartKind KindOf(const std::string& K)
		{
			if (K == "root") return PartKind::Root;
			if (K == "turn") return PartKind::Turn;
			if (K == "spin") return PartKind::Spin;
			if (K == "slide") return PartKind::Slide;
			if (K == "free") return PartKind::Free;
			return PartKind::Fixed;
		}

		/** The month's row of a list of rows (from and to both counted in; a row with neither holds every month), or a null. */
		Json::Value RowFor(const Json::Value& Rows, const std::string& Key)
		{
			for (size_t I = 0; Rows.IsArray() && I < Rows.Count(); ++I)
			{
				const Json::Value Row = Rows.At(I);
				const std::string From = Row["from"].Str(""), To = Row["to"].Str("");
				if ((From.empty() || From <= Key) && (To.empty() || Key <= To))
				{
					return Row;
				}
			}
			return Json::Value();
		}
		/** The month's row of a model's swaps.by_month, or a null. */
		Json::Value MonthRow(const Json::Value& Swaps, const std::string& Key) { return RowFor(Swaps["by_month"], Key); }
		/** A row's choice for one swap: a name, or a mix's "one" (the face a game showing one look a unit takes). */
		std::string ChoiceIn(const Json::Value& Row, const std::string& Swap)
		{
			const Json::Value C = Row[Swap];
			return C.IsString() ? C.Str() : C["one"].Str("");
		}
		/** The first choice a list of rows names for one swap, whatever their months (Dress::bAnyYear: the first coat her
		 * file gives stands in every year), or "". */
		std::string FirstChoice(const Json::Value& Rows, const std::string& Swap)
		{
			for (size_t I = 0; Rows.IsArray() && I < Rows.Count(); ++I)
			{
				const std::string Choice = ChoiceIn(Rows.At(I), Swap);
				if (!Choice.empty())
				{
					return Choice;
				}
			}
			return std::string();
		}

		/** Piecewise straight between keys (times T, Width numbers a key in V), at time X; Out gets Width numbers. */
		void Sample(const std::vector<float>& T, const std::vector<float>& V, size_t Width, double X, double* Out)
		{
			const size_t N = T.size();
			if (N == 0)
			{
				return;
			}
			if (X <= T[0] || N == 1)
			{
				for (size_t I = 0; I < Width; ++I) Out[I] = V[I];
				return;
			}
			if (X >= T[N - 1])
			{
				for (size_t I = 0; I < Width; ++I) Out[I] = V[(N - 1) * Width + I];
				return;
			}
			// (a time just short of the last key can round up to it as a float, and upper_bound then gives the end)
			const size_t Hi = std::min(N - 1, static_cast<size_t>(std::upper_bound(T.begin(), T.end(), static_cast<float>(X)) - T.begin()));
			const size_t Lo = Hi - 1;
			const double Span = static_cast<double>(T[Hi]) - T[Lo];
			const double U = Span > 1e-9 ? (X - T[Lo]) / Span : 0.0;
			for (size_t I = 0; I < Width; ++I)
			{
				Out[I] = Lerp(V[Lo * Width + I], V[Hi * Width + I], U);
			}
		}
		Quat SampleRot(const ClipTrack& K, double X)
		{
			double Q[4] = { 1.0, 0.0, 0.0, 0.0 };
			// (keys a few hundredths of a second apart: a straight blend of the four numbers, kept to one hemisphere,
			// then made a unit again, is a slerp to well under a hundredth of a degree)
			const size_t N = K.RotT.size();
			if (N >= 2 && X > K.RotT[0] && X < K.RotT[N - 1])
			{
				const size_t Hi = std::min(N - 1, static_cast<size_t>(std::upper_bound(K.RotT.begin(), K.RotT.end(), static_cast<float>(X)) - K.RotT.begin()));
				const size_t Lo = Hi - 1;
				const double Span = static_cast<double>(K.RotT[Hi]) - K.RotT[Lo];
				const double U = Span > 1e-9 ? (X - K.RotT[Lo]) / Span : 0.0;
				double Dot = 0.0;
				for (size_t I = 0; I < 4; ++I) Dot += static_cast<double>(K.Rot[Lo * 4 + I]) * K.Rot[Hi * 4 + I];
				const double Sign = Dot < 0.0 ? -1.0 : 1.0;
				for (size_t I = 0; I < 4; ++I) Q[I] = Lerp(K.Rot[Lo * 4 + I], Sign * K.Rot[Hi * 4 + I], U);
			}
			else
			{
				Sample(K.RotT, K.Rot, 4, X, Q);
			}
			return Quat(Q[0], Q[1], Q[2], Q[3]).Unit();
		}

		/** The Americans' olive drab and its two darker tones, as the vehicles' files and NationCoat have them, brought back
		 * toward the paint they stand for (the army's No. 9, as light as they are): two thirds of the way by day, more where
		 * the picture keeps more colour than they were mixed for (Dress::ColourKept), all of it with the sun at its lowest. The desert's pale coats are
		 * brought down to its sand there. Any other paint is let be. */
		void CalmCoat(Lin& Paint, double Kept)
		{
			if (Kept <= 0.0) return;
			// (the olive drab a good half of the way under any sun: its brown was laid on for the clean tanks of November. With the
			// mud, the dust and the rain's runs of the worn skin over it, the Americans' tanks came out red brown)
			const double Late = Clamp((Kept - CoatMixedFor) / (LandDay::ColourLow - CoatMixedFor), 0.0, 1.0);
			const double Drabber = Late + (1.0 - Late) * 0.65;
			for (const char* Hex : { "625024", "4D3F1C", "3B3015" })
			{
				const Lin Is = FromHex(Hex);
				if (std::fabs(Paint.R - Is.R) + std::fabs(Paint.G - Is.G) + std::fabs(Paint.B - Is.B) > 1e-9) continue;
				const auto Light = [](const Lin& Of) { return 0.2126 * Of.R + 0.7152 * Of.G + 0.0722 * Of.B; };
				const Lin Drab = FromHex("4B4732");
				Paint = Mix(Is, Drab * (Light(Is) / Light(Drab)), Drabber);
				return;
			}
			if (Kept <= CoatMixedFor) return;
			// (and the desert's two pale coats, the British light stone and the Germans' light brown of 1942: more than twice
			// as light as the sand they stand on they came out as white cars. A third lighter than the sand, their own hue; and the
			// red brown of the Germans' three colours, which came out as rust or orange under a low sun)
			static constexpr const char* Pale[][2] = { { "C9B88E", "A39468" }, { "7C7258", "655C42" }, { "B49B6C", "A08A5F" }, { "6F6042", "61543A" }, { "5C402C", "4E3D2E" } };
			for (const auto& Each : Pale)
			{
				const Lin Is = FromHex(Each[0]);
				if (std::fabs(Paint.R - Is.R) + std::fabs(Paint.G - Is.G) + std::fabs(Paint.B - Is.B) > 1e-9) continue;
				Paint = FromHex(Each[1]);
				return;
			}
		}

		/** The armies that fought beside the British in British kit. */
		bool Commonwealth(const std::string& Nation)
		{
			return Nation == "CAN" || Nation == "AUS" || Nation == "NZL" || Nation == "SAF" || Nation == "IND";
		}
		/** The nation's coat for a model that has none of its own (the lorry stands in for every army's). */
		bool NationCoat(const Dress& D, std::string& OutName, std::string& OutUpper, std::string& OutUpper2, std::string& OutShade)
		{
			if (D.Coat == "japan")
			{
				// A coat the rules picked (release 2, on its switch): Japan's khaki broken with earth brown, the family
				// her own Type 97 wears, a step darker (the art director, 25 November: the gun and the stand-ins beside
				// her read as a second army, a pea green by a straw khaki). The second colour goes where the file's
				// own blotches are, so the coat is broken and not one flat tone.
				OutName = "japan";
				OutUpper = "796C4F";
				OutUpper2 = "61523C";
				OutShade = "463E2D";
				return true;
			}
			if (D.Coat == "stone")
			{
				// The British Light Stone on any nation's vehicle, one colour all over: for the picture sheets only (the
				// art director's sheet of every nation's mark on a light coat, 26 November 2026). No rule picks it.
				OutName = "stone";
				OutUpper = "C9B88E";
				OutUpper2 = "C9B88E";
				OutShade = "7C7258";
				return true;
			}
			if (D.Terrain == "desert")
			{
				// On a desert field the lorry wears her owner's desert coat, as the tanks' files pick theirs there
				// (swaps.paint.by_ground; tools/battle-models/land tanks_ger.py and motorpool.py): the Germans' order of
				// March 1941 (brown-yellow, the grey-green blotched where the lorry's file lays them) to February 1942,
				// then that of March 1942 (light brown, grey) to May 1943; the British Light Stone and the Italians' own
				// sand khaki, one colour all over. Everyone else (the Americans' olive drab) as on any other ground.
				// (Dress::bAnyYear: the desert is the ground's coat, the first of the two, in every year)
				const int Key = D.Year * 12 + D.Month;
				if (D.Nation == "GER" && (D.bAnyYear || Key <= 1943 * 12 + 5))
				{
					const bool b41 = D.bAnyYear || Key <= 1942 * 12 + 2;
					OutName = b41 ? "desert41" : "desert42";
					OutUpper = b41 ? "A2814F" : "B49B6C";
					OutUpper2 = b41 ? "6B6243" : "7F7D72";
					OutShade = b41 ? "644F30" : "6F6042";
					return true;
				}
				// (and with bAnyYear the Commonwealth's armies, who fought there in the same coat)
				const bool bUK = D.Nation == "UK" || (D.bAnyYear && Commonwealth(D.Nation));
				if (bUK || D.Nation == "ITA")
				{
					OutName = bUK ? "stone" : "sand";
					OutUpper = bUK ? "C9B88E" : "8A7F5E";
					OutUpper2 = OutUpper;
					OutShade = bUK ? "7C7258" : "554E3A";
					return true;
				}
			}
			if (D.Nation == "USA")
			{
				// Olive drab, one colour all over (the camouflage file: a nation with one colour fills upper2 with upper),
				// leaning brown as the paint did (the art director's mend, 21 November 2026: the old 565C3A read lime in
				// the light). Written with about twice the colour wanted on the screen, since the ground's grade keeps
				// 0.48 of the middle tones' colour (her cut 5 read, item 7: 585139 landed blue-grey, 98,108,106); the
				// same coat as the American vehicles' files (tools/battle-models/land/motorpool.py).
				OutName = "olive drab";
				OutUpper = "625024";
				OutUpper2 = "625024";
				OutShade = "3B3015";
				return true;
			}
			if (D.Nation == "GER")
			{
				// Dark yellow from February 1943 with olive green blotches where the lorry's file lays them (grey before);
				// a dull ochre, not a bright sand (the art director's mend, 21 November 2026). Grey for the whole war
				// where no coat goes by the year (Dress::bAnyYear; her ruling of 26 November 2026).
				const bool bYellow = !D.bAnyYear && D.Year * 12 + D.Month >= 1943 * 12 + 2;
				OutName = bYellow ? "yellow" : "grey";
				OutUpper = bYellow ? "8E7E58" : "4E5459";
				OutUpper2 = bYellow ? "5A6240" : "3E4347";
				OutShade = bYellow ? "584E36" : "303437";
				return true;
			}
			return false;
		}
	}

	bool Model::RoofGun() const
	{
		const int I = PartIndex("roof_mg");
		return I >= 0 && Parts[static_cast<size_t>(I)].bShown;
	}

	int Model::PartIndex(const std::string& PartName) const
	{
		for (size_t I = 0; I < Parts.size(); ++I)
		{
			if (Parts[I].Name == PartName)
			{
				return static_cast<int>(I);
			}
		}
		return -1;
	}

	int Model::SocketIndex(const std::string& SocketName) const
	{
		for (size_t I = 0; I < Sockets.size(); ++I)
		{
			if (Sockets[I].Name == SocketName)
			{
				return static_cast<int>(I);
			}
		}
		return -1;
	}

	const Clip* Model::FindClip(const std::string& ClipName) const
	{
		const auto It = Clips.find(ClipName);
		return It == Clips.end() ? nullptr : &It->second;
	}

	namespace
	{
		/** One level of detail as the file has it (every point's part numbered in the full list of parts). */
		struct RawMesh
		{
			std::vector<float> Points, Facings;
			std::vector<int> Paints, Parts, Blend, SootIn, Wear;
			// (the modeller's later files, from the Tiger of 22 November: the third coat colour's blend2, the road dirt
			// dust and the pale haze on what looks up, 0 to 100 a point, and shade, how open a point is to the sky, 0 to 1)
			std::vector<int> Blend2, DustIn, Haze;
			std::vector<float> ShadeIn;
			bool bDust = false;
			// (the burnt coat, release 2, Dress::bBurntCoat: what a point's bare steel is left as once she has burnt out:
			// over 0 the pale ash of her paint lying on it, else rust. Empty with the coat off. CutAlong ends each at a line.)
			std::vector<float> Ash;
			// (release 2, the row "armourskin": each point's place on the model's sheet, two a point; empty without one)
			std::vector<float> Spots;
			// (release 2, the row "openhatches": what shows down an open hatch has a colour of its own, linear light, three a
			// point, which no coat, dust or mud changes; under 0, or past the list's end: a point as any other)
			std::vector<float> Own;
			std::vector<uint32_t> Triangles;
			size_t Count() const { return Paints.size(); }
			bool HasOwn(size_t K) const { return Own.size() >= (K + 1) * 3 && Own[K * 3] >= 0.0f; }
		};

		bool ReadRaw(const Json::Value& M, const std::vector<int>& PartNumbers, RawMesh& Out, std::string& OutError)
		{
			std::vector<int> Tri;
			if (!M["points"].Numbers(Out.Points) || !M["facings"].Numbers(Out.Facings) || !M["paints"].Numbers(Out.Paints)
				|| !M["triangles"].Numbers(Tri) || !M["part"].Numbers(Out.Parts))
			{
				OutError = "a mesh without points, facings, paints, triangles or parts";
				return false;
			}
			const size_t N = Out.Paints.size();
			if (Out.Points.size() != N * 3 || Out.Facings.size() != N * 3 || Out.Parts.size() != N || Tri.size() % 3 != 0)
			{
				OutError = "a mesh whose lists do not agree";
				return false;
			}
			M["blend"].Numbers(Out.Blend);
			M["soot"].Numbers(Out.SootIn);
			M["wear"].Numbers(Out.Wear);
			M["blend2"].Numbers(Out.Blend2);
			Out.bDust = M["dust"].Numbers(Out.DustIn) && Out.DustIn.size() == N;
			M["haze"].Numbers(Out.Haze);
			M["shade"].Numbers(Out.ShadeIn);
			Out.Blend.resize(N, 0);
			Out.SootIn.resize(N, 0);
			Out.Wear.resize(N, 0);
			Out.Blend2.resize(N, 0);
			Out.DustIn.resize(N, 0);
			Out.Haze.resize(N, 0);
			Out.ShadeIn.resize(N, 1.0f);
			Out.Triangles.resize(Tri.size());
			for (size_t I = 0; I < Tri.size(); ++I)
			{
				if (Tri[I] < 0 || static_cast<size_t>(Tri[I]) >= N)
				{
					OutError = "a triangle past the points";
					return false;
				}
				Out.Triangles[I] = static_cast<uint32_t>(Tri[I]);
			}
			// The far mesh numbers its parts without the track links (Tools/battle_vehicle.py): turn them into the full list's.
			for (int& P : Out.Parts)
			{
				if (P < 0 || static_cast<size_t>(P) >= PartNumbers.size())
				{
					OutError = "a point's part past the parts";
					return false;
				}
				P = PartNumbers[static_cast<size_t>(P)];
			}
			return true;
		}

		/** Lays a model's near mesh on its sheet (release 2, the row "armourskin"; the file is Tools/land_armour/unwrap.py's):
		 * every point given its place, the few points the sheet's cuts need added (each a copy of one of hers, in her own
		 * order, so a link's points still run in the file's), and those triangles' corners moved onto them. False, and
		 * nothing changed, where the bytes are not for this mesh. */
		bool LaySkin(RawMesh& R, const std::string& Bytes)
		{
			constexpr size_t Head = 8 + 6 * 4;
			uint32_t H[6] = {};
			if (Bytes.size() < Head || Bytes.compare(0, 8, std::string("TCSKIN1\0", 8)) != 0)
			{
				return false;
			}
			std::memcpy(H, Bytes.data() + 8, sizeof(H));
			const size_t N = R.Count(), Extra = H[2], Moved = H[3];
			if (H[0] != N || H[1] * static_cast<size_t>(3) != R.Triangles.size() || Extra > N * 4 || Moved > R.Triangles.size()
				|| Bytes.size() != Head + Extra * 4 + (N + Extra) * 4 + Moved * 8)
			{
				return false;
			}
			// (the triangles' own short check: 64 lanes side by side, folded into one)
			constexpr uint32_t Prime = 16777619u;
			std::array<uint32_t, 64> Lane;
			Lane.fill(2166136261u);
			const size_t Padded = (R.Triangles.size() + 63) / 64 * 64;
			for (size_t I = 0; I < Padded; ++I)
			{
				Lane[I % 64] = (Lane[I % 64] ^ (I < R.Triangles.size() ? R.Triangles[I] : 0u)) * Prime;
			}
			uint32_t Check = 2166136261u;
			for (const uint32_t L : Lane)
			{
				Check = (Check ^ L) * Prime;
			}
			if (Check != H[4])
			{
				return false;
			}
			std::vector<uint32_t> From(Extra), Corner(Moved), To(Moved);
			std::vector<uint16_t> Spot((N + Extra) * 2);
			const char* At = Bytes.data() + Head;
			auto Take = [&At](void* Into, size_t Size)
			{
				if (Size > 0)
				{
					std::memcpy(Into, At, Size);
				}
				At += Size;
			};
			Take(From.data(), Extra * 4);
			Take(Spot.data(), (N + Extra) * 4);
			Take(Corner.data(), Moved * 4);
			Take(To.data(), Moved * 4);
			for (size_t I = 0; I < Extra; ++I)
			{
				if (From[I] >= N)
				{
					return false;
				}
			}
			for (size_t I = 0; I < Moved; ++I)
			{
				if (Corner[I] >= R.Triangles.size() || To[I] >= N + Extra)
				{
					return false;
				}
			}
			for (const uint32_t F : From)
			{
				for (size_t K = 0; K < 3; ++K)
				{
					const float P = R.Points[F * 3 + K], Way = R.Facings[F * 3 + K];
					R.Points.push_back(P);
					R.Facings.push_back(Way);
				}
				for (std::vector<int>* List : { &R.Paints, &R.Parts, &R.Blend, &R.SootIn, &R.Wear, &R.Blend2, &R.DustIn, &R.Haze })
				{
					const int Own = (*List)[F];
					List->push_back(Own);
				}
				const float Open = R.ShadeIn[F];
				R.ShadeIn.push_back(Open);
			}
			R.Spots.resize((N + Extra) * 2);
			for (size_t I = 0; I < Spot.size(); ++I)
			{
				// (a point never seen has no place: the sheet's first corner, which is left plain)
				R.Spots[I] = Spot[I] == 65535 ? 0.0f : static_cast<float>(Spot[I]) / 65534.0f;
			}
			for (size_t I = 0; I < Moved; ++I)
			{
				R.Triangles[Corner[I]] = To[I];
			}
			return true;
		}

		/** The spots of a far shape's own sheet that are somebody's, as points of hers (LandFarSkin): each where it lies on her
		 * plain shape, with the paint, the second and third colours' shares that her near shape has there. */
		void SpotsAsPoints(const RawMesh& R, const LandFarSkin::Told& Told, const std::vector<LandFarSkin::Spot>& Spots, RawMesh& Out)
		{
			const size_t N = Spots.size();
			Out.Points.resize(N * 3);
			Out.Facings.resize(N * 3);
			Out.Paints.resize(N);
			Out.Parts.resize(N);
			Out.Blend.resize(N);
			Out.Blend2.resize(N);
			for (std::vector<int>* List : { &Out.SootIn, &Out.Wear, &Out.DustIn, &Out.Haze })
			{
				List->assign(N, 0);
			}
			Out.ShadeIn.assign(N, 1.0f);
			for (size_t K = 0; K < N; ++K)
			{
				const LandFarSkin::Spot& S = Spots[K];
				const uint32_t* C = &R.Triangles[static_cast<size_t>(S.Triangle) * 3];
				for (size_t I = 0; I < 3; ++I)
				{
					Out.Points[K * 3 + I] = R.Points[C[0] * 3 + I] * (1.0f - S.U - S.W) + R.Points[C[1] * 3 + I] * S.U + R.Points[C[2] * 3 + I] * S.W;
					Out.Facings[K * 3 + I] = R.Facings[C[0] * 3 + I] * (1.0f - S.U - S.W) + R.Facings[C[1] * 3 + I] * S.U + R.Facings[C[2] * 3 + I] * S.W;
				}
				Out.Parts[K] = R.Parts[C[0]];
				Out.Paints[K] = Told.Plane[7][S.At];
				Out.Blend[K] = Told.Plane[8][S.At];
				Out.Blend2[K] = Told.Plane[9][S.At];
			}
		}

		/** The three pictures of a far shape's sheet, from its spots' paint (four bytes each, in Spots' order) and what is told
		 * of them: what is nobody's filled from beside it. */
		void FlatPictures(const LandFarSkin::Told& Told, const std::vector<LandFarSkin::Spot>& Spots, const std::vector<uint8_t>& Colour, LandFarSkin::Sheet& Out)
		{
			const size_t All = static_cast<size_t>(Out.Size) * static_cast<size_t>(Out.Size);
			Out.Paint.assign(All * 4, 0);
			Out.Dirt.resize(All * 4);
			Out.Lean.resize(All * 4);
			for (size_t K = 0; K < Spots.size(); ++K)
			{
				std::memcpy(&Out.Paint[static_cast<size_t>(Spots[K].At) * 4], &Colour[K * 4], 3);
			}
			LandFarSkin::Spread(Out.Size, Spots, Out.Paint);
			for (size_t At = 0; At < All; ++At)
			{
				// (the other two are told for the whole sheet)
				Out.Paint[At * 4 + 3] = static_cast<uint8_t>(std::min<int>(Told.Plane[10][At], 100) * 255 / 100);
				for (size_t C = 0; C < 4; ++C)
				{
					Out.Dirt[At * 4 + C] = Told.Plane[C][At];
					Out.Lean[At * 4 + C] = Told.Plane[4 + C][At];
				}
			}
		}

		/** Points on a sharp edge (where the mesh splits a corner's normals, as it does on every plate's edge): the
		 * paint chips there first. 1 on an edge, 0 elsewhere. */
		std::vector<float> Edges(const RawMesh& R)
		{
			const size_t N = R.Count();
			std::vector<float> Out(N, 0.0f);
			std::unordered_map<uint64_t, uint32_t> Head;
			Head.reserve(N);
			std::vector<uint32_t> Next(N, UINT32_MAX);
			auto Key = [&R](size_t I)
			{
				const int64_t X = std::llround(R.Points[I * 3] * 2000.0), Y = std::llround(R.Points[I * 3 + 1] * 2000.0), Z = std::llround(R.Points[I * 3 + 2] * 2000.0);
				return (static_cast<uint64_t>(X & 0x1FFFFF) << 42) | (static_cast<uint64_t>(Y & 0x1FFFFF) << 21) | static_cast<uint64_t>(Z & 0x1FFFFF);
			};
			for (size_t I = 0; I < N; ++I)
			{
				const uint64_t K = Key(I);
				const auto It = Head.find(K);
				if (It == Head.end())
				{
					Head.emplace(K, static_cast<uint32_t>(I));
				}
				else
				{
					Next[I] = It->second;
					It->second = static_cast<uint32_t>(I);
				}
			}
			for (const auto& Group : Head)
			{
				double Least = 1.0;
				for (uint32_t A = Group.second; A != UINT32_MAX; A = Next[A])
				{
					for (uint32_t B = Next[A]; B != UINT32_MAX; B = Next[B])
					{
						const double D = static_cast<double>(R.Facings[A * 3]) * R.Facings[B * 3] + static_cast<double>(R.Facings[A * 3 + 1]) * R.Facings[B * 3 + 1]
							+ static_cast<double>(R.Facings[A * 3 + 2]) * R.Facings[B * 3 + 2];
						Least = std::min(Least, D);
					}
				}
				if (Least < 0.82) // more than about 35 degrees between the faces
				{
					for (uint32_t A = Group.second; A != UINT32_MAX; A = Next[A])
					{
						Out[A] = 1.0f;
					}
				}
			}
			return Out;
		}

		/** Cuts the triangles of one paint until none has an edge longer than Most (metres). The colours are laid on
		 * the points, and a hull side is one plate of two triangles: without this a blotch smaller than the plate cannot
		 * show. Each long edge is halved once for every triangle that shares it, and a triangle is cut in two, three
		 * or four by how many of its edges were halved, so no point sits in the middle of a neighbour's edge (that
		 * would open hairline cracks). */
		void Refine(RawMesh& R, int Paint, double Most)
		{
			const double Most2 = Most * Most;
			auto Length2 = [&R](uint32_t A, uint32_t B)
			{
				double S = 0.0;
				for (size_t I = 0; I < 3; ++I)
				{
					const double D = static_cast<double>(R.Points[A * 3 + I]) - R.Points[B * 3 + I];
					S += D * D;
				}
				return S;
			};
			auto EdgeKey = [](uint32_t A, uint32_t B) { return (static_cast<uint64_t>(std::min(A, B)) << 32) | std::max(A, B); };
			// (a few rounds halve a six-metre plate to a quarter of a metre)
			for (int Round = 0; Round < 8; ++Round)
			{
				std::unordered_map<uint64_t, uint32_t> Halves;
				const size_t Before = R.Triangles.size() / 3;
				for (size_t T = 0; T < Before; ++T)
				{
					const uint32_t* V = &R.Triangles[T * 3];
					if (R.Paints[V[0]] != Paint || R.Paints[V[1]] != Paint || R.Paints[V[2]] != Paint)
					{
						continue;
					}
					for (size_t E = 0; E < 3; ++E)
					{
						const uint32_t A = V[E], B = V[(E + 1) % 3];
						if (Length2(A, B) <= Most2 || !Halves.emplace(EdgeKey(A, B), static_cast<uint32_t>(R.Count())).second)
						{
							continue;
						}
						// The new point halfway along, with everything the file gives a point (the pair added in either
						// order gives the same place, so a plate's two split corners stay together).
						for (size_t I = 0; I < 3; ++I)
						{
							R.Points.push_back(0.5f * (R.Points[A * 3 + I] + R.Points[B * 3 + I]));
						}
						const V3 Facing = V3(static_cast<double>(R.Facings[A * 3]) + R.Facings[B * 3], static_cast<double>(R.Facings[A * 3 + 1]) + R.Facings[B * 3 + 1],
							static_cast<double>(R.Facings[A * 3 + 2]) + R.Facings[B * 3 + 2]).Unit();
						R.Facings.push_back(static_cast<float>(Facing.X));
						R.Facings.push_back(static_cast<float>(Facing.Y));
						R.Facings.push_back(static_cast<float>(Facing.Z));
						R.Paints.push_back(Paint);
						R.Parts.push_back(R.Parts[A]);
						R.Blend.push_back((R.Blend[A] + R.Blend[B]) / 2);
						R.SootIn.push_back((R.SootIn[A] + R.SootIn[B]) / 2);
						R.Wear.push_back((R.Wear[A] + R.Wear[B]) / 2);
						R.Blend2.push_back((R.Blend2[A] + R.Blend2[B]) / 2);
						R.DustIn.push_back((R.DustIn[A] + R.DustIn[B]) / 2);
						R.Haze.push_back((R.Haze[A] + R.Haze[B]) / 2);
						R.ShadeIn.push_back(0.5f * (R.ShadeIn[A] + R.ShadeIn[B]));
						if (!R.Spots.empty())
						{
							const float Across = 0.5f * (R.Spots[A * 2] + R.Spots[B * 2]), Down = 0.5f * (R.Spots[A * 2 + 1] + R.Spots[B * 2 + 1]);
							R.Spots.push_back(Across);
							R.Spots.push_back(Down);
						}
					}
				}
				if (Halves.empty())
				{
					return;
				}
				auto Half = [&](uint32_t A, uint32_t B)
				{
					const auto It = Halves.find(EdgeKey(A, B));
					return It == Halves.end() ? UINT32_MAX : It->second;
				};
				std::vector<uint32_t> Cut;
				Cut.reserve(R.Triangles.size() * 2);
				auto Add = [&Cut](uint32_t A, uint32_t B, uint32_t C)
				{
					Cut.push_back(A);
					Cut.push_back(B);
					Cut.push_back(C);
				};
				for (size_t T = 0; T < Before; ++T)
				{
					const uint32_t V[3] = { R.Triangles[T * 3], R.Triangles[T * 3 + 1], R.Triangles[T * 3 + 2] };
					const uint32_t M[3] = { Half(V[0], V[1]), Half(V[1], V[2]), Half(V[2], V[0]) };
					const int Halved = (M[0] != UINT32_MAX) + (M[1] != UINT32_MAX) + (M[2] != UINT32_MAX);
					if (Halved == 0)
					{
						Add(V[0], V[1], V[2]);
					}
					else if (Halved == 3)
					{
						Add(V[0], M[0], M[2]);
						Add(M[0], V[1], M[1]);
						Add(M[2], M[1], V[2]);
						Add(M[0], M[1], M[2]);
					}
					else if (Halved == 1)
					{
						// (the halved edge runs from V[E] to the next corner; the winding is kept)
						const size_t E = M[0] != UINT32_MAX ? 0 : (M[1] != UINT32_MAX ? 1 : 2);
						Add(V[E], M[E], V[(E + 2) % 3]);
						Add(M[E], V[(E + 1) % 3], V[(E + 2) % 3]);
					}
					else
					{
						// Two halved: the whole edge is U's, from corner A to B; the far corner C keeps a small triangle.
						const size_t U = M[0] == UINT32_MAX ? 0 : (M[1] == UINT32_MAX ? 1 : 2);
						const uint32_t A = V[U], B = V[(U + 1) % 3], C = V[(U + 2) % 3];
						const uint32_t BC = M[(U + 1) % 3], CA = M[(U + 2) % 3];
						Add(A, B, BC);
						Add(A, BC, CA);
						Add(CA, BC, C);
					}
				}
				R.Triangles.swap(Cut);
			}
		}

		/** The least of Field at each place: points that lie together (a corner the mesh splits for its faces' own
		 * facings, a seam between two paints) all take the least of theirs, so a line drawn by Field's sign crosses both
		 * sides of a seam at one place (CutAlong: then no point of one triangle sits in the middle of its neighbour's
		 * edge). */
		void LeastTogether(const RawMesh& R, std::vector<float>& Field)
		{
			const size_t N = R.Count();
			if (Field.size() != N)
			{
				return;
			}
			auto Key = [&R](size_t I)
			{
				const int64_t X = std::llround(R.Points[I * 3] * 2000.0), Y = std::llround(R.Points[I * 3 + 1] * 2000.0), Z = std::llround(R.Points[I * 3 + 2] * 2000.0);
				return (static_cast<uint64_t>(X & 0x1FFFFF) << 42) | (static_cast<uint64_t>(Y & 0x1FFFFF) << 21) | static_cast<uint64_t>(Z & 0x1FFFFF);
			};
			std::unordered_map<uint64_t, float> Least;
			Least.reserve(N);
			for (size_t I = 0; I < N; ++I)
			{
				const auto Put = Least.emplace(Key(I), Field[I]);
				if (!Put.second)
				{
					Put.first->second = std::min(Put.first->second, Field[I]);
				}
			}
			for (size_t I = 0; I < N; ++I)
			{
				Field[I] = Least.find(Key(I))->second;
			}
		}

		/** Cuts the mesh along the line where Field crosses 0 (the burnt coat's ash from its rust), so the two end at a
		 * line and do not fade into each other across a whole plate (a hull side's plates are a quarter of a metre
		 * across and more, and the colours are laid on the points: the art director's brief asks an edge under 10 cm).
		 * Each edge longer than MinEdge whose ends lie either side of 0 is cut once, where Field crosses, for every
		 * triangle that shares it (so no point sits in the middle of a neighbour's edge), and the crossing is two points
		 * in one place, one for each side: each with its own side's paint and part, Field just its side of 0, and the
		 * rest of what the file gives a point as far between the ends' as it lies. A triangle is cut in two or three by
		 * how many of its edges were. An edge with an end marked in Whole is left whole (a wheel's points and a track
		 * link's keep their count and their order). Field wants LeastTogether first. */
		void CutAlong(RawMesh& R, std::vector<float>& Field, const std::vector<uint8_t>& Whole, double MinEdge)
		{
			const size_t First = R.Count();
			if (Field.size() != First || Whole.size() != First)
			{
				return;
			}
			const double Min2 = MinEdge * MinEdge;
			struct Pair
			{
				uint32_t Over = 0, Under = 0;
			};
			std::unordered_map<uint64_t, Pair> Cuts;
			auto Over = [&Field](uint32_t P) { return Field[P] > 0.0f; };
			// A point T of the way from From to To, on Of's side of the line (Of is one of the two).
			auto Add = [&R, &Field](uint32_t From, uint32_t To, double T, uint32_t Of, float Value)
			{
				for (size_t I = 0; I < 3; ++I)
				{
					R.Points.push_back(static_cast<float>(Lerp(R.Points[From * 3 + I], R.Points[To * 3 + I], T)));
				}
				const V3 Facing = (V3(R.Facings[From * 3], R.Facings[From * 3 + 1], R.Facings[From * 3 + 2]) * (1.0 - T)
					+ V3(R.Facings[To * 3], R.Facings[To * 3 + 1], R.Facings[To * 3 + 2]) * T).Unit();
				R.Facings.push_back(static_cast<float>(Facing.X));
				R.Facings.push_back(static_cast<float>(Facing.Y));
				R.Facings.push_back(static_cast<float>(Facing.Z));
				R.Paints.push_back(R.Paints[Of]);
				R.Parts.push_back(R.Parts[Of]);
				auto Between = [T](int A, int B) { return static_cast<int>(std::lround(Lerp(A, B, T))); };
				R.Blend.push_back(Between(R.Blend[From], R.Blend[To]));
				R.SootIn.push_back(Between(R.SootIn[From], R.SootIn[To]));
				R.Wear.push_back(Between(R.Wear[From], R.Wear[To]));
				R.Blend2.push_back(Between(R.Blend2[From], R.Blend2[To]));
				R.DustIn.push_back(Between(R.DustIn[From], R.DustIn[To]));
				R.Haze.push_back(Between(R.Haze[From], R.Haze[To]));
				R.ShadeIn.push_back(static_cast<float>(Lerp(R.ShadeIn[From], R.ShadeIn[To], T)));
				if (!R.Spots.empty())
				{
					const double Across = Lerp(R.Spots[From * 2], R.Spots[To * 2], T), Down = Lerp(R.Spots[From * 2 + 1], R.Spots[To * 2 + 1], T);
					R.Spots.push_back(static_cast<float>(Across));
					R.Spots.push_back(static_cast<float>(Down));
				}
				Field.push_back(Value);
				return static_cast<uint32_t>(R.Count() - 1);
			};
			auto CutOf = [&](uint32_t A, uint32_t B, Pair& Out)
			{
				if (Over(A) == Over(B) || Whole[A] != 0 || Whole[B] != 0)
				{
					return false;
				}
				double Length2 = 0.0;
				for (size_t I = 0; I < 3; ++I)
				{
					const double D = static_cast<double>(R.Points[A * 3 + I]) - R.Points[B * 3 + I];
					Length2 += D * D;
				}
				if (Length2 <= Min2)
				{
					return false;
				}
				const uint64_t Key = (static_cast<uint64_t>(std::min(A, B)) << 32) | std::max(A, B);
				auto It = Cuts.find(Key);
				if (It == Cuts.end())
				{
					// (from the end over 0 to the other, whichever way round the triangle names them: one place for
					// both triangles that share the edge; never nearer an end than a twentieth of the edge, no sliver)
					const uint32_t Hi = Over(A) ? A : B, Lo = Over(A) ? B : A;
					const double T = Clamp(static_cast<double>(Field[Hi]) / (static_cast<double>(Field[Hi]) - Field[Lo]), 0.05, 0.95);
					Pair Made;
					Made.Over = Add(Hi, Lo, T, Hi, 1e-4f);
					Made.Under = Add(Hi, Lo, T, Lo, -1e-4f);
					It = Cuts.emplace(Key, Made).first;
				}
				Out = It->second;
				return true;
			};
			const size_t Before = R.Triangles.size() / 3;
			std::vector<uint32_t> Cut;
			Cut.reserve(R.Triangles.size() + R.Triangles.size() / 4);
			auto Tri = [&Cut](uint32_t A, uint32_t B, uint32_t C)
			{
				Cut.push_back(A);
				Cut.push_back(B);
				Cut.push_back(C);
			};
			for (size_t T = 0; T < Before; ++T)
			{
				const uint32_t V[3] = { R.Triangles[T * 3], R.Triangles[T * 3 + 1], R.Triangles[T * 3 + 2] };
				const bool S[3] = { Over(V[0]), Over(V[1]), Over(V[2]) };
				if (S[0] == S[1] && S[1] == S[2])
				{
					Tri(V[0], V[1], V[2]);
					continue;
				}
				// (a triangle of no area, three points in a line where a file's plates meet, is left as it is: it shows
				// nothing, and its pieces would be of no area too)
				const auto PointOf = [&R](uint32_t P) { return V3(R.Points[P * 3], R.Points[P * 3 + 1], R.Points[P * 3 + 2]); };
				const V3 Corner = PointOf(V[0]);
				if ((PointOf(V[1]) - Corner).Cross(PointOf(V[2]) - Corner).Length() < 2e-6)
				{
					Tri(V[0], V[1], V[2]);
					continue;
				}
				// The corner alone on its side of the line, and the two after it as the triangle winds.
				const size_t Lone = S[0] != S[1] && S[0] != S[2] ? 0 : (S[1] != S[0] && S[1] != S[2] ? 1 : 2);
				const uint32_t L = V[Lone], N1 = V[(Lone + 1) % 3], N2 = V[(Lone + 2) % 3];
				Pair M, N;
				const bool bM = CutOf(L, N1, M);
				const bool bN = CutOf(N2, L, N);
				const bool bLoneOver = S[Lone];
				const uint32_t MineM = bLoneOver ? M.Over : M.Under, TheirsM = bLoneOver ? M.Under : M.Over;
				const uint32_t MineN = bLoneOver ? N.Over : N.Under, TheirsN = bLoneOver ? N.Under : N.Over;
				if (bM && bN)
				{
					Tri(L, MineM, MineN);
					Tri(TheirsM, N1, N2);
					Tri(TheirsM, N2, TheirsN);
				}
				else if (bM)
				{
					// (the other crossing edge is short: its fade is no wider than MinEdge)
					Tri(L, MineM, N2);
					Tri(TheirsM, N1, N2);
				}
				else if (bN)
				{
					Tri(L, N1, MineN);
					Tri(TheirsN, N1, N2);
				}
				else
				{
					Tri(V[0], V[1], V[2]);
				}
			}
			R.Triangles.swap(Cut);
		}

		/** What OpenHoles needs to know of one hatch: the part it is, what it hangs on, and the colours of what shows. */
		struct HoleColours
		{
			int Black = 10, Steel = 5;
			Lin Rim, Inside, Seat;
		};

		/** Cuts a real opening under a hatch lid (release 2, the row "openhatches", Dress::bOpenHatches). The files show the
		 * inside of an open hatch as a black disc two millimetres over the solid plate: dust settles on that as on any
		 * roof, so a lid stood open over closed armour (the Mac's close film shots, 25 December 2026). Here the disc goes,
		 * the plate is cut away inside its outline, and a well goes down from the cut: the armour's thickness in worn
		 * steel, then the inside's pale paint, dark within a hand's breadth, a seat, and a black floor.
		 *
		 * Lid: the hatch's part. Hangs: the parts it hangs on, up to the hull or turret (the disc is on one of them). Owner: which
		 * part each part is drawn with. New points are added after the old ones; a removed triangle's points stay, drawn
		 * by nothing. Deepest: how far down the well goes at most (metres); it stops short of the floor or the turret's
		 * underside. Gives what it cut; no depth where there is nothing to open (then nothing changes). */
		Model::HatchHole OpenHoles(RawMesh& R, int Lid, const std::vector<int>& Hangs, const std::vector<int>& Owner, const HoleColours& Of, double Deepest)
		{
			const auto PointOf = [&R](uint32_t P) { return V3(R.Points[P * 3], R.Points[P * 3 + 1], R.Points[P * 3 + 2]); };
			const auto FacingOf = [&R](uint32_t P) { return V3(R.Facings[P * 3], R.Facings[P * 3 + 1], R.Facings[P * 3 + 2]); };
			const size_t Count = R.Triangles.size() / 3;
			V3 Lo(1e9, 1e9, 1e9), Hi(-1e9, -1e9, -1e9);
			for (size_t K = 0; K < R.Count(); ++K)
			{
				if (R.Parts[K] == Lid)
				{
					const V3 At = PointOf(static_cast<uint32_t>(K));
					Lo = V3(std::min(Lo.X, At.X), std::min(Lo.Y, At.Y), std::min(Lo.Z, At.Z));
					Hi = V3(std::max(Hi.X, At.X), std::max(Hi.Y, At.Y), std::max(Hi.Z, At.Z));
				}
			}
			if (Lo.X > Hi.X)
			{
				return {};
			}
			const V3 LidMiddle = (Lo + Hi) * 0.5;
			// The disc: black triangles of what the lid hangs on, under the lid. The side of it that looks at the lid says which
			// way is out.
			struct Dark
			{
				uint32_t T = 0;
				V3 Middle, Out;
				double Area = 0.0;
				bool bIn = false;
			};
			std::vector<Dark> Darks;
			V3 Way(0.0, 0.0, 0.0);
			for (size_t T = 0; T < Count; ++T)
			{
				const uint32_t* V = &R.Triangles[T * 3];
				if (R.Paints[V[0]] != Of.Black || std::find(Hangs.begin(), Hangs.end(), R.Parts[V[0]]) == Hangs.end())
				{
					continue;
				}
				const V3 A = PointOf(V[0]), B = PointOf(V[1]), C = PointOf(V[2]);
				Dark One;
				One.T = static_cast<uint32_t>(T);
				One.Middle = (A + B + C) * (1.0 / 3.0);
				One.Out = (B - A).Cross(C - A);
				One.Area = 0.5 * One.Out.Length();
				if (One.Area < 1e-7)
				{
					continue;
				}
				One.Out = One.Out.Unit();
				if (One.Out.Dot(FacingOf(V[0])) < 0.0)
				{
					One.Out = One.Out * -1.0;
				}
				const double Near = 0.03;
				One.bIn = One.Middle.X > Lo.X - Near && One.Middle.X < Hi.X + Near && One.Middle.Y > Lo.Y - Near && One.Middle.Y < Hi.Y + Near
					&& One.Middle.Z > Lo.Z - Near && One.Middle.Z < Hi.Z + Near && (LidMiddle - One.Middle).Dot(One.Out) > 0.0;
				if (One.bIn)
				{
					Way = Way + One.Out * One.Area;
				}
				Darks.push_back(One);
			}
			// (a side door has no disc in the file: there the way in has the door's own outline, a little inside its edge)
			const bool bDoor = Way.Length() < 0.004;
			int Holds = Hangs.empty() ? -1 : Hangs.front();
			if (bDoor)
			{
				V3 Sum(0.0, 0.0, 0.0);
				double Held = 0.0;
				for (size_t K = 0; K < R.Count(); ++K)
				{
					if (R.Parts[K] == Holds)
					{
						Sum = Sum + PointOf(static_cast<uint32_t>(K));
						Held += 1.0;
					}
				}
				const V3 Size = Hi - Lo;
				if (Held < 1.0 || Size.Z < 2.5 * std::min(Size.X, Size.Y))
				{
					return {};
				}
				const V3 Off = LidMiddle - Sum * (1.0 / Held);
				Way = Size.X < Size.Y ? V3(Off.X < 0.0 ? -1.0 : 1.0, 0.0, 0.0) : V3(0.0, Off.Y < 0.0 ? -1.0 : 1.0, 0.0);
			}
			else
			{
				Holds = R.Parts[R.Triangles[std::find_if(Darks.begin(), Darks.end(), [](const Dark& One) { return One.bIn; })->T * 3]];
			}
			const V3 N = Way.Unit();
			// (all of the disc that lies in the one plane: the highest of what looks out)
			double Plane = bDoor ? std::min(Lo.Dot(N), Hi.Dot(N)) : -1e9;
			for (const Dark& One : Darks)
			{
				if (One.bIn && One.Out.Dot(N) > 0.98)
				{
					Plane = std::max(Plane, One.Middle.Dot(N));
				}
			}
			const V3 Across = (std::fabs(N.X) < 0.8 ? V3(1.0, 0.0, 0.0) : V3(0.0, 1.0, 0.0)).Cross(N).Unit(), Along = N.Cross(Across);
			struct Flat
			{
				double X = 0.0, Y = 0.0;
			};
			std::vector<Flat> Spread;
			double Dark2 = 0.0;
			for (const Dark& One : Darks)
			{
				if (One.bIn && One.Out.Dot(N) > 0.98 && std::fabs(One.Middle.Dot(N) - Plane) < 0.003)
				{
					Dark2 += One.Area;
					for (size_t I = 0; I < 3; ++I)
					{
						const V3 At = PointOf(R.Triangles[One.T * 3 + I]);
						Spread.push_back({ At.Dot(Across), At.Dot(Along) });
					}
				}
			}
			for (size_t K = 0; bDoor && K < R.Count(); ++K)
			{
				if (R.Parts[K] == Lid)
				{
					const V3 At = LidMiddle + (PointOf(static_cast<uint32_t>(K)) - LidMiddle) * 0.88;
					Spread.push_back({ At.Dot(Across), At.Dot(Along) });
				}
			}
			// Its outline: the hull round its points, corner after corner the way round that N sees as leftward.
			std::sort(Spread.begin(), Spread.end(), [](const Flat& A, const Flat& B) { return A.X < B.X || (A.X == B.X && A.Y < B.Y); });
			const auto Turn = [](const Flat& A, const Flat& B, const Flat& C) { return (B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X); };
			std::vector<Flat> Rim;
			for (int Pass = 0; Pass < 2; ++Pass)
			{
				const size_t Base = Rim.size();
				for (size_t I = 0; I < Spread.size(); ++I)
				{
					const Flat& At = Spread[Pass == 0 ? I : Spread.size() - 1 - I];
					while (Rim.size() >= Base + 2 && Turn(Rim[Rim.size() - 2], Rim.back(), At) <= 1e-7)
					{
						Rim.pop_back();
					}
					Rim.push_back(At);
				}
				if (!Rim.empty())
				{
					Rim.pop_back();
				}
			}
			double Area = 0.0;
			for (size_t I = 0; I < Rim.size(); ++I)
			{
				const Flat &A = Rim[I], &B = Rim[(I + 1) % Rim.size()];
				Area += 0.5 * (A.X * B.Y - A.Y * B.X);
			}
			// (a shape with a bay in it, or no bigger than a hand, is no way in)
			if (Rim.size() < 3 || Area < 0.02 || (!bDoor && Dark2 < 0.9 * Area))
			{
				return {};
			}
			Flat Middle;
			for (const Flat& At : Rim)
			{
				Middle.X += At.X / static_cast<double>(Rim.size());
				Middle.Y += At.Y / static_cast<double>(Rim.size());
			}
			const auto Inside = [&Rim, &Turn](const Flat& At, double Slack)
			{
				for (size_t I = 0; I < Rim.size(); ++I)
				{
					const Flat &A = Rim[I], &B = Rim[(I + 1) % Rim.size()];
					const double Long = std::max(1e-9, std::sqrt((B.X - A.X) * (B.X - A.X) + (B.Y - A.Y) * (B.Y - A.Y)));
					if (Turn(A, B, At) < -Slack * Long)
					{
						return false;
					}
				}
				return true;
			};
			const int Drawn = Owner[static_cast<size_t>(Holds)];
			const double Bed = -Plane;
			// (what lies just over the plane is the plate's own dome, more of it under a door in a round turret)
			const double Over = bDoor ? 0.06 : 0.02;
			// (how high a face lies over the plane where this spot sees it: false where the spot is off the triangle)
			const auto HeightAt = [&](const uint32_t* V, const Flat& At, double& Out)
			{
				Flat C[3];
				double H[3];
				for (size_t I = 0; I < 3; ++I)
				{
					const V3 P = PointOf(V[I]);
					C[I] = { P.Dot(Across), P.Dot(Along) };
					H[I] = P.Dot(N) + Bed;
				}
				const double Whole = Turn(C[0], C[1], C[2]);
				if (std::fabs(Whole) < 1e-10)
				{
					return false;
				}
				const double U = Turn(C[1], C[2], At) / Whole, W = Turn(C[2], C[0], At) / Whole, Q = 1.0 - U - W;
				if (U < -1e-6 || W < -1e-6 || Q < -1e-6)
				{
					return false;
				}
				Out = H[0] * U + H[1] * W + H[2] * Q;
				return true;
			};
			std::vector<double> Top(Rim.size(), -1.0);
			// (her plates that may lie under the disc, her faces below it that look the other way, and those that stand upright)
			std::vector<uint32_t> Under, Below, Beside;
			double RimLo[2] = { 1e9, 1e9 }, RimHi[2] = { -1e9, -1e9 };
			for (const Flat& At : Rim)
			{
				RimLo[0] = std::min(RimLo[0], At.X);
				RimHi[0] = std::max(RimHi[0], At.X);
				RimLo[1] = std::min(RimLo[1], At.Y);
				RimHi[1] = std::max(RimHi[1], At.Y);
			}
			for (size_t T = 0; T < Count; ++T)
			{
				const uint32_t* V = &R.Triangles[T * 3];
				if (Owner[static_cast<size_t>(R.Parts[V[0]])] != Drawn || R.Paints[V[0]] == Of.Black)
				{
					continue;
				}
				const double Up = (FacingOf(V[0]) + FacingOf(V[1]) + FacingOf(V[2])).Dot(N) / 3.0;
				double Least[2] = { 1e9, 1e9 }, Most[2] = { -1e9, -1e9 }, Low = 1e9, High = -1e9;
				for (size_t I = 0; I < 3; ++I)
				{
					const V3 P = PointOf(V[I]);
					const double X = P.Dot(Across), Y = P.Dot(Along), Z = P.Dot(N) + Bed;
					Least[0] = std::min(Least[0], X);
					Most[0] = std::max(Most[0], X);
					Least[1] = std::min(Least[1], Y);
					Most[1] = std::max(Most[1], Y);
					Low = std::min(Low, Z);
					High = std::max(High, Z);
				}
				if (High < -2.0 * Deepest || Low > Over || Least[0] > RimHi[0] || Most[0] < RimLo[0] || Least[1] > RimHi[1] || Most[1] < RimLo[1])
				{
					continue;
				}
				(Up > 0.05 ? Under : Up < -0.05 ? Below : Beside).push_back(static_cast<uint32_t>(T));
				double H = 0.0;
				for (size_t I = 0; I < Rim.size(); ++I)
				{
					// (the highest of her plates along the rim, no further under the disc than a cupola's ring is high)
					if (Up > 0.2 && HeightAt(V, Rim[I], H) && H < Over - 0.008 && H > -0.07)
					{
						Top[I] = std::max(Top[I], H);
					}
				}
			}
			if (Under.empty())
			{
				return {};
			}
			// How deep: down through her from the middle, in at each face that looks up and out at each that looks away, short of
			// where the way comes out into the air (a turret's underside). Shells that touch or overlap count as one: a cupola
			// stands on the roof with a floor of its own. Under a thin plate with more of her below it lies a room of hers, as in
			// an open gun carriage: the well goes on into it.
			double Depth = Deepest;
			{
				const Flat At{ Middle.X + 0.0131, Middle.Y + 0.0073 };
				std::vector<std::pair<double, int>> Met;
				double H = 0.0;
				for (const uint32_t T : Under)
				{
					if (HeightAt(&R.Triangles[T * 3], At, H)) Met.push_back({ H, 1 });
				}
				for (const uint32_t T : Below)
				{
					if (HeightAt(&R.Triangles[T * 3], At, H)) Met.push_back({ H, -1 });
				}
				std::sort(Met.begin(), Met.end(), [](const std::pair<double, int>& A, const std::pair<double, int>& B) { return A.first > B.first; });
				// (nothing of hers close under the lid: a door in a spaced plate, a mesh screen over an open turret)
				if (Met.empty() || Met.front().first < -0.09)
				{
					return {};
				}
				int In = 0;
				for (size_t I = 0; I < Met.size(); ++I)
				{
					In = std::max(0, In + Met[I].second);
					if (In > 0 || Met[I].second > 0 || Met[I].first > -0.005)
					{
						continue;
					}
					const bool bMore = I + 1 < Met.size();
					if (!bMore || (Met[I].first - Met[I + 1].first > 0.03 && Met.front().first - Met[I].first > 0.09))
					{
						Depth = std::min(Depth, -Met[I].first - 0.04);
						break;
					}
				}
			}
			if (Depth < 0.12)
			{
				return {};
			}
			// The disc goes, and what the plate has inside the outline.
			std::vector<uint8_t> Gone(Count, 0);
			for (const Dark& One : Darks)
			{
				const Flat At{ One.Middle.Dot(Across), One.Middle.Dot(Along) };
				const double H = One.Middle.Dot(N) + Bed;
				if (H < 0.004 && H > -0.02 && Inside(At, 0.002))
				{
					Gone[One.T] = 1;
				}
			}
			struct Corner
			{
				Flat At;
				double H = 0.0, U = 0.0, W = 0.0, Q = 0.0; // (its height over the plane, and its share of each corner of the triangle cut)
			};
			std::vector<uint32_t> More;
			// A point of a cut triangle, with everything the file gives a point as far between the corners' as it lies.
			const auto Add = [&R](const uint32_t* V, const Corner& C)
			{
				const double S[3] = { C.U, C.W, C.Q };
				const auto Whole = [&](const std::vector<int>& List)
				{
					return static_cast<int>(std::lround(List[V[0]] * S[0] + List[V[1]] * S[1] + List[V[2]] * S[2]));
				};
				V3 At(0.0, 0.0, 0.0), Faces(0.0, 0.0, 0.0);
				double Open = 0.0, Spot[2] = { 0.0, 0.0 };
				for (size_t I = 0; I < 3; ++I)
				{
					At = At + V3(R.Points[V[I] * 3], R.Points[V[I] * 3 + 1], R.Points[V[I] * 3 + 2]) * S[I];
					Faces = Faces + V3(R.Facings[V[I] * 3], R.Facings[V[I] * 3 + 1], R.Facings[V[I] * 3 + 2]) * S[I];
					Open += static_cast<double>(R.ShadeIn[V[I]]) * S[I];
					if (!R.Spots.empty())
					{
						Spot[0] += static_cast<double>(R.Spots[V[I] * 2]) * S[I];
						Spot[1] += static_cast<double>(R.Spots[V[I] * 2 + 1]) * S[I];
					}
				}
				Faces = Faces.Unit();
				const int Blend = Whole(R.Blend), Soot = Whole(R.SootIn), Wear = Whole(R.Wear), Second = Whole(R.Blend2), Dust = Whole(R.DustIn), Haze = Whole(R.Haze);
				const int PaintOf = R.Paints[V[0]], PartOf = R.Parts[V[0]];
				for (const double P : { At.X, At.Y, At.Z }) R.Points.push_back(static_cast<float>(P));
				for (const double P : { Faces.X, Faces.Y, Faces.Z }) R.Facings.push_back(static_cast<float>(P));
				R.Paints.push_back(PaintOf);
				R.Parts.push_back(PartOf);
				R.Blend.push_back(Blend);
				R.SootIn.push_back(Soot);
				R.Wear.push_back(Wear);
				R.Blend2.push_back(Second);
				R.DustIn.push_back(Dust);
				R.Haze.push_back(Haze);
				R.ShadeIn.push_back(static_cast<float>(Open));
				if (!R.Spots.empty())
				{
					R.Spots.push_back(static_cast<float>(Spot[0]));
					R.Spots.push_back(static_cast<float>(Spot[1]));
				}
				return static_cast<uint32_t>(R.Count() - 1);
			};
			const auto Between = [](const Corner& A, const Corner& B, double T)
			{
				Corner C;
				C.At = { Lerp(A.At.X, B.At.X, T), Lerp(A.At.Y, B.At.Y, T) };
				C.H = Lerp(A.H, B.H, T);
				C.U = Lerp(A.U, B.U, T);
				C.W = Lerp(A.W, B.W, T);
				C.Q = Lerp(A.Q, B.Q, T);
				return C;
			};
			std::vector<uint32_t> Within = Under;
			Within.insert(Within.end(), Below.begin(), Below.end());
			Within.insert(Within.end(), Beside.begin(), Beside.end());
			for (const uint32_t T : Within)
			{
				const uint32_t V[3] = { R.Triangles[T * 3], R.Triangles[T * 3 + 1], R.Triangles[T * 3 + 2] };
				std::vector<Corner> Left(3);
				for (size_t I = 0; I < 3; ++I)
				{
					const V3 P = PointOf(V[I]);
					Left[I].At = { P.Dot(Across), P.Dot(Along) };
					Left[I].H = P.Dot(N) + Bed;
				}
				Left[0].U = Left[1].W = Left[2].Q = 1.0;
				std::vector<std::vector<Corner>> Kept;
				for (size_t E = 0; E < Rim.size() && Left.size() >= 3; ++E)
				{
					const Flat &A = Rim[E], &B = Rim[(E + 1) % Rim.size()];
					std::vector<Corner> In, Away;
					for (size_t I = 0; I < Left.size(); ++I)
					{
						const Corner &P = Left[I], &Q = Left[(I + 1) % Left.size()];
						const double Dp = Turn(A, B, P.At), Dq = Turn(A, B, Q.At);
						(Dp >= 0.0 ? In : Away).push_back(P);
						if ((Dp >= 0.0) != (Dq >= 0.0))
						{
							const Corner C = Between(P, Q, Dp / (Dp - Dq));
							In.push_back(C);
							Away.push_back(C);
						}
					}
					if (Away.size() >= 3)
					{
						Kept.push_back(std::move(Away));
					}
					Left = std::move(In);
				}
				double Low = 1e9, High = -1e9, Size = 0.0;
				for (size_t I = 0; I < Left.size(); ++I)
				{
					Low = std::min(Low, Left[I].H);
					High = std::max(High, Left[I].H);
					if (I >= 2)
					{
						const V3 A(Left[I - 1].At.X - Left[0].At.X, Left[I - 1].At.Y - Left[0].At.Y, Left[I - 1].H - Left[0].H);
						const V3 B(Left[I].At.X - Left[0].At.X, Left[I].At.Y - Left[0].At.Y, Left[I].H - Left[0].H);
						Size += 0.5 * A.Cross(B).Length();
					}
				}
				// (nothing of it over the hole, or it stands clear of it: left whole)
				if (Left.size() < 3 || Size < 1e-7 || Low < -Depth - 0.01 || High > Over)
				{
					continue;
				}
				Gone[T] = 1;
				for (const std::vector<Corner>& Piece : Kept)
				{
					uint32_t First = 0, Last = 0;
					for (size_t I = 0; I < Piece.size(); ++I)
					{
						const uint32_t Here = Add(V, Piece[I]);
						if (I == 0)
						{
							First = Here;
						}
						if (I >= 2)
						{
							More.insert(More.end(), { First, Last, Here });
						}
						Last = Here;
					}
				}
			}
			std::vector<uint32_t> Kept;
			Kept.reserve(R.Triangles.size() + More.size() + Rim.size() * 36);
			for (size_t T = 0; T < Count; ++T)
			{
				if (!Gone[T])
				{
					Kept.insert(Kept.end(), { R.Triangles[T * 3], R.Triangles[T * 3 + 1], R.Triangles[T * 3 + 2] });
				}
			}
			Kept.insert(Kept.end(), More.begin(), More.end());
			// (which way round the file winds a face that looks at you)
			double Winds = 0.0;
			for (const uint32_t T : Under)
			{
				const uint32_t* V = &R.Triangles[T * 3];
				Winds += (PointOf(V[1]) - PointOf(V[0])).Cross(PointOf(V[2]) - PointOf(V[0])).Dot(FacingOf(V[0]));
			}
			// The well. (its colours are its own, RawMesh::Own: no coat, no dust and no mud reach it)
			R.Own.resize(R.Count() * 3, -1.0f);
			const auto Put = [&](const Flat& At, double H, const V3& Faces, int PaintOf, const Lin& C)
			{
				const V3 P = Across * At.X + Along * At.Y + N * (H - Bed);
				for (const double X : { P.X, P.Y, P.Z }) R.Points.push_back(static_cast<float>(X));
				for (const double X : { Faces.X, Faces.Y, Faces.Z }) R.Facings.push_back(static_cast<float>(X));
				R.Paints.push_back(PaintOf);
				R.Parts.push_back(Holds);
				for (std::vector<int>* List : { &R.Blend, &R.SootIn, &R.Wear, &R.Blend2, &R.DustIn, &R.Haze }) List->push_back(0);
				R.ShadeIn.push_back(1.0f);
				if (!R.Spots.empty())
				{
					// (the sheet's plain corner)
					R.Spots.push_back(0.0f);
					R.Spots.push_back(0.0f);
				}
				for (const double X : { C.R, C.G, C.B }) R.Own.push_back(static_cast<float>(X));
				return static_cast<uint32_t>(R.Count() - 1);
			};
			const auto Face = [&Kept, Winds](uint32_t A, uint32_t B, uint32_t C)
			{
				if (Winds >= 0.0) Kept.insert(Kept.end(), { A, B, C });
				else Kept.insert(Kept.end(), { A, C, B });
			};
			struct Ring
			{
				double Down = 0.0, Wide = 1.0;
				Lin C;
				bool bSteel = false;
			};
			const double Thick = std::min(0.035, 0.2 * Depth);
			const std::vector<Ring> Rings = {
				{ 0.0, 1.0, Of.Rim, true }, { Thick, 1.0, Of.Rim * 0.55, true },
				{ Thick, 1.0, Of.Inside * 0.34, false }, { Lerp(Thick, Depth, 0.22), 1.0, Of.Inside * 0.13, false },
				{ Lerp(Thick, Depth, 0.52), 0.97, Of.Inside * 0.035, false }, { Depth, 0.92, Of.Inside * 0.008, false } };
			std::vector<uint32_t> Before;
			for (size_t K = 0; K < Rings.size(); ++K)
			{
				const Ring& One = Rings[K];
				std::vector<uint32_t> Now;
				for (size_t I = 0; I < Rim.size(); ++I)
				{
					const Flat At{ Lerp(Middle.X, Rim[I].X, One.Wide), Lerp(Middle.Y, Rim[I].Y, One.Wide) };
					const V3 In = (Across * (Middle.X - Rim[I].X) + Along * (Middle.Y - Rim[I].Y)).Unit();
					// (the rim takes the plate's own height, a domed roof's or a cupola's sunk ring's; the floor is level)
					const double From = Top[I] > -0.9 ? Top[I] + 0.0005 : -0.0015;
					Now.push_back(Put(At, K + 1 == Rings.size() ? -Depth : From - One.Down, In, One.bSteel ? Of.Steel : Of.Black, One.C));
				}
				if (K > 0 && K != 2)
				{
					for (size_t I = 0; I < Rim.size(); ++I)
					{
						const size_t J = (I + 1) % Rim.size();
						// (seen from inside the well: round the rim leftward, then down)
						Face(Before[I], Before[J], Now[I]);
						Face(Before[J], Now[J], Now[I]);
					}
				}
				Before = std::move(Now);
			}
			// (the floor looks down, away from the sun and from what falls)
			const uint32_t Centre = Put(Middle, -Depth, N * -1.0, Of.Black, Of.Inside * 0.004);
			for (size_t I = 0; I < Rim.size(); ++I)
			{
				Face(Before[I], Before[(I + 1) % Rim.size()], Centre);
			}
			// A seat, where there is room for one and it lies level under the hole.
			if (N.Z > 0.8 && Depth > 0.4)
			{
				const double Half = 0.55 * std::sqrt(Area / 3.14159265);
				// (it faces half aside, so no dust lies on it either)
				const V3 Faces = (Across * 0.95 + N * 0.3).Unit();
				std::vector<uint32_t> Edge;
				for (int I = 0; I < 12; ++I)
				{
					const double A = I * 6.28318531 / 12.0;
					Edge.push_back(Put({ Middle.X + Half * std::cos(A), Middle.Y + Half * std::sin(A) }, -0.8 * Depth, Faces, Of.Black, Of.Seat * 0.5));
				}
				const uint32_t Mid = Put(Middle, -0.8 * Depth + 0.015, Faces, Of.Black, Of.Seat);
				for (size_t I = 0; I < 12; ++I)
				{
					Face(Edge[I], Edge[(I + 1) % 12], Mid);
				}
			}
			R.Triangles.swap(Kept);
			// The lid's inner side: her sheet was baked with the lids shut, so it holds nothing but the crack's own dark and wear there,
			// drawn out over the whole lid like planks. Open to the sky it wears plain paint.
			for (size_t K = 0; !R.Spots.empty() && K < R.Count(); ++K)
			{
				if (R.Parts[K] == Lid && FacingOf(static_cast<uint32_t>(K)).Dot(N) < -0.7)
				{
					R.Spots[K * 2] = R.Spots[K * 2 + 1] = 0.0f;
				}
			}
			Model::HatchHole Cut;
			Cut.Depth = Depth;
			Cut.Area = Area;
			Cut.Middle = Across * Middle.X + Along * Middle.Y + N * Plane;
			Cut.Out = N;
			return Cut;
		}
	}

	// ---------------------------------------------------------------------------------------------------------------
	// National marks (release 2, Dress::bMarks).

	namespace
	{
		/** One flat piece of a mark in one paint: a rectangle (filled in a grid) or a convex outline (fanned from its
		 * first corner), in the mark's radii, across (+ to her right as you face the plate) and up; the layers stack a
		 * few millimetres apart, the higher over the lower. */
		struct MarkPiece
		{
			std::vector<std::pair<double, double>> Outline;
			bool bBox = false;
			uint8_t R = 0, G = 0, B = 0;
			int Layer = 0;
		};
		struct MarkPaint
		{
			uint8_t R, G, B;
		};
		// (sRGB, as the files' own colours: the white the captured kit's stars wear, the black of its crosses, the tank
		// files' own red, A82020; the Japanese star a period ochre, the art director's mend of 24 November: lemon read
		// too bright)
		constexpr MarkPaint MarkWhite{ 214, 211, 196 }, MarkBlack{ 20, 20, 20 }, MarkRed{ 168, 32, 32 }, MarkYellow{ 172, 134, 58 },
			MarkBlue{ 40, 58, 120 };

		void MarkBox(std::vector<MarkPiece>& Out, double A0, double U0, double A1, double U1, const MarkPaint& C, int Layer)
		{
			MarkPiece P;
			P.Outline = { { A0, U0 }, { A1, U0 }, { A1, U1 }, { A0, U1 } };
			P.bBox = true;
			P.R = C.R;
			P.G = C.G;
			P.B = C.B;
			P.Layer = Layer;
			Out.push_back(std::move(P));
		}
		void MarkDisc(std::vector<MarkPiece>& Out, double Size, const MarkPaint& C, int Layer)
		{
			MarkPiece P;
			for (int K = 0; K < 24; ++K)
			{
				P.Outline.push_back({ Size * std::cos(K * Pi / 12.0), Size * std::sin(K * Pi / 12.0) });
			}
			P.R = C.R;
			P.G = C.G;
			P.B = C.B;
			P.Layer = Layer;
			Out.push_back(std::move(P));
		}
		/** A ring from Inner to Outer, as 24 four-sided pieces (each convex) on the bottom layer. */
		void MarkRing(std::vector<MarkPiece>& Out, double Inner, double Outer, const MarkPaint& C)
		{
			for (int K = 0; K < 24; ++K)
			{
				const double A0 = K * Pi / 12.0, A1 = (K + 1) * Pi / 12.0;
				MarkPiece P;
				P.Outline = { { Inner * std::cos(A0), Inner * std::sin(A0) }, { Outer * std::cos(A0), Outer * std::sin(A0) }, { Outer * std::cos(A1), Outer * std::sin(A1) },
					{ Inner * std::cos(A1), Inner * std::sin(A1) } };
				P.R = C.R;
				P.G = C.G;
				P.B = C.B;
				Out.push_back(std::move(P));
			}
		}
		/** A five-pointed star, a point straight up: its middle pentagon and the five points, each convex. */
		void MarkStar(std::vector<MarkPiece>& Out, double Size, const MarkPaint& C, int Layer)
		{
			const double Inner = Size * 0.382;
			auto Corner = [](double R, double Deg) { return std::pair<double, double>(R * std::cos(Deg * Rad), R * std::sin(Deg * Rad)); };
			MarkPiece Middle;
			for (int K = 0; K < 5; ++K)
			{
				Middle.Outline.push_back(Corner(Inner, 90.0 + 36.0 + 72.0 * K));
			}
			Middle.R = C.R;
			Middle.G = C.G;
			Middle.B = C.B;
			Middle.Layer = Layer;
			for (int K = 0; K < 5; ++K)
			{
				const double Tip = 90.0 + 72.0 * K;
				MarkPiece Point = Middle;
				Point.Outline = { Corner(Inner, Tip - 36.0), Corner(Size, Tip), Corner(Inner, Tip + 36.0) };
				Out.push_back(std::move(Point));
			}
			Out.push_back(std::move(Middle));
		}

		// ---- Every nation's mark (release 2, Dress::bAllMarks, the trial word "allmarks"): the art director's paper of
		// 26 November 2026, 04:06Z. Nothing new is invented: each of thirty-three more nations wears the mark the
		// campaign map's pieces and the aircraft already wear (Campaign/CampaignMiniatures.cpp's painter and the unit
		// table's rings), in the map's own colours, as plain rings and discs written outside first, every piece side by
		// side in one coat (a piece over another stood off a stepped plate lets the lower show in cracks). Three are new
		// here by her ruling: Portugal's red and green (the map's red cross on white is the medical emblem), China's
		// plain white disc on blue (no rayed sun) and Venezuela's, Colombia's with a thin white ring outside it. Latvia's
		// red is her flag's carmine, so that her mark is not Denmark's or Peru's. Her note of 06:17Z adds five, so
		// thirty-eight: Australia's, New Zealand's, South Africa's and India's roundels (the last row of each in the unit
		// table's "marking_months", its rings only) and Poland's chequer (the map painter's); and the three new ones wait
		// on the historian behind a word of their own (Dress::bNewMarks). ----
		constexpr MarkPaint MapWhite{ 242, 240, 232 }, MapRed{ 200, 16, 46 }, MapBlue{ 31, 58, 147 }, MapBlack{ 20, 20, 20 }, MapYellow{ 242, 194, 0 },
			MapGreen{ 30, 138, 68 }, MapOrange{ 244, 123, 32 };
		// (the unit table's own white, blue, black, green and light blue; the painter's own blues and reds for six flags)
		constexpr MarkPaint TableWhite{ 242, 238, 226 }, TableBlue{ 31, 63, 143 }, TableBlack{ 26, 26, 26 }, TableGreen{ 30, 122, 60 }, TableSky{ 116, 172, 223 },
			GreekBlue{ 13, 94, 175 }, SwedishBlue{ 0, 106, 167 }, FinnishBlue{ 0, 53, 128 }, SwissRed{ 218, 41, 28 }, TurkishRed{ 227, 10, 23 },
			ChineseBlue{ 10, 28, 140 }, Carmine{ 158, 48, 57 };
		// (the unit table's last "marking_months" rows: South Africa's orange, India's dark blue and light blue)
		constexpr MarkPaint TableOrange{ 226, 122, 31 }, TableNavy{ 28, 44, 85 }, TablePale{ 143, 176, 208 };

		/** One convex piece of a mark from its corners, wound the way the painter fills (counter-clockwise, across then up). */
		void MarkShape(std::vector<MarkPiece>& Out, std::vector<std::pair<double, double>> Corners, const MarkPaint& C)
		{
			double Twice = 0.0;
			for (size_t K = 0; K < Corners.size(); ++K)
			{
				const auto& C0 = Corners[K];
				const auto& C1 = Corners[(K + 1) % Corners.size()];
				Twice += C0.first * C1.second - C1.first * C0.second;
			}
			if (Twice < 0.0)
			{
				std::reverse(Corners.begin(), Corners.end());
			}
			MarkPiece P;
			P.Outline = std::move(Corners);
			P.R = C.R;
			P.G = C.G;
			P.B = C.B;
			Out.push_back(std::move(P));
		}
		/** Three rings as the map's painter lays them: the outer to 0.66 of the mark, the middle to 0.33, a disc within. */
		void MarkRings(std::vector<MarkPiece>& Out, const MarkPaint& Outer, const MarkPaint& Middle, const MarkPaint& Centre)
		{
			MarkRing(Out, 0.66, 1.0, Outer);
			MarkRing(Out, 0.33, 0.66, Middle);
			MarkDisc(Out, 0.33, Centre, 0);
		}
		/** The band between two five-pointed stars about one middle, a point straight up (Inner smaller than Outer): ten
		 * four-sided pieces, one along each side of the stars (the two sides are level with each other, so each is convex). */
		void MarkStarBand(std::vector<MarkPiece>& Out, double Outer, double Inner, const MarkPaint& C)
		{
			auto Corner = [](double R, double Deg) { return std::pair<double, double>(R * std::cos(Deg * Rad), R * std::sin(Deg * Rad)); };
			for (int K = 0; K < 10; ++K)
			{
				// (the stars' corners in turn: a tip, then the notch 36 degrees on, at 0.382 of the tip's distance)
				const double Deg0 = 90.0 + 36.0 * K, Deg1 = Deg0 + 36.0;
				const double Far0 = K % 2 == 0 ? 1.0 : 0.382, Far1 = K % 2 == 0 ? 0.382 : 1.0;
				MarkShape(Out, { Corner(Outer * Far0, Deg0), Corner(Outer * Far1, Deg1), Corner(Inner * Far1, Deg1), Corner(Inner * Far0, Deg0) }, C);
			}
		}
		/** What of a disc lies outside a five-pointed star on it (the star Size, the disc Reach, a point straight up):
		 * five pieces, each from a notch of the star out between two of its tips to the disc's edge (convex). */
		void MarkRoundStar(std::vector<MarkPiece>& Out, double Size, double Reach, const MarkPaint& C)
		{
			auto Corner = [](double R, double Deg) { return std::pair<double, double>(R * std::cos(Deg * Rad), R * std::sin(Deg * Rad)); };
			for (int K = 0; K < 5; ++K)
			{
				const double Tip = 90.0 + 72.0 * K;
				std::vector<std::pair<double, double>> Corners = { Corner(Size * 0.382, Tip + 36.0), Corner(Size, Tip) };
				for (int Step = 0; Step <= 6; ++Step)
				{
					Corners.push_back(Corner(Reach, Tip + 12.0 * Step));
				}
				Corners.push_back(Corner(Size, Tip + 72.0));
				MarkShape(Out, std::move(Corners), C);
			}
		}
		/** One of the thirty-eight nations' marks of the art director's paper and her note of 06:17Z, its pieces added to
		 * Out where one is given; false where the nation is not one of them (her mark is an older one's, or she has
		 * none), and for the three that wait on the historian (Portugal, China, Venezuela) unless bNewMarks. */
		bool NationMark(const std::string& Nation, std::vector<MarkPiece>* Out, bool bNewMarks)
		{
			struct Three
			{
				const char* Nation;
				MarkPaint Outer, Middle, Centre;
			};
			static const Three Ringed[] = {
				{ "BEL", MapRed, MapYellow, MapBlack }, { "DEN", MapRed, MapWhite, MapRed }, { "NOR", MapRed, MapWhite, MapBlue },
				{ "IRL", MapGreen, MapWhite, MapOrange }, { "ESP", MapRed, MapYellow, MapRed }, { "HUN", MapRed, MapWhite, MapGreen },
				{ "ROM", MapRed, MapYellow, MapBlue }, { "YUG", MapBlue, MapWhite, MapRed }, { "BUL", MapRed, MapGreen, MapWhite },
				{ "GRE", GreekBlue, MapWhite, GreekBlue }, { "SVK", TableWhite, TableBlue, MapRed }, { "LUX", MapRed, TableWhite, TableSky },
				{ "EST", TableBlue, TableBlack, TableWhite }, { "LAT", Carmine, TableWhite, Carmine }, { "LIT", MapYellow, TableGreen, MapRed },
				{ "IRQ", TableBlack, TableWhite, TableGreen }, { "IRN", TableGreen, TableWhite, MapRed }, { "THA", MapRed, TableWhite, TableBlue },
				{ "MEX", TableGreen, TableWhite, MapRed }, { "ARG", TableSky, TableWhite, TableSky }, { "PER", MapRed, TableWhite, MapRed },
				{ "COL", MapYellow, TableBlue, MapRed } };
			std::vector<MarkPiece> Unkept;
			std::vector<MarkPiece>& To = Out ? *Out : Unkept;
			for (const Three& Each : Ringed)
			{
				if (Nation == Each.Nation)
				{
					MarkRings(To, Each.Outer, Each.Middle, Each.Centre);
					return true;
				}
			}
			if (Nation == "NED")
			{
				// (red, white and blue, the orange disc small in the middle)
				MarkRing(To, 0.66, 1.0, MapRed);
				MarkRing(To, 0.33, 0.66, MapWhite);
				MarkRing(To, 0.16, 0.33, MapBlue);
				MarkDisc(To, 0.16, MapOrange, 0);
				return true;
			}
			if (Nation == "SWE")
			{
				// (a thin yellow ring round the blue: the three crowns are for aircraft, at half a metre they are mush)
				MarkRing(To, 0.82, 1.0, MapYellow);
				MarkDisc(To, 0.82, SwedishBlue, 0);
				return true;
			}
			if (Nation == "FIN")
			{
				MarkRing(To, 0.7, 1.0, MapWhite);
				MarkRing(To, 0.4, 0.7, FinnishBlue);
				MarkDisc(To, 0.4, MapWhite, 0);
				return true;
			}
			if (Nation == "SUI")
			{
				// A red disc and a white beam cross inside it, its arms 0.62 of the disc and not reaching its edge: the
				// cross, then the red round it, as the four quarters between its arms and the four caps beyond their ends.
				const double Arm = 0.62, Half = 0.19, Edge = std::sqrt(1.0 - Half * Half), From = std::asin(Half) / Rad;
				MarkBox(To, -Half, -Arm, Half, Arm, MapWhite, 0);
				MarkBox(To, -Arm, -Half, -Half, Half, MapWhite, 0);
				MarkBox(To, Half, -Half, Arm, Half, MapWhite, 0);
				for (int Turn = 0; Turn < 4; ++Turn)
				{
					const double Co = std::cos(Turn * 90.0 * Rad), Si = std::sin(Turn * 90.0 * Rad);
					auto Turned = [Co, Si](double A, double U) { return std::pair<double, double>(A * Co - U * Si, A * Si + U * Co); };
					std::vector<std::pair<double, double>> Quarter = { Turned(Half, Half) }, Cap = { Turned(Arm, Half), Turned(Arm, -Half) };
					for (int Step = 0; Step <= 6; ++Step)
					{
						const double Deg = From + (90.0 - 2.0 * From) * Step / 6.0, Low = -From + 2.0 * From * Step / 6.0;
						Quarter.push_back(Turned(std::cos(Deg * Rad), std::sin(Deg * Rad)));
						Cap.push_back(Turned(Step == 0 || Step == 6 ? Edge : std::cos(Low * Rad), Step == 0 ? -Half : Step == 6 ? Half : std::sin(Low * Rad)));
					}
					MarkShape(To, std::move(Quarter), SwissRed);
					MarkShape(To, std::move(Cap), SwissRed);
				}
				return true;
			}
			if (Nation == "AUS" || Nation == "NZL")
			{
				// (the unit table's last "marking_months" row of each, its rings only: the red taken out, blue and white.
				// New Zealand's white side bars are for aircraft, so on land the two are alike; their flags tell them apart)
				MarkRing(To, 0.5, 1.0, TableBlue);
				MarkDisc(To, 0.5, TableWhite, 0);
				return true;
			}
			if (Nation == "SAF")
			{
				// (the table's: orange in place of the red)
				MarkRing(To, 0.62, 1.0, TableBlue);
				MarkRing(To, 0.3, 0.62, TableWhite);
				MarkDisc(To, 0.3, TableOrange, 0);
				return true;
			}
			if (Nation == "IND")
			{
				// (the table's last: dark blue with a light blue middle)
				MarkRing(To, 0.45, 1.0, TableNavy);
				MarkDisc(To, 0.45, TablePale, 0);
				return true;
			}
			if (Nation == "POL")
			{
				// (the map painter's chequer: a white square, its side the place's width, red in two opposite quarters. A
				// mark's across runs to the left of whoever looks at the plate (PaintMark's Across), on every side of her
				// alike, so the red is seen upper left and lower right)
				MarkBox(To, -1.0, -1.0, 0.0, 0.0, MapRed, 0);
				MarkBox(To, 0.0, 0.0, 1.0, 1.0, MapRed, 0);
				MarkBox(To, -1.0, 0.0, 0.0, 1.0, MapWhite, 0);
				MarkBox(To, 0.0, -1.0, 1.0, 0.0, MapWhite, 0);
				return true;
			}
			if (!bNewMarks && (Nation == "POR" || Nation == "CHN" || Nation == "CHI" || Nation == "VEN"))
			{
				return false;
			}
			if (Nation == "POR")
			{
				MarkRing(To, 0.62, 1.0, MapRed);
				MarkDisc(To, 0.62, MapGreen, 0);
				return true;
			}
			if (Nation == "TUR")
			{
				// (a thin white ring round the red: no crescent)
				MarkRing(To, 0.8, 1.0, MapWhite);
				MarkDisc(To, 0.8, TurkishRed, 0);
				return true;
			}
			if (Nation == "CHN" || Nation == "CHI")
			{
				MarkRing(To, 0.45, 1.0, ChineseBlue);
				MarkDisc(To, 0.45, MapWhite, 0);
				return true;
			}
			if (Nation == "BRA")
			{
				// (the table's star: green, yellow, blue and white five-pointed stars, one inside the other)
				MarkStarBand(To, 1.0, 0.78, TableGreen);
				MarkStarBand(To, 0.78, 0.56, MapYellow);
				MarkStarBand(To, 0.56, 0.32, TableBlue);
				MarkStar(To, 0.32, TableWhite, 0);
				return true;
			}
			if (Nation == "CHL")
			{
				// (a red ring, a blue disc, and a white five-pointed star on the blue)
				MarkRing(To, 0.8, 1.0, MapRed);
				MarkRoundStar(To, 0.72, 0.8, TableBlue);
				MarkStar(To, 0.72, TableWhite, 0);
				return true;
			}
			if (Nation == "VEN")
			{
				// (Colombia's, with a thin white ring outside the yellow so that it is not hers)
				MarkRing(To, 0.9, 1.0, TableWhite);
				MarkRing(To, 0.66, 0.9, MapYellow);
				MarkRing(To, 0.33, 0.66, TableBlue);
				MarkDisc(To, 0.33, MapRed, 0);
				return true;
			}
			return false;
		}

		/** Which mark her owner painted: each nation's plain period marking, never a party emblem (the art director's
		 * rule). By the battle's month as before: the file's own "mark_months" rows for her nation first (the British:
		 * none, then the recognition flash from November 1941, the Allies' white star from July 1943); "none" where her
		 * army painted none that the art director has ruled on. With bAnyYear (Dress::bAnyYear, release 2, the trial word
		 * "anyyear"; Brian, 26 November 2026: "have the paint be on it regardless of the year", of a British tank at
		 * Cairo with no markings) no month chooses it and none leaves her bare: the first mark her file's rows give, else
		 * her nation's first. With bAllMarks (Dress::bAllMarks, the trial word "allmarks") a nation with none of these
		 * wears her own of the art director's thirty-eight ("mark " and her tag; Vichy the French roundel), three of
		 * them only with bNewMarks, and no mark goes by the year either. The art director's rulings of 26 November,
		 * 06:17Z, under either word: the flash is the campaign map's own, red, white, red ("red flash"), and never the
		 * Allies' star, which is America's; the British and the Canadians wear it; Australia, New Zealand, South Africa
		 * and India wear it until "allmarks" gives them their own roundels; Poland never wears it (bare until her
		 * chequer comes with "allmarks"). */
		std::string MarkWorn(const std::string& Nation, int Year, int Month, const Json::Value& Months, bool bAnyYear, bool bAllMarks, bool bNewMarks)
		{
			const bool bNoYear = bAnyYear || bAllMarks;
			const int Key = Year * 12 + Month;
			auto KeyOf = [](const std::string& Text, int Otherwise)
			{
				int Y = 0, M = 0;
				return std::sscanf(Text.c_str(), "%d-%d", &Y, &M) == 2 ? Y * 12 + M : Otherwise;
			};
			auto NameOf = [bNoYear](const std::string& Kind) { return Kind == "star" ? std::string("white star") : Kind == "flash" && bNoYear ? std::string("red flash") : Kind; };
			const bool bOwnMark = Nation == "AUS" || Nation == "NZL" || Nation == "SAF" || Nation == "IND" || Nation == "POL";
			if (bAllMarks && bOwnMark)
			{
				return "mark " + Nation;
			}
			const Json::Value Rows = Months[Nation];
			// (no mark by the year: the first mark her file's rows give, whatever their months; none there, her nation's below)
			for (size_t I = 0; bNoYear && I < Rows.Count(); ++I)
			{
				const std::string Kind = Rows.At(I)["mark"].Str("none");
				if (Kind != "none")
				{
					return NameOf(Kind);
				}
			}
			for (size_t I = 0; !bNoYear && I < Rows.Count(); ++I)
			{
				const Json::Value Row = Rows.At(I);
				if (KeyOf(Row["from"].Str(), -1) <= Key && Key <= KeyOf(Row["to"].Str(), 1 << 30))
				{
					const std::string Kind = Row["mark"].Str("none");
					return NameOf(Kind);
				}
			}
			if (Nation == "GER")
			{
				return "cross";
			}
			// (the Free French wear the Americans' star as shipped; with every nation's mark, France's own roundel, on
			// land as on the campaign map: the star is America's (the art director, 26 November 2026 13:09Z))
			if (Nation == "USA" || (Nation == "FFR" && !bAllMarks))
			{
				return "white star";
			}
			if (Nation == "SOV")
			{
				return "red star";
			}
			if (bNoYear && (Nation == "UK" || Nation == "CAN" || bOwnMark))
			{
				// (the flash in every year: not bare before November 1941, never the Allies' star from July 1943; the
				// Poles bare, never in a British flash)
				return Nation == "POL" ? "none" : "red flash";
			}
			if (Nation == "UK" || Nation == "CAN" || Nation == "AUS" || Nation == "NZL" || Nation == "SAF" || Nation == "IND" || (Nation == "POL" && Year >= 1940))
			{
				return Key >= 1943 * 12 + 7 ? "white star" : Key >= 1941 * 12 + 11 ? "flash" : "none";
			}
			if (Nation == "ITA")
			{
				return "rectangle";
			}
			if (Nation == "JAP")
			{
				return "army star";
			}
			if (Nation == "FRA" || (bAllMarks && (Nation == "VIC" || Nation == "FFR")))
			{
				// (with every nation's mark, France's in the campaign map's order, red outside: the kit's first roundel
				// has its colours the British way about, blue outside)
				return bAllMarks ? "red roundel" : "roundel";
			}
			if (bAllMarks && NationMark(Nation, nullptr, bNewMarks))
			{
				return "mark " + Nation;
			}
			return "none";
		}

		/** Whether her crews painted the mark by hand (the Soviet star, the British flash, the Italian patch, the Japanese
		 * star: slightly uneven brushed edges) rather than through a stencil (the German cross, the American star, the
		 * French roundel: sharp edges, scuffed); the art director, 24 November. */
		bool MarkByHand(const std::string& Kind)
		{
			return Kind == "red star" || Kind == "flash" || Kind == "red flash" || Kind == "rectangle" || Kind == "army star";
		}

		/** A mark's real painted size: half its overall width in metres, as PaintMark's Radius (Dress::bRealMarks, the
		 * trial word "realmarks"; Brian, 26 November 2026: "the tank markings are way to big"; the art director's rule
		 * of 17:24Z the same day: a mark's size comes from the real mark, in metres, never from a share of the plate).
		 * By her kind and role (her file's "kind" and "role"), her name, and whether the place looks up (a bonnet, a
		 * deck). The figures, each looked up and then checked by a second reader, 26 November 2026; where no order or
		 * table was found the figure is what photographs show, and says so:
		 *   the German cross: 0.25 m, the figure commonly given for the black cross of 1940 on, on the Panzer III and IV
		 *     ("about 10 inches or 25 cm tall"); 0.30 m on the Tiger's and the Panther's hull (photographs: none is
		 *     recorded). The one order with sizes, of July 1939, gave 0.34 m on their sides for the solid white cross of
		 *     the Polish campaign, which the order of October 1939 replaced without a size;
		 *   the American star, by Wise's table of the 1942 to 1945 sizes, across its points: 15 in (0.38 m) on a medium
		 *     tank's turret and hull sides and on an armoured car; 20 in (0.51 m) on a light tank's turret, a tank
		 *     destroyer, a self-propelled gun and a half-track; a jeep's bonnet 15 in and her sides 6 in (0.15 m); a
		 *     motorcycle's tank 6 in; a lorry's door 25 in (0.64 m); a towed gun wore none (0.25 m at most);
		 *   the British flash: 18 in by 10 in (0.46 by 0.25 m), the flash of 1942 (the desert's of late 1941 was 18 in
		 *     square; no size is recorded for the red, white, red one, taken as the same);
		 *   the Red Army's star: no order found; 0.30 m, within what photographs show (0.2 to 0.6);
		 *   the Japanese army's star on the front plate: no order found; about 0.12 m in photographs;
		 *   the Italian company rectangle: 0.20 by 0.12 m, the figure commonly given;
		 *   the French roundel: no order found; about 0.35 m in photographs;
		 *   a nation with no record (the thirty-eight): 0.25 m (the documented figures nearest it are Finland's own, 0.325 m
		 *     in 1941 and a cockade of 0.24 or 0.30 m in 1945), and never over half the height of the plate (PlateHigh,
		 *     the caller's; the art director's ruling of 17:39Z: at a third a small army's mark sat at six tenths of
		 *     France's on the same turret, "which says a small army is a lesser one").
		 * 0: none known for the kind, her place's own. */
		double MarkReal(const std::string& MarkKind, const std::string& VehicleKind, const std::string& Role, const std::string& ModelName, bool bOnTop)
		{
			const double Inch = 0.0254;
			if (MarkKind == "cross")
			{
				return (ModelName.compare(0, 5, "Tiger") == 0 || ModelName.compare(0, 7, "Panther") == 0 ? 0.30 : 0.25) / 2.0;
			}
			if (MarkKind == "white star")
			{
				if (VehicleKind == "bike")
				{
					return 6.0 * Inch / 2.0;
				}
				if (Role == "light car")
				{
					return (bOnTop ? 15.0 : 6.0) * Inch / 2.0;
				}
				if (Role == "lorry" || Role == "anti-aircraft truck")
				{
					return 25.0 * Inch / 2.0;
				}
				if (VehicleKind == "gun")
				{
					return 0.25 / 2.0;
				}
				if (Role == "medium tank" || Role == "heavy tank" || Role == "armored car")
				{
					return 15.0 * Inch / 2.0;
				}
				return 20.0 * Inch / 2.0;
			}
			if (MarkKind == "flash" || MarkKind == "red flash")
			{
				return 18.0 * Inch / 2.0;
			}
			if (MarkKind == "red star")
			{
				return 0.30 / 2.0;
			}
			if (MarkKind == "army star")
			{
				return 0.12 / 2.0 / 0.7; // (its star is drawn at 0.7 of the mark's own size: MarkPieces)
			}
			if (MarkKind == "rectangle")
			{
				return 0.20 / 2.0;
			}
			if (MarkKind == "roundel" || MarkKind == "red roundel")
			{
				return 0.35 / 2.0;
			}
			if (MarkKind.compare(0, 5, "mark ") == 0)
			{
				return 0.25 / 2.0;
			}
			return 0.0;
		}

		/** How high the one face of her skin under a mark's place stands, metres: up and down from the place along the
		 * mark's own up, a centimetre at a time, for as long as the outermost skin there still faces the mark's way and
		 * does not step (a plate's edge, a lip, a hatch, a turret's ring). 0 where the place itself finds no skin. Only
		 * her own first OwnPoints points are her skin (0: all of them): a mark laid on her before is not. With
		 * Dress::bRealMarks a mark that has no record takes at most half of it (the art director, 26 November 2026).
		 * ToMiddle: from the place to the middle of that height (a captor's big mark is laid there). bSideways: the same
		 * read across the mark's up in place of along it (how wide the face is: a captor's roof mark is bounded by the
		 * shorter of the two). */
		double PlateHigh(const Mesh& Out, const V3& Pivot, const V3& At, const V3& Facing, size_t OwnPoints, V3* ToMiddle = nullptr, bool bSideways = false)
		{
			const V3 F = Facing.Unit(V3(1.0, 0.0, 0.0));
			const V3 Hint = std::fabs(F.Z) > 0.8 ? V3(1.0, 0.0, 0.0) : V3(0.0, 0.0, 1.0);
			const V3 Up0 = (Hint - F * F.Dot(Hint)).Unit(V3(0.0, 0.0, 1.0));
			const V3 Across0 = Up0.Cross(F).Unit(V3(0.0, 1.0, 0.0));
			const V3 Up = bSideways ? Across0 : Up0;
			const V3 Across = bSideways ? Up0 : Across0;
			const V3 Place = At - Pivot;
			const double Front = 0.04, Back = 0.3, Reach = 1.0;
			struct Tri
			{
				V3 A, E1, E2;
				double Out;
			};
			std::vector<Tri> Near;
			auto PointOf = [&Out](uint32_t I) { return V3(Out.Points[I * 3], Out.Points[I * 3 + 1], Out.Points[I * 3 + 2]); };
			for (size_t T = 0; T + 2 < Out.Triangles.size(); T += 3)
			{
				const uint32_t I0 = Out.Triangles[T], I1 = Out.Triangles[T + 1], I2 = Out.Triangles[T + 2];
				if (OwnPoints > 0 && std::max({ I0, I1, I2 }) >= OwnPoints)
				{
					continue;
				}
				const V3 A = PointOf(I0), B = PointOf(I1), C = PointOf(I2);
				double Lo[3] = { 1e9, 1e9, 1e9 }, Hi[3] = { -1e9, -1e9, -1e9 };
				for (const V3& P : { A, B, C })
				{
					const V3 D = P - Place;
					const double Co[3] = { D.Dot(Across), D.Dot(Up), D.Dot(F) };
					for (int K = 0; K < 3; ++K)
					{
						Lo[K] = std::min(Lo[K], Co[K]);
						Hi[K] = std::max(Hi[K], Co[K]);
					}
				}
				if (Hi[0] < -0.01 || Lo[0] > 0.01 || Hi[1] < -Reach || Lo[1] > Reach || Hi[2] < -Back || Lo[2] > Front)
				{
					continue;
				}
				const V3 Face = (B - A).Cross(C - A);
				const V3 N0(Out.Normals[I0 * 3], Out.Normals[I0 * 3 + 1], Out.Normals[I0 * 3 + 2]);
				Near.push_back({ A, B - A, C - A, (Face.Dot(N0) >= 0.0 ? Face : -Face).Unit(F).Dot(F) });
			}
			// (the ray in against the facing, as PaintMark's: the outermost skin that faces out; how far behind the place's
			// own flat it lies and how squarely it faces the mark's way)
			auto Cast = [&Near, &F, &Up, &Place, Front, Back](double U, double& Behind, double& Square)
			{
				const V3 From = Place + Up * U + F * Front;
				const V3 Way = -F;
				double Nearest = Front + Back;
				bool bHit = false;
				for (const Tri& T : Near)
				{
					if (T.Out < 0.2)
					{
						continue;
					}
					const V3 Pv = Way.Cross(T.E2);
					const double Det = T.E1.Dot(Pv);
					if (std::fabs(Det) < 1e-12)
					{
						continue;
					}
					const double Inv = 1.0 / Det;
					const V3 Sv = From - T.A;
					const double Bu = Sv.Dot(Pv) * Inv;
					if (Bu < -1e-6 || Bu > 1.0 + 1e-6)
					{
						continue;
					}
					const V3 Qv = Sv.Cross(T.E1);
					const double Bv = Way.Dot(Qv) * Inv;
					if (Bv < -1e-6 || Bu + Bv > 1.0 + 1e-6)
					{
						continue;
					}
					const double Far = T.E2.Dot(Qv) * Inv;
					if (Far < 0.0 || Far >= Nearest)
					{
						continue;
					}
					Nearest = Far;
					Behind = Far - Front;
					Square = T.Out;
					bHit = true;
				}
				return bHit;
			};
			double Behind0 = 0.0, Square0 = 0.0;
			if (!Cast(0.0, Behind0, Square0))
			{
				return 0.0;
			}
			double High = 0.0, Above = 0.0;
			for (const double Way : { 1.0, -1.0 })
			{
				double Last = Behind0;
				for (int K = 1; K <= 100; ++K)
				{
					double Behind = 0.0, Square = 0.0;
					// (a step of more than 8 mm in a centimetre, or a face turned more than some 37 degrees from the mark's
					// way: the plate has ended)
					if (!Cast(Way * 0.01 * K, Behind, Square) || std::fabs(Behind - Last) > 0.008 || Square < 0.8)
					{
						break;
					}
					Last = Behind;
					High += 0.01;
					Above += Way * 0.01;
				}
			}
			if (ToMiddle)
			{
				// (from the place to the middle of that height, along the mark's own up)
				*ToMiddle = Up * (Above / 2.0);
			}
			return High;
		}

		/** A mark's pieces, bottom layer first. bReal (Dress::bRealMarks): the British flash in its real shape, 18 inches
		 * by 10, in place of the shipped one's 1.2 to 1 and the campaign map's 1.6 to 1 (three equal bands either way). */
		void MarkPieces(const std::string& Kind, std::vector<MarkPiece>& Out, bool bReal = false)
		{
			Out.clear();
			if (bReal && (Kind == "flash" || Kind == "red flash"))
			{
				const double Tall = 10.0 / 18.0;
				const MarkPaint Outer = Kind == "flash" ? MarkWhite : MarkRed, Inner = Kind == "flash" ? MarkRed : MarkWhite;
				MarkBox(Out, -1.0, -Tall, -1.0 / 3.0, Tall, Outer, 0);
				MarkBox(Out, -1.0 / 3.0, -Tall, 1.0 / 3.0, Tall, Inner, 0);
				MarkBox(Out, 1.0 / 3.0, -Tall, 1.0, Tall, Outer, 0);
				return;
			}
			if (Kind == "cross")
			{
				// The straight-armed beam cross (the art director: "the plain beam cross only"): a black cross over a
				// slightly wider white one of the same length, so the white shows only along the arms' sides and each arm
				// is black right to its end (the art director's mend of 24 November). Laid as one coat of pieces side by
				// side: a layer of black over white stood off a stepped plate (the Tiger's welded seams) let the white show
				// through in cracks.
				const double E = 1.0, W = 0.36, K = 0.27;
				MarkBox(Out, -K, -E, K, E, MarkBlack, 0);
				MarkBox(Out, -E, -K, -K, K, MarkBlack, 0);
				MarkBox(Out, K, -K, E, K, MarkBlack, 0);
				// (the white along the upright arms' sides, the four inside corners with them; then along the level arms')
				MarkBox(Out, K, K, W, E, MarkWhite, 0);
				MarkBox(Out, -W, K, -K, E, MarkWhite, 0);
				MarkBox(Out, K, -E, W, -K, MarkWhite, 0);
				MarkBox(Out, -W, -E, -K, -K, MarkWhite, 0);
				MarkBox(Out, W, K, E, W, MarkWhite, 0);
				MarkBox(Out, W, -W, E, -K, MarkWhite, 0);
				MarkBox(Out, -E, K, -W, W, MarkWhite, 0);
				MarkBox(Out, -E, -W, -W, -K, MarkWhite, 0);
			}
			else if (Kind == "white star")
			{
				MarkStar(Out, 1.0, MarkWhite, 0); // the Allies' plain white star
			}
			else if (Kind == "red star")
			{
				MarkStar(Out, 1.0, MarkRed, 0); // the Red Army's plain red star
			}
			else if (Kind == "flash")
			{
				// The British recognition flash: white, red, white, upright bars side by side.
				MarkBox(Out, -0.9, -0.75, -0.3, 0.75, MarkWhite, 0);
				MarkBox(Out, -0.3, -0.75, 0.3, 0.75, MarkRed, 0);
				MarkBox(Out, 0.3, -0.75, 0.9, 0.75, MarkWhite, 0);
			}
			else if (Kind == "red flash")
			{
				// The flash as the campaign map's pieces wear it (Campaign/CampaignMiniatures.cpp, UK-FLASH; the art
				// director, 26 November 2026: one nation, one mark): red, white, red, three upright bands of equal width,
				// 1.6 wide to 1 high. The red outside holds its edge on a sand coat, where a white band melts into stone.
				MarkBox(Out, -1.0, -0.62, -1.0 / 3.0, 0.62, MarkRed, 0);
				MarkBox(Out, -1.0 / 3.0, -0.62, 1.0 / 3.0, 0.62, MarkWhite, 0);
				MarkBox(Out, 1.0 / 3.0, -0.62, 1.0, 0.62, MarkRed, 0);
			}
			else if (Kind == "rectangle")
			{
				// The Italians' company rectangle, the first company's red, with the first platoon's one white bar (their
				// tanks wore no national cockade on their sides).
				MarkBox(Out, -1.0, -0.62, -0.11, 0.62, MarkRed, 0);
				MarkBox(Out, -0.11, -0.62, 0.11, 0.62, MarkWhite, 0);
				MarkBox(Out, 0.11, -0.62, 1.0, 0.62, MarkRed, 0);
			}
			else if (Kind == "army star")
			{
				MarkStar(Out, 0.7, MarkYellow, 0); // the Japanese army's small yellow star
			}
			else if (Kind == "roundel")
			{
				// The French tricolour roundel of 1940, blue outside.
				MarkRing(Out, 0.66, 1.0, MarkBlue);
				MarkRing(Out, 0.33, 0.66, MarkWhite);
				MarkDisc(Out, 0.33, MarkRed, 0);
			}
			else if (Kind == "red roundel")
			{
				// France's roundel as the campaign map's pieces wear it (Campaign/CampaignMiniatures.cpp: FRA, VIC and FFR,
				// red, white, blue from the outside in): the kit's "roundel" above has the colours the other way about,
				// which is Britain's. Worn with every nation's mark (Dress::bAllMarks), in the kit's own three paints.
				MarkRing(Out, 0.66, 1.0, MarkRed);
				MarkRing(Out, 0.33, 0.66, MarkWhite);
				MarkDisc(Out, 0.33, MarkBlue, 0);
			}
			else if (Kind.compare(0, 5, "mark ") == 0)
			{
				NationMark(Kind.substr(5), &Out, true); // one of the thirty-eight nations' own (Dress::bAllMarks)
			}
		}

		/** A country's own mark (NationKit::Emblem) as pieces, bottom coat first, each layer in the coat that NationKit::Coats
		 * gives it. A bar that reaches out past the mark's disc is an aircraft's and is left out (as the campaign's vehicles
		 * leave it), and its colours are paint in the field, a little duller than the flag's. */
		void OwnPieces(const NationKit::Emblem& Mark, std::vector<MarkPiece>& Out)
		{
			Out.clear();
			NationKit::Emblem Kept;
			for (const NationKit::Layer& L : Mark)
			{
				const bool bPast = L.Of == NationKit::Layer::Shape::Bar && std::max({ std::fabs(L.Across0), std::fabs(L.Across1), std::fabs(L.Up0), std::fabs(L.Up1) }) > 1.001;
				if (!bPast) Kept.push_back(L);
			}
			const std::vector<int> Coats = NationKit::Coats(Kept);
			for (size_t I = 0; I < Kept.size(); ++I)
			{
				const NationKit::Layer& L = Kept[I];
				const int Layer = Coats[I];
				const unsigned Dull = NationKit::Darker(L.Colour, 0.88);
				const MarkPaint C{ static_cast<uint8_t>((Dull >> 16) & 255u), static_cast<uint8_t>((Dull >> 8) & 255u), static_cast<uint8_t>(Dull & 255u) };
				const size_t First = Out.size();
				switch (L.Of)
				{
				case NationKit::Layer::Shape::Ring:
					if (L.Inner > 0.0) MarkRing(Out, L.Inner, L.Outer, C);
					else MarkDisc(Out, L.Outer, C, Layer);
					break;
				case NationKit::Layer::Shape::Triangle:
				{
					MarkPiece P;
					for (int K = 0; K < 3; ++K)
					{
						const double A = L.Turn * Rad + K * 2.0 * Pi / 3.0;
						P.Outline.push_back({ L.Outer * std::sin(A), L.Outer * std::cos(A) });
					}
					P.R = C.R;
					P.G = C.G;
					P.B = C.B;
					Out.push_back(std::move(P));
					break;
				}
				case NationKit::Layer::Shape::Star:
				{
					// (its points as kites from the middle, each convex)
					const double In = L.Outer * L.Inner;
					const int Points = std::max(3, L.Points);
					for (int K = 0; K < Points; ++K)
					{
						const double A = K * 2.0 * Pi / Points, H = Pi / Points;
						MarkPiece P;
						P.Outline = { { 0.0, 0.0 }, { In * std::sin(A - H), In * std::cos(A - H) }, { L.Outer * std::sin(A), L.Outer * std::cos(A) }, { In * std::sin(A + H), In * std::cos(A + H) } };
						P.R = C.R;
						P.G = C.G;
						P.B = C.B;
						Out.push_back(std::move(P));
					}
					break;
				}
				case NationKit::Layer::Shape::Bar:
					MarkBox(Out, std::min(L.Across0, L.Across1), std::min(L.Up0, L.Up1), std::max(L.Across0, L.Across1), std::max(L.Up0, L.Up1), C, Layer);
					break;
				}
				for (size_t K = First; K < Out.size(); ++K) Out[K].Layer = Layer;
			}
		}

		/**
		 * Paints one mark on one level of a body (Out: its points from Pivot, model axes) at At (model frame), facing
		 * out along Facing, Radius metres: each piece cut into a grid of about Step metres, every point carried in along
		 * the facing onto her own skin (the outermost of her triangles there that faces out) and stood Lift metres off
		 * it (a layer a little more), so a mark on a rounded turret lies on the round as a painted one. Where her file's
		 * place would hang the mark over an edge (a wheel arch, a body's top lip, a step in a plate), it is moved the
		 * least that sets the whole of it on one face of her skin (up to six tenths of its radius), else made smaller
		 * (to seven tenths); what still finds no skin is left out. Each point takes some of the skin's own colour under
		 * it (more where her file's "dust" says the mark is dusty: 0 to 100) and the skin's soot, so it weathers and
		 * burns as she does. Gives the triangles added (Moved: how far it was moved, metres; Scale: its size kept).
		 *
		 * The art director's mends of 24 November ("a mark should never be cleaner than the paint around it"): where Skin
		 * gives her own dirt, each point of the mark takes exactly what her skin under it took over its paint (her file's
		 * road dust, haze, chips to the metal, creases' shade and exhaust soot, or the game's own dust and chipped edges);
		 * its lower third takes more of the track's dust; it is chipped back to her paint here and there (most at a plate's
		 * edge and round a bolt or a weld); a stencilled mark is scuffed in streaks and a hand-painted one (bHand) has
		 * slightly uneven brushed edges. bMustFit: none at all where no place within reach takes the whole of it.
		 *
		 * bReadable (Dress::bAllMarks, the art director's rules of 26 November 2026): the mark takes at most half the dirt
		 * of the coat round it, and on a light coat its white may rise to 20 levels brighter than the coat beside it.
		 *
		 * Clear and FlakeMost (Dress::bRealMarks, her rules of 17:24Z the same day): the mark fits only where it has Clear
		 * metres of the same face beyond its own ends, each way (a plate's edge, a hatch, a slit); a flake of chipped
		 * paint reaches at most FlakeMost of the mark's half-width from its own middle (0.085: a tenth of the mark across).
		 * StepMost (metres; the British flash where it is painted larger than her file's place): the mark fits only where
		 * the skin under it does not step by more than that between three samples in a row, across or up (a pistol
		 * port's boss, a hatch's lip: a round turret's own curve is a few millimetres, a rivet's head under a
		 * centimetre), so a mark made larger is moved clear of a fitting rather than laid over it.
		 * AtLeast (metres, half its width; a captured tank's back and roof marks, the art director's floor of 27 November
		 * 2026): none
		 * at all where the skin takes the mark only smaller than that.
		 */
		struct MarkSkin
		{
			const std::vector<uint32_t>* Raw = nullptr; // her body's points' places in her file's mesh
			const std::vector<float>* Dirt = nullptr;   // per file point: what her paint was scaled by, then what was added (linear rgb)
			size_t Count = 0;                           // her own points (before any mark)
			Lin DustColour = Lin(0.33, 0.27, 0.15);
		};
		size_t PaintMark(Mesh& Out, const V3& Pivot, const std::vector<MarkPiece>& Pieces, const V3& At, const V3& Facing, double Radius,
			double Dust, double Step, double Lift, uint64_t Seed, const MarkSkin& Skin = MarkSkin(), bool bHand = false, bool bMustFit = false,
			double* Moved = nullptr, double* Scale = nullptr, bool bReadable = false, double Clear = 0.0, double FlakeMost = 0.12, double StepMost = 0.0,
			double AtLeast = 0.0)
		{
			const V3 F = Facing.Unit(V3(1.0, 0.0, 0.0));
			// (on a wall its top is toward the sky; on a roof, toward her front)
			const V3 Hint = std::fabs(F.Z) > 0.8 ? V3(1.0, 0.0, 0.0) : V3(0.0, 0.0, 1.0);
			const V3 Up = (Hint - F * F.Dot(Hint)).Unit(V3(0.0, 0.0, 1.0));
			const V3 Across = Up.Cross(F).Unit(V3(0.0, 1.0, 0.0));
			const V3 Place = At - Pivot;
			const double Front = 0.04, Back = 0.06 + 0.25 * Radius, Shift = 0.6 * Radius;
			double Reach = 0.0;
			for (const MarkPiece& P : Pieces)
			{
				for (const auto& C : P.Outline)
				{
					Reach = std::max(Reach, std::max(std::fabs(C.first), std::fabs(C.second)) * Radius);
				}
			}
			// (with room asked for round it, Clear: that much further each way; none asked, the sum is the same number)
			const double Around = Reach + Shift + 0.02 + Clear;
			// Her triangles about the place: within the mark's reach (and the most it may move) across and up, and Front
			// before to Back behind it.
			struct Tri
			{
				V3 A, E1, E2;
				uint32_t I0, I1, I2;
			};
			std::vector<Tri> Near;
			auto PointOf = [&Out](uint32_t I) { return V3(Out.Points[I * 3], Out.Points[I * 3 + 1], Out.Points[I * 3 + 2]); };
			for (size_t T = 0; T + 2 < Out.Triangles.size(); T += 3)
			{
				const uint32_t I0 = Out.Triangles[T], I1 = Out.Triangles[T + 1], I2 = Out.Triangles[T + 2];
				if (Skin.Count > 0 && std::max({ I0, I1, I2 }) >= Skin.Count)
				{
					continue; // (another mark's: only her own skin takes one)
				}
				const V3 A = PointOf(I0), B = PointOf(I1), C = PointOf(I2);
				double Lo[3] = { 1e9, 1e9, 1e9 }, Hi[3] = { -1e9, -1e9, -1e9 };
				for (const V3& P : { A, B, C })
				{
					const V3 D = P - Place;
					const double Co[3] = { D.Dot(Across), D.Dot(Up), D.Dot(F) };
					for (int K = 0; K < 3; ++K)
					{
						Lo[K] = std::min(Lo[K], Co[K]);
						Hi[K] = std::max(Hi[K], Co[K]);
					}
				}
				if (Hi[0] < -Around || Lo[0] > Around || Hi[1] < -Around || Lo[1] > Around || Hi[2] < -Back || Lo[2] > Front)
				{
					continue;
				}
				Near.push_back({ A, B - A, C - A, I0, I1, I2 });
			}
			// The ray in against the facing from Front before Flat (Moller and Trumbore's), to the outermost skin that faces
			// out (the inside of a plate behind it is passed by): how far behind Flat it lies, and where.
			struct Hit
			{
				const Tri* T = nullptr;
				double U = 0.0, V = 0.0, Behind = 0.0;
			};
			auto Cast = [&Near, &Out, &F, Front, Back](const V3& Flat)
			{
				Hit Best;
				double Nearest = Front + Back;
				const V3 From = Flat + F * Front;
				const V3 Way = -F;
				for (const Tri& T : Near)
				{
					const V3 Pv = Way.Cross(T.E2);
					const double Det = T.E1.Dot(Pv);
					if (std::fabs(Det) < 1e-12)
					{
						continue;
					}
					const double Inv = 1.0 / Det;
					const V3 S = From - T.A;
					const double Bu = S.Dot(Pv) * Inv;
					if (Bu < -1e-6 || Bu > 1.0 + 1e-6)
					{
						continue;
					}
					const V3 Qv = S.Cross(T.E1);
					const double Bv = Way.Dot(Qv) * Inv;
					if (Bv < -1e-6 || Bu + Bv > 1.0 + 1e-6)
					{
						continue;
					}
					const double Far = T.E2.Dot(Qv) * Inv;
					if (Far < 0.0 || Far >= Nearest)
					{
						continue;
					}
					const V3 Face = T.E1.Cross(T.E2);
					const V3 N0(Out.Normals[T.I0 * 3], Out.Normals[T.I0 * 3 + 1], Out.Normals[T.I0 * 3 + 2]);
					if ((Face.Dot(N0) >= 0.0 ? Face : -Face).Unit().Dot(F) < 0.2)
					{
						continue;
					}
					Nearest = Far;
					Best.T = &T;
					Best.U = Bu;
					Best.V = Bv;
					Best.Behind = Far - Front;
				}
				return Best;
			};

			// Where it fits: the place, or the nearest move (then a smaller size) that has every sample of the mark on her
			// skin, on one face of it (the depth under it spread no more than its round allows).
			std::vector<std::pair<double, double>> Samples;
			std::vector<int> Cells; // (each sample's place in the 13 by 13 grid: StepMost reads its neighbours)
			for (int J = -6; J <= 6; ++J)
			{
				for (int I = -6; I <= 6; ++I)
				{
					const double A = I / 6.0, U = J / 6.0;
					bool bIn = false;
					for (const MarkPiece& P : Pieces)
					{
						bool bInside = true;
						for (size_t K = 0; K < P.Outline.size() && bInside; ++K)
						{
							const auto& C0 = P.Outline[K];
							const auto& C1 = P.Outline[(K + 1) % P.Outline.size()];
							bInside = (C1.first - C0.first) * (U - C0.second) - (C1.second - C0.second) * (A - C0.first) >= -1e-9;
						}
						bIn = bIn || bInside;
					}
					if (bIn)
					{
						Samples.push_back({ A, U });
						Cells.push_back((J + 6) * 13 + (I + 6));
					}
				}
			}
			// (Clear: each sample is pushed out from the mark's middle by that much at the mark's own ends, across and up,
			// and by its share of the way there nearer in, so the mark's whole outline stands that far inside the face)
			double EndA = 0.0, EndU = 0.0;
			for (const auto& Sm : Samples)
			{
				EndA = std::max(EndA, std::fabs(Sm.first));
				EndU = std::max(EndU, std::fabs(Sm.second));
			}
			auto Fits = [&](const V3& Middle, double Size)
			{
				double Lo = 1e9, Hi = -1e9;
				std::array<double, 169> Deep;
				if (StepMost > 0.0)
				{
					Deep.fill(1e9);
				}
				for (size_t K = 0; K < Samples.size(); ++K)
				{
					const auto& Sm = Samples[K];
					const Hit H = Clear > 0.0 ? Cast(Middle + Across * (Sm.first * Size + Clear * Sm.first / std::max(EndA, 1e-6))
						+ Up * (Sm.second * Size + Clear * Sm.second / std::max(EndU, 1e-6)))
						: Cast(Middle + Across * (Sm.first * Size) + Up * (Sm.second * Size));
					if (!H.T)
					{
						return false;
					}
					Lo = std::min(Lo, H.Behind);
					Hi = std::max(Hi, H.Behind);
					if (StepMost > 0.0)
					{
						Deep[static_cast<size_t>(Cells[K])] = H.Behind;
					}
				}
				if (Hi - Lo > 0.02 + 0.2 * Size)
				{
					return false;
				}
				// (StepMost: no step in the skin under it, by three samples in a row across and up)
				for (int Cell = 0; StepMost > 0.0 && Cell < 169; ++Cell)
				{
					const int Col = Cell % 13, Row = Cell / 13;
					const double Mid = Deep[static_cast<size_t>(Cell)];
					if (Mid > 1e8)
					{
						continue;
					}
					if (Col > 0 && Col < 12 && Deep[static_cast<size_t>(Cell - 1)] < 1e8 && Deep[static_cast<size_t>(Cell + 1)] < 1e8
						&& std::fabs(Deep[static_cast<size_t>(Cell - 1)] - 2.0 * Mid + Deep[static_cast<size_t>(Cell + 1)]) > StepMost)
					{
						return false;
					}
					if (Row > 0 && Row < 12 && Deep[static_cast<size_t>(Cell - 13)] < 1e8 && Deep[static_cast<size_t>(Cell + 13)] < 1e8
						&& std::fabs(Deep[static_cast<size_t>(Cell - 13)] - 2.0 * Mid + Deep[static_cast<size_t>(Cell + 13)]) > StepMost)
					{
						return false;
					}
				}
				return true;
			};
			V3 Middle = Place;
			double Size = Radius;
			bool bFound = Fits(Middle, Size);
			for (const double Shrink : { 1.0, 0.85, 0.7 })
			{
				for (int Ring = bFound ? 7 : 1; Ring <= 6 && !bFound; ++Ring)
				{
					const double By = Shift * Ring / 6.0;
					// (up and down first: a mark keeps its place along her side; then across, then the corners)
					for (const auto& Way : { std::pair<double, double>(0.0, 1.0), { 0.0, -1.0 }, { 1.0, 0.0 }, { -1.0, 0.0 }, { 0.7071, 0.7071 }, { -0.7071, 0.7071 },
							 { 0.7071, -0.7071 }, { -0.7071, -0.7071 } })
					{
						const V3 Try = Place + Across * (Way.first * By) + Up * (Way.second * By);
						if (Fits(Try, Radius * Shrink))
						{
							Middle = Try;
							Size = Radius * Shrink;
							bFound = true;
							break;
						}
					}
				}
				if (!bFound && Shrink > 0.7 && Fits(Place, Radius * Shrink * 0.85))
				{
					Size = Radius * Shrink * 0.85;
					bFound = true;
				}
			}
			if ((!bFound && bMustFit) || Size < AtLeast)
			{
				return 0;
			}
			if (Moved)
			{
				*Moved = (Middle - Place).Length();
			}
			if (Scale)
			{
				*Scale = Size / Radius;
			}

			const double DustShare = 0.1 + 0.3 * Clamp(Dust / 100.0, 0.0, 1.0);
			const uint32_t FirstPoint = static_cast<uint32_t>(Out.Count());
			const size_t FirstTriangle = Out.Triangles.size();
			std::vector<uint8_t> Missed;
			const bool bDirt = Skin.Raw && Skin.Dirt && !Skin.Dirt->empty();
			// One point of the mark: carried onto the skin, coloured, kept.
			// (her dirt's colour as a picture's: the track's dust, and the darker grime a rain streak carries down)
			const double DustPic[3] = { static_cast<double>(ToPicture(Skin.DustColour.R)), static_cast<double>(ToPicture(Skin.DustColour.G)),
				static_cast<double>(ToPicture(Skin.DustColour.B)) };
			auto Point = [&](double A0, double U0, int Layer, const MarkPiece& P, double Streak = 0.0)
			{
				// (a hand-painted mark's edges wander a little, a few hundredths of its size, as a brush leaves them: every
				// point is moved by the same smooth noise of its place on the mark, so pieces side by side still meet point
				// for point)
				double A = A0, U = U0;
				if (bHand)
				{
					const V3 On(A0 * Size, U0 * Size, 0.0);
					A += 0.025 * (Noise(On * 8.0 + V3(0.0, 0.0, 0.5), Seed + 11) - 0.5) + 0.03 * (Noise(On * 30.0 + V3(0.0, 0.0, 1.5), Seed + 12) - 0.5);
					U += 0.025 * (Noise(On * 8.0 + V3(0.0, 0.0, 2.5), Seed + 13) - 0.5) + 0.03 * (Noise(On * 30.0 + V3(0.0, 0.0, 3.5), Seed + 14) - 0.5);
				}
				const V3 Flat = Middle + Across * (A * Size) + Up * (U * Size);
				const Hit H = Cast(Flat);
				const double Raise = Lift * (1.0 + 0.4 * Layer);
				V3 Where = Flat + F * Raise, Normal = F;
				double R = P.R, G = P.G, B = P.B;
				float Soot = 0.7f;
				if (H.T)
				{
					const uint32_t Ix[3] = { H.T->I0, H.T->I1, H.T->I2 };
					const double Wt[3] = { 1.0 - H.U - H.V, H.U, H.V };
					V3 Nm;
					double Sk[3] = { 0.0, 0.0, 0.0 };
					double Burnt = 0.0;
					for (int K = 0; K < 3; ++K)
					{
						Nm += V3(Out.Normals[Ix[K] * 3], Out.Normals[Ix[K] * 3 + 1], Out.Normals[Ix[K] * 3 + 2]) * Wt[K];
						for (int Ch = 0; Ch < 3; ++Ch)
						{
							Sk[Ch] += Out.Colours[Ix[K] * 4 + Ch] * Wt[K];
						}
						Burnt += Out.Soot[Ix[K]] * Wt[K];
					}
					Normal = Nm.Unit(F);
					if (Normal.Dot(F) < 0.2)
					{
						Normal = F;
					}
					// (the outermost of the skin about the point, half a grid's step each way (a fifth of a small mark's
					// size): the mark rides over a weld bead or a ridge narrower than its grid, up to a centimetre proud, as a
					// coat of paint would, and none pokes through it)
					double Behind = H.Behind;
					const double Half = std::min(0.5 * Step, 0.2 * Size);
					for (const V3& Off : { Across * Half, Across * -Half, Up * Half, Up * -Half })
					{
						const Hit Round = Cast(Flat + Off);
						if (Round.T && Round.Behind < Behind && Round.Behind > H.Behind - 0.01)
						{
							Behind = Round.Behind;
						}
					}
					Where = Flat - F * Behind + Normal * Raise;
					if (bDirt)
					{
						// Her own dirt over the mark's paint, as over hers (dust, haze, chips to the metal, her creases' shade,
						// soot), as a share of the way to the dirt's own colour, mixed as the eye mixes paint: never her paint's
						// own colours, so no camouflage shows through a mark, and a black stays black (the art director's
						// mends of 24 November, rounds 1 and 2).
						double Kept = 0.0, Ad[3] = { 0.0, 0.0, 0.0 };
						for (int K = 0; K < 3; ++K)
						{
							const size_t RawK = Ix[K] < Skin.Raw->size() ? (*Skin.Raw)[Ix[K]] : 0;
							for (int Ch = 0; Ch < 3; ++Ch)
							{
								Kept += (*Skin.Dirt)[RawK * 6 + static_cast<size_t>(Ch)] * Wt[K] / 3.0;
								Ad[Ch] += (*Skin.Dirt)[RawK * 6 + 3 + static_cast<size_t>(Ch)] * Wt[K];
							}
						}
						// (at most six tenths of the way: a mark under a caked hull still reads as hers)
						const double Share = Clamp(1.0 - Kept, 0.0, 0.6);
						// (bReadable: half of that, and no more than half the coat's own dirt in all: a crew repaints its
						// mark, and a mark dusted to the coat's colour is no mark)
						const double Taken = bReadable ? 0.5 * Share : Share;
						if (Share > 0.002)
						{
							R = Lerp(R, ToPicture(Ad[0] / Share), Taken);
							G = Lerp(G, ToPicture(Ad[1] / Share), Taken);
							B = Lerp(B, ToPicture(Ad[2] / Share), Taken);
						}
						// Its own dust, fine and even, graded up from its foot (the track's dust thrown up the plate), a
						// little by her file's word for the mark.
						const double Low = Smooth(-0.15, -1.0, U0);
						const double DustedAll = Clamp(0.03 + 0.1 * Clamp(Dust / 100.0, 0.0, 1.0) + 0.25 * Low + 0.04 * (Noise(Flat * 70.0, Seed + 17) - 0.5), 0.0, 0.5);
						const double Dusted = bReadable ? std::min(DustedAll, std::max(0.0, 0.5 * Clamp(1.0 - Kept, 0.0, 1.0) - Taken)) : DustedAll;
						R = Lerp(R, DustPic[0], Dusted);
						G = Lerp(G, DustPic[1], Dusted);
						B = Lerp(B, DustPic[2], Dusted);
						// (a rain streak: grime carried down, weaker on a dark paint)
						if (Streak > 0.0)
						{
							const double By = Streak * (0.1 + 0.22 * (R + G + B) / 765.0);
							R = Lerp(R, 0.66 * DustPic[0], By);
							G = Lerp(G, 0.66 * DustPic[1], By);
							B = Lerp(B, 0.66 * DustPic[2], By);
						}
						// (no mark brighter than the Sherman's star, 184, 177, 157 at its brightest, the art director's mend of
						// 24 November: the British flash on a clean light tank read the brightest thing on her)
						double CapR = 184.0, CapG = 177.0, CapB = 157.0, Want = 0.0;
						if (bReadable)
						{
							// (on a light coat, its own brightness 150 or more beside the point, a white may rise until it
							// is 20 levels brighter than that coat, never past 222, 216, 200: the British flash on a sand
							// coat was capped at the sand's own brightness and its white bands were lost. On a dark coat the
							// cap above stands. Brightness is 0.21 red, 0.72 green, 0.07 blue.)
							const double CoatBright = 0.21 * Sk[0] + 0.72 * Sk[1] + 0.07 * Sk[2];
							if (CoatBright >= 150.0)
							{
								const double DarkCap = 0.21 * 184.0 + 0.72 * 177.0 + 0.07 * 157.0, LightCap = 0.21 * 222.0 + 0.72 * 216.0 + 0.07 * 200.0;
								Want = std::min(CoatBright + 20.0, LightCap);
								const double Rise = Clamp((Want - DarkCap) / (LightCap - DarkCap), 0.0, 1.0);
								CapR = Lerp(184.0, 222.0, Rise);
								CapG = Lerp(177.0, 216.0, Rise);
								CapB = Lerp(157.0, 200.0, Rise);
							}
						}
						const double Down = std::min({ 1.0, CapR / std::max(R, 1.0), CapG / std::max(G, 1.0), CapB / std::max(B, 1.0) });
						R *= Down;
						G *= Down;
						B *= Down;
						if (Want > 0.0 && P.R >= 190 && P.G >= 190 && P.B >= 180)
						{
							// (a white paint under its dust and cap, still short of that: lifted to it, no channel past the most)
							const double Now = 0.21 * R + 0.72 * G + 0.07 * B;
							if (Now > 1.0 && Now < Want)
							{
								const double Lifted = std::min({ Want / Now, 222.0 / std::max(R, 1.0), 216.0 / std::max(G, 1.0), 200.0 / std::max(B, 1.0) });
								R *= std::max(1.0, Lifted);
								G *= std::max(1.0, Lifted);
								B *= std::max(1.0, Lifted);
							}
						}
					}
					else
					{
						const double Grime = Clamp(DustShare + 0.14 * (Noise(Flat * 9.0, Seed) - 0.5) + 0.1 * (Noise(Flat * 31.0, Seed + 1) - 0.5), 0.0, 0.6);
						R = Lerp(R, Sk[0], Grime);
						G = Lerp(G, Sk[1], Grime);
						B = Lerp(B, Sk[2], Grime);
					}
					Soot = static_cast<float>(Burnt);
				}
				Missed.push_back(H.T ? 0 : 1);
				if (!Out.Spots.empty())
				{
					// (her sheet: the mark lies where the skin under it does, so the same wear and dirt run over both)
					double On[2] = { 0.0, 0.0 }, Smoked = 0.0;
					if (H.T)
					{
						const uint32_t Ix[3] = { H.T->I0, H.T->I1, H.T->I2 };
						const double Wt[3] = { 1.0 - H.U - H.V, H.U, H.V };
						for (int K = 0; K < 3; ++K)
						{
							On[0] += Out.Spots[Ix[K] * 2] * Wt[K];
							On[1] += Out.Spots[Ix[K] * 2 + 1] * Wt[K];
							Smoked += Out.Smoke[Ix[K]] * Wt[K];
						}
					}
					Out.Spots.push_back(static_cast<float>(On[0]));
					Out.Spots.push_back(static_cast<float>(On[1]));
					Out.Smoke.push_back(static_cast<uint8_t>(Clamp(Smoked, 0.0, 255.0)));
				}
				Out.Points.insert(Out.Points.end(), { static_cast<float>(Where.X), static_cast<float>(Where.Y), static_cast<float>(Where.Z) });
				Out.Normals.insert(Out.Normals.end(), { static_cast<float>(Normal.X), static_cast<float>(Normal.Y), static_cast<float>(Normal.Z) });
				Out.Colours.insert(Out.Colours.end(), { static_cast<uint8_t>(Clamp(R, 0.0, 255.0) + 0.5), static_cast<uint8_t>(Clamp(G, 0.0, 255.0) + 0.5),
					static_cast<uint8_t>(Clamp(B, 0.0, 255.0) + 0.5), 255 });
				if (!Out.Burnt.empty())
				{
					// (the burnt coat: the mark burns to what the skin under it does)
					uint8_t To[3] = { 38, 33, 29 };
					if (H.T)
					{
						const uint32_t Ix[3] = { H.T->I0, H.T->I1, H.T->I2 };
						const double Wt[3] = { 1.0 - H.U - H.V, H.U, H.V };
						for (size_t Ch = 0; Ch < 3; ++Ch)
						{
							double Sum = 0.0;
							for (int K = 0; K < 3; ++K)
							{
								Sum += Out.Burnt[Ix[K] * 3 + Ch] * Wt[K];
							}
							To[Ch] = static_cast<uint8_t>(Clamp(Sum, 0.0, 255.0) + 0.5);
						}
					}
					Out.Burnt.insert(Out.Burnt.end(), To, To + 3);
				}
				Out.Soot.push_back(Soot);
				return static_cast<uint32_t>(Out.Soot.size() - 1);
			};
			// (counter-clockwise seen from before her facing, as her files wind theirs: across, up, out is right-handed; a
			// triangle with a corner that found no skin is left out)
			size_t Added = 0;
			auto Face = [&Out, &Added, &Missed, FirstPoint](uint32_t A, uint32_t B, uint32_t C)
			{
				if (Missed[A - FirstPoint] || Missed[B - FirstPoint] || Missed[C - FirstPoint])
				{
					return;
				}
				Out.Triangles.insert(Out.Triangles.end(), { A, B, C });
				++Added;
			};
			// The rectangles are cut on lines shared by all of them (every rectangle's edges, and a grid about Step apart from
			// the middle), so pieces side by side meet point for point and no crack opens between them on a stepped plate.
			std::vector<double> CutA, CutU;
			for (const MarkPiece& P : Pieces)
			{
				if (P.bBox)
				{
					CutA.insert(CutA.end(), { P.Outline[0].first, P.Outline[2].first });
					CutU.insert(CutU.end(), { P.Outline[0].second, P.Outline[2].second });
				}
			}
			const double Grid = Step / std::max(Size, 1e-3);
			for (int K = -static_cast<int>(1.05 / Grid); K <= static_cast<int>(1.05 / Grid); ++K)
			{
				CutA.push_back(K * Grid);
				CutU.push_back(K * Grid);
			}
			for (std::vector<double>* Cuts : { &CutA, &CutU })
			{
				std::sort(Cuts->begin(), Cuts->end());
				Cuts->erase(std::unique(Cuts->begin(), Cuts->end(), [](double X, double Y) { return std::fabs(X - Y) < 1e-6; }), Cuts->end());
			}
			auto Within = [](const std::vector<double>& Cuts, double Lo, double Hi)
			{
				std::vector<double> Kept;
				for (double C : Cuts)
				{
					if (C >= Lo - 1e-6 && C <= Hi + 1e-6)
					{
						Kept.push_back(C);
					}
				}
				return Kept;
			};
			for (const MarkPiece& P : Pieces)
			{
				if (P.bBox)
				{
					const std::vector<double> As = Within(CutA, P.Outline[0].first, P.Outline[2].first), Us = Within(CutU, P.Outline[0].second, P.Outline[2].second);
					const int NA = static_cast<int>(As.size()) - 1, NU = static_cast<int>(Us.size()) - 1;
					if (NA < 1 || NU < 1)
					{
						continue;
					}
					const uint32_t First = static_cast<uint32_t>(Out.Count());
					for (int J = 0; J <= NU; ++J)
					{
						for (int I = 0; I <= NA; ++I)
						{
							Point(As[static_cast<size_t>(I)], Us[static_cast<size_t>(J)], P.Layer, P);
						}
					}
					for (int J = 0; J < NU; ++J)
					{
						for (int I = 0; I < NA; ++I)
						{
							const uint32_t C00 = First + static_cast<uint32_t>(J * (NA + 1) + I), C10 = C00 + 1;
							const uint32_t C01 = C00 + static_cast<uint32_t>(NA + 1), C11 = C01 + 1;
							Face(C00, C10, C11);
							Face(C00, C11, C01);
						}
					}
					continue;
				}
				// A convex outline: fanned from its first corner, each fan's triangle cut into N by N.
				for (size_t K = 1; K + 1 < P.Outline.size(); ++K)
				{
					const auto& Ca = P.Outline[0];
					const auto& Cb = P.Outline[K];
					const auto& Cc = P.Outline[K + 1];
					const double Longest = std::max({ std::hypot(Cb.first - Ca.first, Cb.second - Ca.second), std::hypot(Cc.first - Cb.first, Cc.second - Cb.second),
						std::hypot(Ca.first - Cc.first, Ca.second - Cc.second) }) * Size;
					const int Cuts = std::max(1, static_cast<int>(std::ceil(Longest / Step)));
					// (rows from corner a: row J holds J + 1 points between the a-b and a-c edges)
					std::vector<uint32_t> Row, Last;
					for (int J = 0; J <= Cuts; ++J)
					{
						Row.clear();
						for (int I = 0; I <= J; ++I)
						{
							const double Tb = static_cast<double>(J - I) / Cuts, Tc = static_cast<double>(I) / Cuts;
							Row.push_back(Point(Ca.first + (Cb.first - Ca.first) * Tb + (Cc.first - Ca.first) * Tc,
								Ca.second + (Cb.second - Ca.second) * Tb + (Cc.second - Ca.second) * Tc, P.Layer, P));
						}
						if (J > 0)
						{
							for (int I = 0; I < J; ++I)
							{
								Face(Last[static_cast<size_t>(I)], Row[static_cast<size_t>(I)], Row[static_cast<size_t>(I) + 1]);
								if (I + 1 < J)
								{
									Face(Last[static_cast<size_t>(I)], Row[static_cast<size_t>(I) + 1], Last[static_cast<size_t>(I) + 1]);
								}
							}
						}
						Last.swap(Row);
					}
				}
			}
			// Wear laid over the paint, on the near level (the art director's mends of 24 November, round 2): small chips with
			// hard edges, one to three centimetres across, back to the primer and the metal (most at a plate's edge, a bolt
			// or a weld and along the mark's own edges), and a few rain streaks run down from its top. (None on a mark under
			// ten centimetres across its middle, a motorcycle's: a flake would take a whole arm of it.)
			if (bDirt && Step < 0.06 && Size >= 0.1)
			{
				auto PaintAt = [&Pieces](double A, double U) -> const MarkPiece*
				{
					for (const MarkPiece& Pc : Pieces)
					{
						bool bInside = true;
						for (size_t K = 0; K < Pc.Outline.size() && bInside; ++K)
						{
							const auto& C0 = Pc.Outline[K];
							const auto& C1 = Pc.Outline[(K + 1) % Pc.Outline.size()];
							bInside = (C1.first - C0.first) * (U - C0.second) - (C1.second - C0.second) * (A - C0.first) >= -1e-9;
						}
						if (bInside)
						{
							return &Pc;
						}
					}
					return nullptr;
				};
				auto Rough = [&](double A, double U)
				{
					const V3 Flat = Middle + Across * (A * Size) + Up * (U * Size);
					const Hit H = Cast(Flat);
					// (a plate's edge or a bend: the skin there turned from the mark's facing; a bolt or a weld: a step in it)
					double Most = H.T ? Clamp((0.97 - std::fabs(H.T->E1.Cross(H.T->E2).Unit(F).Dot(F))) / 0.12, 0.0, 1.0) : 1.0;
					for (const V3& Off : { Across * 0.012, Across * -0.012, Up * 0.012, Up * -0.012 })
					{
						const Hit Round = Cast(Flat + Off);
						Most = std::max(Most, Round.T && H.T ? Clamp((std::fabs(Round.Behind - H.Behind) - 0.002) / 0.006, 0.0, 1.0) : 1.0);
					}
					return Most;
				};
				uint64_t Roll = Mix(Seed, 0xC41Bull);
				auto Next = [&Roll]()
				{
					Roll = Mix(Roll, 0x9E37ull);
					return Unit01(Roll);
				};
				MarkPiece Primer;
				Primer.R = 86;
				Primer.G = 72;
				Primer.B = 62;
				const double Edge = 0.06;
				// (by the mark's area: some sixteen on a Sherman's star, one on a motorcycle's cross)
				const int Wanted = static_cast<int>(std::lround((bHand ? 12.0 : 16.0) * (Size / 0.2) * (Size / 0.2)));
				int Chips = 0;
				for (int Try = 0; Try < 12 * Wanted && Chips < Wanted; ++Try)
				{
					const double A = Next() * 2.0 - 1.0, U = Next() * 2.0 - 1.0;
					if (!PaintAt(A, U))
					{
						continue;
					}
					const bool bEdge = !PaintAt(A + Edge, U) || !PaintAt(A - Edge, U) || !PaintAt(A, U + Edge) || !PaintAt(A, U - Edge);
					if (Next() > 0.15 + (bEdge ? 0.45 : 0.0) + 0.5 * Rough(A, U))
					{
						continue;
					}
					// (an irregular six-sided flake, half a centimetre to one and a half from its middle, all of it on the mark)
					const double Across1 = std::min(0.005 + 0.01 * Next(), FlakeMost * Size) / Size, Squash = 0.6 + 0.4 * Next();
					std::array<std::pair<double, double>, 6> Corner;
					bool bOn = true;
					for (int K = 0; K < 6; ++K)
					{
						const double Ang = (K + 0.35 * Next()) * Pi / 3.0, Spoke = Across1 * (0.55 + 0.6 * Next());
						Corner[static_cast<size_t>(K)] = { A + Spoke * std::cos(Ang), U + Spoke * std::sin(Ang) * Squash };
						bOn = bOn && PaintAt(Corner[static_cast<size_t>(K)].first, Corner[static_cast<size_t>(K)].second);
					}
					if (!bOn)
					{
						continue;
					}
					const uint32_t Mid = Point(A, U, 2, Primer);
					uint32_t Ring[6];
					for (int K = 0; K < 6; ++K)
					{
						Ring[K] = Point(Corner[static_cast<size_t>(K)].first, Corner[static_cast<size_t>(K)].second, 2, Primer);
					}
					for (int K = 0; K < 6; ++K)
					{
						Face(Mid, Ring[K], Ring[(K + 1) % 6]);
					}
					++Chips;
				}
				const int Streaks = 2 + static_cast<int>(Next() * 3.0);
				for (int K = 0; K < Streaks; ++K)
				{
					const double A = Next() * 1.6 - 0.8;
					double Top = 1.0;
					while (Top > -1.0 && !PaintAt(A, Top))
					{
						Top -= 0.02;
					}
					if (Top <= -1.0)
					{
						continue;
					}
					// (a centimetre or so wide, narrowing as it runs down a third to four fifths of the mark, fading out)
					const double Long = 0.3 + 0.5 * Next(), Wide = (0.004 + 0.004 * Next()) / Size;
					const int Rows = std::max(2, static_cast<int>(std::ceil(Long * Size / Step)));
					std::vector<uint32_t> Last;
					for (int J = 0; J <= Rows; ++J)
					{
						const double T = static_cast<double>(J) / Rows, U = Top - 0.01 - Long * T, W = Wide * (1.0 - 0.5 * T);
						const MarkPiece* Under = PaintAt(A, U);
						if (!Under || !PaintAt(A - W, U) || !PaintAt(A + W, U))
						{
							break;
						}
						const double Strength = 0.9 * (1.0 - T) * (0.7 + 0.3 * Next());
						const std::vector<uint32_t> Row = { Point(A - W, U, 1, *Under, Strength), Point(A + W, U, 1, *Under, Strength) };
						if (!Last.empty())
						{
							// (the row below is lower: across, then up, as the grid's triangles)
							Face(Row[0], Row[1], Last[1]);
							Face(Row[0], Last[1], Last[0]);
						}
						Last = Row;
					}
				}
			}
			// (the points that found no skin, and so no triangle, taken out again)
			std::vector<int64_t> NewIndex(Out.Count() - FirstPoint, -1);
			for (size_t T = FirstTriangle; T < Out.Triangles.size(); ++T)
			{
				NewIndex[Out.Triangles[T] - FirstPoint] = 0;
			}
			uint32_t Next = FirstPoint;
			for (size_t K = 0; K < NewIndex.size(); ++K)
			{
				if (NewIndex[K] < 0)
				{
					continue;
				}
				const size_t From = FirstPoint + K;
				NewIndex[K] = Next;
				if (From != Next)
				{
					std::copy_n(&Out.Points[From * 3], 3, &Out.Points[Next * 3]);
					std::copy_n(&Out.Normals[From * 3], 3, &Out.Normals[Next * 3]);
					std::copy_n(&Out.Colours[From * 4], 4, &Out.Colours[Next * 4]);
					Out.Soot[Next] = Out.Soot[From];
					if (!Out.Spots.empty())
					{
						std::copy_n(&Out.Spots[From * 2], 2, &Out.Spots[static_cast<size_t>(Next) * 2]);
						Out.Smoke[Next] = Out.Smoke[From];
					}
					if (!Out.Burnt.empty())
					{
						std::copy_n(&Out.Burnt[From * 3], 3, &Out.Burnt[static_cast<size_t>(Next) * 3]);
					}
				}
				++Next;
			}
			Out.Points.resize(static_cast<size_t>(Next) * 3);
			Out.Normals.resize(static_cast<size_t>(Next) * 3);
			Out.Colours.resize(static_cast<size_t>(Next) * 4);
			Out.Soot.resize(Next);
			if (!Out.Spots.empty())
			{
				Out.Spots.resize(static_cast<size_t>(Next) * 2);
				Out.Smoke.resize(Next);
			}
			if (!Out.Burnt.empty())
			{
				Out.Burnt.resize(static_cast<size_t>(Next) * 3);
			}
			for (size_t T = FirstTriangle; T < Out.Triangles.size(); ++T)
			{
				Out.Triangles[T] = static_cast<uint32_t>(NewIndex[Out.Triangles[T] - FirstPoint]);
			}
			return Added;
		}

		/** The broadest flat plate of a part's skin that faces Toward (its outward facing within MinDot of it), among
		 * those within Window metres of the part's outermost that way: where an army painted a mark her file gives no
		 * place for (the Panther's hull sides, a Japanese tank's front plate). At is on the plate (model frame) and
		 * Facing its outward facing. False where the part has no such plate. */
		bool FindPlate(const RawMesh& Raw, int PartIx, const V3& Toward, double MinDot, double Window, V3& OutAt, V3& OutFacing)
		{
			struct Bit
			{
				V3 Mid, Normal;
				double Area = 0.0, Out = 0.0;
			};
			std::vector<Bit> Bits;
			double Outermost = -1e9;
			for (size_t T = 0; T + 2 < Raw.Triangles.size(); T += 3)
			{
				const uint32_t I0 = Raw.Triangles[T], I1 = Raw.Triangles[T + 1], I2 = Raw.Triangles[T + 2];
				if (Raw.Parts[I0] != PartIx || Raw.Parts[I1] != PartIx || Raw.Parts[I2] != PartIx)
				{
					continue;
				}
				const V3 A(Raw.Points[I0 * 3], Raw.Points[I0 * 3 + 1], Raw.Points[I0 * 3 + 2]);
				const V3 B(Raw.Points[I1 * 3], Raw.Points[I1 * 3 + 1], Raw.Points[I1 * 3 + 2]);
				const V3 C(Raw.Points[I2 * 3], Raw.Points[I2 * 3 + 1], Raw.Points[I2 * 3 + 2]);
				const V3 Cr = (B - A).Cross(C - A);
				const double Area = 0.5 * Cr.Length();
				if (Area < 1e-7)
				{
					continue;
				}
				// (wound as her files wind theirs, counter-clockwise about the outward facing; checked against the points' own)
				V3 Normal = Cr * (0.5 / Area);
				const V3 Own(Raw.Facings[I0 * 3] + Raw.Facings[I1 * 3] + Raw.Facings[I2 * 3], Raw.Facings[I0 * 3 + 1] + Raw.Facings[I1 * 3 + 1] + Raw.Facings[I2 * 3 + 1],
					Raw.Facings[I0 * 3 + 2] + Raw.Facings[I1 * 3 + 2] + Raw.Facings[I2 * 3 + 2]);
				if (Normal.Dot(Own) < 0.0)
				{
					Normal = -Normal;
				}
				if (Normal.Dot(Toward) < MinDot)
				{
					continue;
				}
				const V3 Mid = (A + B + C) * (1.0 / 3.0);
				Bits.push_back({ Mid, Normal, Area, Mid.Dot(Toward) });
				Outermost = std::max(Outermost, Mid.Dot(Toward));
			}
			// (one plate: one facing to a tenth, one plane to three centimetres)
			std::map<std::tuple<long, long, long, long>, std::array<double, 7>> Plates; // area; area-weighted mid; area-weighted facing
			for (const Bit& Bt : Bits)
			{
				if (Bt.Out < Outermost - Window)
				{
					continue;
				}
				const auto Key = std::make_tuple(std::lround(Bt.Normal.X * 10.0), std::lround(Bt.Normal.Y * 10.0), std::lround(Bt.Normal.Z * 10.0),
					std::lround(Bt.Mid.Dot(Bt.Normal) / 0.03));
				std::array<double, 7>& P = Plates[Key];
				P[0] += Bt.Area;
				P[1] += Bt.Area * Bt.Mid.X;
				P[2] += Bt.Area * Bt.Mid.Y;
				P[3] += Bt.Area * Bt.Mid.Z;
				P[4] += Bt.Area * Bt.Normal.X;
				P[5] += Bt.Area * Bt.Normal.Y;
				P[6] += Bt.Area * Bt.Normal.Z;
			}
			const std::array<double, 7>* Best = nullptr;
			for (const auto& Pl : Plates)
			{
				if (!Best || Pl.second[0] > (*Best)[0])
				{
					Best = &Pl.second;
				}
			}
			if (!Best || (*Best)[0] < 0.02)
			{
				return false;
			}
			OutAt = V3((*Best)[1], (*Best)[2], (*Best)[3]) * (1.0 / (*Best)[0]);
			OutFacing = V3((*Best)[4], (*Best)[5], (*Best)[6]).Unit(Toward);
			return true;
		}
	}

	bool Model::Load(const std::string& Text, const Dress& D, std::string& OutError, const std::string* SkinBytes, const std::string* FarBytes)
	{
		Json Doc;
		if (!Doc.Parse(Text, OutError))
		{
			return false;
		}
		const Json::Value R = Doc.Root();
		if (!R.IsObject() || !R["parts"].IsArray() || !R["near"].IsObject() || !R["far"].IsObject())
		{
			OutError = "not a battle model (no parts, near or far)";
			return false;
		}
		*this = Model();
		Dressed = D;
		Name = R["name"].Str();
		Title = Name;
		Kind = R["kind"].Str();
		Nation = R["nation"].Str();
		Long = R["long"].Num();
		Wide = R["wide"].Num();
		High = R["high"].Num();

		// The paints: the file's own colours, the coat of the month in place of upper, upper2 and shade.
		const Json::Value ColourList = R["colours"], PaintList = R["paint_names"];
		PaintNames.clear();
		for (size_t I = 0; I < PaintList.Count(); ++I)
		{
			PaintNames.push_back(PaintList.At(I).Str());
		}
		std::vector<Lin> Paint(std::max<size_t>(ColourList.Count(), 23), Lin(0.2, 0.2, 0.2));
		for (size_t I = 0; I < ColourList.Count(); ++I)
		{
			Paint[I] = FromHex(ColourList.At(I).Str("808080"));
		}
		auto PaintNumber = [&PaintList](const char* PaintName, int Otherwise)
		{
			for (size_t I = 0; I < PaintList.Count(); ++I)
			{
				if (PaintList.At(I).Is(PaintName))
				{
					return static_cast<int>(I);
				}
			}
			return Otherwise;
		};
		const int Upper = PaintNumber("upper", 0), Upper2 = PaintNumber("upper2", 1), Shade = PaintNumber("shade", 2);
		const int Tread = PaintNumber("track", 3), Rubber = PaintNumber("rubber", 4), Steel = PaintNumber("steel", 5);
		const int Black = PaintNumber("black", 10), Glass = PaintNumber("glass", 9), Canvas = PaintNumber("canvas", 8);
		const int Upper3 = PaintNumber("upper3", -1);
		// A file that lays its own road dirt (dust, from the modeller's Tiger of 22 November) is painted as it says, and
		// nothing of the game's own goes over it: no dust, sun fade, sprayed camouflage or chipped edges (its own wear
		// says where the paint is chipped). Its dust and haze colours: the file's, or the chosen coat's own.
		const bool bFileDust = R["near"]["dust"].IsArray();
		Lin DustColour = FromHex(R["dust_colour"].Str("9A8A6A")), HazeColour = FromHex(R["haze_colour"].Str(R["dust_colour"].Str("9A8A6A").c_str()));

		char MonthKey[16];
		std::snprintf(MonthKey, sizeof(MonthKey), "%04d-%02d", D.Year, D.Month);
		const Json::Value Swaps = R["swaps"];
		const Json::Value Row = MonthRow(Swaps, MonthKey);
		const Json::Value PaintSwap = Swaps["paint"];
		bool bCamouflage = false, bOwnPaint = false;
		std::string CoatUpper, CoatUpper2, CoatShade, CoatUpper3;
		if (PaintSwap["choices"].IsObject())
		{
			// The field's ground first (swaps.paint.by_ground: on a desert field the German desert coats of 1941 and 1942
			// and the British Light Stone): its rows are read as by_month's are, and a month none of them holds (or a
			// coat the file does not have) falls back to by_month.
			// No coat by the year (Dress::bAnyYear, release 2, the trial word "anyyear"; Brian, 26 November 2026, and the
			// art director's ruling of the same day): the ground's coat is the first of that ground's rows whatever the
			// month; else a German vehicle is tank grey for the whole war, every model; else the first coat her file's
			// by_month rows name stands in every year.
			std::string Choice;
			if (!D.Terrain.empty())
			{
				const Json::Value GroundRows = PaintSwap["by_ground"][D.Terrain];
				Choice = D.bAnyYear ? FirstChoice(GroundRows, "paint") : ChoiceIn(RowFor(GroundRows, MonthKey), "paint");
				if (!Choice.empty() && !PaintSwap["choices"][Choice].IsObject())
				{
					Choice.clear();
				}
			}
			// (a German model whose file has no grey of its own, the Panther's and the Hummel's: the army's grey laid in
			// below, one colour all over where her file breaks its coat three ways, the lorry's two greys where it does not)
			const bool bOwnGrey = D.bAnyYear && Choice.empty() && Nation == "GER" && !PaintSwap["choices"]["grey"].IsObject();
			if (Choice.empty() && D.bAnyYear)
			{
				Choice = Nation == "GER" ? std::string("grey") : FirstChoice(Swaps["by_month"], "paint");
				if (!bOwnGrey && !Choice.empty() && !PaintSwap["choices"][Choice].IsObject())
				{
					Choice.clear();
				}
			}
			if (Choice.empty())
			{
				Choice = ChoiceIn(Row, "paint");
			}
			if (Choice.empty() && Nation == "GER" && PaintSwap["choices"]["yellow"].IsObject())
			{
				// Dark yellow from February 1943 (the Tiger's file names the years but has no months).
				Choice = std::string(MonthKey) >= "1943-02" ? "yellow" : "grey";
			}
			if (Choice.empty())
			{
				Choice = PaintSwap["default"].Str("");
			}
			const Json::Value Chosen = PaintSwap["choices"][Choice]["paints"];
			CoatUpper = Chosen["upper"].Str("");
			CoatUpper2 = Chosen["upper2"].Str("");
			CoatShade = Chosen["shade"].Str("");
			CoatUpper3 = Chosen["upper3"].Str("");
			const Json::Value ChoiceRow = PaintSwap["choices"][Choice];
			if (ChoiceRow["dust_colour"].IsString()) DustColour = FromHex(ChoiceRow["dust_colour"].Str());
			if (ChoiceRow["haze_colour"].IsString()) HazeColour = FromHex(ChoiceRow["haze_colour"].Str());
			if (bOwnGrey)
			{
				// (the tanks' files' own grey and its dust, as the Panzer IV's: 4E5459 over 303437)
				CoatUpper = "4E5459";
				CoatUpper2 = Upper3 >= 0 ? "4E5459" : "3E4347";
				CoatShade = "303437";
				CoatUpper3 = Upper3 >= 0 ? "4E5459" : "";
				DustColour = FromHex("9A8A6A");
				HazeColour = FromHex("9A8A6A");
			}
			Coat = Choice;
			// The dark yellow came out as a base coat with pastes of olive green and red-brown for the crews to spray in
			// blotches and bands, and by 1944 nearly every German vehicle at the front wore them. The model files give
			// the blotches only for the lorry, so they are laid here, point by point: the green goes in upper2 (the
			// file's own upper2, a darker yellow, is too near the base to read as camouflage at any distance).
			bCamouflage = Choice == "yellow" && !bFileDust;
			if (bCamouflage)
			{
				CoatUpper2 = "5A6240";
			}
		}
		else if (Nation == "any" || R["camouflage"].IsObject())
		{
			// The lorry stands in for both sides' (the real ones were the GMC two-and-a-half-tonner and the Opel Blitz):
			// painted in her owner's coat, olive drab for the Americans and dark yellow for the Germans.
			if (!NationCoat(D, Coat, CoatUpper, CoatUpper2, CoatShade))
			{
				Coat = "own";
				bOwnPaint = D.Own.bPaint;
			}
		}
		else
		{
			Coat = Nation == "USA" ? "olive drab" : "own";
		}
		// (release 2, the country's own machines: a country the game has no coat for in its own paint, on a model several
		// armies share and on one that another army's works built; Battle/NationKit.h)
		if (bOwnPaint || (D.bOwnMachine && D.Own.bPaint && Nation != D.Nation))
		{
			Coat = "own, " + D.Nation;
			CoatUpper = NationKit::Hex(D.Own.Paint);
			CoatUpper2 = D.Own.bSecond ? NationKit::Hex(D.Own.Second) : CoatUpper;
			CoatUpper3 = CoatUpper2;
			CoatShade = NationKit::Hex(NationKit::Darker(D.Own.Paint, 0.6));
			bCamouflage = false;
		}
		// (on a desert field the British armies' Shermans, Stuarts, Crusaders and self-propelled guns are Light Stone, as
		// their Matilda, whose file has the coat: the others' have none for the ground, and stood there in dark olive)
		if (D.bAnyYear && D.Terrain == "desert" && D.Captured.empty() && (D.Nation == "UK" || Commonwealth(D.Nation)) && NationCoat(D, Coat, CoatUpper, CoatUpper2, CoatShade))
		{
			CoatUpper3 = CoatUpper2;
			bCamouflage = false;
		}
		if (!CoatUpper.empty()) Paint[static_cast<size_t>(Upper)] = FromHex(CoatUpper);
		if (!CoatUpper2.empty()) Paint[static_cast<size_t>(Upper2)] = FromHex(CoatUpper2);
		if (!CoatShade.empty()) Paint[static_cast<size_t>(Shade)] = FromHex(CoatShade);
		if (Upper3 >= 0 && static_cast<size_t>(Upper3) < Paint.size())
		{
			// (a coat with no third colour of its own: the second's, so blend2 changes nothing)
			Paint[static_cast<size_t>(Upper3)] = !CoatUpper3.empty() ? FromHex(CoatUpper3) : !CoatUpper2.empty() ? FromHex(CoatUpper2) : Paint[static_cast<size_t>(Upper3)];
		}
		// Captured kit (release 2, on its switch): her maker's coat as above kept for the wear, then her captor's put over
		// it, one colour brushed on in the field (no sprayed blotches): the captor's coat where the game has one already
		// (NationCoat: the Germans' grey or dark yellow, the Americans' olive drab, the British and Italian desert
		// coats), the Soviets' the T-34's own green (the tanks thread's file); any other captor keeps her maker's coat.
		Lin OldCoat[3] = { Paint[static_cast<size_t>(Upper)], Paint[static_cast<size_t>(Upper2)], Paint[static_cast<size_t>(Shade)] };
		bool bCaptured = false;
		if (!D.Captured.empty())
		{
			std::string New, NewUpper, NewUpper2, NewShade;
			if (D.Nation == "SOV")
			{
				New = "the T-34's green";
				NewUpper = "4F5E3E";
				NewUpper2 = "3F4B31";
				NewShade = "303A26";
			}
			else if (!NationCoat(D, New, NewUpper, NewUpper2, NewShade))
			{
				New.clear();
			}
			if (!New.empty())
			{
				bCaptured = true;
				bCamouflage = false;
				Coat = "captured from " + D.Captured + ", " + New;
				Paint[static_cast<size_t>(Upper)] = FromHex(NewUpper);
				Paint[static_cast<size_t>(Upper2)] = FromHex(NewUpper);
				Paint[static_cast<size_t>(Shade)] = FromHex(NewShade);
				if (Upper3 >= 0 && static_cast<size_t>(Upper3) < Paint.size()) Paint[static_cast<size_t>(Upper3)] = FromHex(NewUpper);
			}
		}
		for (Lin& Each : Paint) CalmCoat(Each, D.ColourKept);
		for (Lin& Each : OldCoat) CalmCoat(Each, D.ColourKept);
		const bool bAmerican = D.Nation == "USA";
		// Less road dust on the grey where no coat goes by the year (Dress::bAnyYear; the art director's mend of 26
		// November 2026, 06:17Z). The files' dust for the grey is the pale sand that suits the dark yellow: on the grey
		// her wheels stood 60 to 85 levels above her hull and half of each skirt was sand, and it read as the yellow
		// coat showing through. So the grey's road dust is a dry earth about as bright as the grey itself and warmer
		// (5C5447: wheels, lower hull and a skirt's foot at most 25 levels above the grey beside them in one light, which
		// is about 16 as paint), and on a skirt it lies in the lowest third only. By the month, and every other coat, as
		// before.
		const bool bGreyDust = D.bAnyYear && !bCaptured && Coat == "grey" && D.Nation == "GER";
		if (bGreyDust)
		{
			DustColour = FromHex("5C5447");
		}

		// The month's swaps of parts (the Panzer IV's long gun and her skirts, the lorry's tilt): parts named only by a
		// choice not taken are scaled to nothing, and the chosen face's sockets stand in for the default ones.
		std::vector<std::string> Hidden;
		std::vector<std::pair<std::string, std::string>> SocketSwaps;
		for (size_t I = 0; I < Swaps.Count(); ++I)
		{
			const std::string Group = Swaps.Name(I);
			const Json::Value S = Swaps.At(I);
			if (Group == "paint" || !S["choices"].IsObject())
			{
				continue;
			}
			// (release 2: a choice the rules picked for her, where her model has it: a motorcycle's sidecar, a staff jeep's gun)
			const auto Chosen = D.Choose.find(Group);
			std::string Pick = Chosen != D.Choose.end() && S["choices"][Chosen->second].IsObject() ? Chosen->second : ChoiceIn(Row, Group);
			// (a swap the battle chooses: Men in lorries, the Truck's tilt stowed)
			if (const auto Forced = D.Force.find(Group); Forced != D.Force.end() && S["choices"][Forced->second].IsObject())
			{
				Pick = Forced->second;
			}
			// (a swap chosen by the nation she serves, where the month does not choose it: by_nation, the British
			// Sherman without the American's .50 on her roof)
			if (Pick.empty() && S["by_nation"].IsObject())
			{
				Pick = S["by_nation"][D.Nation].Str("");
			}
			if (Pick.empty() || !S["choices"][Pick].IsObject())
			{
				Pick = S["default"].Str("");
			}
			const Json::Value Choices = S["choices"];
			std::vector<std::string> Keep;
			const Json::Value KeepList = Choices[Pick]["parts"];
			for (size_t J = 0; J < KeepList.Count(); ++J)
			{
				Keep.push_back(KeepList.At(J).Str());
			}
			for (size_t C = 0; C < Choices.Count(); ++C)
			{
				if (Choices.Name(C) == Pick)
				{
					continue;
				}
				const Json::Value Others = Choices.At(C)["parts"];
				for (size_t J = 0; J < Others.Count(); ++J)
				{
					const std::string P = Others.At(J).Str();
					if (std::find(Keep.begin(), Keep.end(), P) == Keep.end())
					{
						Hidden.push_back(P);
					}
				}
			}
			const Json::Value Sock = Choices[Pick]["sockets"];
			for (size_t J = 0; J < Sock.Count(); ++J)
			{
				SocketSwaps.emplace_back(Sock.Name(J), Sock.At(J).Str());
			}
		}

		// The parts.
		const Json::Value PartList = R["parts"];
		Parts.resize(PartList.Count());
		for (size_t I = 0; I < Parts.size(); ++I)
		{
			const Json::Value P = PartList.At(I);
			Part& Out = Parts[I];
			Out.Name = P["name"].Str();
			Out.Parent = P["parent"].Int(-1);
			if (Out.Parent >= static_cast<int>(I))
			{
				OutError = "a part listed before its parent: " + Out.Name;
				return false;
			}
			Out.Pivot = ReadV3(P["pivot"]);
			Out.Kind = KindOf(P["kind"].Str());
			Out.Axis = ReadV3(P["axis"], V3(0.0, 0.0, 1.0)).Unit();
			if (P["limits"].Count() >= 2)
			{
				Out.bLimits = true;
				Out.Lo = P["limits"].At(0).Num();
				Out.Hi = P["limits"].At(1).Num();
			}
			Out.SlideWay = ReadV3(P["slide"], V3(0.0, 0.0, 0.0));
			if (P["slide_limits"].Count() >= 2)
			{
				Out.SlideLo = P["slide_limits"].At(0).Num();
				Out.SlideHi = P["slide_limits"].At(1).Num();
			}
			Out.bLink = IsLinkName(Out.Name);
			if (Out.bLink || IsTrackName(Out.Name))
			{
				Out.Side = Out.Name[6] == 'l' ? -1 : 1;
			}
			Out.bShown = std::find(Hidden.begin(), Hidden.end(), Out.Name) == Hidden.end()
				&& (Out.Parent < 0 || Parts[static_cast<size_t>(Out.Parent)].bShown);
		}

		// The controls and the running gear.
		const Json::Value Controls = R["controls"];
		Turret = PartIndex(Controls["turret"]["part"].Str());
		TurretDps = Controls["turret"]["degrees_per_second"].Num(0.0);
		Gun = PartIndex(Controls["gun"]["part"].Str());
		Traverse = PartIndex(Controls["traverse"]["part"].Str());
		TraverseDps = Controls["traverse"]["degrees_per_second"].Num(0.0);
		for (size_t I = 0; I < Controls["hatches"].Count(); ++I)
		{
			const int H = PartIndex(Controls["hatches"].At(I).Str());
			if (H >= 0)
			{
				Hatches.push_back(H);
			}
		}
		CommanderHatch = PartIndex("hatch_commander");
		for (size_t I = 0; I < Controls["steer"]["parts"].Count(); ++I)
		{
			const int P = PartIndex(Controls["steer"]["parts"].At(I).Str());
			if (P >= 0)
			{
				Steer.push_back(P);
			}
		}
		if (Controls["steer"]["limits"].Count() >= 2)
		{
			SteerLimit = std::fabs(Controls["steer"]["limits"].At(1).Num(32.0));
		}
		for (size_t I = 0; I < Controls["trail"]["parts"].Count(); ++I)
		{
			const int P = PartIndex(Controls["trail"]["parts"].At(I).Str());
			if (P >= 0)
			{
				Trails.push_back(P);
			}
		}
		TrailClosed = Controls["trail"]["closed"].Num(0.0);
		Hull = PartIndex("hull") >= 0 ? PartIndex("hull") : PartIndex("carriage");
		Barrel = PartIndex("barrel");
		Breech = PartIndex("breech");
		const Json::Value WheelList = R["running"]["wheels"];
		for (size_t I = 0; I < WheelList.Count(); ++I)
		{
			const int P = PartIndex(WheelList.At(I)["part"].Str());
			if (P >= 0)
			{
				Parts[static_cast<size_t>(P)].Radius = WheelList.At(I)["radius"].Num(0.3);
				Parts[static_cast<size_t>(P)].Side = Parts[static_cast<size_t>(P)].Pivot.Y < 0.0 ? -1 : 1;
				Wheels.push_back(P);
			}
		}

		// The sockets (with the month's face's in place of the default ones) and the marks.
		const Json::Value SocketList = R["sockets"];
		for (size_t I = 0; I < SocketList.Count(); ++I)
		{
			const Json::Value S = SocketList.At(I);
			Socket Out;
			Out.Name = S["name"].Str();
			Out.Part = std::max(0, std::min(S["part"].Int(0), static_cast<int>(Parts.size()) - 1));
			Out.At = ReadV3(S["at"]);
			Out.Facing = ReadV3(S["facing"], V3(1.0, 0.0, 0.0)).Unit(V3(1.0, 0.0, 0.0));
			Sockets.push_back(Out);
		}
		for (const auto& [Default, Chosen] : SocketSwaps)
		{
			const int A = SocketIndex(Default), B = SocketIndex(Chosen);
			if (A >= 0 && B >= 0 && A != B)
			{
				const std::string Keep = Sockets[static_cast<size_t>(A)].Name;
				Sockets[static_cast<size_t>(A)] = Sockets[static_cast<size_t>(B)];
				Sockets[static_cast<size_t>(A)].Name = Keep;
			}
		}
		const Json::Value MarkList = R["marks"];
		for (size_t I = 0; I < MarkList.Count(); ++I)
		{
			const Json::Value S = MarkList.At(I);
			Mark Out;
			Out.Tag = S["tag"].Str();
			Out.At = ReadV3(S["at"]);
			Out.Facing = ReadV3(S["facing"], V3(1.0, 0.0, 0.0)).Unit(V3(1.0, 0.0, 0.0));
			Out.Radius = S["radius"].Num(0.2);
			Out.Part = std::max(0, PartIndex(S["part"].Str()));
			Out.Dust = S["dust"].Num(0.0);
			Marks.push_back(Out);
		}

		// The clips.
		const Json::Value ClipList = R["clips"];
		for (size_t I = 0; I < ClipList.Count(); ++I)
		{
			const Json::Value C = ClipList.At(I);
			Clip Out;
			Out.Name = ClipList.Name(I);
			Out.About = C["about"].Str();
			Out.Long = std::max(0.01, C["long"].Num(1.0));
			Out.bLoop = C["loop"].Truth();
			Out.Stride = C["stride"].Num(0.0);
			const Json::Value TrackList = C["tracks"];
			for (size_t J = 0; J < TrackList.Count(); ++J)
			{
				const Json::Value T = TrackList.At(J);
				ClipTrack K;
				K.Part = T["part"].Int(-1);
				if (K.Part < 0 || static_cast<size_t>(K.Part) >= Parts.size())
				{
					continue;
				}
				auto Keys = [](const Json::Value& List, size_t Width, std::vector<float>& OutT, std::vector<float>& OutV)
				{
					std::vector<double> Key;
					for (size_t Q = 0; Q < List.Count(); ++Q)
					{
						if (List.At(Q).Numbers(Key) && Key.size() >= Width + 1)
						{
							OutT.push_back(static_cast<float>(Key[0]));
							for (size_t W = 0; W < Width; ++W)
							{
								OutV.push_back(static_cast<float>(Key[1 + W]));
							}
						}
					}
				};
				Keys(T["rot"], 4, K.RotT, K.Rot);
				Keys(T["move"], 3, K.MoveT, K.Move);
				Keys(T["turn"], 1, K.TurnT, K.Turn);
				Keys(T["slide"], 1, K.SlideT, K.Slide);
				Out.Tracks.push_back(std::move(K));
			}
			const Json::Value EventList = C["events"];
			for (size_t J = 0; J < EventList.Count(); ++J)
			{
				const Json::Value E = EventList.At(J);
				ClipEvent Ev;
				Ev.T = E["t"].Num();
				Ev.Fx = E["fx"].Str();
				Ev.Socket = E["socket"].Str("");
				Ev.Cue = E["cue"].Str("");
				Ev.bCueLoops = E["cue_loop"].Truth() || (Ev.Cue.size() > 5 && Ev.Cue.compare(Ev.Cue.size() - 5, 5, "_loop") == 0);
				Out.Events.push_back(Ev);
			}
			std::sort(Out.Events.begin(), Out.Events.end(), [](const ClipEvent& A, const ClipEvent& B) { return A.T < B.T; });
			Clips[Out.Name] = std::move(Out);
		}
		LinkTrack.assign(Parts.size(), -1);
		for (const char* Side : { "tracks.left", "tracks.right" })
		{
			if (const Clip* C = FindClip(Side))
			{
				for (size_t J = 0; J < C->Tracks.size(); ++J)
				{
					LinkTrack[static_cast<size_t>(C->Tracks[J].Part)] = static_cast<int>(J);
				}
			}
		}
		if (const Clip* C = FindClip("tracks.left")) TrackStride[0] = C->Stride;
		if (const Clip* C = FindClip("tracks.right")) TrackStride[1] = C->Stride;

		// The bodies: each part that moves on its own, with the fixed parts under it; a track's links in the track.
		std::vector<int> Owner(Parts.size());
		std::vector<int> Coarse; // the far mesh's part numbers: the full list without the links
		for (size_t I = 0; I < Parts.size(); ++I)
		{
			const Part& P = Parts[I];
			if (P.bLink && P.Parent >= 0)
			{
				Owner[I] = P.Parent;
			}
			else if (P.Kind == PartKind::Fixed && !IsTrackName(P.Name) && P.Parent >= 0)
			{
				Owner[I] = Owner[static_cast<size_t>(P.Parent)];
			}
			else
			{
				Owner[I] = static_cast<int>(I);
			}
			if (!P.bLink)
			{
				Coarse.push_back(static_cast<int>(I));
			}
			if (P.bLink)
			{
				(P.Side < 0 ? LinksL : LinksR).push_back(static_cast<int>(I));
			}
		}
		std::vector<int> Every(Parts.size());
		for (size_t I = 0; I < Every.size(); ++I) Every[I] = static_cast<int>(I);
		RawMesh Near, Far;
		if (!ReadRaw(R["near"], Every, Near, OutError) || !ReadRaw(R["far"], Coarse, Far, OutError))
		{
			return false;
		}
		// (release 2, the row "armourskin": her places on her sheet, before any cut below, which carries them on)
		bSkin = SkinBytes && LaySkin(Near, *SkinBytes);
		// (release 2, the row "farworn": the far shape's places on its own small sheet, and each spot of that sheet as a point
		// of its own: where it lies on her, and the paint her near shape has there. Painted below as her points are)
		Flat = LandFarSkin::Sheet();
		LandFarSkin::Told FlatTold;
		RawMesh FlatRaw;
		std::vector<LandFarSkin::Spot> FlatSpots;
		if (bSkin && FarBytes && LandFarSkin::Read(*FarBytes, FlatTold) && LaySkin(Far, FlatTold.Layout))
		{
			Flat.Size = FlatTold.Size;
			FlatSpots = LandFarSkin::Whose(Flat.Size, Far.Triangles, Far.Spots);
			SpotsAsPoints(Far, FlatTold, FlatSpots, FlatRaw);
		}
		if (bCamouflage)
		{
			// (near only: from far off a blotch is smaller than a pixel, and the far mesh's plates blend it well enough)
			Refine(Near, Upper, 0.25);
		}
		const uint64_t Seed = Mix(std::hash<std::string>()(Name) & 0xFFFFFFFFull, 0x5EED);
		// The burnt coat (release 2, Dress::bBurntCoat; the art director's brief of 25 November): what each point's
		// steel is left as once she has burnt out, the pale ash of her paint lying on it or rust (RawMesh::Ash, laid in
		// patches some 0.3 to 0.8 m across), and the near mesh cut along the line between the two. Ash lies on what looks
		// up and a little more the higher it is; an upright plate sheds it and rusts. The running gear and bare steel
		// rust; a burnt tyre leaves its ash on the rim; never ash on a plate's edge (no pale line on an edge).
		bBurntCoat = D.bBurntCoat;
		// (her own near points, before the cut adds its own after them: what counts her paint's shares counts these)
		const size_t NearOwn = Near.Count();
		// (release 2, the row "openhatches", Dress::bOpenHatches: a real opening under every lid. After the count, so her paint's
		// shares and her camouflage stay as they are.)
		if (D.bOpenHatches)
		{
			Holes.resize(Hatches.size());
			HoleColours Of;
			Of.Black = Black;
			Of.Steel = Steel;
			Of.Rim = FromPicture(92, 86, 78);
			Of.Inside = FromPicture(196, 188, 166);
			Of.Seat = FromPicture(58, 40, 28);
			for (size_t I = 0; I < Hatches.size(); ++I)
			{
				const size_t H = static_cast<size_t>(Hatches[I]);
				if (!Parts[H].bShown)
				{
					continue;
				}
				std::vector<int> Hangs;
				for (int P = Parts[H].Parent; P >= 0; P = Parts[static_cast<size_t>(P)].Parent)
				{
					Hangs.push_back(P);
				}
				Holes[I] = OpenHoles(Near, Hatches[I], Hangs, Owner, Of, 0.55);
			}
		}
		std::vector<float> NearEdgeOwn;
		if (D.bBurntCoat)
		{
			for (RawMesh* Raw : { &Near, &Far })
			{
				const std::vector<float> Edge = Edges(*Raw);
				if (Raw == &Near)
				{
					NearEdgeOwn = Edge;
				}
				const size_t N = Raw->Count();
				Raw->Ash.assign(N, -0.3f);
				for (size_t K = 0; K < N; ++K)
				{
					const int PaintK = std::max(0, std::min(Raw->Paints[K], static_cast<int>(Paint.size()) - 1));
					const Part& P = Parts[static_cast<size_t>(Raw->Parts[K])];
					if (PaintK == Rubber)
					{
						Raw->Ash[K] = 0.3f;
					}
					else if (P.Kind != PartKind::Spin && !P.bLink && PaintK != Tread && PaintK != Steel && Edge[K] <= 0.0f)
					{
						const V3 At(Raw->Points[K * 3], Raw->Points[K * 3 + 1], Raw->Points[K * 3 + 2]);
						const double Broad = Noise(At * 3.2, Seed + 203);
						const double Fine = Noise(At * 5.5, Seed + 204);
						const double Lean = Lerp(-0.2, 0.025, Smooth(0.15, 0.7, Raw->Facings[K * 3 + 2])) + 0.04 * Smooth(0.8, 2.2, At.Z);
						Raw->Ash[K] = static_cast<float>(0.66 * Broad + 0.34 * Fine - 0.5 + Lean);
					}
				}
				LeastTogether(*Raw, Raw->Ash);
			}
			// (near only: from far off a patch's edge is smaller than a pixel. A wheel's points and a link's are left as
			// they are: every wheel of a side is one mesh, and a track's links are runs of points in file order.)
			std::vector<uint8_t> Whole(Near.Count(), 0);
			for (size_t K = 0; K < Whole.size(); ++K)
			{
				const Part& P = Parts[static_cast<size_t>(Near.Parts[K])];
				Whole[K] = P.Kind == PartKind::Spin || P.bLink || Near.HasOwn(K) ? 1 : 0;
			}
			CutAlong(Near, Near.Ash, Whole, 0.2);
		}
		std::vector<size_t> Points(Parts.size(), 0);
		for (const RawMesh* Raw : { &Near, &Far })
		{
			for (int P : Raw->Parts)
			{
				if (Parts[static_cast<size_t>(P)].bShown)
				{
					++Points[static_cast<size_t>(Owner[static_cast<size_t>(P)])];
				}
			}
		}
		for (size_t I = 0; I < Parts.size(); ++I)
		{
			if (Owner[I] != static_cast<int>(I) || !Parts[I].bShown || Points[I] == 0)
			{
				continue;
			}
			Body B;
			B.Name = Parts[I].Name;
			B.Part = static_cast<int>(I);
			B.Pivot = Parts[I].Pivot;
			B.bTrack = IsTrackName(Parts[I].Name);
			B.Side = Parts[I].Side;
			int Up = Parts[I].Parent;
			while (Up >= 0 && Parts[static_cast<size_t>(Owner[static_cast<size_t>(Up)])].Body < 0)
			{
				Up = Parts[static_cast<size_t>(Up)].Parent;
			}
			B.Parent = Up >= 0 ? Parts[static_cast<size_t>(Owner[static_cast<size_t>(Up)])].Body : -1;
			Parts[I].Body = static_cast<int>(Bodies.size());
			if (B.bTrack)
			{
				TrackBody[B.Side < 0 ? 0 : 1] = static_cast<int>(Bodies.size());
			}
			Bodies.push_back(std::move(B));
		}
		for (size_t I = 0; I < Parts.size(); ++I)
		{
			Parts[I].Body = Parts[I].bShown ? Parts[static_cast<size_t>(Owner[I])].Body : -1;
		}
		auto Under = [this](int P, int Top)
		{
			for (; P >= 0; P = Parts[static_cast<size_t>(P)].Parent)
			{
				if (P == Top)
				{
					return true;
				}
			}
			return false;
		};

		// The fire's places, for how black each point burns (the engine deck and the hatches the flames come out of).
		std::vector<V3> Fires;
		for (const Socket& S : Sockets)
		{
			if (S.Name == "engine" || S.Name.compare(0, 5, "fire.") == 0 || S.Name == "ring")
			{
				Fires.push_back(S.At);
			}
		}
		const Lin Dust = bGreyDust ? FromHex("5C5447") : FromPicture(156, 141, 112), SunFaded = FromPicture(108, 101, 76);
		// (release 2, the whole picture's worn paint: the field's own ground, Dress::FieldDust; her lower third is the third
		// of her height, never under 0.6 m)
		const bool bFieldDust = D.FieldDust[0] >= 0.0;
		const Lin FieldDust(std::max(0.0, D.FieldDust[0]), std::max(0.0, D.FieldDust[1]), std::max(0.0, D.FieldDust[2]));
		const double LowerThird = std::max(High / 3.0, 0.6);
		// (the burnt coat's three colours: her soot, the model's one burnt colour as it was; rust from a dark red-brown
		// to an orange, about 105, 62, 40 between them; ash grey, about 115, 110, 104)
		const Lin SootBlack = FromPicture(BurntColour[0], BurntColour[1], BurntColour[2]);
		const Lin RustDark = FromPicture(60, 42, 35), RustBright = FromPicture(112, 70, 46);
		const Lin AshDark = FromPicture(101, 96, 91), AshPale = FromPicture(129, 124, 117);
		// (how far a vent's smoke blackens her goes with her size, by her half width: a light tank is not all soot; and
		// half as far on what is no longer than a motorcycle and its sidecar, a small fire with little to feed it)
		double HalfWide = 0.0, HalfLong = 0.0;
		for (size_t K = 0; K < NearOwn; ++K)
		{
			HalfLong = std::max(HalfLong, std::fabs(static_cast<double>(Near.Points[K * 3])));
			HalfWide = std::max(HalfWide, std::fabs(static_cast<double>(Near.Points[K * 3 + 1])));
		}
		const double Small = Lerp(0.5, 1.0, Smooth(1.2, 1.6, HalfLong));
		const double VentReach = Clamp(HalfWide / 1.5, 0.7, 1.1) * Small;
		// (a fire's place that hangs in the air of an open body, a half-track's or a lorry's, more than a quarter of a
		// metre from her nearest skin: its smoke's reach is counted from that much nearer, or it would blacken nothing;
		// and which wheels wear only a thin band of rubber, a tank's road wheels: that burns away to ash, where a
		// lorry's or a motorcycle's tyre chars)
		std::vector<double> FireSlack(Fires.size(), 0.0);
		std::vector<uint8_t> ThinBand(Parts.size(), 0);
		if (D.bBurntCoat)
		{
			std::vector<double> Least(Fires.size(), 1e9), In(Parts.size(), 1e9), Out(Parts.size(), 0.0);
			for (size_t K = 0; K < NearOwn; ++K)
			{
				const V3 At(Near.Points[K * 3], Near.Points[K * 3 + 1], Near.Points[K * 3 + 2]);
				for (size_t F = 0; F < Fires.size(); ++F)
				{
					Least[F] = std::min(Least[F], (At - Fires[F]).Length());
				}
				const size_t PartK = static_cast<size_t>(Near.Parts[K]);
				if (Near.Paints[K] == Rubber && Parts[PartK].Kind == PartKind::Spin)
				{
					const V3 Off = At - Parts[PartK].Pivot;
					const double Round = std::sqrt(Off.X * Off.X + Off.Z * Off.Z);
					In[PartK] = std::min(In[PartK], Round);
					Out[PartK] = std::max(Out[PartK], Round);
				}
			}
			for (size_t F = 0; F < Fires.size(); ++F)
			{
				FireSlack[F] = std::max(0.0, Least[F] - 0.25);
			}
			for (size_t I = 0; I < Parts.size(); ++I)
			{
				ThinBand[I] = Out[I] > 0.0 && Out[I] - In[I] < 0.28 * Out[I] ? 1 : 0;
			}
		}

		// The German three colours: olive green and red-brown sprayed over the dark yellow, each in its own blotches
		// (two noises), the green a quarter of the coat and the brown a sixth, about the share photographs of
		// Normandy's Tigers and Panzer IVs show. The colours are the campaign miniatures' (Panther: 5A6240, 6E4A34).
		const uint64_t BrownSeed = Seed + 97;
		const Lin Brown = FromHex("6E4A34");
		// The thresholds: the noise's value that leaves that share of her coat's points above it.
		const auto Threshold = [&](uint64_t Of, double Cover)
		{
			std::vector<double> Values;
			for (size_t K = 0; K < NearOwn; ++K)
			{
				if (Near.Paints[K] == Upper)
				{
					Values.push_back(Blotch(V3(Near.Points[K * 3], Near.Points[K * 3 + 1], Near.Points[K * 3 + 2]), Of));
				}
			}
			if (Values.empty())
			{
				return 0.5;
			}
			const size_t At = static_cast<size_t>(Clamp(1.0 - Cover, 0.0, 1.0) * static_cast<double>(Values.size() - 1));
			std::nth_element(Values.begin(), Values.begin() + static_cast<std::ptrdiff_t>(At), Values.end());
			return Values[At];
		};
		const double GreenAt = bCamouflage ? Threshold(Seed, 0.26) : 0.5;
		const double BrownAt = bCamouflage ? Threshold(BrownSeed, 0.17) : 0.5;

		// (where her national marks go, found on the near level and kept for the far one; those the army painted where
		// her file gives no place, each only if it fits whole on her near skin)
		std::vector<uint8_t> PaintedMade;
		Painted.clear();
		// (a captured vehicle's captor marks at her file's places with Dress::bRealMarks: each one's size and place,
		// settled on the near level and kept for the far one)
		std::vector<std::pair<double, V3>> CaptorPlaces;
		// (and her roof's and her back plate's: size, place, and the plate's own facing; size 0, none)
		struct CaptorPlate
		{
			double Size = 0.0;
			V3 At, Facing;
		};
		CaptorPlate CaptorRoof, CaptorBack;

		// Each level of detail painted and cut into the bodies. (And the far shape's own sheet, spot by spot, where she has
		// one: painted by the same lines, and put away before the cut.)
		for (int Level = 0; Level < (Flat.Empty() ? 2 : 3); ++Level)
		{
			const RawMesh& Raw = Level == 0 ? Near : Level == 1 ? Far : FlatRaw;
			const size_t N = Raw.Count();
			bool bFileBlend = false;
			for (int B : Raw.Blend)
			{
				if (B > 0)
				{
					bFileBlend = true;
					break;
				}
			}
			std::vector<float> Edge = Level < 2 ? Edges(Raw) : std::vector<float>(N, 0.0f);
			if (Level == 0 && NearEdgeOwn.size() <= Edge.size())
			{
				// (the burnt coat's cut adds points: her own keep the edges they had before it)
				std::copy(NearEdgeOwn.begin(), NearEdgeOwn.end(), Edge.begin());
			}
			// (the grey's dust, Dress::bAnyYear: each skirt plate's foot and top, to keep its dust to the lowest third)
			std::vector<double> SkirtFoot(Parts.size(), 1.0), SkirtTop(Parts.size(), 0.0);
			for (size_t K = 0; bGreyDust && K < N; ++K)
			{
				const size_t Of = static_cast<size_t>(Raw.Parts[K]);
				if (Parts[Of].Name.compare(0, 5, "skirt") == 0)
				{
					const double Zed = Raw.Points[K * 3 + 2];
					const bool bFirst = SkirtFoot[Of] > SkirtTop[Of];
					SkirtFoot[Of] = bFirst ? Zed : std::min(SkirtFoot[Of], Zed);
					SkirtTop[Of] = bFirst ? Zed : std::max(SkirtTop[Of], Zed);
				}
			}
			std::vector<uint8_t> Colour(N * 4, 255);
			std::vector<float> Burn(N, 0.0f);
			std::vector<uint8_t> BurntTo(D.bBurntCoat ? N * 3 : 0, 0);
			std::vector<float> Dirt(D.bMarks && Level < 2 ? N * 6 : 0, 0.0f);
			for (size_t K = 0; K < N; ++K)
			{
				const int PaintK = std::max(0, std::min(Raw.Paints[K], static_cast<int>(Paint.size()) - 1));
				const int PartK = Raw.Parts[K];
				const V3 At(Raw.Points[K * 3], Raw.Points[K * 3 + 1], Raw.Points[K * 3 + 2]);
				const V3 Up(Raw.Facings[K * 3], Raw.Facings[K * 3 + 1], Raw.Facings[K * 3 + 2]);
				if (Raw.HasOwn(K))
				{
					// (down an open hatch: its own colour, whatever she wears; burnt out, the black of a gutted hull)
					const Lin Mine(Raw.Own[K * 3], Raw.Own[K * 3 + 1], Raw.Own[K * 3 + 2]);
					const Lin After = Mix(Mine, SootBlack, 0.8) * 0.4;
					Colour[K * 4] = ToPicture(Mine.R);
					Colour[K * 4 + 1] = ToPicture(Mine.G);
					Colour[K * 4 + 2] = ToPicture(Mine.B);
					Burn[K] = 1.0f;
					if (D.bMarks)
					{
						float* To = &Dirt[K * 6];
						To[3] = static_cast<float>(Mine.R);
						To[4] = static_cast<float>(Mine.G);
						To[5] = static_cast<float>(Mine.B);
					}
					if (D.bBurntCoat)
					{
						BurntTo[K * 3] = ToPicture(After.R);
						BurntTo[K * 3 + 1] = ToPicture(After.G);
						BurntTo[K * 3 + 2] = ToPicture(After.B);
					}
					continue;
				}
				// A spinning part's blotches go round with it, and every wheel of a side wears the same ones (so a road
				// wheel is one mesh drawn many times): their noise is read in the part's own place.
				const Part& P = Parts[static_cast<size_t>(PartK)];
				const bool bSpins = P.Kind == PartKind::Spin;
				const V3 Here = bSpins ? At - P.Pivot + V3(0.0, P.Side * 5.0, 0.0) : At;
				Lin C = Paint[static_cast<size_t>(PaintK)];
				const bool bCoat = PaintK == Upper || PaintK == Upper2 || PaintK == Shade;
				if (PaintK == Upper)
				{
					Lin First = C;
					if (bAmerican && !bFileDust)
					{
						// (the art director's sheet: an American vehicle's olive is faded by the sun on what faces the sky,
						// paler and greyer, never greener: red stays over green)
						First = Mix(First, SunFaded, 0.65 * Smooth(0.5, 0.9, Up.Z));
					}
					if (bFileBlend)
					{
						C = Mix(First, Paint[static_cast<size_t>(Upper2)], Clamp(Raw.Blend[K] / 100.0, 0.0, 1.0));
						// (the third colour sprayed over the second where they meet: mix(mix(upper, upper2, blend), upper3, blend2))
						if (Upper3 >= 0 && Raw.Blend2[K] > 0)
						{
							C = Mix(C, Paint[static_cast<size_t>(Upper3)], Clamp(Raw.Blend2[K] / 100.0, 0.0, 1.0));
						}
					}
					else if (bCamouflage)
					{
						// (soft edged, as a spray gun leaves them; the brown over the green where they meet)
						C = Mix(First, Paint[static_cast<size_t>(Upper2)], Smooth(GreenAt - 0.03, GreenAt + 0.03, Blotch(Here, Seed)));
						C = Mix(C, Brown, Smooth(BrownAt - 0.03, BrownAt + 0.03, Blotch(Here, BrownSeed)));
					}
					else
					{
						C = First;
					}
				}
				// Worn edges: the paint chipped back toward a pale primer and bright steel along the plates' edges (a file
				// with its own dirt says where with its wear: chipped to the metal that far).
				// (captured: her maker's coat, where the captor's brush missed it, in strokes and patches, most low down
				// on the running gear and the lower hull, and at the edges where the new paint has chipped)
				const Lin Old = !bCaptured ? C : PaintK == Upper2 ? OldCoat[1] : PaintK == Shade ? OldCoat[2] : OldCoat[0];
				// (the grey's dust on a skirt: all of it in the plate's lowest third, none above; 1 everywhere else)
				const double SkirtFootK = SkirtFoot[static_cast<size_t>(PartK)], SkirtTopK = SkirtTop[static_cast<size_t>(PartK)];
				const double SkirtDust = SkirtTopK > SkirtFootK ? 1.0 - Smooth(0.27, 0.36, (At.Z - SkirtFootK) / (SkirtTopK - SkirtFootK)) : 1.0;
				// (release 2, the whole picture's worn paint, tc.Look.Worn: the field's own ground over her dust, a third layer
				// (the ground thread, 25 Nov 05:48Z): thickest at the ground and patchy, half as thick by the top of her lower
				// third and gone a quarter of it above, so it leaves no line; her tracks carry some all over. Some 44 in 100
				// of the field's colour over her lower third, inside the art director's 30 to 50. Her tyres take half as much
				// and no more higher up, so a road wheel's rubber stays dark (the art director's Type 97 rims, L 35 to 55;
				// the ground thread's read, 25 Nov 12:47Z). Over her exhaust soot and her file's dust and haze, under her
				// creases' shade, the same order with or without a file's dust. Nothing without Dress::FieldDust; her
				// national marks take it as they take her dust)
				auto OwnGround = [&](const Lin& Cv)
				{
					if (!bFieldDust || !(bCoat || PaintK == Tread || PaintK == Rubber || PaintK == Steel))
					{
						return Cv;
					}
					double Ramp = 1.0 - 0.5 * Smooth(0.5 * LowerThird, LowerThird, At.Z) - 0.5 * Smooth(LowerThird, 1.25 * LowerThird, At.Z);
					if (PaintK == Tread)
					{
						Ramp = std::max(Ramp, 0.7);
					}
					const double Patch = 0.7 + 0.6 * Noise(Here * 2.0, Seed + 41);
					const double Share = PaintK == Rubber ? 0.25 : 0.5;
					return Mix(Cv, FieldDust, std::min(0.6, Share * Ramp * Patch));
				};
				// (everything done to her paint from here: worn edges, dust, soot, her creases' shade; a scale and an addition
				// to the paint, which the national marks read to take on her own dirt, Dress::bMarks)
				// (release 2, the row "armourskin": her wear and dirt are the chip's, laid by her sheet, so her paint is kept
				// clean but for a captor's brush; her far mesh wears their mean, LandArmour::DirtFar)
				const bool bClean = bSkin;
				auto Finish = [&](Lin Cv)
				{
					if (bCaptured && bCoat)
					{
						// (a hasty overpaint by brush: the big flat plates near all covered, some 12 in 100 of the old left in
						// streaks along the strokes; up to some 40 in 100 where a brush cannot reach: the running gear, the
						// lower hull behind the wheels; the art director's mend, 23 November)
						const double Low = Clamp(1.0 - At.Z / 0.75, 0.0, 1.0); // (behind the wheels; the skirts above it covered)
						// (a plate's edges are left to the chips below: a thin plate such as a skirt is all edges, and
						// its few corners would each carry a stripe of the old coat down the whole plate)
						const double Reach = std::max(Low * Low, bSpins ? 1.0 : 0.0);
						const double At0 = 0.71 - 0.17 * Reach;
						const double Streak = Noise(V3(Here.X * 0.8, Here.Y * 0.8, Here.Z * 9.0), Seed + 77);
						Cv = Mix(Cv, Old, 0.9 * Smooth(At0, At0 + 0.025, Streak));
					}
					if (bClean)
					{
						// (far, where no sheet is read: her exhaust's soot and the shade of her creases stay in the points)
						if (Level == 1)
						{
							Cv = Raw.SootIn[K] > 4 ? Mix(Cv, Paint[static_cast<size_t>(Black)], 0.72 * std::min(Raw.SootIn[K], 100) / 100.0) : Cv;
							Cv = Cv * Clamp(static_cast<double>(Raw.ShadeIn[K]), 0.0, 1.0);
						}
						return Cv;
					}
					if (bFileDust)
					{
						if (bCoat && Raw.Wear[K] > 0)
						{
							// (captured: the file's wear is the maker's own scuffs, mostly painted over by the captor; a
							// third of it shows the old coat through)
							Cv = Mix(Cv, bCaptured ? Old : Paint[static_cast<size_t>(Steel)], (bCaptured ? 0.35 : 1.0) * Clamp(Raw.Wear[K] / 100.0, 0.0, 1.0));
						}
					}
					else if (bCoat && Edge[K] > 0.0f)
					{
						const double Chip = Smooth(0.5, 0.78, Noise(Here * 9.0, Seed + 31));
						Cv = bCaptured ? Mix(Cv, Old, 0.25 * Chip) : Mix(Cv, Cv * 1.55 + Lin(0.012, 0.011, 0.009), 0.5 * Chip);
					}
					// Road dust, thickest low down: tracks, wheels and the lower hull of a summer Normandy.
					if (!bFileDust && (bCoat || PaintK == Tread || PaintK == Rubber || PaintK == Steel))
					{
						const double Low = Clamp(1.0 - At.Z / 1.0, 0.0, 1.0);
						Cv = Mix(Cv, Dust, 0.42 * Low * Low * (0.6 + 0.8 * Noise(Here * 3.0, Seed + 5)) * SkirtDust);
					}
					// Exhaust soot as the file lays it.
					if (Raw.SootIn[K] > 4)
					{
						Cv = Mix(Cv, Paint[static_cast<size_t>(Black)], 0.72 * std::min(Raw.SootIn[K], 100) / 100.0);
					}
					// (the field's own ground over the soot as over the file's dust below: the same order either way)
					if (!bFileDust)
					{
						Cv = OwnGround(Cv);
					}
					if (bFileDust)
					{
						// The file's own dirt over the finished paint: the road's dust that far to her coat's dust colour, then
						// the thin pale haze on what looks up, then the shadow in her creases (how open the point is to the sky).
						// (captured: her new coat is weeks old, not months, so half the file's road dust; the art director's
						// mend, 23 November: on a captor's green the file's pale streaks down the skirts read as the old coat)
						const double DustBy = bCaptured ? 0.5 : 1.0;
						Cv = Mix(Cv, DustColour, DustBy * Clamp(Raw.DustIn[K] / 100.0, 0.0, 1.0) * SkirtDust);
						Cv = Mix(Cv, HazeColour, DustBy * Clamp(Raw.Haze[K] / 100.0, 0.0, 1.0));
						Cv = OwnGround(Cv);
						Cv = Cv * Clamp(static_cast<double>(Raw.ShadeIn[K]), 0.0, 1.0);
					}
					return Cv;
				};
				if (!Dirt.empty())
				{
					const Lin Added = Finish(Lin()), Whole = Finish(Lin(1.0, 1.0, 1.0));
					float* To = &Dirt[K * 6];
					To[0] = static_cast<float>(Whole.R - Added.R);
					To[1] = static_cast<float>(Whole.G - Added.G);
					To[2] = static_cast<float>(Whole.B - Added.B);
					To[3] = static_cast<float>(Added.R);
					To[4] = static_cast<float>(Added.G);
					To[5] = static_cast<float>(Added.B);
				}
				C = Finish(C);
				Colour[K * 4] = ToPicture(C.R);
				Colour[K * 4 + 1] = ToPicture(C.G);
				Colour[K * 4 + 2] = ToPicture(C.B);
				Colour[K * 4 + 3] = 255;
				if (Level == 2)
				{
					continue; // (a spot of the sheet: how she burns is told by her points)
				}
				// How black she burns here: everything chars, most round the engine deck and the hatches, and what
				// faces the sky; rubber and canvas burn away to black.
				double Near2Fire = 0.0;
				for (const V3& F : Fires)
				{
					Near2Fire = std::max(Near2Fire, Smooth(2.6, 0.4, (At - F).Length()));
				}
				// (a tank that burns out keeps little of her paint anywhere: the ammunition and fuel burn for an hour)
				double B = 0.7 + 0.2 * Near2Fire + 0.1 * std::max(0.0, Up.Z);
				if (PaintK == Rubber || PaintK == Canvas || PaintK == Glass)
				{
					B = 0.95;
				}
				else if (PaintK == Tread || PaintK == Steel)
				{
					B = 0.5;
				}
				if (D.bBurntCoat)
				{
					// The burnt coat: three colours in place of one. Soot above and round what the smoke poured from
					// (it climbs: what is over a vent is blackened further from it than what is beside or under it),
					// under an overhang, where it gathered, in stains here and there, and over what the fire left
					// coolest, far from every vent, where her paint charred and did not burn away; laid soft, in thick
					// and thin. Under the soot her steel as RawMesh::Ash left it: pale ash, or rust from a dark scale to a
					// red-brown, in streaks down an upright plate. Her running gear's rust is darkened by her tyres'
					// smoke. Cloth and glass have no steel under them: ash, or charred black. Little of her paint is
					// left anywhere, and her tracks and bare steel rust with the rest.
					// (a gun or a cart, with no place the fire comes out of: burnt evenly, half way between)
					double Vent = 0.0, Heat = Fires.empty() ? 0.5 : 0.0;
					for (size_t F = 0; F < Fires.size(); ++F)
					{
						V3 Off = At - Fires[F];
						Heat = std::max(Heat, Smooth(3.4, 1.2, Off.Length()));
						Off.Z *= Off.Z > 0.0 ? 0.6 : 1.7;
						Vent = std::max(Vent, Smooth(1.3 * VentReach, 0.3 * VentReach, std::max(0.0, Off.Length() - FireSlack[F])));
					}
					// (the soot's thick and thin and its stains are as much smaller on a motorcycle as its fire is: else one
					// stain covers the whole of her, or none of her)
					const double Thick = Noise(Here * (1.5 / Small), Seed + 201);
					const double Veil = Noise(Here * (0.9 / Small), Seed + 209);
					double Sooted = std::max({ Vent * (0.55 + 0.9 * Thick), Smooth(-0.15, -0.6, Up.Z) * (0.7 + 0.5 * Thick),
						(1.0 - Heat) * (0.5 + 0.9 * Veil), 0.9 * Smooth(0.55, 0.8, Veil) });
					const bool bCloth = PaintK == Canvas || PaintK == Glass;
					const bool bRuns = bSpins || P.bLink || PaintK == Tread;
					const double Down = std::fabs(Up.Z) < 0.5 ? 0.9 : 2.6;
					const double Scale = Noise(V3(Here.X * 2.6, Here.Y * 2.6, Here.Z * Down), Seed + 205);
					// (a thin film of soot over her rust, more here, less there: never one clean orange)
					Lin To = Mix(Mix(RustDark, RustBright, Smooth(0.2, 0.8, Scale)), SootBlack, 0.3 * Noise(Here * 6.5, Seed + 210));
					// (the ash ends at RawMesh::Ash's line, the near mesh cut there, and thins toward it from both sides:
					// a flake's edge with a soft shoulder, not a painted patch's)
					const double A = Raw.Ash[K];
					// (cloth leaves less of it than paint on steel does)
					double Ashen = (PaintK == Glass ? 0.0 : A > 0.0 ? Lerp(0.72, 1.0, Smooth(0.0, 0.03, A)) : Lerp(0.28, 0.0, Smooth(0.0, -0.03, A)))
						* (PaintK == Canvas ? 0.55 : 1.0);
					if (bCloth && A <= 0.0)
					{
						Sooted = 1.0;
					}
					else if (bRuns)
					{
						To = Mix(To, SootBlack, 0.2);
					}
					if (PaintK == Rubber && !ThinBand[static_cast<size_t>(PartK)])
					{
						// (a burnt tyre: its carcass charred, its own pale ash lying on that in flakes, thick and thin;
						// never a clean pale ring, which reads as a white-walled tyre. The thin band of rubber round a
						// tank's road wheel burns away to ash, as RawMesh::Ash has it.)
						To = SootBlack * 1.2;
						Ashen = 0.7 * Smooth(0.36, 0.64, Noise(Here * 9.0, Seed + 211));
					}
					To = Mix(To, Mix(AshDark, AshPale, Noise(Here * 2.7, Seed + 206)), Ashen);
					To = To * (0.92 + 0.16 * Noise(Here * 21.0, Seed + 207));
					To = Mix(To, SootBlack * (0.85 + 0.3 * Noise(Here * 4.0, Seed + 208)), Smooth(0.4, 0.62, Sooted));
					BurntTo[K * 3] = ToPicture(To.R);
					BurntTo[K * 3 + 1] = ToPicture(To.G);
					BurntTo[K * 3 + 2] = ToPicture(To.B);
					// (where the fire was coolest her paint charred and a little of its own tone is left under the black: a
					// grey hull's wreck and an olive one's are not one colour)
					B = (0.86 + 0.14 * std::max(Near2Fire, std::max(0.0, Up.Z))) * (1.0 - 0.2 * (1.0 - Heat));
					if (PaintK == Rubber || bCloth)
					{
						B = 0.97;
					}
					else if (PaintK == Tread || PaintK == Steel)
					{
						B = 0.8;
					}
				}
				// (the burnt coat: more even, its unevenness is in its colours)
				const double Uneven = Noise(Here * 1.7, Seed + 77);
				Burn[K] = static_cast<float>(Clamp(B * (D.bBurntCoat ? 0.9 + 0.2 * Uneven : 0.8 + 0.4 * Uneven), 0.0, 1.0));
			}

			if (Level == 2)
			{
				FlatPictures(FlatTold, FlatSpots, Colour, Flat);
				break;
			}

			// The cut: every point to its owner's body, in file order (a track's links one after another).
			std::vector<std::vector<uint32_t>> Members(Bodies.size());
			std::vector<std::vector<uint32_t>> ByPart(Parts.size());
			for (size_t K = 0; K < N; ++K)
			{
				const Part& P = Parts[static_cast<size_t>(Raw.Parts[K])];
				if (P.Body < 0)
				{
					continue;
				}
				if (P.bLink)
				{
					ByPart[static_cast<size_t>(Raw.Parts[K])].push_back(static_cast<uint32_t>(K));
				}
				else
				{
					Members[static_cast<size_t>(P.Body)].push_back(static_cast<uint32_t>(K));
				}
			}
			for (size_t B = 0; B < Bodies.size(); ++B)
			{
				Body& Bo = Bodies[B];
				Mesh& Out = Level == 0 ? Bo.Near : Bo.Far;
				std::vector<uint32_t>& List = Members[B];
				if (Bo.bTrack)
				{
					for (int L : Links(Bo.Side))
					{
						const std::vector<uint32_t>& Of = ByPart[static_cast<size_t>(L)];
						Out.LinkFirst.push_back(static_cast<uint32_t>(List.size()));
						Out.LinkCount.push_back(static_cast<uint32_t>(Of.size()));
						List.insert(List.end(), Of.begin(), Of.end());
					}
					if (Level == 1)
					{
						Out.LinkFirst.clear();
						Out.LinkCount.clear();
					}
				}
				Out.Points.resize(List.size() * 3);
				Out.Normals.resize(List.size() * 3);
				Out.Colours.resize(List.size() * 4);
				Out.Soot.resize(List.size());
				Out.Paints.resize(List.size());
				Out.Burnt.resize(D.bBurntCoat ? List.size() * 3 : 0);
				const bool bPlaces = Level == 0 ? bSkin : !Flat.Empty();
				Out.Spots.resize(bPlaces ? List.size() * 2 : 0);
				Out.Smoke.resize(bPlaces ? List.size() : 0);
				for (size_t J = 0; J < List.size(); ++J)
				{
					const size_t K = List[J];
					if (bPlaces)
					{
						Out.Spots[J * 2] = Raw.Spots[K * 2];
						Out.Spots[J * 2 + 1] = Raw.Spots[K * 2 + 1];
						Out.Smoke[J] = static_cast<uint8_t>(std::clamp(Raw.SootIn[K], 0, 100) * 255 / 100);
					}
					Out.Points[J * 3] = static_cast<float>(Raw.Points[K * 3] - Bo.Pivot.X);
					Out.Points[J * 3 + 1] = static_cast<float>(Raw.Points[K * 3 + 1] - Bo.Pivot.Y);
					Out.Points[J * 3 + 2] = static_cast<float>(Raw.Points[K * 3 + 2] - Bo.Pivot.Z);
					const V3 F = V3(Raw.Facings[K * 3], Raw.Facings[K * 3 + 1], Raw.Facings[K * 3 + 2]).Unit();
					Out.Normals[J * 3] = static_cast<float>(F.X);
					Out.Normals[J * 3 + 1] = static_cast<float>(F.Y);
					Out.Normals[J * 3 + 2] = static_cast<float>(F.Z);
					std::memcpy(&Out.Colours[J * 4], &Colour[K * 4], 4);
					Out.Soot[J] = Burn[K];
					Out.Paints[J] = static_cast<uint8_t>(std::clamp(Raw.Paints[K], 0, 255));
					if (D.bBurntCoat)
					{
						std::memcpy(&Out.Burnt[J * 3], &BurntTo[K * 3], 3);
					}
				}
			}
			std::vector<int32_t> BodyOf(N, -1), Local(N, -1);
			for (size_t B = 0; B < Bodies.size(); ++B)
			{
				const std::vector<uint32_t>& List = Members[B];
				for (size_t J = 0; J < List.size(); ++J)
				{
					BodyOf[List[J]] = static_cast<int32_t>(B);
					Local[List[J]] = static_cast<int32_t>(J);
				}
			}
			for (size_t T = 0; T + 2 < Raw.Triangles.size(); T += 3)
			{
				const uint32_t A = Raw.Triangles[T], Bv = Raw.Triangles[T + 1], C = Raw.Triangles[T + 2];
				const int32_t Of = BodyOf[A];
				if (Of < 0 || BodyOf[Bv] != Of || BodyOf[C] != Of)
				{
					continue; // a swapped-out part's (none of the files' triangles cross two bodies)
				}
				Mesh& Out = Level == 0 ? Bodies[static_cast<size_t>(Of)].Near : Bodies[static_cast<size_t>(Of)].Far;
				Out.Triangles.push_back(static_cast<uint32_t>(Local[A]));
				Out.Triangles.push_back(static_cast<uint32_t>(Local[Bv]));
				Out.Triangles.push_back(static_cast<uint32_t>(Local[C]));
			}

			// Captured kit: her captor's mark, big (the art director, 23 November: crews painted them oversize so their
			// own side would hold its fire, and the player must see whose she is at a glance): half as big again at each
			// place her file gives for her maker's marks, once on her roof and once on her hull's back plate. The Germans'
			// cross, black edged white, and the Americans' white star, as the cloud's pictures draw them; the Soviets' plain
			// red star (the tank files' own red, A82020; the art director's carry, 23 November: a captor with no mark leaves
			// the player guessing); a captor with no mark drawn yet (British, Italian), none.
			if (bCaptured && (D.Nation == "GER" || D.Nation == "USA" || D.Nation == "SOV"))
			{
				const bool bStar = D.Nation == "USA" || D.Nation == "SOV";
				const uint8_t StarR = D.Nation == "SOV" ? 168 : 214, StarG = D.Nation == "SOV" ? 32 : 211, StarB = D.Nation == "SOV" ? 32 : 196;
				auto AddMark = [&](int BodyIx, const V3& Place, const V3& Facing, double Size, const V3& UpHint) {
					if (BodyIx < 0 || static_cast<size_t>(BodyIx) >= Bodies.size()) return;
					Body& Bo = Bodies[static_cast<size_t>(BodyIx)];
					Mesh& Out = Level == 0 ? Bo.Near : Bo.Far;
					const V3 Nf = Facing.Unit(V3(1.0, 0.0, 0.0));
					V3 Upw = UpHint - Nf * Nf.Dot(UpHint);
					if (Upw.Length() < 0.3) Upw = V3(1.0, 0.0, 0.0) - Nf * Nf.X;
					Upw = Upw.Unit(V3(0.0, 0.0, 1.0));
					const V3 Across = Upw.Cross(Nf).Unit(V3(0.0, 1.0, 0.0));
					auto Point = [&](double A, double U, double Lift, uint8_t Cr, uint8_t Cg, uint8_t Cb) {
						const V3 P = Place + Nf * Lift + Across * A + Upw * U - Bo.Pivot;
						Out.Points.insert(Out.Points.end(), { static_cast<float>(P.X), static_cast<float>(P.Y), static_cast<float>(P.Z) });
						Out.Normals.insert(Out.Normals.end(), { static_cast<float>(Nf.X), static_cast<float>(Nf.Y), static_cast<float>(Nf.Z) });
						Out.Colours.insert(Out.Colours.end(), { Cr, Cg, Cb, 255 });
						if (!Out.Burnt.empty())
						{
							Out.Burnt.insert(Out.Burnt.end(), { BurntColour[0], BurntColour[1], BurntColour[2] });
						}
						Out.Soot.push_back(0.6f);
						if (!Out.Spots.empty())
						{
							// (a captor's big mark lies over whatever is under it: the sheet's plain corner)
							Out.Spots.insert(Out.Spots.end(), { 0.0f, 0.0f });
							Out.Smoke.push_back(0);
						}
						return static_cast<uint32_t>(Out.Soot.size() - 1);
					};
					auto Quad = [&](double A0, double U0, double A1, double U1, double Lift, uint8_t Cr, uint8_t Cg, uint8_t Cb) {
						const uint32_t P0 = Point(A0, U0, Lift, Cr, Cg, Cb), P1 = Point(A1, U0, Lift, Cr, Cg, Cb);
						const uint32_t P2 = Point(A1, U1, Lift, Cr, Cg, Cb), P3 = Point(A0, U1, Lift, Cr, Cg, Cb);
						Out.Triangles.insert(Out.Triangles.end(), { P0, P1, P2, P0, P2, P3 }); // (counter-clockwise about her facing, as the files wind theirs)
					};
					if (bStar)
					{
						const uint32_t Mid = Point(0.0, 0.0, 0.012, StarR, StarG, StarB);
						std::vector<uint32_t> Rim;
						for (int I = 0; I < 10; ++I)
						{
							const double A = I * 36.0 * 3.14159265358979 / 180.0, Rr = I % 2 == 0 ? Size : Size * 0.382;
							Rim.push_back(Point(Rr * std::sin(A), Rr * std::cos(A), 0.012, StarR, StarG, StarB));
						}
						for (int I = 0; I < 10; ++I) Out.Triangles.insert(Out.Triangles.end(), { Mid, Rim[static_cast<size_t>((I + 1) % 10)], Rim[static_cast<size_t>(I)] });
					}
					else
					{
						const double Bar = Size * 0.36, Rim = Size * 0.09;
						Quad(-Size, -Bar, Size, Bar, 0.012, 206, 204, 194);
						Quad(-Bar, -Size, Bar, Size, 0.012, 206, 204, 194);
						Quad(-Size + Rim, -Bar + Rim, Size - Rim, Bar - Rim, 0.016, 24, 24, 24);
						Quad(-Bar + Rim, -Size + Rim, Bar - Rim, Size - Rim, 0.016, 24, 24, 24);
					}
				};
				// With marks at their real size (Dress::bRealMarks; the art director's ruling of 26 November 2026, 17:56Z:
				// "the captor's mark stays LARGE. It is the one mark whose job was to stop a crew's own gunners, and both
				// sides painted it oversize"): half as big again as the captor's mark at its real size (MarkReal), never
				// over three quarters of the height of the plate it lies on, and laid at the middle of that height with
				// 5 cm of the plate above and below it. Off: half as big again as her file's place, as before.
				const std::string CaptorKind = D.Nation == "GER" ? "cross" : D.Nation == "USA" ? "white star" : "red star";
				// With marks at their real size her captor's marks are also painted onto her own skin, as her own army's
				// are below (PaintMark), in place of the flat mark laid before it: on a sloped or rounded plate the flat
				// one stood off the armour and threw a shadow of itself (the art director, 26 November 2026, 18:22Z:
				// "lay it at the others' depth"). Off: the flat mark, as before.
				std::vector<MarkPiece> CaptorPieces;
				if (D.bRealMarks)
				{
					MarkPieces(CaptorKind, CaptorPieces, true);
				}
				double CaptorDust = 0.0;
				for (const Mark& Mk : Marks)
				{
					CaptorDust = std::max(CaptorDust, Mk.Dust);
				}
				auto PaintCaptor = [&](int BodyIx, const V3& Place, const V3& Facing, double Size, double DustWord, uint64_t Which, double* Sized, double AtLeast) -> size_t {
					if (BodyIx < 0 || static_cast<size_t>(BodyIx) >= Bodies.size() || CaptorPieces.empty() || Bodies[static_cast<size_t>(BodyIx)].bTrack) return 0;
					Body& Bo = Bodies[static_cast<size_t>(BodyIx)];
					MarkSkin Skin;
					Skin.Raw = &Members[static_cast<size_t>(BodyIx)];
					Skin.Dirt = &Dirt;
					Skin.Count = Members[static_cast<size_t>(BodyIx)].size();
					Skin.DustColour = bFileDust ? DustColour : Dust;
					const uint64_t CaptorSeed = Mix(Which + 1, static_cast<uint64_t>(Level) + 1, 0x43415054ull);
					return PaintMark(Level == 0 ? Bo.Near : Bo.Far, Bo.Pivot, CaptorPieces, Place, Facing, Size, DustWord > 0.0 ? DustWord : 45.0, Level == 0 ? 0.03 : 0.12,
						Level == 0 ? 0.004 : 0.012, CaptorSeed, Skin, MarkByHand(CaptorKind), false, nullptr, Sized, false, 0.05, 0.085, 0.0, AtLeast);
				};
				for (size_t I = 0; I < Marks.size(); ++I)
				{
					const Mark& Mk = Marks[I];
					const int BodyIx = Parts[static_cast<size_t>(Mk.Part)].Body;
					double Size = Mk.Radius * 1.5;
					V3 Place = Mk.At;
					if (D.bRealMarks && Level == 0)
					{
						const double Real = MarkReal(CaptorKind, Kind, R["role"].Str(), Name, Mk.Facing.Z > 0.7);
						Size = Real > 0.0 ? 1.5 * Real : Size;
						if (BodyIx >= 0 && static_cast<size_t>(BodyIx) < Bodies.size())
						{
							const Body& Bo = Bodies[static_cast<size_t>(BodyIx)];
							V3 ToMiddle;
							const double Tall = PlateHigh(Bo.Near, Bo.Pivot, Mk.At, Mk.Facing, Members[static_cast<size_t>(BodyIx)].size(), &ToMiddle);
							if (Tall > 0.0)
							{
								Size = std::min(Size, std::max(std::min(0.75 * Tall, Tall - 0.10), 0.0) / 2.0);
								Place = Mk.At + ToMiddle;
							}
						}
						// (painted here, on the near level: where the skin made it smaller to lie whole on one face, that
						// is its size for the far level and for whoever reads her marks' places: the picture sheet's
						// ruler, the kit's test)
						double Sized = 1.0;
						if (Size > 0.0 && PaintCaptor(BodyIx, Place, Mk.Facing, Size, Mk.Dust, I, &Sized, 0.0) > 0)
						{
							Size *= Sized;
						}
						else
						{
							Size = 0.0;
						}
						CaptorPlaces.push_back({ Size, Place });
						if (Size > 0.0)
						{
							Mark Laid = Mk;
							Laid.At = Place;
							Laid.Radius = Size;
							Painted.push_back(Laid);
							PaintedMade.push_back(0);
						}
					}
					else if (D.bRealMarks)
					{
						if (I < CaptorPlaces.size() && CaptorPlaces[I].first > 0.0)
						{
							PaintCaptor(BodyIx, CaptorPlaces[I].second, Mk.Facing, CaptorPlaces[I].first, Mk.Dust, I, nullptr, 0.0);
						}
					}
					else
					{
						AddMark(BodyIx, Place, Mk.Facing, Size, V3(0.0, 0.0, 1.0));
					}
				}
				// (her roof and her back: the biggest flat plate of her turret's top (else her hull's) and of her hull's
				// back, by area, among those within half a metre of the very top or back, her files' fore being +X; only
				// where nothing of hers (any part: a hatch, a cupola, an exhaust) stands proud of the plate within the
				// mark's reach)
				// (Room: how far beyond the mark's own reach nothing may stand proud, 3 cm as shipped; OutFacing: the
				// plate's own facing, by area, for a mark painted onto it)
				auto Plate = [&](int PartIx, int Axis, double Sign, double Size, V3& OutAt, double Room, V3* OutFacing) {
					if (PartIx < 0 || Parts[static_cast<size_t>(PartIx)].Body < 0) return false;
					auto Along = [Axis, Sign](const V3& P) { return Sign * (Axis == 0 ? P.X : P.Z); };
					auto Apart2 = [Axis](const V3& P, const V3& Q) {
						const double D1 = Axis == 0 ? P.Z - Q.Z : P.X - Q.X, D2 = P.Y - Q.Y;
						return D1 * D1 + D2 * D2;
					};
					struct Bit { V3 Mid; double Area, Height; V3 Facing; };
					std::vector<Bit> Bits;
					double Top = -1e9;
					for (size_t T = 0; T + 2 < Raw.Triangles.size(); T += 3)
					{
						const uint32_t I0 = Raw.Triangles[T], I1 = Raw.Triangles[T + 1], I2 = Raw.Triangles[T + 2];
						if (Raw.Parts[I0] != PartIx || Raw.Parts[I1] != PartIx || Raw.Parts[I2] != PartIx) continue;
						const V3 A(Raw.Points[I0 * 3], Raw.Points[I0 * 3 + 1], Raw.Points[I0 * 3 + 2]);
						const V3 B(Raw.Points[I1 * 3], Raw.Points[I1 * 3 + 1], Raw.Points[I1 * 3 + 2]);
						const V3 C(Raw.Points[I2 * 3], Raw.Points[I2 * 3 + 1], Raw.Points[I2 * 3 + 2]);
						const V3 Cr = (B - A).Cross(C - A);
						const double Area = 0.5 * Cr.Length();
						if (Area < 1e-7) continue;
						const V3 Nm = Cr * (0.5 / Area);
						if (Sign * (Axis == 0 ? Nm.X : Nm.Z) < 0.8) continue;
						const V3 Mid = (A + B + C) * (1.0 / 3.0);
						Bits.push_back({ Mid, Area, Along(Mid), Nm });
						Top = std::max(Top, Along(Mid));
					}
					Bits.erase(std::remove_if(Bits.begin(), Bits.end(), [Top](const Bit& Bt) { return Bt.Height < Top - 0.5; }), Bits.end());
					std::vector<V3> Proud;
					for (size_t K = 0; K < N; ++K)
					{
						const V3 P(Raw.Points[K * 3], Raw.Points[K * 3 + 1], Raw.Points[K * 3 + 2]);
						if (Along(P) > Top - 0.44) Proud.push_back(P);
					}
					const double Reach2 = (Size + Room) * (Size + Room);
					std::map<long, std::array<double, 7>> Bins; // (area, then the area-weighted sums of x, y, z, and of the facing's)
					for (const Bit& Bt : Bits)
					{
						bool bClear = true;
						for (const V3& P : Proud)
						{
							if (Along(P) > Bt.Height + 0.06 && Apart2(P, Bt.Mid) < Reach2)
							{
								bClear = false;
								break;
							}
						}
						if (!bClear) continue;
						std::array<double, 7>& Bin = Bins[static_cast<long>(std::floor(Bt.Height / 0.06))];
						Bin[0] += Bt.Area;
						Bin[1] += Bt.Area * Bt.Mid.X;
						Bin[2] += Bt.Area * Bt.Mid.Y;
						Bin[3] += Bt.Area * Bt.Mid.Z;
						Bin[4] += Bt.Area * Bt.Facing.X;
						Bin[5] += Bt.Area * Bt.Facing.Y;
						Bin[6] += Bt.Area * Bt.Facing.Z;
					}
					const std::array<double, 7>* Best = nullptr;
					for (const auto& Bin : Bins)
						if (!Best || Bin.second[0] > (*Best)[0]) Best = &Bin.second;
					if (!Best || (*Best)[0] < 0.02) return false;
					OutAt = V3((*Best)[1] / (*Best)[0], (*Best)[2] / (*Best)[0], (*Best)[3] / (*Best)[0]);
					if (OutFacing)
					{
						*OutFacing = V3((*Best)[4], (*Best)[5], (*Best)[6]).Unit(Axis == 0 ? V3(Sign, 0.0, 0.0) : V3(0.0, 0.0, Sign));
					}
					return true;
				};
				int RoofPart = PartIndex("turret");
				if (RoofPart < 0 || Parts[static_cast<size_t>(RoofPart)].Body < 0) RoofPart = PartIndex("hull");
				const int BackPart = PartIndex("hull");
				V3 At;
				if (!D.bRealMarks)
				{
					if (Plate(RoofPart, 2, 1.0, 0.3, At, 0.03, nullptr)) AddMark(Parts[static_cast<size_t>(RoofPart)].Body, At, V3(0.0, 0.0, 1.0), 0.3, V3(1.0, 0.0, 0.0));
					if (Plate(BackPart, 0, -1.0, 0.25, At, 0.03, nullptr)) AddMark(Parts[static_cast<size_t>(BackPart)].Body, At, V3(-1.0, 0.0, 0.0), 0.25, V3(0.0, 0.0, 1.0));
				}
				else
				{
					// With marks at their real size (the art director's rulings of 26 November 2026, 18:22Z), settled on
					// the near level and kept for the far one, each painted onto her skin as her side marks are above:
					// her BACK plate's mark comes down by her sides' rule ("one tank, one size on her upright plates"):
					// half as big again as her captor's mark at its real size, never over three quarters of the plate's
					// height, 5 cm clear of its edges and of anything that stands proud of it. Her ROOF's stays large,
					// bounded: it is an air mark, and a captured vehicle is the one whose shape lies to whoever looks
					// down on her. At most 0.6 m across, never over three quarters of the clear plate's shorter side,
					// 5 cm clear of hatches and edges. Where the plate takes no mark of the size wanted, the largest of
					// a few smaller ones it does take; but none under a quarter of a metre across, back or roof (her
					// rulings of 27 November 2026, the floor below).
					if (Level == 0)
					{
						// (her plate's whole run through a place, along the mark's up or across it, and the way from the place
						// to that run's middle; 0 where the place finds no skin under it)
						auto CaptorRun = [&](int BodyIx, const V3& Place, const V3& Facing, bool bSideways, V3& ToMiddle) {
							const Body& Bo = Bodies[static_cast<size_t>(BodyIx)];
							ToMiddle = V3(0.0, 0.0, 0.0);
							return PlateHigh(Bo.Near, Bo.Pivot, Place, Facing, Members[static_cast<size_t>(BodyIx)].size(), &ToMiddle, bSideways);
						};
							CaptorRoof = CaptorPlate();
							CaptorBack = CaptorPlate();
							// The largest mark her plate takes whole, and where on it. Her plate: the biggest run of flat skin of the part
							// that faces the way wanted, by area, among those within half a metre of the very top or back (flat: each
							// piece of it within some 8 degrees of the piece it joins, so a dome or a lid moulded onto the plate is not
							// the plate). Every place on it, some 5 cm apart, is asked two things. How far, across the plate's own flat,
							// to the nearest thing of hers that stands proud of it there: another part of hers level with it or above (a
							// hatch, a cupola, a ventilator, an exhaust), or her own part's skin 15 mm or more above it. And how far to
							// the plate's edge, along the mark's up and across it. An air mark (her roof) takes three quarters of the
							// nearest of these and keeps 5 cm clear of it; an upright one (her back) at most three quarters of the
							// plate's height, 5 cm clear of its edges and of whatever stands proud. The place that takes the largest
							// mark is kept; among those within half a centimetre of it the one nearest her middle line, then nearest
							// the plate's own middle.
							// (As first built, 26 November 2026, the place was the middle of the plate's clear pieces, which is not itself
							// a clear place: a T-34's roof mark lay between her two hatches and under their rims.)
							auto CaptorFind = [&](int PartIx, int Axis, double Sign, double Cap, bool bAirMark, CaptorPlate& Found) {
								Found = CaptorPlate();
								if (PartIx < 0 || Parts[static_cast<size_t>(PartIx)].Body < 0 || Cap <= 0.05)
								{
									return;
								}
								const int BodyIx = Parts[static_cast<size_t>(PartIx)].Body;
								auto Outward = [Axis, Sign](const V3& P) { return Sign * (Axis == 0 ? P.X : P.Z); };
								auto RawPoint = [&](uint32_t I) { return V3(Raw.Points[I * 3], Raw.Points[I * 3 + 1], Raw.Points[I * 3 + 2]); };
								// (a triangle with its shortest side from its first corner to its third, so a grid laid along its first two
								// sides is as even on a sliver as on a square one)
								auto ShortLast = [](V3& A, V3& B, V3& C) {
									const double AB = (B - A).Length(), BC = (C - B).Length(), CA = (A - C).Length();
									if (AB <= BC && AB <= CA)
									{
										// (A to B the shortest: B, C, A)
										const V3 Was = A;
										A = B;
										B = C;
										C = Was;
									}
									else if (BC <= AB && BC <= CA)
									{
										// (B to C the shortest: C, A, B)
										const V3 Was = C;
										C = B;
										B = A;
										A = Was;
									}
								};
								struct CaptorFlat
								{
									V3 A, B, C, Nm;
									double Area = 0.0;
									size_t Tri = 0;
									uint32_t Ix[3] = { 0, 0, 0 };
								};
								std::vector<CaptorFlat> Flats;
								double Outmost = -1e9;
								for (size_t T = 0; T + 2 < Raw.Triangles.size(); T += 3)
								{
									const uint32_t I0 = Raw.Triangles[T], I1 = Raw.Triangles[T + 1], I2 = Raw.Triangles[T + 2];
									if (Raw.Parts[I0] != PartIx || Raw.Parts[I1] != PartIx || Raw.Parts[I2] != PartIx)
									{
										continue;
									}
									CaptorFlat Fl;
									Fl.A = RawPoint(I0);
									Fl.B = RawPoint(I1);
									Fl.C = RawPoint(I2);
									const V3 Cr = (Fl.B - Fl.A).Cross(Fl.C - Fl.A);
									Fl.Area = 0.5 * Cr.Length();
									if (Fl.Area < 1e-7)
									{
										continue;
									}
									Fl.Nm = Cr * (0.5 / Fl.Area);
									if (Outward(Fl.Nm) < 0.8)
									{
										continue;
									}
									Fl.Tri = T / 3;
									Fl.Ix[0] = I0;
									Fl.Ix[1] = I1;
									Fl.Ix[2] = I2;
									Flats.push_back(Fl);
									Outmost = std::max(Outmost, Outward((Fl.A + Fl.B + Fl.C) * (1.0 / 3.0)));
								}
								Flats.erase(std::remove_if(Flats.begin(), Flats.end(), [&](const CaptorFlat& Fl) { return Outward((Fl.A + Fl.B + Fl.C) * (1.0 / 3.0)) < Outmost - 0.5; }), Flats.end());
								if (Flats.empty())
								{
									return;
								}
								// (the pieces that join: two that share a corner, to half a millimetre, and face within some 8 degrees)
								using CaptorCorner = std::array<long long, 3>;
								auto CornerOf = [](const V3& P) { return CaptorCorner{ std::llround(P.X * 2000.0), std::llround(P.Y * 2000.0), std::llround(P.Z * 2000.0) }; };
								std::map<CaptorCorner, std::vector<size_t>> Welded;
								for (size_t F = 0; F < Flats.size(); ++F)
								{
									for (const V3& P : { Flats[F].A, Flats[F].B, Flats[F].C })
									{
										Welded[CornerOf(P)].push_back(F);
									}
								}
								std::vector<size_t> Root(Flats.size());
								for (size_t F = 0; F < Flats.size(); ++F)
								{
									Root[F] = F;
								}
								auto RootOf = [&Root](size_t F) {
									while (Root[F] != F)
									{
										Root[F] = Root[Root[F]];
										F = Root[F];
									}
									return F;
								};
								for (const auto& Corner : Welded)
								{
									const std::vector<size_t>& Meet = Corner.second;
									for (size_t I = 0; I < Meet.size(); ++I)
									{
										for (size_t J = I + 1; J < Meet.size(); ++J)
										{
											if (Flats[Meet[I]].Nm.Dot(Flats[Meet[J]].Nm) < 0.99)
											{
												continue;
											}
											const size_t Ra = RootOf(Meet[I]), Rb = RootOf(Meet[J]);
											if (Ra != Rb)
											{
												Root[std::max(Ra, Rb)] = std::min(Ra, Rb);
											}
										}
									}
								}
								std::vector<double> Areas(Flats.size(), 0.0);
								for (size_t F = 0; F < Flats.size(); ++F)
								{
									Areas[RootOf(F)] += Flats[F].Area;
								}
								size_t Biggest = 0;
								for (size_t F = 1; F < Flats.size(); ++F)
								{
									if (Areas[F] > Areas[Biggest])
									{
										Biggest = F;
									}
								}
								if (Areas[Biggest] < 0.02)
								{
									return;
								}
								// (the plate's rim: every side of a piece of it that no other piece of it shares, corner for corner)
								std::map<std::pair<CaptorCorner, CaptorCorner>, int> SidesShared;
								auto SideOf = [&CornerOf](const V3& P, const V3& Q) {
									const CaptorCorner Cp = CornerOf(P), Cq = CornerOf(Q);
									return Cp < Cq ? std::make_pair(Cp, Cq) : std::make_pair(Cq, Cp);
								};
								struct CaptorRim
								{
									V3 A, B;
								};
								std::vector<CaptorRim> Rim;
								for (int Pass = 0; Pass < 2; ++Pass)
								{
									for (size_t F = 0; F < Flats.size(); ++F)
									{
										if (RootOf(F) != Biggest)
										{
											continue;
										}
										const V3 Corners[3] = { Flats[F].A, Flats[F].B, Flats[F].C };
										for (int K = 0; K < 3; ++K)
										{
											const V3& P = Corners[K];
											const V3& Q = Corners[(K + 1) % 3];
											if (Pass == 0)
											{
												++SidesShared[SideOf(P, Q)];
											}
											else if (SidesShared[SideOf(P, Q)] == 1)
											{
												Rim.push_back({ P, Q });
											}
										}
									}
								}
								// (whatever of hers might stand proud of the plate: every point of hers not of the plate itself, and a grid
								// 25 mm apart over every triangle of hers wider than that, so a broad flat lid counts across its whole face;
								// never a part this month's swaps leave undrawn, which stands nowhere. Only what could lie within reach of a
								// place asked: no further across the plate's flat than a mark of the size wanted is bounded by, from a place
								// on the plate or eased 40 cm off it at most. The plate leans no more than some 37 degrees from the way it is
								// asked to face, so nothing lower than six tenths of that reach below its own lowest corner stands proud of
								// it there. As first built the cut was 56 cm below the part's outermost piece, which a deep or leaning plate
								// reaches past.)
								std::vector<char> OfPlate(Raw.Triangles.size() / 3, 0), OfPlatePoint(N, 0);
								double Lowest = 1e9;
								for (size_t F = 0; F < Flats.size(); ++F)
								{
									if (RootOf(F) == Biggest)
									{
										OfPlate[Flats[F].Tri] = 1;
										for (const uint32_t I : Flats[F].Ix)
										{
											OfPlatePoint[I] = 1;
										}
										for (const V3& P : { Flats[F].A, Flats[F].B, Flats[F].C })
										{
											Lowest = std::min(Lowest, Outward(P));
										}
									}
								}
								struct CaptorStander
								{
									V3 P;
									bool bOwn = false;
								};
								std::vector<CaptorStander> Standers;
								const double Within = bAirMark ? std::max(Cap / 0.75, Cap + 0.05) : Cap + 0.05;
								const double Floor = Lowest - 0.6 * (Within + 0.4) - 0.02;
								for (size_t K = 0; K < N; ++K)
								{
									const V3 P = RawPoint(static_cast<uint32_t>(K));
									if (!OfPlatePoint[K] && Outward(P) > Floor && Parts[static_cast<size_t>(Raw.Parts[K])].Body >= 0)
									{
										Standers.push_back({ P, Raw.Parts[K] == PartIx });
									}
								}
								for (size_t T = 0; T + 2 < Raw.Triangles.size(); T += 3)
								{
									if (OfPlate[T / 3])
									{
										continue;
									}
									const uint32_t I0 = Raw.Triangles[T];
									V3 A = RawPoint(I0), B = RawPoint(Raw.Triangles[T + 1]), C = RawPoint(Raw.Triangles[T + 2]);
									if (Parts[static_cast<size_t>(Raw.Parts[I0])].Body < 0 || (Outward(A) <= Floor && Outward(B) <= Floor && Outward(C) <= Floor))
									{
										continue;
									}
									ShortLast(A, B, C);
									const int CutsU = std::max(1, static_cast<int>(std::ceil((B - A).Length() / 0.025)));
									const int CutsV = std::max(1, static_cast<int>(std::ceil((C - A).Length() / 0.025)));
									if (CutsU == 1 && CutsV == 1)
									{
										continue;
									}
									const bool bOwn = Raw.Parts[I0] == PartIx;
									for (int I = 0; I <= CutsU; ++I)
									{
										for (int J = 0; J <= CutsV; ++J)
										{
											const double U = static_cast<double>(I) / CutsU, V = static_cast<double>(J) / CutsV;
											if (U + V > 1.0 + 1e-9)
											{
												break;
											}
											const V3 P = A + (B - A) * U + (C - A) * V;
											if (Outward(P) > Floor)
											{
												Standers.push_back({ P, bOwn });
											}
										}
									}
								}
								// (the places asked, each with how far the nearest proud thing is across the plate's flat there; the mark
								// that distance alone would let it take, which no place can better; and the mark it likely takes, the
								// plate's rim read for its edges)
								struct CaptorSpot
								{
									V3 P, Nm;
									double Clear = 0.0, Bound = 0.0, Likely = 0.0, FromMiddle = 0.0;
								};
								std::vector<CaptorSpot> Spots;
								V3 Middle;
								double Summed = 0.0;
								for (size_t F = 0; F < Flats.size(); ++F)
								{
									if (RootOf(F) != Biggest)
									{
										continue;
									}
									const CaptorFlat& Fl = Flats[F];
									Middle += (Fl.A + Fl.B + Fl.C) * (Fl.Area / 3.0);
									Summed += Fl.Area;
									V3 A = Fl.A, B = Fl.B, C = Fl.C;
									ShortLast(A, B, C);
									const int CutsU = std::max(1, static_cast<int>(std::ceil((B - A).Length() / 0.05)));
									const int CutsV = std::max(1, static_cast<int>(std::ceil((C - A).Length() / 0.05)));
									for (int I = 0; I < CutsU; ++I)
									{
										for (int J = 0; J < CutsV; ++J)
										{
											const double U = (I + 1.0 / 3.0) / CutsU, V = (J + 1.0 / 3.0) / CutsV;
											if (U + V > 1.0)
											{
												break;
											}
											CaptorSpot Sp;
											Sp.P = A + (B - A) * U + (C - A) * V;
											Sp.Nm = Fl.Nm;
											Spots.push_back(Sp);
										}
									}
								}
								Middle = Middle * (1.0 / Summed);
								// (how far the nearest proud thing is from a place, across the plate's flat there; no further than bounds a
								// mark of the size wanted, which is all that is asked of it. The things are read in order of how far to her
								// side of the place they lie, nearest first either way, and no further out than the nearest found so far:
								// a thing lies at least as far from the place across the plate's flat as it does to her side, less only
								// what the plate leans to her side over the thing's height, which is under her own length.)
								std::sort(Standers.begin(), Standers.end(), [](const CaptorStander& L, const CaptorStander& G) { return L.P.Y < G.P.Y; });
								double Span = 1.0;
								{
									V3 Least(1e9, 1e9, 1e9), Greatest(-1e9, -1e9, -1e9);
									for (size_t K = 0; K < N; ++K)
									{
										const V3 P = RawPoint(static_cast<uint32_t>(K));
										Least = V3(std::min(Least.X, P.X), std::min(Least.Y, P.Y), std::min(Least.Z, P.Z));
										Greatest = V3(std::max(Greatest.X, P.X), std::max(Greatest.Y, P.Y), std::max(Greatest.Z, P.Z));
									}
									Span += (Greatest - Least).Length();
								}
								auto ClearAt = [&Standers, Within, Span](const V3& P, const V3& Nm) {
									double Least2 = Within * Within;
									const double Leans = std::fabs(Nm.Y) * Span;
									auto Read = [&](const CaptorStander& St) {
										const V3 Dv = St.P - P;
										const double Above = Dv.Dot(Nm);
										if (Above > (St.bOwn ? 0.015 : -0.01))
										{
											Least2 = std::min(Least2, Dv.Dot(Dv) - Above * Above);
										}
									};
									const size_t From = static_cast<size_t>(std::lower_bound(Standers.begin(), Standers.end(), P.Y, [](const CaptorStander& St, double Y) { return St.P.Y < Y; }) - Standers.begin());
									for (size_t K = From; K < Standers.size(); ++K)
									{
										const double Aside = Standers[K].P.Y - P.Y - Leans;
										if (Aside > 0.0 && Aside * Aside >= Least2)
										{
											break;
										}
										Read(Standers[K]);
									}
									for (size_t K = From; K > 0; --K)
									{
										const double Aside = P.Y - Standers[K - 1].P.Y - Leans;
										if (Aside > 0.0 && Aside * Aside >= Least2)
										{
											break;
										}
										Read(Standers[K - 1]);
									}
									return std::sqrt(std::max(Least2, 0.0));
								};
								// (the rule above: the mark a place takes, of the plate's whole run through it along the mark's up, how far
								// its edge is along the mark's up and across it, and how far the nearest proud thing)
								auto RuleOf = [Cap, bAirMark](double TallRun, double TallEdge, double WideEdge, double Clear) {
									if (bAirMark)
									{
										const double Nearest = std::min({ Clear, TallEdge, WideEdge });
										return std::min({ Cap, 0.75 * Nearest, Nearest - 0.05 });
									}
									return std::min({ Cap, 0.375 * TallRun, TallEdge - 0.05, WideEdge - 0.05, Clear - 0.05 });
								};
								// (the mark a place takes, her skin itself asked for the plate's edges through the place; 0 where the place
								// finds no skin under it)
								auto TakesAt = [&](const V3& P, const V3& Nm, double Clear) {
									V3 ToTallMid, ToWideMid;
									const double TallRun = CaptorRun(BodyIx, P, Nm, false, ToTallMid);
									if (TallRun <= 0.0)
									{
										return 0.0;
									}
									const double WideRun = CaptorRun(BodyIx, P, Nm, true, ToWideMid);
									if (WideRun <= 0.0)
									{
										return 0.0;
									}
									return RuleOf(TallRun, TallRun / 2.0 - ToTallMid.Length(), WideRun / 2.0 - ToWideMid.Length(), Clear);
								};
								// (the mark a place likely takes: the same rule, the plate's rim read for its edges in place of her skin. Only
								// to choose which places her skin is asked about first: her skin may run on past the rim, onto a piece that
								// joins the plate at a gentle angle.)
								auto LikelyAt = [&Rim, &RuleOf](const V3& P, const V3& Nm, double Clear) {
									const V3 Hint = std::fabs(Nm.Z) > 0.8 ? V3(1.0, 0.0, 0.0) : V3(0.0, 0.0, 1.0);
									const V3 Along = (Hint - Nm * Nm.Dot(Hint)).Unit(V3(0.0, 0.0, 1.0));
									const V3 Athwart = Along.Cross(Nm).Unit(V3(0.0, 1.0, 0.0));
									// (to the rim up, down, and either way across: a metre at most, as her skin is asked)
									double Reaches[4] = { 1.0, 1.0, 1.0, 1.0 };
									for (const CaptorRim& Rm : Rim)
									{
										const V3 Da = Rm.A - P, Db = Rm.B - P;
										const double Au = Da.Dot(Along), Av = Da.Dot(Athwart), Bu = Db.Dot(Along), Bv = Db.Dot(Athwart);
										if ((Av <= 0.0) != (Bv <= 0.0))
										{
											const double Hit = Au + (Bu - Au) * (Av / (Av - Bv));
											double& Reach = Reaches[Hit >= 0.0 ? 0 : 1];
											Reach = std::min(Reach, std::fabs(Hit));
										}
										if ((Au <= 0.0) != (Bu <= 0.0))
										{
											const double Hit = Av + (Bv - Av) * (Au / (Au - Bu));
											double& Reach = Reaches[Hit >= 0.0 ? 2 : 3];
											Reach = std::min(Reach, std::fabs(Hit));
										}
									}
									return RuleOf(Reaches[0] + Reaches[1], std::min(Reaches[0], Reaches[1]), std::min(Reaches[2], Reaches[3]), Clear);
								};
								for (CaptorSpot& Sp : Spots)
								{
									Sp.Clear = ClearAt(Sp.P, Sp.Nm);
									Sp.Bound = RuleOf(2.0, 1.0, 1.0, Sp.Clear);
									Sp.Likely = LikelyAt(Sp.P, Sp.Nm, Sp.Clear);
									Sp.FromMiddle = (Sp.P - Middle).Length();
								}
								// (of two places, the one nearer her middle line, to the centimetre; then nearer the plate's middle; then by
								// place, so the same model always gives the same answer)
								auto Nearer = [](const CaptorSpot& L, const CaptorSpot& G) {
									const long long Ly = std::llround(std::fabs(L.P.Y) * 100.0), Gy = std::llround(std::fabs(G.P.Y) * 100.0);
									if (Ly != Gy)
									{
										return Ly < Gy;
									}
									const long long Lm = std::llround(L.FromMiddle * 100.0), Gm = std::llround(G.FromMiddle * 100.0);
									if (Lm != Gm)
									{
										return Lm < Gm;
									}
									if (L.P.X != G.P.X)
									{
										return L.P.X < G.P.X;
									}
									if (L.P.Y != G.P.Y)
									{
										return L.P.Y < G.P.Y;
									}
									return L.P.Z < G.P.Z;
								};
								// (the likeliest first: by the mark each likely takes, to the centimetre, then the nearer)
								std::sort(Spots.begin(), Spots.end(), [&Nearer](const CaptorSpot& L, const CaptorSpot& G) {
									const long long Ll = std::llround(L.Likely * 100.0), Gl = std::llround(G.Likely * 100.0);
									if (Ll != Gl)
									{
										return Ll > Gl;
									}
									return Nearer(L, G);
								});
								// (her skin asked about the likeliest one after another, a hundred or so at most; never about a place the proud
								// things alone keep from taking a larger mark than the largest found. As first built the places were asked in
								// the order of what the proud things alone allow, which on a roof with her hatches in its middle is its rim
								// first: the hundred or so were spent there.)
								struct CaptorAnswer
								{
									double Size = 0.0;
									size_t Spot = 0;
								};
								std::vector<CaptorAnswer> Answers;
								double Most = 0.0;
								for (size_t K = 0; K < Spots.size() && Answers.size() < 128; ++K)
								{
									if (Spots[K].Bound <= 0.05 || Spots[K].Bound <= Most + 0.005)
									{
										continue;
									}
									const double Size = TakesAt(Spots[K].P, Spots[K].Nm, Spots[K].Clear);
									Answers.push_back({ Size, K });
									Most = std::max(Most, Size);
								}
								// (kept: of the places that take the largest mark found, or one within half a centimetre of it, the nearer)
								size_t Kept = Spots.size();
								for (const CaptorAnswer& An : Answers)
								{
									if (An.Size > 0.0 && An.Size >= Most - 0.005 && (Kept == Spots.size() || Nearer(Spots[An.Spot], Spots[Kept])))
									{
										Kept = An.Spot;
										Found.Size = An.Size;
										Found.At = Spots[An.Spot].P;
										Found.Facing = Spots[An.Spot].Nm;
									}
								}
								// (then the place is eased about on the plate, 2 cm and then 1 cm at a time along the mark's up, across it and
								// aslant, each time the way that lets it take the largest mark, for as long as one does: the places asked lie
								// 5 cm apart, and the best lies between. Aslant too: in a corner the mark is bounded by two edges at once, and
								// a move along either alone gains nothing.)
								if (Found.Size > 0.0 && Found.Size < Cap)
								{
									const V3 Fc = Found.Facing;
									const V3 Hint = std::fabs(Fc.Z) > 0.8 ? V3(1.0, 0.0, 0.0) : V3(0.0, 0.0, 1.0);
									const V3 Upright = (Hint - Fc * Fc.Dot(Hint)).Unit(V3(0.0, 0.0, 1.0));
									const V3 Sideways = Upright.Cross(Fc).Unit(V3(0.0, 1.0, 0.0));
									const V3 Slant = (Upright + Sideways) * std::sqrt(0.5), Aslant = (Upright - Sideways) * std::sqrt(0.5);
									for (const double Pace : { 0.02, 0.01 })
									{
										for (int Moves = 0; Moves < 12; ++Moves)
										{
											V3 Better = Found.At;
											double BetterSize = Found.Size;
											for (const V3& Way : { Upright, -Upright, Sideways, -Sideways, Slant, -Slant, Aslant, -Aslant })
											{
												const V3 P = Found.At + Way * Pace;
												const double Size = TakesAt(P, Fc, ClearAt(P, Fc));
												if (Size > BetterSize + 1e-6)
												{
													BetterSize = Size;
													Better = P;
												}
											}
											if (BetterSize <= Found.Size)
											{
												break;
											}
											Found.Size = BetterSize;
											Found.At = Better;
										}
									}
								}
							};
							CaptorFind(RoofPart, 2, 1.0, 0.3, true, CaptorRoof);
							const double Real = MarkReal(CaptorKind, Kind, R["role"].Str(), Name, false);
							CaptorFind(BackPart, 0, -1.0, Real > 0.0 ? 1.5 * Real : 0.25, false, CaptorBack);
						// Each has a floor (the art director's rulings of 27 November 2026, "one tank, one floor"): under a
						// quarter of a metre across, her smallest captor's mark at its real size, NO mark on that plate. Smaller, a
						// back mark is a speck low in a corner of her plate and reads as a blemish, and a roof mark is a speck from
						// the air as surely; her sides' marks and her captor's coat carry her. The floor is for the mark as
						// painted, so the painting keeps it too where her skin would take the mark only smaller.
						const double MarkLeast = 0.125;
						for (CaptorPlate* Speck : { &CaptorRoof, &CaptorBack })
						{
							if (Speck->Size < MarkLeast)
							{
								*Speck = CaptorPlate();
							}
						}
						for (int Which = 0; Which < 2; ++Which)
						{
							CaptorPlate& Pl = Which == 0 ? CaptorRoof : CaptorBack;
							const int PartIx = Which == 0 ? RoofPart : BackPart;
							double Sized = 1.0;
							if (Pl.Size > 0.0 && PaintCaptor(Parts[static_cast<size_t>(PartIx)].Body, Pl.At, Pl.Facing, Pl.Size, CaptorDust, 1000 + static_cast<uint64_t>(Which), &Sized, MarkLeast) > 0)
							{
								Pl.Size *= Sized;
								Mark Laid;
								Laid.Tag = Which == 0 ? "_roof" : "_back";
								Laid.At = Pl.At;
								Laid.Facing = Pl.Facing;
								Laid.Radius = Pl.Size;
								Laid.Part = PartIx;
								Laid.Dust = CaptorDust;
								Painted.push_back(Laid);
								PaintedMade.push_back(0);
							}
							else
							{
								Pl.Size = 0.0;
							}
						}
					}
					else
					{
						if (CaptorRoof.Size > 0.0) PaintCaptor(Parts[static_cast<size_t>(RoofPart)].Body, CaptorRoof.At, CaptorRoof.Facing, CaptorRoof.Size, CaptorDust, 1000, nullptr, 0.0);
						if (CaptorBack.Size > 0.0) PaintCaptor(Parts[static_cast<size_t>(BackPart)].Body, CaptorBack.At, CaptorBack.Facing, CaptorBack.Size, CaptorDust, 1001, nullptr, 0.0);
					}
				}
			}

			// National marks (release 2, Dress::bMarks, "-TheaterLandMarks"; Brian, 24 November, the tanks' country
			// markings).
			const bool bCaptorMarked = bCaptured && (D.Nation == "GER" || D.Nation == "USA" || D.Nation == "SOV");
			if (D.bMarks && !bCaptorMarked && !Marks.empty())
			{
				// (release 2, the country's own machines: a country's own mark, in every year, where the game has none for it)
				const bool bOwnMark = !D.Own.Mark.empty();
				const std::string MarkKind = bOwnMark ? std::string("own") : MarkWorn(D.Nation, D.Year, D.Month, R["mark_months"], D.bAnyYear, D.bAllMarks, D.bNewMarks);
				std::vector<MarkPiece> Pieces;
				if (bOwnMark) OwnPieces(D.Own.Mark, Pieces);
				else MarkPieces(MarkKind, Pieces, D.bRealMarks);
				if (Level == 0 && !Pieces.empty())
				{
					// Where her owner's army painted it (the art director's mends of 24 November): her file's places, but
					// the Tiger's and the Panther's crews painted the cross on the hull's sides and a number on the turret
					// (the Panther's file has only turret places, so hers go on her hull's sides, on its broadest plate),
					// and the Japanese army's star went on the front plate, not the sides.
					const bool bNumbered = MarkKind == "cross" && (Name.compare(0, 5, "Tiger") == 0 || Name.compare(0, 7, "Panther") == 0);
					const int TurretPart = PartIndex("turret"), HullPart = PartIndex("hull");
					double Biggest = 0.0, DustOf = 0.0;
					for (const Mark& Mk : Marks)
					{
						Biggest = std::max(Biggest, Mk.Radius);
						DustOf = std::max(DustOf, Mk.Dust);
						if (MarkKind == "army star" || (bNumbered && Mk.Part == TurretPart))
						{
							continue;
						}
						Painted.push_back(Mk);
						PaintedMade.push_back(0);
					}
					auto OnPlate = [&](int PartIx, const V3& Toward, double MinDot, double Window, double Radius)
					{
						V3 At, Facing;
						if (PartIx < 0 || Parts[static_cast<size_t>(PartIx)].Body < 0 || !FindPlate(Raw, PartIx, Toward, MinDot, Window, At, Facing))
						{
							return false;
						}
						Mark Mk;
						Mk.Tag = "_";
						Mk.At = At;
						Mk.Facing = Facing;
						Mk.Radius = Radius;
						Mk.Part = PartIx;
						Mk.Dust = DustOf;
						Painted.push_back(Mk);
						PaintedMade.push_back(1);
						return true;
					};
					if (bNumbered)
					{
						for (const double Side : { -1.0, 1.0 })
						{
							bool bHas = false;
							for (const Mark& Mk : Painted)
							{
								bHas = bHas || (Mk.Part == HullPart && Mk.Facing.Y * Side > 0.5);
							}
							if (!bHas)
							{
								OnPlate(HullPart, V3(0.0, Side, 0.0), 0.6, 0.3, std::max(0.2, Biggest));
							}
						}
					}
					if (MarkKind == "army star" && !OnPlate(HullPart, V3(1.0, 0.0, 0.0), 0.75, 0.5, Biggest))
					{
						OnPlate(TurretPart, V3(1.0, 0.0, 0.0), 0.75, 0.3, Biggest);
					}
				}
				// Her owner's plain period marking at each of those places (a "_" place, a lorry's door, is whoever owns
				// her; any other is her maker's spot, and her owner's mark goes there), painted onto her own skin at both
				// levels (the far one coarser and a little further off its coarser skin), under her own dirt. A captured
				// vehicle keeps the captor's big marks above; a captor the captured kit has no mark for (the British, the
				// Italians) wears his own here, half as big again, as the captured kit's are.
				std::vector<uint8_t> Kept(Painted.size(), 1);
				for (size_t I = 0; I < Painted.size() && !Pieces.empty(); ++I)
				{
					const Mark& Mk = Painted[I];
					const Part& Pt = Parts[static_cast<size_t>(Mk.Part)];
					if (Pt.Body < 0 || !Pt.bShown || Bodies[static_cast<size_t>(Pt.Body)].bTrack)
					{
						continue;
					}
					Body& Bo = Bodies[static_cast<size_t>(Pt.Body)];
					MarkSkin Skin;
					Skin.Raw = &Members[static_cast<size_t>(Pt.Body)];
					Skin.Dirt = &Dirt;
					Skin.Count = Members[static_cast<size_t>(Pt.Body)].size();
					Skin.DustColour = bFileDust ? DustColour : Dust;
					// (a file that gives no dust for its mark: as dusty as the files' middling marks, 45)
					const double DustWord = Mk.Dust > 0.0 ? Mk.Dust : 45.0;
					const uint64_t MarkSeed = Mix(I + 1, static_cast<uint64_t>(Level) + 1, 0x4D41524Bull);
					size_t Added = 0;
					bool bSized = false;
					if (D.bRealMarks && !bCaptured)
					{
						// Marks at their real size (Dress::bRealMarks; Brian, 26 November 2026: "the tank markings are way
						// to big"; the art director's rules of 17:24Z). Her mark's kind has one real size (MarkReal): a
						// place in her file that is larger takes it, a smaller one keeps its own, and none grows but the
						// British flash on a tank, 18 inches by 10 wherever one plate takes the whole of it. One of the
						// thirty-eight nations' own marks, which have no record, takes no more than half the height of
						// the plate it lies on. Every mark stands 5 cm clear of its plate's edge or is moved or made
						// smaller (PaintMark's Clear), and its flakes are a tenth of it at most. The sizes "allmarks"
						// tried are not used with it. Settled on the near level; the far one and whoever reads her places
						// take the size from there.
						if (Level == 0)
						{
							const double Real = MarkReal(MarkKind, Kind, R["role"].Str(), Name, Mk.Facing.Z > 0.7);
							double Want = Real > 0.0 ? std::min(Mk.Radius, Real) : Mk.Radius;
							if (MarkKind.compare(0, 5, "mark ") == 0)
							{
								// (their marks are as high as they are wide: rings, a star, the chequer)
								const double Tall = PlateHigh(Bo.Near, Bo.Pivot, Mk.At, Mk.Facing, Skin.Count);
								if (Tall > 0.0)
								{
									Want = std::min(Want, Tall / 2.0 / 2.0);
								}
							}
							if ((MarkKind == "flash" || MarkKind == "red flash") && Kind == "tank" && Real > Want)
							{
								double Sized = 1.0;
								// (made larger than her file's place, so moved clear of a pistol port or a hatch's lip: StepMost)
								Added = PaintMark(Bo.Near, Bo.Pivot, Pieces, Mk.At, Mk.Facing, Real, DustWord, 0.03, 0.004, MarkSeed, Skin, MarkByHand(MarkKind), true, nullptr, &Sized,
									D.bAllMarks, 0.05, 0.085, 0.012);
								if (Added > 0)
								{
									Want = Real * Sized;
									bSized = true;
								}
							}
							Painted[I].Radius = Want;
						}
						if (!bSized)
						{
							Added = PaintMark(Level == 0 ? Bo.Near : Bo.Far, Bo.Pivot, Pieces, Mk.At, Mk.Facing, Mk.Radius, DustWord, Level == 0 ? 0.03 : 0.12,
								Level == 0 ? 0.004 : 0.012, MarkSeed, Skin, MarkByHand(MarkKind), Level == 0 && PaintedMade[I], nullptr, nullptr, D.bAllMarks, 0.05, 0.085);
							bSized = true;
						}
					}
					else if (D.bRealMarks)
					{
						// A captor the captured kit has no big mark for (the British, the Italians), with marks at their
						// real size: his own mark stays large, half as big again as its real size and never over three
						// quarters of the height of the plate it lies on, 5 cm clear of the plate's edge (the art
						// director's ruling of 17:56Z). Settled on the near level, as above.
						if (Level == 0)
						{
							const double Real = MarkReal(MarkKind, Kind, R["role"].Str(), Name, Mk.Facing.Z > 0.7);
							double Want = 1.5 * (Real > 0.0 ? Real : Mk.Radius);
							const double Tall = PlateHigh(Bo.Near, Bo.Pivot, Mk.At, Mk.Facing, Skin.Count);
							if (Tall > 0.0)
							{
								// (the flash is ten eighteenths as high as it is wide; the others as high as wide)
								const double Shape = MarkKind == "flash" || MarkKind == "red flash" ? 10.0 / 18.0 : 1.0;
								Want = std::min(Want, 0.75 * Tall / 2.0 / Shape);
							}
							Painted[I].Radius = Want;
						}
						Added = PaintMark(Level == 0 ? Bo.Near : Bo.Far, Bo.Pivot, Pieces, Mk.At, Mk.Facing, Mk.Radius, DustWord, Level == 0 ? 0.03 : 0.12,
							Level == 0 ? 0.004 : 0.012, MarkSeed, Skin, MarkByHand(MarkKind), Level == 0 && PaintedMade[I], nullptr, nullptr, D.bAllMarks, 0.05, 0.085);
						bSized = true;
					}
					else if (D.bAllMarks && Level == 0 && !bCaptured)
					{
						// Marks that read (Dress::bAllMarks; the art director, 26 November 2026). The British flash is
						// painted smaller than life at her files' places: tried at 1.4 times its true size (0.46 m wide
						// by 0.29 high), then at true, the largest that lies whole on one plate, else at its place's size as
						// before. One of the thirty-eight nations' ring marks on a tank is tried at 0.22 m, the least that
						// reads, where her file's place is smaller (Poland's chequer is her place's own width). Where the
						// plate takes neither, the place's own size: never left off.
						const double FlashTrue = 0.46 / 2.0;
						// (France's, Vichy's and the Free French roundel take the one size rule with them: the art director,
						// 13:09Z. The kind "red roundel" is worn only with every nation's mark.)
						const bool bRingMark = (MarkKind.compare(0, 5, "mark ") == 0 && MarkKind != "mark POL") || MarkKind == "red roundel";
						std::vector<double> Tries;
						if (MarkKind == "red flash")
						{
							Tries = { 1.4 * FlashTrue, FlashTrue };
						}
						else if (bRingMark && PartIndex("turret") >= 0)
						{
							Tries = { 0.22 };
						}
						for (const double Try : Tries)
						{
							if (Try <= Mk.Radius)
							{
								continue;
							}
							double Sized = 1.0;
							Added = PaintMark(Bo.Near, Bo.Pivot, Pieces, Mk.At, Mk.Facing, Try, DustWord, 0.03, 0.004, MarkSeed, Skin, MarkByHand(MarkKind), true, nullptr, &Sized, true);
							if (Added > 0)
							{
								// (the far level, and whoever reads her places, at the size it was painted)
								Painted[I].Radius = Try * Sized;
								bSized = true;
								break;
							}
						}
					}
					if (!bSized)
					{
						Added = PaintMark(Level == 0 ? Bo.Near : Bo.Far, Bo.Pivot, Pieces, Mk.At, Mk.Facing, Mk.Radius * (bCaptured ? 1.5 : 1.0), DustWord,
							Level == 0 ? 0.03 : 0.12, Level == 0 ? 0.004 : 0.012, MarkSeed, Skin, MarkByHand(MarkKind), Level == 0 && PaintedMade[I], nullptr, nullptr,
							D.bAllMarks);
					}
					Kept[I] = Added > 0 || !(Level == 0 && PaintedMade[I]) ? 1 : 0;
				}
				if (Level == 0)
				{
					size_t To = 0;
					for (size_t I = 0; I < Painted.size(); ++I)
					{
						if (Kept[I])
						{
							Painted[To] = Painted[I];
							PaintedMade[To] = PaintedMade[I];
							++To;
						}
					}
					Painted.resize(To);
					PaintedMade.resize(To);
				}
			}
		}

		// Bodies of one shape (a side's road wheels): drawn from one mesh.
		auto Same = [](const Mesh& A, const Mesh& B)
		{
			if (A.Points.size() != B.Points.size() || A.Triangles != B.Triangles)
			{
				return false;
			}
			for (size_t I = 0; I < A.Points.size(); ++I)
			{
				if (std::fabs(A.Points[I] - B.Points[I]) > 1e-3f)
				{
					return false;
				}
			}
			for (size_t I = 0; I < A.Colours.size(); ++I)
			{
				if (std::abs(static_cast<int>(A.Colours[I]) - static_cast<int>(B.Colours[I])) > 2)
				{
					return false;
				}
			}
			return true;
		};
		for (size_t B = 1; B < Bodies.size(); ++B)
		{
			if (Bodies[B].bTrack)
			{
				continue;
			}
			for (size_t A = 0; A < B; ++A)
			{
				if (Bodies[A].SameAs < 0 && !Bodies[A].bTrack && Same(Bodies[A].Near, Bodies[B].Near) && Same(Bodies[A].Far, Bodies[B].Far))
				{
					Bodies[B].SameAs = static_cast<int>(A);
					break;
				}
			}
		}

		// Where she stands: the footprint of her tracks or wheels.
		const int TrackPart[2] = { PartIndex("track_l"), PartIndex("track_r") };
		if (TrackBody[0] >= 0 && TrackBody[1] >= 0)
		{
			double Front[2] = { -1e9, -1e9 }, Rear[2] = { 1e9, 1e9 }, Y[2] = { 0.0, 0.0 };
			for (size_t K = 0; K < Near.Count(); ++K)
			{
				const Part& P = Parts[static_cast<size_t>(Near.Parts[K])];
				if (!P.bLink || Near.Points[K * 3 + 2] > 0.03f)
				{
					continue;
				}
				const int S = P.Side < 0 ? 0 : 1;
				Front[S] = std::max(Front[S], static_cast<double>(Near.Points[K * 3]));
				Rear[S] = std::min(Rear[S], static_cast<double>(Near.Points[K * 3]));
			}
			for (int S = 0; S < 2; ++S)
			{
				Y[S] = TrackPart[S] >= 0 ? Parts[static_cast<size_t>(TrackPart[S])].Pivot.Y : (S == 0 ? -1.0 : 1.0);
				if (Front[S] < Rear[S])
				{
					Front[S] = Long * 0.33;
					Rear[S] = -Long * 0.33;
				}
			}
			Foot[0] = V3(Front[0], Y[0], 0.0);
			Foot[1] = V3(Front[1], Y[1], 0.0);
			Foot[2] = V3(Rear[0], Y[0], 0.0);
			Foot[3] = V3(Rear[1], Y[1], 0.0);
			TrackHalf = 0.5 * std::fabs(Y[1] - Y[0]);
		}
		else
		{
			// Wheels on the ground (their lowest point at the ground), and a gun's spades. (Not a wheel her swaps leave off: a
			// solo motorcycle's sidecar wheel.)
			std::vector<V3> Contacts;
			for (int P : Wheels)
			{
				const Part& W = Parts[static_cast<size_t>(P)];
				if (W.bShown && W.Pivot.Z - W.Radius < 0.05)
				{
					Contacts.emplace_back(W.Pivot.X, W.Pivot.Y, 0.0);
				}
			}
			double FrontX = -1e9, RearX = 1e9;
			for (const V3& C : Contacts)
			{
				FrontX = std::max(FrontX, C.X);
				RearX = std::min(RearX, C.X);
			}
			const int SpadeL = SocketIndex("spade.left"), SpadeR = SocketIndex("spade.right");
			double HalfY = 0.0;
			for (const V3& C : Contacts) HalfY = std::max(HalfY, std::fabs(C.Y));
			if (HalfY <= 0.0) HalfY = Wide * 0.4;
			TrackHalf = HalfY;
			if (SpadeL >= 0 && SpadeR >= 0)
			{
				Foot[0] = V3(FrontX > -1e8 ? FrontX : 0.0, -HalfY, 0.0);
				Foot[1] = V3(FrontX > -1e8 ? FrontX : 0.0, HalfY, 0.0);
				Foot[2] = V3(Sockets[static_cast<size_t>(SpadeL)].At.X, Sockets[static_cast<size_t>(SpadeL)].At.Y, 0.0);
				Foot[3] = V3(Sockets[static_cast<size_t>(SpadeR)].At.X, Sockets[static_cast<size_t>(SpadeR)].At.Y, 0.0);
			}
			else
			{
				if (FrontX < RearX + 0.5)
				{
					FrontX = Long * 0.3;
					RearX = -Long * 0.3;
				}
				Foot[0] = V3(FrontX, -HalfY, 0.0);
				Foot[1] = V3(FrontX, HalfY, 0.0);
				Foot[2] = V3(RearX, -HalfY, 0.0);
				Foot[3] = V3(RearX, HalfY, 0.0);
			}
		}

		// The boxes a scar is cast into: the hull with its running gear (not the turret, the aerial or a gun's barrel
		// beyond her), and the turret alone.
		HullLo = V3(1e9, 1e9, 1e9);
		HullHi = V3(-1e9, -1e9, -1e9);
		TurretLo = HullLo;
		TurretHi = HullHi;
		for (size_t K = 0; K < Near.Count(); ++K)
		{
			const int P = Near.Parts[K];
			const Part& Pa = Parts[static_cast<size_t>(P)];
			if (Pa.Body < 0 || Pa.Name == "aerial")
			{
				continue;
			}
			const V3 At(Near.Points[K * 3], Near.Points[K * 3 + 1], Near.Points[K * 3 + 2]);
			const bool bOnTurret = Turret >= 0 && Under(P, Turret);
			if (bOnTurret && Owner[static_cast<size_t>(P)] != Turret)
			{
				continue;
			}
			V3& Lo = bOnTurret ? TurretLo : HullLo;
			V3& Hi = bOnTurret ? TurretHi : HullHi;
			Lo = V3(std::min(Lo.X, At.X), std::min(Lo.Y, At.Y), std::min(Lo.Z, At.Z));
			Hi = V3(std::max(Hi.X, At.X), std::max(Hi.Y, At.Y), std::max(Hi.Z, At.Z));
		}
		if (TurretLo.X > TurretHi.X)
		{
			TurretLo = HullLo;
			TurretHi = HullHi;
		}
		if (Bodies.empty())
		{
			OutError = "a model with no bodies";
			return false;
		}
		// Each body's near triangles boxed a run at a time, for the rounds cast at her (Vehicle::Cast): a live battle
		// casts each round as it comes, and most runs are far off its line.
		for (Body& Bo : Bodies)
		{
			const Mesh& Me = Bo.Near;
			const size_t Count = Me.Triangles.size() / 3;
			Bo.Runs.assign(((Count + TriangleRun - 1) / TriangleRun) * 6, 0.0f);
			for (size_t Run = 0; Run * TriangleRun < Count; ++Run)
			{
				float* Box = &Bo.Runs[Run * 6];
				Box[0] = Box[1] = Box[2] = 1e30f;
				Box[3] = Box[4] = Box[5] = -1e30f;
				for (size_t K = Run * TriangleRun * 3; K < std::min(Count, (Run + 1) * TriangleRun) * 3; ++K)
				{
					const float* P = &Me.Points[static_cast<size_t>(Me.Triangles[K]) * 3];
					for (int A = 0; A < 3; ++A)
					{
						Box[A] = std::min(Box[A], P[A]);
						Box[A + 3] = std::max(Box[A + 3], P[A]);
					}
				}
			}
		}
		return true;
	}

	void Model::Play(const Clip& C, double Time, double Share, std::vector<PartState>& S, double Turned) const
	{
		if (Share <= 0.0)
		{
			return;
		}
		double T = Time;
		if (C.bLoop)
		{
			T = std::fmod(T, C.Long);
			if (T < 0.0)
			{
				T += C.Long;
			}
		}
		else
		{
			T = Clamp(T, 0.0, C.Long);
		}
		const Quat Spin = Turned != 0.0 ? Quat::Axis(V3(0.0, 0.0, 1.0), Turned * Rad) : Quat();
		for (const ClipTrack& K : C.Tracks)
		{
			const size_t P = static_cast<size_t>(K.Part);
			if (P >= S.size() || Parts[P].bLink)
			{
				continue;
			}
			PartState& St = S[P];
			if (!K.RotT.empty())
			{
				Quat Q = SampleRot(K, T).Scaled(Share);
				if (Turned != 0.0)
				{
					Q = Spin * Q * Spin.Conj();
				}
				St.Rot = (Q * St.Rot).Unit();
			}
			if (!K.MoveT.empty())
			{
				double M[3] = { 0.0, 0.0, 0.0 };
				Sample(K.MoveT, K.Move, 3, T, M);
				V3 Mv = V3(M[0], M[1], M[2]) * Share;
				if (Turned != 0.0)
				{
					Mv = Spin.Rotate(Mv);
				}
				St.Move += Mv;
			}
			if (!K.TurnT.empty())
			{
				double V = 0.0;
				Sample(K.TurnT, K.Turn, 1, T, &V);
				St.Turn += V * Share;
			}
			if (!K.SlideT.empty())
			{
				double V = 0.0;
				Sample(K.SlideT, K.Slide, 1, T, &V);
				St.Slide += V * Share;
			}
		}
	}

	void Model::Solve(const Xf& RootXf, const std::vector<PartState>& S, std::vector<Xf>& OutParts) const
	{
		OutParts.resize(Parts.size());
		for (size_t I = 0; I < Parts.size(); ++I)
		{
			const Part& P = Parts[I];
			if (P.bLink)
			{
				OutParts[I] = OutParts[static_cast<size_t>(P.Parent)];
				continue;
			}
			const PartState& St = S[I];
			Quat A;
			if ((P.Kind == PartKind::Turn || P.Kind == PartKind::Spin) && St.Turn != 0.0)
			{
				A = Quat::Axis(P.Axis, St.Turn * Rad);
			}
			Xf Local;
			Local.Q = (St.Rot * A).Unit();
			Local.T = P.Pivot + St.Move + P.SlideWay * St.Slide - Local.Q.Rotate(P.Pivot);
			OutParts[I] = P.Parent < 0 ? RootXf * Local : OutParts[static_cast<size_t>(P.Parent)] * Local;
		}
	}

	void Model::Places(const std::vector<Xf>& PartXf, std::vector<Place>& Out) const
	{
		Out.resize(Bodies.size());
		for (size_t B = 0; B < Bodies.size(); ++B)
		{
			const Xf& X = PartXf[static_cast<size_t>(Bodies[B].Part)];
			Out[B].At = Swap(X.Apply(Bodies[B].Pivot));
			Out[B].Q = X.Q;
		}
	}

	void Model::PoseLinks(int Side, double Run, float* Out) const
	{
		const int B = TrackBody[Side < 0 ? 0 : 1];
		const Clip* C = FindClip(Side < 0 ? "tracks.left" : "tracks.right");
		if (B < 0 || !Out)
		{
			return;
		}
		const Body& Bo = Bodies[static_cast<size_t>(B)];
		const Mesh& Me = Bo.Near;
		const std::vector<int>& Of = Links(Side);
		const double Stride = C && C->Stride > 1e-6 ? C->Stride : 0.15;
		double Phase = Run / Stride;
		Phase -= std::floor(Phase);
		const double T = C ? Phase * C->Long : 0.0;
		for (size_t L = 0; L < Of.size() && L < Me.LinkFirst.size(); ++L)
		{
			const Part& P = Parts[static_cast<size_t>(Of[L])];
			Quat Q;
			V3 Mv;
			const int K = LinkTrack[static_cast<size_t>(Of[L])];
			if (C && K >= 0)
			{
				const ClipTrack& Tr = C->Tracks[static_cast<size_t>(K)];
				if (!Tr.RotT.empty())
				{
					Q = SampleRot(Tr, T);
				}
				if (!Tr.MoveT.empty())
				{
					double M[3] = { 0.0, 0.0, 0.0 };
					Sample(Tr.MoveT, Tr.Move, 3, T, M);
					Mv = V3(M[0], M[1], M[2]);
				}
			}
			// x' = pivot + move + Q (x - pivot), every point of the link, kept from the track's pivot: as a matrix.
			const double XX = Q.X * Q.X, YY = Q.Y * Q.Y, ZZ = Q.Z * Q.Z, XY = Q.X * Q.Y, XZ = Q.X * Q.Z, YZ = Q.Y * Q.Z;
			const double WX = Q.W * Q.X, WY = Q.W * Q.Y, WZ = Q.W * Q.Z;
			const float M00 = static_cast<float>(1 - 2 * (YY + ZZ)), M01 = static_cast<float>(2 * (XY - WZ)), M02 = static_cast<float>(2 * (XZ + WY));
			const float M10 = static_cast<float>(2 * (XY + WZ)), M11 = static_cast<float>(1 - 2 * (XX + ZZ)), M12 = static_cast<float>(2 * (YZ - WX));
			const float M20 = static_cast<float>(2 * (XZ - WY)), M21 = static_cast<float>(2 * (YZ + WX)), M22 = static_cast<float>(1 - 2 * (XX + YY));
			const V3 Rel = P.Pivot - Bo.Pivot; // the link's pivot from the track's
			const float PX = static_cast<float>(Rel.X), PY = static_cast<float>(Rel.Y), PZ = static_cast<float>(Rel.Z);
			const float TX = static_cast<float>(Rel.X + Mv.X), TY = static_cast<float>(Rel.Y + Mv.Y), TZ = static_cast<float>(Rel.Z + Mv.Z);
			const size_t First = Me.LinkFirst[L], Count = Me.LinkCount[L];
			const float* In = Me.Points.data() + First * 3;
			float* To = Out + First * 3;
			for (size_t J = 0; J < Count; ++J)
			{
				const float X = In[J * 3] - PX, Y = In[J * 3 + 1] - PY, Z = In[J * 3 + 2] - PZ;
				To[J * 3] = TX + M00 * X + M01 * Y + M02 * Z;
				To[J * 3 + 1] = TY + M10 * X + M11 * Y + M12 * Z;
				To[J * 3 + 2] = TZ + M20 * X + M21 * Y + M22 * Z;
			}
		}
	}

	// ---------------------------------------------------------------------------------------------------------------
	// One vehicle played from the recording.

	namespace
	{
		constexpr double Gravity = 9.81;

		bool EndsWith(const std::string& S, const char* Tail)
		{
			const size_t L = std::strlen(Tail);
			return S.size() >= L && S.compare(S.size() - L, L, Tail) == 0;
		}

		/** A tank gun's muzzle velocity (m/s) with its usual armour-piercing round: the drop she is laid up for. */
		double MuzzleVelocity(const std::string& ModelName)
		{
			if (ModelName.find("Tiger") != std::string::npos)
			{
				return 773.0; // 8.8 cm KwK 36, Pzgr 39
			}
			if (ModelName.find("anzer") != std::string::npos)
			{
				return 750.0; // 7.5 cm KwK 40 (L/48), Pzgr 39
			}
			if (ModelName.find("Sherman") != std::string::npos)
			{
				return 619.0; // 75 mm M3, M61
			}
			return 700.0;
		}

		/** How far up a tank gun is laid to strike at Range with the aim Rise metres above the gun: the round's drop over
		 * the range, and the slope. Degrees (a few tenths at the ranges tanks fought at in the hedgerows). */
		double DirectLay(double Range, double Rise, double Velocity)
		{
			const double R = std::max(Range, 1.0);
			return (0.5 * std::asin(Clamp(Gravity * R / (Velocity * Velocity), 0.0, 1.0)) + std::atan2(Rise, R)) / Rad;
		}

		/**
		 * How far up a howitzer is laid at Range. A battery fires the least charge that carries comfortably past the
		 * target (four fifths of the charge's greatest reach): the steepest fall of shot at the low angle. The angle in
		 * a vacuum, and an eighth more for the air's drag. Muzzle velocities about those of the 105 mm M2A1's charges 1
		 * to 7 and the leFH 18's 1 to 6 and its special charge.
		 */
		double HowitzerLay(const std::string& ModelName, double Range, double Rise)
		{
			static const double Ours[7] = { 198.0, 216.0, 238.0, 267.0, 311.0, 376.0, 472.0 };
			static const double Theirs[7] = { 200.0, 237.0, 265.0, 300.0, 342.0, 395.0, 470.0 };
			const double* Charges = ModelName.find("leFH") != std::string::npos ? Theirs : Ours;
			const double R = std::max(Range, 1.0);
			double V = Charges[6];
			for (int I = 0; I < 7; ++I)
			{
				if (Charges[I] * Charges[I] / Gravity * 0.8 >= R)
				{
					V = Charges[I];
					break;
				}
			}
			return (0.5 * std::asin(Clamp(Gravity * R / (V * V), 0.0, 1.0)) * 1.12 + std::atan2(Rise, R)) / Rad;
		}

		bool IsUnder(const Model& M, int P, int Top)
		{
			for (; P >= 0; P = M.Parts[static_cast<size_t>(P)].Parent)
			{
				if (P == Top)
				{
					return true;
				}
			}
			return false;
		}

		/** Where a ray meets a triangle (Moller and Trumbore's test): how far along Way. */
		bool RayHit(const V3& From, const V3& Way, const V3& A, const V3& B, const V3& C, double& OutT)
		{
			const V3 E1 = B - A, E2 = C - A;
			const V3 P = Way.Cross(E2);
			const double Det = E1.Dot(P);
			if (std::fabs(Det) < 1e-12)
			{
				return false;
			}
			const double Inv = 1.0 / Det;
			const V3 S = From - A;
			const double U = S.Dot(P) * Inv;
			if (U < 0.0 || U > 1.0)
			{
				return false;
			}
			const V3 Q = S.Cross(E1);
			const double V = Way.Dot(Q) * Inv;
			if (V < 0.0 || U + V > 1.0)
			{
				return false;
			}
			OutT = E2.Dot(Q) * Inv;
			return OutT > 0.0;
		}

		/** Whether a ray can meet anything in a box (lo x, y, z, hi x, y, z) nearer than Best: false only when it
		 * misses the box, a tenth of a millimetre wider all round, or meets it only beyond Best. So a run of triangles
		 * it passes by holds no hit RayHit would take (a nearer one, or the first of equals, as they come in order). */
		bool RayBox(const V3& From, const V3& Way, const float* Box, double Best)
		{
			const double O[3] = { From.X, From.Y, From.Z };
			const double D[3] = { Way.X, Way.Y, Way.Z };
			double Near = -1e300, Far = 1e300;
			for (int A = 0; A < 3; ++A)
			{
				const double Lo = static_cast<double>(Box[A]) - 1e-4, Hi = static_cast<double>(Box[A + 3]) + 1e-4;
				if (std::fabs(D[A]) < 1e-12)
				{
					if (O[A] < Lo || O[A] > Hi)
					{
						return false;
					}
					continue;
				}
				double T0 = (Lo - O[A]) / D[A], T1 = (Hi - O[A]) / D[A];
				if (T0 > T1)
				{
					std::swap(T0, T1);
				}
				Near = std::max(Near, T0);
				Far = std::min(Far, T1);
				if (Near > Far)
				{
					return false;
				}
			}
			return Far > 0.0 && Near <= Best;
		}

		/** A death clip over the pose so far: every hatch goes as far open as either opens it (a hatch already open is
		 * not shut to be thrown open again), and the gun droops no further than its stop. */
		void PlayDeath(const Model& M, const Clip& C, double Age, std::vector<PartState>& S)
		{
			std::vector<double> Open;
			Open.reserve(M.Hatches.size());
			for (int H : M.Hatches)
			{
				Open.push_back(S[static_cast<size_t>(H)].Turn);
				S[static_cast<size_t>(H)].Turn = 0.0;
			}
			// a lid's lift up its post, as its hatch: as far up as either puts it, not both added
			std::vector<std::pair<size_t, double>> Lifted;
			for (size_t P = 0; P < M.Parts.size(); ++P)
			{
				if (M.Parts[P].Kind == PartKind::Slide && M.Parts[P].Name.find("_lift") != std::string::npos)
				{
					Lifted.emplace_back(P, S[P].Slide);
					S[P].Slide = 0.0;
				}
			}
			M.Play(C, Age, 1.0, S);
			for (size_t I = 0; I < M.Hatches.size(); ++I)
			{
				double& Turn = S[static_cast<size_t>(M.Hatches[I])].Turn;
				Turn = std::max(Turn, Open[I]);
			}
			for (const auto& L : Lifted)
			{
				S[L.first].Slide = std::max(S[L.first].Slide, L.second);
			}
			if (M.Gun >= 0 && M.Parts[static_cast<size_t>(M.Gun)].bLimits)
			{
				double& Turn = S[static_cast<size_t>(M.Gun)].Turn;
				Turn = std::max(Turn, M.Parts[static_cast<size_t>(M.Gun)].Lo);
			}
		}

		/** The loop cue a clip plays at her engine (the sound of her idling or driving), or empty. */
		std::string EngineLoop(const Model& M, const char* ClipName)
		{
			if (const Clip* C = M.FindClip(ClipName))
			{
				for (const ClipEvent& E : C->Events)
				{
					if (E.Socket == "engine" && !E.Cue.empty())
					{
						return E.Cue;
					}
				}
			}
			return std::string();
		}
	}

	double Vehicle::Latest(const std::vector<double>& Times, double T)
	{
		const auto It = std::upper_bound(Times.begin(), Times.end(), T);
		return It == Times.begin() ? -1e9 : *(It - 1);
	}

	double Vehicle::SinceShot(double T) const { return std::min(1e9, T - Latest(Shots, T)); }

	double Vehicle::TillShot(double T) const
	{
		const auto It = std::upper_bound(Shots.begin(), Shots.end(), T);
		return It == Shots.end() ? -1.0 : *It - T;
	}

	void Vehicle::PlaceAt(double T, double& OutX, double& OutY, double& OutF, size_t* Near) const
	{
		const std::vector<double>& A = Track.At;
		const size_t N = A.size() / 4;
		OutX = OutY = OutF = 0.0;
		if (N == 0)
		{
			return;
		}
		// A wreck stays where she was struck. (The recording puts her, the instant she dies, where the killing round
		// was aimed ahead of her: 14 and 19 metres on in the Normandy dry run. She keeps the place she was seen at.)
		if (Track.Died >= 0.0 && T > Track.Died - 1e-3)
		{
			T = Track.Died - 1e-3;
		}
		if (T <= A[0] || N == 1)
		{
			OutX = A[1];
			OutY = A[2];
			OutF = A[3];
			return;
		}
		if (T >= A[(N - 1) * 4])
		{
			OutX = A[(N - 1) * 4 + 1];
			OutY = A[(N - 1) * 4 + 2];
			OutF = A[(N - 1) * 4 + 3];
			return;
		}
		// (the two kept points she is between: those of the time asked before, or the next two, when she still is)
		size_t Lo = Near ? *Near : 0, Hi = Lo + 1;
		if (Near && Hi + 1 < N && A[Hi * 4] <= T)
		{
			++Lo;
			++Hi;
		}
		if (!Near || Hi >= N || A[Lo * 4] > T || A[Hi * 4] <= T)
		{
			Lo = 0;
			Hi = N - 1;
		}
		while (Hi - Lo > 1)
		{
			const size_t Mid = (Lo + Hi) / 2;
			if (A[Mid * 4] <= T)
			{
				Lo = Mid;
			}
			else
			{
				Hi = Mid;
			}
		}
		if (Near)
		{
			*Near = Lo;
		}
		const double Span = A[Hi * 4] - A[Lo * 4];
		const double DX = A[Hi * 4 + 1] - A[Lo * 4 + 1], DY = A[Hi * 4 + 2] - A[Lo * 4 + 2];
		// A step faster than anything on the field drives (25 m/s) is the recording putting her somewhere, not her
		// driving there: she holds her place until then.
		if (Span <= 1e-9 || std::hypot(DX, DY) > 25.0 * Span)
		{
			OutX = A[Lo * 4 + 1];
			OutY = A[Lo * 4 + 2];
			OutF = A[Lo * 4 + 3];
			return;
		}
		const double U = (T - A[Lo * 4]) / Span;
		OutX = A[Lo * 4 + 1] + DX * U;
		OutY = A[Lo * 4 + 2] + DY * U;
		OutF = Wrap(A[Lo * 4 + 3] + Wrap(A[Hi * 4 + 3] - A[Lo * 4 + 3]) * U);
	}

	Vehicle::Tick Vehicle::TickAt(double T) const
	{
		if (Ticks.empty())
		{
			return Tick();
		}
		const double Last = static_cast<double>(Ticks.size() - 1);
		const double P = Clamp(T / Step, 0.0, Last);
		const size_t I = std::min(static_cast<size_t>(P), Ticks.size() - 1);
		const size_t J = std::min(I + 1, Ticks.size() - 1);
		const double U = P - static_cast<double>(I);
		const Tick& A = Ticks[I];
		const Tick& B = Ticks[J];
		auto Straight = [U](float From, float To) { return static_cast<float>(From + (To - From) * U); };
		auto Round360 = [U](float From, float To)
		{
			return static_cast<float>(WrapDeg(From + WrapDeg(static_cast<double>(To) - From) * U));
		};
		Tick Out;
		Out.X = Straight(A.X, B.X);
		Out.Y = Straight(A.Y, B.Y);
		Out.F = static_cast<float>(Wrap(A.F + Wrap(static_cast<double>(B.F) - A.F) * U));
		Out.V = Straight(A.V, B.V);
		Out.W = Straight(A.W, B.W);
		Out.RunL = Straight(A.RunL, B.RunL);
		Out.RunR = Straight(A.RunR, B.RunR);
		Out.Turret = Round360(A.Turret, B.Turret);
		Out.Gun = Straight(A.Gun, B.Gun);
		Out.Traverse = Straight(A.Traverse, B.Traverse);
		Out.Steer = Straight(A.Steer, B.Steer);
		Out.Drive = Straight(A.Drive, B.Drive);
		return Out;
	}

	Xf Vehicle::Seat(double X, double Y, double F, double* OutPitch, double* OutRoll) const
	{
		const Model& M = *Shape;
		const double Sn = std::sin(F), Cs = std::cos(F);
		// The ground under the four corners of her footprint, and the plane that fits them best: her height, and how
		// she pitches and rolls on it.
		double A[3][3] = { { 0.0, 0.0, 0.0 }, { 0.0, 0.0, 0.0 }, { 0.0, 0.0, 0.0 } };
		double B[3] = { 0.0, 0.0, 0.0 };
		for (int I = 0; I < 4; ++I)
		{
			const double U = M.Foot[I].X, V = M.Foot[I].Y;
			double Z = 0.0;
			V3 Up(0.0, 0.0, 1.0);
			if (Ground)
			{
				Ground(X + U * Sn + V * Cs, Y + U * Cs - V * Sn, Z, Up);
			}
			const double Row[3] = { 1.0, U, V };
			for (int R = 0; R < 3; ++R)
			{
				for (int C = 0; C < 3; ++C)
				{
					A[R][C] += Row[R] * Row[C];
				}
				B[R] += Row[R] * Z;
			}
		}
		auto Det = [](const double Mx[3][3])
		{
			return Mx[0][0] * (Mx[1][1] * Mx[2][2] - Mx[1][2] * Mx[2][1]) - Mx[0][1] * (Mx[1][0] * Mx[2][2] - Mx[1][2] * Mx[2][0])
				+ Mx[0][2] * (Mx[1][0] * Mx[2][1] - Mx[1][1] * Mx[2][0]);
		};
		double Fit[3] = { B[0] / 4.0, 0.0, 0.0 };
		const double D = Det(A);
		if (std::fabs(D) > 1e-9)
		{
			for (int K = 0; K < 3; ++K)
			{
				double Mx[3][3];
				for (int R = 0; R < 3; ++R)
				{
					for (int C = 0; C < 3; ++C)
					{
						Mx[R][C] = C == K ? B[R] : A[R][C];
					}
				}
				Fit[K] = Det(Mx) / D;
			}
		}
		const double NoseUp = std::atan(Fit[1]), RightUp = std::atan(Fit[2]);
		if (OutPitch)
		{
			*OutPitch = NoseUp / Rad;
		}
		if (OutRoll)
		{
			*OutRoll = RightUp / Rad;
		}
		Xf Out;
		Out.Q = (Quat::Axis(V3(0.0, 0.0, 1.0), F) * Quat::Axis(V3(0.0, 1.0, 0.0), -NoseUp) * Quat::Axis(V3(1.0, 0.0, 0.0), RightUp)).Unit();
		Out.T = V3(Y, X, Fit[0]);
		return Out;
	}

	namespace
	{
		/** The passes keep their running state every this many steps (a battle second), and a pass looks at most this
		 * many steps past the one it works out (a lorry's way of going, read up to a second either side; her speed from
		 * the steps either side, smoothed over three more), and one more: how far Grow keeps clear of a change. */
		constexpr size_t ResumeEvery = 20;
		constexpr size_t LookAhead = 26;
		// Worked out again, she eases from the line the screen showed her on to the new one over a second (20 steps):
		// slower than she would be read as going (a tenth of a metre or three degrees in it).
		constexpr size_t EaseSteps = 20;

		/** The rolling's bell added up as before 26 December, every step and every pair of steps for itself: only the cloud
		 * test builds it, to hold the quick sum against (Tools/land_roll). */
#ifdef LAND_KIT_BELL_BY_PAIRS
		constexpr bool BellByPairs = true;
#else
		constexpr bool BellByPairs = false;
#endif

		/** Where the recording has a tank at a step, and the sine and cosine of her facing there. */
		struct PlainStep
		{
			double X = 0.0, Y = 0.0, Sin = 0.0, Cos = 1.0;
		};

		/** The passes' working lists, kept from one vehicle to the next (working one out again allocates nothing). */
		struct PassLists
		{
			std::vector<uint8_t> bAimed, bAstern, Going;
			std::vector<double> AimX, AimY, Way, RawV, RawW, V, W;
			// (tanks rolling smoothly: the recording's places a step, the steps she was put at, counted, and for how many
			// steps before each she had its place and its facing already)
			std::vector<PlainStep> Plain;
			std::vector<double> PlainF, Bell;
			std::vector<uint32_t> PutUpTo, SamePlace, SameFacing;
		};
		PassLists& Lists()
		{
			thread_local PassLists Kept;
			return Kept;
		}
	}

	void Vehicle::Build(const Model& InModel, const TrackWords& InWords, const std::vector<Round>& Rounds, double InEnd,
		const GroundFn& InGround, bool bInBrewUp, int InIndex, const std::string& InSide, const std::string& InNation)
	{
		Shape = &InModel;
		Track = InWords;
		Ground = InGround;
		End = std::max(InEnd, 1.0);
		Index = InIndex;
		Side = InSide;
		Nation = InNation;
		bPinned = false;
		LastT = -1.0;
		NextEvent = 0;
		Strikes.clear();
		StrikesSeen = 0;
		FirstMove = static_cast<size_t>(-1);
		TurnFrom = 0;
		Work(0, Rounds, bInBrewUp, -1e300);

		// The pose at the battle's opening (no events yet: the first Update gives them).
		Xf First;
		Pose(0.0, PartXf, &First, &Pitch, &Roll);
		Finish(First);
	}

	void Vehicle::Grow(const TrackWords& InWords, const std::vector<Round>& Rounds, double InEnd, bool bInBrewUp)
	{
		if (!Shape || bPinned || Ticks.empty())
		{
			return;
		}
		// The first time the new words can change her passes: where her places part (from the last kept point both
		// have: a new point, or her provisional one dropped or moved, changes her way from there), her first new change
		// (an aim, going astern), her death.
		double Changed = 1e300;
		{
			const std::vector<double>& A = Track.At;
			const std::vector<double>& B = InWords.At;
			const size_t Both = std::min(A.size(), B.size()) / 4;
			size_t K = 0;
			while (K < Both && A[K * 4] == B[K * 4] && A[K * 4 + 1] == B[K * 4 + 1] && A[K * 4 + 2] == B[K * 4 + 2] && A[K * 4 + 3] == B[K * 4 + 3])
			{
				++K;
			}
			if (K * 4 < A.size() || K * 4 < B.size())
			{
				Changed = K > 0 ? A[(K - 1) * 4] : 0.0;
			}
		}
		{
			const std::vector<Change>& A = Track.Changes;
			const std::vector<Change>& B = InWords.Changes;
			auto Same = [](const Change& P, const Change& Q)
			{
				return P.T == Q.T && P.Pose == Q.Pose && P.Cover == Q.Cover && P.bAim == Q.bAim && P.AimX == Q.AimX && P.AimY == Q.AimY
					&& P.bHidden == Q.bHidden && P.bButtoned == Q.bButtoned;
			};
			size_t K = 0;
			while (K < A.size() && K < B.size() && Same(A[K], B[K]))
			{
				++K;
			}
			if (K < A.size())
			{
				Changed = std::min(Changed, A[K].T);
			}
			if (K < B.size())
			{
				Changed = std::min(Changed, B[K].T);
			}
		}
		if (InWords.Died != Track.Died)
		{
			Changed = std::min(Changed, std::min(Track.Died < 0.0 ? 1e300 : Track.Died, InWords.Died < 0.0 ? 1e300 : InWords.Died) - 0.01);
		}
		Track = InWords;
		End = std::max(InEnd, 1.0);
		// Taken up at the last battle second at least LookAhead steps before that, and before the steps that looked past
		// the end she was worked out to (what comes after them is known now).
		size_t Keep = Ticks.size() > LookAhead ? Ticks.size() - LookAhead : 0;
		if (Changed < 1e299)
		{
			const double At = std::floor(std::max(Changed, 0.0) / Step);
			Keep = std::min(Keep, At > static_cast<double>(LookAhead) ? static_cast<size_t>(At) - LookAhead : 0);
		}
		Work(Keep / ResumeEvery * ResumeEvery, Rounds, bInBrewUp, LastT >= 0.0 ? LastT : -1e300);
		if (LastT >= 0.0)
		{
			Show(LastT);
		}
		else
		{
			Xf First;
			Pose(0.0, PartXf, &First, &Pitch, &Roll);
			Finish(First);
		}
	}

	void Vehicle::Work(size_t From, const std::vector<Round>& Rounds, bool bInBrewUp, double Given)
	{
		const Model& M = *Shape;
		Died = Track.Died;
		bBrewUp = bInBrewUp && Died >= 0.0 && M.Turret >= 0 && M.FindClip("brew_up") != nullptr;
		const bool bTank = Track.Role == "tank", bGun = Track.Role == "gun", bLorry = Track.Role == "lorry";
		bTowed = false;
		// Her own offset into the looping clips, so a platoon idling side by side does not shake as one.
		Phase = 7.0 * Unit01(Mix(static_cast<uint64_t>(Track.Block), static_cast<uint64_t>(Track.K), 0x51));
		auto Alive = [this](double T) { return Died < 0.0 || T < Died; };
		auto GroundZ = [this](double PX, double PY)
		{
			double Z = 0.0;
			V3 Up(0.0, 0.0, 1.0);
			if (Ground)
			{
				Ground(PX, PY, Z, Up);
			}
			return Z;
		};
		PassLists& Li = Lists();

		// Her place every step. (Worked out again from From: the steps before it, and every pass's state as it enters
		// it, are as the last time.)
		const size_t N = static_cast<size_t>(std::ceil(End / Step)) + 2;
		auto TimeOf = [this](size_t I) { return static_cast<double>(I) * Step; };
		// (the first step the screen has not shown: from Given on)
		const size_t Seen = Given > -1e299 ? static_cast<size_t>(std::max(0.0, std::floor(Given / Step) + 1.0)) : 0;
		if (From > 0)
		{
			From = std::min(From, std::min(PathX.size(), N) - 1) / ResumeEvery * ResumeEvery;
		}
		const size_t Had = PathX.size();
		PathX.resize(N);
		PathY.resize(N);
		PathF.resize(N);
		Resumes.resize(N / ResumeEvery + 1);
		std::vector<double>& X = PathX;
		std::vector<double>& Y = PathY;
		std::vector<double>& F = PathF;
		// The steps the screen has shown keep the place they were shown at (a tank her facing too: a lorry's and a gun's
		// are worked from the recording's below), and from there she eases onto the new line: a kept point that comes
		// late, or a provisional one, may move her line under the screen by a tenth of a metre or a few degrees.
		const size_t Hold = Given > -1e299 ? std::max(From, std::min(Seen, Had)) : From;
		// Tanks rolling smoothly (R2, SmoothTanks; Brian, 23 November 15:24Z: "have the tanks move more smooth and not rigid
		// and zig zagging"): the drill's tank makes for a place it picks again twice a second, so the recording's line
		// zigzags a few metres either way of her road and turns sharp at its corners, and her hull swings at one steady
		// rate, starting and stopping dead. Her place and her facing each step are the recording's blended over
		// SmoothTanks battle seconds either way by a bell: her line rounds its corners and loses its zigzag (0.06 m off
		// the rules' line on average at 0.4 s, under 0.8 m for 99 steps in 100), and her hull eases into and out of a
		// turn. Only her facing's own blend, never her line's way, turns her, so a live battle's provisional points move
		// her no more than they do unblended. Never blended across a place she was put at (a step over 2 m), and less and
		// less toward her end, so she dies on the very spot, facing as she did.
		const double Sigma = bTank ? SmoothTanks : 0.0;
		const size_t Reach = Sigma > 0.0 ? std::min<size_t>(LookAhead - 3, static_cast<size_t>(std::ceil(2.5 * Sigma / Step))) : 0;
		const size_t PlainFrom = From >= Reach + 2 ? From - Reach - 2 : 0;
		std::vector<PlainStep>& Plain = Li.Plain;
		std::vector<double>& PlainF = Li.PlainF;
		std::vector<double>& Bell = Li.Bell;
		std::vector<uint32_t>& PutUpTo = Li.PutUpTo;
		std::vector<uint32_t>& SamePlace = Li.SamePlace;
		std::vector<uint32_t>& SameFacing = Li.SameFacing;
		const size_t PlainCount = Reach > 0 ? N + Reach + 2 - PlainFrom : 0;
		size_t NearPoint = 0; // (the kept point before the step asked last: the steps are asked in order)
		if (Reach > 0)
		{
			Plain.resize(PlainCount);
			PlainF.resize(PlainCount);
			PutUpTo.resize(PlainCount + 1);
			SamePlace.resize(PlainCount);
			SameFacing.resize(PlainCount);
			Bell.resize(Reach + 1);
			for (size_t K = 0; K <= Reach; ++K)
			{
				const double U = static_cast<double>(K) * Step / Sigma;
				Bell[K] = std::exp(-0.5 * U * U);
			}
			PutUpTo[0] = 0;
			for (size_t R = 0; R < PlainCount; ++R)
			{
				PlainStep& P = Plain[R];
				PlaceAt(TimeOf(PlainFrom + R), P.X, P.Y, PlainF[R], &NearPoint);
				const PlainStep& Was = Plain[R > 0 ? R - 1 : 0];
				const bool bPut = R > 0 && std::hypot(P.X - Was.X, P.Y - Was.Y) > 2.0;
				PutUpTo[R + 1] = PutUpTo[R] + (bPut ? 1u : 0u);
				// (how many steps on end before this one had the very same facing, and the very same facing and place)
				SameFacing[R] = R > 0 && PlainF[R] == PlainF[R - 1] ? SameFacing[R - 1] + 1u : 0u;
				SamePlace[R] = SameFacing[R] > 0 && P.X == Was.X && P.Y == Was.Y ? SamePlace[R - 1] + 1u : 0u;
				P.Sin = SameFacing[R] > 0 ? Was.Sin : std::sin(PlainF[R]);
				P.Cos = SameFacing[R] > 0 ? Was.Cos : std::cos(PlainF[R]);
			}
		}
		// A step's blend, worked out only for the steps asked for (those round the ends are read, never blended). (26
		// December: a sine and a cosine for every pair of steps within a bell, for every step, most of them of tanks that
		// stood or held their heading, were half of what a piece of a live battle's news cost the vehicles; now a sine and
		// a cosine a step, and none of it where nothing changes.) A tank that stands still right through this step's bell
		// and the one before's keeps that step's blend, and one that holds her facing right through it has no turn.
		// Against the old sum (BellByPairs): Normandy and Prokhorovka come out the same to the bit; in a crowded city and a
		// desert some 900 of 317 million numbers differ in their last digit, by 0.0000000000002 at the most, none of them
		// an event's. So a check here holds a largest difference, never an equal sum.
		size_t BlendedAt = static_cast<size_t>(-1);
		double BlendX = 0.0, BlendY = 0.0, BlendF = 0.0; // (her facing's blend, as a turn from her own facing that step)
		auto Blend = [&](size_t R)
		{
			const size_t A = R >= Reach ? R - Reach : 0, B = std::min(PlainCount - 1, R + Reach);
			const bool bWhole = B - A == 2 * Reach;
			const bool bAsBefore = R == BlendedAt || (R == BlendedAt + 1 && bWhole && A > 0 && SamePlace[B] > 2 * Reach);
			BlendedAt = R;
			if (bAsBefore && !BellByPairs)
			{
				return;
			}
			double SX = 0.0, SY = 0.0, SS = 0.0, SC = 0.0, SW = 0.0;
			for (size_t Q = A; Q <= B; ++Q)
			{
				const double Wt = Bell[Q > R ? Q - R : R - Q];
				const PlainStep& P = Plain[Q];
				SX += P.X * Wt;
				SY += P.Y * Wt;
				SS += (BellByPairs ? std::sin(Wrap(PlainF[Q] - PlainF[R])) : P.Sin) * Wt;
				SC += (BellByPairs ? std::cos(Wrap(PlainF[Q] - PlainF[R])) : P.Cos) * Wt;
				SW += Wt;
			}
			BlendX = SX / SW;
			BlendY = SY / SW;
			BlendF = BellByPairs ? std::atan2(SS, SC) : SameFacing[B] >= B - A ? 0.0 : Wrap(std::atan2(SS, SC) - PlainF[R]);
		};
		auto Placed = [&](size_t I, double& OutX, double& OutY, double& OutF)
		{
			if (Reach == 0 || I < PlainFrom || I - PlainFrom + 1 >= PlainCount)
			{
				PlaceAt(TimeOf(I), OutX, OutY, OutF, &NearPoint);
				return;
			}
			const size_t R = I - PlainFrom;
			OutX = Plain[R].X;
			OutY = Plain[R].Y;
			OutF = PlainF[R];
			const double T = TimeOf(I);
			const size_t A = R >= Reach ? R - Reach : 0, B = std::min(PlainCount - 1, R + Reach);
			if ((Died >= 0.0 && T >= Died) || R == 0 || PutUpTo[B + 1] != PutUpTo[A + 1])
			{
				return;
			}
			const double Tail = Died >= 0.0 ? Clamp((Died - T) / (static_cast<double>(Reach) * Step), 0.0, 1.0) : 1.0;
			Blend(R);
			OutX += (BlendX - OutX) * Tail;
			OutY += (BlendY - OutY) * Tail;
			OutF = Wrap(OutF + BlendF * Tail);
		};
		double EaseX = 0.0, EaseY = 0.0, EaseF = 0.0;
		for (size_t I = From; I < N; ++I)
		{
			if (I >= Hold)
			{
				Placed(I, X[I], Y[I], F[I]);
				continue;
			}
			if (bTank && I + 1 != Hold)
			{
				continue; // (kept as the screen showed it: her new place there is asked only where the easing starts)
			}
			double NX = 0.0, NY = 0.0, NF = 0.0;
			Placed(I, NX, NY, NF);
			F[I] = bTank ? F[I] : NF;
			if (I + 1 == Hold)
			{
				EaseX = X[I] - NX;
				EaseY = Y[I] - NY;
				EaseF = bTank ? Wrap(F[I] - NF) : 0.0;
			}
		}
		if (Given > -1e299 && Hold == From && Hold > 0)
		{
			// (still easing from the last time, or none of the steps worked out again shown yet)
			double NX = 0.0, NY = 0.0, NF = 0.0;
			Placed(Hold - 1, NX, NY, NF);
			EaseX = X[Hold - 1] - NX;
			EaseY = Y[Hold - 1] - NY;
			EaseF = bTank ? Wrap(F[Hold - 1] - NF) : 0.0;
		}
		for (size_t I = Hold; I < std::min(N, Hold + EaseSteps) && (EaseX != 0.0 || EaseY != 0.0 || EaseF != 0.0); ++I)
		{
			const double U = 1.0 - static_cast<double>(I - Hold + 1) / static_cast<double>(EaseSteps);
			X[I] += EaseX * U;
			Y[I] += EaseY * U;
			F[I] = Wrap(F[I] + EaseF * U);
		}
		// (a lorry's way of going about a step: read over at least a metre of road, up to a second either side; the
		// recording keeps places to a tenth of a metre, which on a short step would swing her nose by several degrees)
		auto WayAt = [&X, &Y, N](size_t I, double& DX, double& DY)
		{
			bool bWay = false;
			for (size_t Look = 5; Look <= 20 && !bWay; Look += 5)
			{
				const size_t A = I >= Look ? I - Look : 0, B = std::min(N - 1, I + Look);
				DX = X[B] - X[A];
				DY = Y[B] - Y[A];
				bWay = std::hypot(DX, DY) >= 1.0;
			}
			return bWay;
		};
		if (bLorry && From > 0 && FirstMove == static_cast<size_t>(-1) && Given < -1e299)
		{
			// (a lorry faces her first way of going from the battle's start, as she stood: one that first moves now, in a
			// battle not shown yet, is worked out again from the start)
			bool bMoves = false;
			for (size_t I = From; I < N && !bMoves; ++I)
			{
				double DX = 0.0, DY = 0.0;
				bMoves = WayAt(I, DX, DY);
			}
			if (bMoves)
			{
				for (size_t I = 0; I < From; ++I)
				{
					PlaceAt(TimeOf(I), X[I], Y[I], F[I]);
				}
				From = 0;
			}
		}

		// What she is told: the last aim she was given, held while she has none.
		std::vector<uint8_t>& bAimed = Li.bAimed;
		std::vector<uint8_t>& bAstern = Li.bAstern;
		std::vector<double>& AimX = Li.AimX;
		std::vector<double>& AimY = Li.AimY;
		bAimed.resize(N);
		bAstern.resize(N);
		AimX.resize(N);
		AimY.resize(N);
		{
			size_t C = 0;
			bool bHas = false, bBack = false;
			double AX = 0.0, AY = 0.0;
			for (size_t I = From; I < N; ++I)
			{
				while (C < Track.Changes.size() && Track.Changes[C].T <= TimeOf(I) + 1e-9)
				{
					if (Track.Changes[C].bAim)
					{
						bHas = true;
						AX = Track.Changes[C].AimX;
						AY = Track.Changes[C].AimY;
					}
					bBack = Track.Changes[C].Pose == "reverse";
					++C;
				}
				bAstern[I] = bBack ? 1 : 0;
				bAimed[I] = bHas ? 1 : 0;
				AimX[I] = AX;
				AimY[I] = AY;
			}
		}

		if (bLorry)
		{
			// A lorry turns only as she rolls (the recording swings a parked one round on the spot, as it may a tank):
			// her heading is her way of going, held while she stands, no quicker than about 70 degrees a second.
			std::vector<double>& Going = Li.Way;
			Going.resize(N);
			double Last = From > 0 ? Resumes[From / ResumeEvery].Last : F[0];
			const double Stood = Last;
			size_t First = From > 0 && FirstMove < From ? FirstMove : N;
			for (size_t I = From; I < N; ++I)
			{
				if (I % ResumeEvery == 0)
				{
					Resumes[I / ResumeEvery].Last = Last;
				}
				double DX = 0.0, DY = 0.0;
				if (WayAt(I, DX, DY))
				{
					double Way = std::atan2(DX, DY);
					if (bAstern[I])
					{
						Way = Wrap(Way + Pi); // backing: her nose stays the other way
					}
					Last = Way;
					First = std::min(First, I);
				}
				Going[I] = Last;
			}
			if (FirstMove == static_cast<size_t>(-1) && First < N && Given > -1e299)
			{
				// (her first move has come after her standing was shown: she keeps it, and turns to her way at her own
				// pace so as to face it as she sets off rolling, or from the step after the last one shown if that is
				// later; turned too soon, she would stand again a moment, and brake, before she rolls)
				size_t Off = First;
				while (Off + 1 < N && std::hypot(X[Off + 1] - X[Off], Y[Off + 1] - Y[Off]) <= 0.35 * Step)
				{
					++Off;
				}
				const double Turn = std::fabs(Wrap(Going[First] - (First > From ? Going[First - 1] : Stood)));
				const size_t Turning = static_cast<size_t>(std::ceil(Turn / (1.2 * Step)));
				TurnFrom = std::max(std::max(From, Seen), std::min(First, Off > Turning ? Off - Turning : 0));
			}
			for (size_t I = std::max(From, TurnFrom); I < First && First < N; ++I)
			{
				Going[I] = Going[First];
			}
			if (From == 0)
			{
				F[0] = Going[0];
			}
			for (size_t I = std::max<size_t>(From, 1); I < N; ++I)
			{
				F[I] = Wrap(F[I - 1] + Clamp(Wrap(Going[I] - F[I - 1]), -1.2 * Step, 1.2 * Step));
			}
			FirstMove = First < N ? First : static_cast<size_t>(-1);
		}

		const Part* TraversePart = M.Traverse >= 0 ? &M.Parts[static_cast<size_t>(M.Traverse)] : nullptr;
		const double TraverseLimit = TraversePart && TraversePart->bLimits ? std::min(std::fabs(TraversePart->Lo), std::fabs(TraversePart->Hi)) : 0.0;
		if (bGun)
		{
			// A gun's carriage stays as it was dug in, its barrel laid round on the traverse; only when the aim goes past
			// the traverse do the crew lift the trail and swing her round (about 8 degrees a second). The recording's
			// small changes of a deployed gun's facing are left to the traverse.
			double Carriage = From > 0 ? Resumes[From / ResumeEvery].Carriage : F[0];
			bool bShifting = From > 0 && Resumes[From / ResumeEvery].bShifting;
			const double ShiftRate = 8.0 * Rad * Step;
			for (size_t I = From; I < N; ++I)
			{
				if (I % ResumeEvery == 0)
				{
					Resumes[I / ResumeEvery].Carriage = Carriage;
					Resumes[I / ResumeEvery].bShifting = bShifting;
				}
				const bool bRolling = I > 0 && std::hypot(X[I] - X[I - 1], Y[I] - Y[I - 1]) > 0.02;
				if (bRolling)
				{
					Carriage = F[I];
					bShifting = false;
				}
				else if (Alive(TimeOf(I)))
				{
					const double Want = bAimed[I] ? std::atan2(AimX[I] - X[I], AimY[I] - Y[I]) : F[I];
					if (std::fabs(Wrap(Want - Carriage)) / Rad > std::max(TraverseLimit - 1.0, 1.0))
					{
						bShifting = true;
					}
					if (bShifting)
					{
						Carriage = Wrap(Carriage + Clamp(Wrap(Want - Carriage), -ShiftRate, ShiftRate));
						bShifting = std::fabs(Wrap(Want - Carriage)) > 2.0 * Rad;
					}
				}
				F[I] = Carriage;
			}
		}

		// Speed along her heading and rate of turn, smoothed over a third of a second.
		std::vector<double>& RawV = Li.RawV;
		std::vector<double>& RawW = Li.RawW;
		std::vector<double>& V = Li.V;
		std::vector<double>& W = Li.W;
		RawV.resize(N);
		RawW.resize(N);
		V.resize(N);
		W.resize(N);
		double FacingWas = 0.0, FacingSin = 0.0, FacingCos = 1.0; // (a step that faces as the one before keeps its sine and cosine)
		for (size_t I = From >= 3 ? From - 3 : 0; I < N; ++I)
		{
			const size_t A = I > 0 ? I - 1 : 0, B = std::min(N - 1, I + 1);
			RawV[I] = 0.0;
			RawW[I] = 0.0;
			if (B == A)
			{
				continue;
			}
			const double Dt = static_cast<double>(B - A) * Step;
			if (F[I] != FacingWas)
			{
				FacingWas = F[I];
				FacingSin = std::sin(F[I]);
				FacingCos = std::cos(F[I]);
			}
			RawV[I] = ((X[B] - X[A]) * FacingSin + (Y[B] - Y[A]) * FacingCos) / Dt;
			RawW[I] = Wrap(F[B] - F[A]) / Dt;
		}
		auto Soften = [N, From](const std::vector<double>& In, std::vector<double>& Out)
		{
			for (size_t I = From; I < N; ++I)
			{
				double Sum = 0.0;
				double Count = 0.0;
				for (size_t J = I >= 3 ? I - 3 : 0; J <= std::min(N - 1, I + 3); ++J)
				{
					Sum += In[J];
					Count += 1.0;
				}
				Out[I] = Sum / Count;
			}
		};
		Soften(RawV, V);
		Soften(RawW, W);
		for (size_t I = From; I < N; ++I)
		{
			if (!Alive(TimeOf(I)))
			{
				V[I] = 0.0;
				W[I] = 0.0;
			}
		}

		// When she moves off and stops (a tenth of a second of going to move off, three tenths of standing to stop, so a
		// halt of a moment in the recording does not jerk her). Each is dated back to when she began to go or to stand.
		// A turn on the spot alone must hold TurnHolds to move her off: in a live battle the reader dates a provisional
		// point at its piece's own time, so a hull wandering inside the keeper's own slack (KEEP_F, 0.05 rad) over the
		// 0.2 to 0.4 s before the next kept point reads as 0.2 rad/s, over the turning threshold below, and a vehicle
		// standing still gave an engine note, a brake and a puff of dust she never gave in the battle read whole (the
		// pre-check's find of 23 November, an M4 at 247.65 s). A real turn on the spot of under half a second is a
		// twitch nobody sees; one that lasts is still dated back to where it began.
		// (Worked out again: her moving off and stopping by Given are as the screen showed them, and so is she through
		// those steps, while the new words still count how long she has been going or standing; one that the new words
		// date by Given, too late to be shown then, comes at the first step after it.)
		std::vector<uint8_t>& Going = Li.Going;
		Going.resize(N);
		{
			const double Soonest = TimeOf(Seen);
			auto ShownOf = [Given](const std::vector<double>& L) { return static_cast<size_t>(std::upper_bound(L.begin(), L.end(), Given) - L.begin()); };
			bool bOn = false;
			double OnFor = 0.0, OffFor = 0.0, RollFor = 0.0;
			constexpr double TurnHolds = 0.45;
			size_t KeepOffs = ShownOf(MoveOffs), KeepStops = ShownOf(Stops);
			if (From > 0)
			{
				const Resume& R = Resumes[From / ResumeEvery];
				bOn = R.bOn;
				OnFor = R.OnFor;
				OffFor = R.OffFor;
				RollFor = R.RollFor;
				KeepOffs = std::max(KeepOffs, R.MoveOffs);
				KeepStops = std::max(KeepStops, R.Stops);
			}
			MoveOffs.resize(std::min(MoveOffs.size(), KeepOffs));
			Stops.resize(std::min(Stops.size(), KeepStops));
			// (a move-off took hold the step after its date, a stop five steps after)
			auto Took = [this](double When, size_t Lag) { return static_cast<size_t>(std::max(0.0, std::round(When / Step))) + Lag; };
			size_t OffsTaken = 0, StopsTaken = 0;
			for (size_t I = From; I < N; ++I)
			{
				if (I % ResumeEvery == 0)
				{
					Resume& R = Resumes[I / ResumeEvery];
					R.bOn = bOn;
					R.OnFor = OnFor;
					R.OffFor = OffFor;
					R.RollFor = RollFor;
					R.MoveOffs = MoveOffs.size();
					R.Stops = Stops.size();
				}
				const double T = TimeOf(I);
				Going[I] = 0;
				if (!Alive(T))
				{
					continue; // (knocked out for good: nothing moves her again)
				}
				const bool bTurning = !bGun && std::fabs(W[I]) > 0.12;
				const bool bRolling = std::fabs(V[I]) > 0.35;
				const bool bGo = bRolling || bTurning;
				const bool bStill = std::fabs(V[I]) < 0.15 && (bGun || std::fabs(W[I]) < 0.06);
				if (I <= Seen || I == From)
				{
					// (as shown; from the first step not shown, as her moving off and stopping so far leave her)
					bool bNow = MoveOffs.size() > Stops.size();
					if (I < Seen)
					{
						while (OffsTaken < MoveOffs.size() && Took(MoveOffs[OffsTaken], 1) <= I)
						{
							++OffsTaken;
						}
						while (StopsTaken < Stops.size() && Took(Stops[StopsTaken], 5) <= I)
						{
							++StopsTaken;
						}
						bNow = OffsTaken > StopsTaken;
					}
					if (bNow != bOn)
					{
						bOn = bNow;
						OnFor = bOn ? OnFor : 0.0;
						RollFor = bOn ? RollFor : 0.0;
						OffFor = bOn ? 0.0 : OffFor;
					}
				}
				// (RollFor: how long of this run of going she has rolled, not only turned; a run that breaks clears it)
				if (I < Seen)
				{
					OnFor = !bOn && bGo ? OnFor + Step : 0.0;
					RollFor = !bOn && bGo ? (bRolling ? RollFor + Step : RollFor) : 0.0;
					OffFor = bOn && bStill ? OffFor + Step : 0.0;
				}
				else if (!bOn)
				{
					OnFor = bGo ? OnFor + Step : 0.0;
					RollFor = bGo ? (bRolling ? RollFor + Step : RollFor) : 0.0;
					if (OnFor > 0.1 - 1e-9 && (RollFor > 0.0 || OnFor > TurnHolds - 1e-9))
					{
						bOn = true;
						OffFor = 0.0;
						MoveOffs.push_back(std::max(Soonest, T - OnFor + Step));
					}
				}
				else
				{
					OffFor = bStill ? OffFor + Step : 0.0;
					if (OffFor > 0.3 - 1e-9)
					{
						bOn = false;
						OnFor = 0.0;
						RollFor = 0.0;
						Stops.push_back(std::max(Soonest, T - OffFor + Step));
					}
				}
				Going[I] = bOn ? 1 : 0;
			}
		}

		// The front wheels' lock for her turn (a lorry): the wheelbase over the radius of the turn.
		double Wheelbase = 3.5;
		if (!M.Steer.empty())
		{
			double Front = 0.0;
			for (int P : M.Steer)
			{
				Front += M.Parts[static_cast<size_t>(P)].Pivot.X;
			}
			Front /= static_cast<double>(M.Steer.size());
			double Rear = Front;
			for (int P : M.Wheels)
			{
				Rear = std::min(Rear, M.Parts[static_cast<size_t>(P)].Pivot.X);
			}
			if (Front - Rear > 0.5)
			{
				Wheelbase = Front - Rear;
			}
		}

		// The turret, the gun and the steering, step by step, each at its own speed.
		const Part* GunPart = M.Gun >= 0 ? &M.Parts[static_cast<size_t>(M.Gun)] : nullptr;
		const double GunLo = GunPart && GunPart->bLimits ? GunPart->Lo : -10.0;
		const double GunHi = GunPart && GunPart->bLimits ? GunPart->Hi : 25.0;
		// (a crew's hands and motors are life's: on the battle's clock, Life times as quick)
		const double TurretRate = (M.TurretDps > 0.0 ? M.TurretDps : 15.0) * Step * Life;
		const double TraverseRate = (M.TraverseDps > 0.0 ? M.TraverseDps : 4.0) * Step * Life;
		const double LayRate = 4.0 * Step * Life; // an elevating handwheel turned briskly: four degrees a second
		const double Velocity0 = MuzzleVelocity(M.Name);
		double Turret = 0.0, Lay = bGun ? 2.0 : 0.0, Trav = 0.0, SteerNow = 0.0, Drive = 0.0, RunL = 0.0, RunR = 0.0;
		double Rise = 0.0, RiseX = -1e9, RiseY = -1e9, RiseAX = -1e9, RiseAY = -1e9;
		if (From > 0)
		{
			const Resume& R = Resumes[From / ResumeEvery];
			Turret = R.Turret;
			Lay = R.Lay;
			Trav = R.Trav;
			SteerNow = R.Steer;
			Drive = R.Drive;
			RunL = R.RunL;
			RunR = R.RunR;
			Rise = R.Rise;
			RiseX = R.RiseX;
			RiseY = R.RiseY;
			RiseAX = R.RiseAX;
			RiseAY = R.RiseAY;
		}
		Ticks.resize(N);
		for (size_t I = From; I < N; ++I)
		{
			if (I % ResumeEvery == 0)
			{
				Resume& R = Resumes[I / ResumeEvery];
				R.Turret = Turret;
				R.Lay = Lay;
				R.Trav = Trav;
				R.Steer = SteerNow;
				R.Drive = Drive;
				R.RunL = RunL;
				R.RunR = RunR;
				R.Rise = Rise;
				R.RiseX = RiseX;
				R.RiseY = RiseY;
				R.RiseAX = RiseAX;
				R.RiseAY = RiseAY;
			}
			const double T = TimeOf(I);
			if (Alive(T))
			{
				const bool bAim = bAimed[I] != 0;
				const double Range = bAim ? std::hypot(AimX[I] - X[I], AimY[I] - Y[I]) : 0.0;
				const double Bearing = bAim ? std::atan2(AimX[I] - X[I], AimY[I] - Y[I]) : F[I];
				if (bAim && GunPart && (std::hypot(X[I] - RiseX, Y[I] - RiseY) > 5.0 || AimX[I] != RiseAX || AimY[I] != RiseAY))
				{
					// (the ground under her and under her aim, read again only when either has moved)
					RiseX = X[I];
					RiseY = Y[I];
					RiseAX = AimX[I];
					RiseAY = AimY[I];
					Rise = GroundZ(AimX[I], AimY[I]) + 1.0 - (GroundZ(X[I], Y[I]) + GunPart->Pivot.Z);
				}
				if (bTank && M.Turret >= 0)
				{
					const double Want = bAim ? WrapDeg((Bearing - F[I]) / Rad) : 0.0;
					Turret = WrapDeg(Turret + Clamp(WrapDeg(Want - Turret), -TurretRate, TurretRate));
				}
				if (GunPart)
				{
					double Want = Lay;
					if (bTank)
					{
						Want = bAim ? DirectLay(Range, Rise, Velocity0) : 0.0;
					}
					else if (bGun)
					{
						Want = Going[I] ? 0.0 : bAim ? HowitzerLay(M.Name, Range, Rise) : 2.0;
					}
					Want = Clamp(Want, bGun ? std::max(GunLo, 0.0) : GunLo, GunHi);
					Lay += Clamp(Want - Lay, -LayRate, LayRate);
				}
				if (bGun && TraversePart)
				{
					const double Want = Going[I] || !bAim ? 0.0 : Clamp(WrapDeg((Bearing - F[I]) / Rad), -TraverseLimit, TraverseLimit);
					Trav += Clamp(Want - Trav, -TraverseRate, TraverseRate);
				}
				if (!M.Steer.empty())
				{
					double Want = SteerNow;
					// (rolling: the lock for her turn; creeping or standing, the wheels stay where the driver left them)
					if (Going[I] && std::fabs(V[I]) > 0.4)
					{
						Want = std::atan(Wheelbase * W[I] / V[I]) / Rad;
					}
					Want = Clamp(Want, -M.SteerLimit, M.SteerLimit);
					SteerNow += Clamp(Want - SteerNow, -90.0 * Step * Life, 90.0 * Step * Life);
				}
				Drive = Going[I] ? std::min(1.0, Drive + Step * Life / 0.4) : std::max(0.0, Drive - Step * Life / 0.6);
				if (I > 0)
				{
					// (a gun's wheels roll only as she is towed; the swing of her trail is not a roll)
					const double Turn = bGun ? 0.0 : W[I] * M.TrackHalf;
					RunL += (V[I] + Turn) * Step;
					RunR += (V[I] - Turn) * Step;
				}
			}
			else
			{
				Drive = 0.0;
			}
			Tick& K = Ticks[I];
			K.X = static_cast<float>(X[I]);
			K.Y = static_cast<float>(Y[I]);
			K.F = static_cast<float>(F[I]);
			K.V = static_cast<float>(V[I]);
			K.W = static_cast<float>(W[I]);
			K.RunL = static_cast<float>(RunL);
			K.RunR = static_cast<float>(RunR);
			K.Turret = static_cast<float>(Turret);
			K.Gun = static_cast<float>(Lay);
			K.Traverse = static_cast<float>(Trav);
			K.Steer = static_cast<float>(SteerNow);
			K.Drive = static_cast<float>(Drive);
		}

		// Her hatches: open while she is not buttoned up, shut when she is (the commander's, as the open_up clip has it).
		Hatch.clear();
		HatchOpens.clear();
		if (bTank && !M.Hatches.empty())
		{
			bool bOpen = !Track.Changes.empty() && !Track.Changes[0].bButtoned;
			Hatch.push_back(-1000.0);
			HatchOpens.push_back(bOpen);
			for (size_t C = 1; C < Track.Changes.size(); ++C)
			{
				const Change& Ch = Track.Changes[C];
				if (!Alive(Ch.T))
				{
					break;
				}
				if (!Ch.bButtoned != bOpen)
				{
					bOpen = !Ch.bButtoned;
					Hatch.push_back(Ch.T);
					HatchOpens.push_back(bOpen);
				}
			}
		}

		// Her shots: the recording's stamps, and her rounds in the list (the same, as a rule; a stamp a twentieth of a
		// second from another is the same shot).
		Shots.clear();
		{
			std::vector<double> Fired = Track.Shots;
			for (const Round& R : Rounds)
			{
				if (R.By == Track.Block && R.K == Track.K && R.J == Track.J && (R.W == "tank" || R.W == "gun"))
				{
					Fired.push_back(R.T);
				}
			}
			std::sort(Fired.begin(), Fired.end());
			for (double S : Fired)
			{
				if (Alive(S) && (Shots.empty() || S - Shots.back() > 0.05))
				{
					Shots.push_back(S);
				}
			}
		}

		// The rounds that struck her, each found on her surface. (Worked out again: only the new rounds are cast, and
		// those on her turret that its training at the strike has changed for; the casting is the dear part, and a round
		// on her hull is cast the same whatever the turret's training.)
		bool bStruck = false;
		if (StrikesSeen > Rounds.size())
		{
			Strikes.clear();
			StrikesSeen = 0;
		}
		const double Settled = From > 0 ? static_cast<double>(From - 1) * Step : -1e300; // the ticks before are as they were
		for (Strike& S : Strikes)
		{
			if (S.L < Settled)
			{
				continue;
			}
			if (!bTank || M.Turret < 0 || S.Face.empty() || S.H <= 0.65)
			{
				continue;
			}
			const double TurretAt = TickAt(S.L).Turret;
			if (TurretAt != S.TurretAt)
			{
				S.bOnSurface = Cast(S.Face, S.U, S.H, TurretAt, S.Body, S.Local, S.Normal);
				S.TurretAt = TurretAt;
				bStruck = true;
			}
		}
		for (size_t K = StrikesSeen; K < Rounds.size(); ++K)
		{
			const Round& R = Rounds[K];
			if (R.On != Track.Block || R.Ok != Track.K || R.Oj != Track.J || R.R.empty() || R.R == "miss")
			{
				continue;
			}
			Strike S;
			S.N = R.N;
			S.L = R.L;
			S.W = R.W;
			S.R = R.R;
			S.Face = R.Face;
			S.U = R.U;
			S.H = R.H;
			S.bHeavy = R.W == "tank" || R.W == "gun" || R.W == "at";
			const bool bFace = !R.Face.empty();
			S.TurretAt = TickAt(R.L).Turret;
			S.bOnSurface = Cast(bFace ? R.Face : "front", bFace ? R.U : 0.0, bFace ? R.H : 0.4, S.TurretAt, S.Body, S.Local, S.Normal);
			Strikes.push_back(S);
			bStruck = true;
		}
		StrikesSeen = Rounds.size();
		int KillRound = 0;
		const Strike* Kill = nullptr;
		HeavyHits.clear();
		for (const Strike& S : Strikes)
		{
			if (S.R == "kill")
			{
				KillRound = S.N;
				Kill = &S;
			}
			else if ((S.bHeavy || S.W == "mortar") && Alive(S.L))
			{
				HeavyHits.push_back(S.L);
			}
		}
		std::sort(HeavyHits.begin(), HeavyHits.end());

		// Her scars: where a round that struck her left one, the same place. (Found again only when they, the rounds
		// that struck her or her turret's training at one of them may have changed.)
		bool bScars = From == 0 || bStruck || ScarList.size() != Track.Scars.size();
		for (size_t K = 0; K < ScarList.size() && !bScars; ++K)
		{
			const ScarWord& A = ScarList[K].Word;
			const ScarWord& B = Track.Scars[K];
			bScars = A.Face != B.Face || A.Kind != B.Kind || A.U != B.U || A.H != B.H || A.From != B.From || B.From >= Settled - 0.2;
		}
		if (bScars)
		{
			ScarList.clear();
			for (const ScarWord& Wd : Track.Scars)
			{
				Scar Sc;
				Sc.Word = Wd;
				const Strike* Same = nullptr;
				for (const Strike& S : Strikes)
				{
					if (S.Face == Wd.Face && std::fabs(S.U - Wd.U) < 1e-6 && std::fabs(S.H - Wd.H) < 1e-6 && std::fabs(S.L - Wd.From) < 0.11)
					{
						Same = &S;
						break;
					}
				}
				if (Same)
				{
					Sc.Body = Same->Body;
					Sc.Local = Same->Local;
					Sc.Normal = Same->Normal;
					Sc.bOnSurface = Same->bOnSurface;
				}
				else
				{
					Sc.bOnSurface = Cast(Wd.Face, Wd.U, Wd.H, TickAt(Wd.From).Turret, Sc.Body, Sc.Local, Sc.Normal);
				}
				ScarList.push_back(Sc);
			}
		}

		// Her end: knocked out (or brewed up), and the fire that takes hold and burns to the battle's end.
		BurnFrom = -1.0;
		BurnUntil = std::max(End, LoopsUntil);
		if (Died >= 0.0)
		{
			BurnFrom = std::min(End, Died + (bBrewUp ? BrewWait + 0.6 / Life : 1.2 / Life)); // (0.6 or 1.2 s of life after the hit, or the blast)
		}

		// What she shows the effects and the sound, worked out ahead. (Worked out again: what falls by Given, the last
		// Update's time, has been given out and stays as it was; what comes after is made anew from the new words.)
		const size_t Kept = static_cast<size_t>(std::upper_bound(Timeline.begin(), Timeline.end(), Given,
			[](double Value, const Timed& Ti) { return Value < Ti.T; }) - Timeline.begin());
		Timeline.erase(Timeline.begin() + static_cast<std::ptrdiff_t>(Kept), Timeline.end());
		NextEvent = Kept;
		double Longest = 0.0; // the latest any clip's event falls into it (life's seconds)
		for (const auto& Named : M.Clips)
		{
			for (const ClipEvent& E : Named.second.Events)
			{
				Longest = std::max(Longest, E.T);
			}
		}
		auto AddClip = [this, &M, Given, Longest](const char* ClipName, double At, double Cut, bool bLoops, double Until, int RoundN, const Strike* Of)
		{
			if (At + Longest / Life <= Given)
			{
				return; // (every event of it given out already)
			}
			const Clip* C = M.FindClip(ClipName);
			if (!C)
			{
				return;
			}
			for (const ClipEvent& E : C->Events)
			{
				const double When = At + E.T / Life; // (a clip's seconds are life's)
				if (When > Cut + 1e-9 || When > End || When <= Given)
				{
					continue;
				}
				Timed Ti;
				Ti.T = When;
				Ti.E = &E;
				Ti.Fx = E.Fx;
				Ti.Cue = E.Cue;
				Ti.bLoop = bLoops || E.bCueLoops || EndsWith(E.Fx, "_loop");
				Ti.Until = Ti.bLoop ? std::max(When, Until) : When;
				if (Of && E.Socket.empty())
				{
					Ti.Round = RoundN;
					Ti.Weapon = Of->W;
					Ti.Result = Of->R;
					Ti.Face = Of->Face;
				}
				Timeline.push_back(Ti);
			}
		};
		const double Gone = Died >= 0.0 ? Died : End;
		if (bTank || bLorry)
		{
			// The engine: started at the battle's opening, then idling and driving by turns until she dies.
			AddClip("start", 0.0, Gone, false, 0.0, 0, nullptr);
			std::vector<std::pair<double, bool>> Spans;
			Spans.emplace_back(0.0, false);
			for (double T : MoveOffs)
			{
				Spans.emplace_back(T, true);
			}
			for (double T : Stops)
			{
				Spans.emplace_back(T, false);
			}
			std::stable_sort(Spans.begin(), Spans.end(), [](const std::pair<double, bool>& A, const std::pair<double, bool>& B) { return A.first < B.first; });
			for (size_t K = 0; K < Spans.size(); ++K)
			{
				const double From0 = Spans[K].first;
				const double To = K + 1 < Spans.size() ? Spans[K + 1].first : Gone;
				if (From0 >= Gone)
				{
					break;
				}
				if (Spans[K].second)
				{
					AddClip("move_off", From0, Gone, false, 0.0, 0, nullptr);
					AddClip("drive", From0, Gone, true, To, 0, nullptr);
				}
				else
				{
					if (K > 0)
					{
						AddClip("stop", From0, Gone, false, 0.0, 0, nullptr);
					}
					// (the first idle takes over as the starter's roar dies away)
					const double IdleFrom = K == 0 ? std::min(1.0, 0.5 * To) : From0;
					AddClip("idle", IdleFrom, Gone, true, To, 0, nullptr);
				}
			}
		}
		const Clip* FireClip = M.FindClip("fire");
		for (double S : Shots)
		{
			AddClip("fire", S, std::min(Gone, S + (FireClip ? FireClip->Long : 2.5) / Life), false, 0.0, 0, nullptr);
		}
		for (size_t K = 1; K < Hatch.size(); ++K)
		{
			if (HatchOpens[K])
			{
				AddClip("open_up", Hatch[K], Gone, false, 0.0, 0, nullptr);
			}
		}
		std::string HitFx = "hit_sparks", HitCue = "shell_impact_near";
		const Clip* HitClip = M.FindClip("hit");
		if (HitClip && !HitClip->Events.empty())
		{
			const ClipEvent& E = HitClip->Events.front();
			HitFx = E.Fx;
			if (!E.Cue.empty())
			{
				HitCue = E.Cue;
			}
		}
		for (const Strike& S : Strikes)
		{
			if (S.L <= Given)
			{
				continue;
			}
			Timed Ti;
			Ti.T = S.L;
			Ti.Until = S.L;
			Ti.Round = S.N;
			Ti.Weapon = S.W;
			Ti.Result = S.R;
			Ti.Face = S.Face;
			if (S.W == "mg" || S.W == "rifle")
			{
				Ti.Fx = "rattle"; // small arms only rattle on armour: sparks and a whine
				Ti.Cue = "ricochet_01";
			}
			else if (S.W == "mortar" || S.W == "grenade")
			{
				Ti.Fx = "hit_burst"; // a bomb or a grenade bursting on her
				Ti.Cue = S.W == "mortar" ? "shell_impact_near" : "";
			}
			else
			{
				Ti.Fx = HitFx;
				Ti.Cue = HitCue;
			}
			Timeline.push_back(Ti);
		}
		if (Died >= 0.0)
		{
			if (bBrewUp && BrewWait > 0.0)
			{
				// Effects (R2): knocked out first, her crew getting out, then her ammunition going (BrewWait)
				AddClip("knocked_out", Died, Died + BrewWait, false, BurnUntil, KillRound, Kill);
				AddClip("brew_up", Died + BrewWait, End, false, BurnUntil, 0, nullptr);
			}
			else
			{
				AddClip(bBrewUp ? "brew_up" : "knocked_out", Died, End, false, BurnUntil, KillRound, Kill);
			}
			if (BurnFrom >= 0.0)
			{
				AddClip("burn", BurnFrom, End, true, BurnUntil, 0, nullptr);
			}
		}
		std::stable_sort(Timeline.begin() + static_cast<std::ptrdiff_t>(Kept), Timeline.end(), [](const Timed& A, const Timed& B) { return A.T < B.T; });
	}

	bool Vehicle::Cast(const std::string& Face, double U, double H, double TurretAt, int& OutBody, V3& OutLocal, V3& OutNormal) const
	{
		const Model& M = *Shape;
		OutBody = -1;
		OutLocal = V3();
		OutNormal = V3(0.0, 0.0, 1.0);
		const bool bTank = Track.Role == "tank" && M.Turret >= 0;
		// A tank's round high on a face (the recording's h over 0.65) strikes her turret, low on it her hull.
		const bool bOnTurret = bTank && H > 0.65;
		const V3 Lo = bOnTurret ? M.TurretLo : M.HullLo, Hi = bOnTurret ? M.TurretHi : M.HullHi;
		const V3 Mid = (Lo + Hi) * 0.5, Half = (Hi - Lo) * 0.5;
		const double Top = std::max(M.HullHi.Z, M.TurretHi.Z);
		// The round's way in and the way across the face, her own axes: u runs across the face (left to right seen from
		// the front, rear to front on a side), h up it, as a share of her height.
		V3 In(-1.0, 0.0, 0.0), Across(0.0, 1.0, 0.0);
		if (Face == "rear")
		{
			In = V3(1.0, 0.0, 0.0);
			Across = V3(0.0, -1.0, 0.0);
		}
		else if (Face == "left")
		{
			In = V3(0.0, 1.0, 0.0);
			Across = V3(1.0, 0.0, 0.0);
		}
		else if (Face == "right")
		{
			In = V3(0.0, -1.0, 0.0);
			Across = V3(-1.0, 0.0, 0.0);
		}
		else if (Face == "top")
		{
			In = V3(0.0, 0.0, -1.0);
			Across = V3(0.0, 1.0, 0.0);
		}
		// On the turret the face is the hull's (the battle names faces by the hull's heading): cast in the turret's own
		// frame at rest, the round's way turned back by her training.
		const Quat Back = bOnTurret ? Quat::Axis(V3(0.0, 0.0, 1.0), -TurretAt * Rad) : Quat();
		std::vector<int> Candidates;
		for (size_t B = 0; B < M.Bodies.size(); ++B)
		{
			const Body& Bo = M.Bodies[B];
			const Part& P = M.Parts[static_cast<size_t>(Bo.Part)];
			const bool bUnderTurret = M.Turret >= 0 && IsUnder(M, Bo.Part, M.Turret);
			if (bUnderTurret != bOnTurret && bTank)
			{
				continue;
			}
			// (not a track, the aerial or a wheel that rolls: a scar there would run round with it)
			if (Bo.bTrack || Bo.Name == "aerial" || (P.Kind == PartKind::Spin && Track.Role != "gun"))
			{
				continue;
			}
			Candidates.push_back(static_cast<int>(B));
		}
		for (int Try = 0; Try < 6; ++Try)
		{
			const double UU = U * std::pow(0.7, Try);
			V3 From, Way;
			if (Face == "top")
			{
				const double FX = bOnTurret ? Mid.X + Clamp((H - 0.8) / 0.15, -1.0, 1.0) * Half.X * 0.7
					: Lo.X + Clamp(H / 0.65, 0.05, 0.95) * (Hi.X - Lo.X);
				From = V3(FX, Mid.Y + UU * Half.Y, Hi.Z + 1.0);
				Way = In;
			}
			else
			{
				Way = Back.Rotate(In);
				const V3 A = Back.Rotate(Across);
				const double Z = Clamp(H * Top, Lo.Z + 0.05, Hi.Z - 0.05);
				const double Reach = Half.Length() + 1.0;
				const double AcrossHalf = std::fabs(A.X) * Half.X + std::fabs(A.Y) * Half.Y;
				From = V3(Mid.X, Mid.Y, Z) - Way * Reach + A * (UU * AcrossHalf);
			}
			double Best = 1e18;
			for (int B : Candidates)
			{
				const Body& Bo = M.Bodies[static_cast<size_t>(B)];
				const Mesh& Me = Bo.Near;
				const size_t Count = Me.Triangles.size() / 3;
				const V3 FromHere = From - Bo.Pivot;
				for (size_t Run = 0; Run * TriangleRun < Count; ++Run)
				{
					// (a run whose box the round misses, or meets only beyond the nearest hit so far, is passed by)
					if (Run * 6 + 5 < Bo.Runs.size() && !RayBox(FromHere, Way, &Bo.Runs[Run * 6], Best))
					{
						continue;
					}
					for (size_t K = Run * TriangleRun * 3; K < std::min(Count, (Run + 1) * TriangleRun) * 3; K += 3)
					{
						auto Corner = [&Me, &Bo](uint32_t I)
						{
							return V3(Me.Points[I * 3], Me.Points[I * 3 + 1], Me.Points[I * 3 + 2]) + Bo.Pivot;
						};
						const V3 A = Corner(Me.Triangles[K]), Bv = Corner(Me.Triangles[K + 1]), C = Corner(Me.Triangles[K + 2]);
						double T = 0.0;
						if (RayHit(From, Way, A, Bv, C, T) && T < Best)
						{
							Best = T;
							OutBody = B;
							V3 Normal = (Bv - A).Cross(C - A).Unit(-Way);
							if (Normal.Dot(Way) > 0.0)
							{
								Normal = -Normal;
							}
							OutNormal = Normal;
							OutLocal = From + Way * T - Bo.Pivot;
						}
					}
				}
			}
			if (OutBody >= 0)
			{
				return true;
			}
		}
		// Nothing there (a gap in the mesh): the model's own hit socket for that face.
		const std::string Name = bOnTurret ? "hit.turret" : "hit." + Face;
		int S = M.SocketIndex(Name);
		if (S < 0)
		{
			S = M.SocketIndex("hit.front");
		}
		if (S >= 0)
		{
			const Socket& So = M.Sockets[static_cast<size_t>(S)];
			OutBody = std::max(0, M.Parts[static_cast<size_t>(So.Part)].Body);
			OutLocal = So.At - M.Bodies[static_cast<size_t>(OutBody)].Pivot;
			OutNormal = So.Facing;
			return false;
		}
		OutBody = 0;
		OutLocal = Mid - M.Bodies[0].Pivot;
		OutNormal = -In;
		return false;
	}

	void Vehicle::Pose(double T, std::vector<Xf>& OutParts, Xf* OutRoot, double* OutPitch, double* OutRoll) const
	{
		const Model& M = *Shape;
		const Tick K = TickAt(T);
		const Xf RootXf = Seat(K.X, K.Y, K.F, OutPitch, OutRoll);
		std::vector<PartState>& S = Scratch;
		S.assign(M.Parts.size(), PartState());
		const bool bDeadNow = Died >= 0.0 && T >= Died;
		if (M.Turret >= 0)
		{
			S[static_cast<size_t>(M.Turret)].Turn = K.Turret;
		}
		if (M.Gun >= 0)
		{
			S[static_cast<size_t>(M.Gun)].Turn = K.Gun;
		}
		if (M.Traverse >= 0)
		{
			S[static_cast<size_t>(M.Traverse)].Turn = K.Traverse;
		}
		for (int P : M.Steer)
		{
			S[static_cast<size_t>(P)].Turn = K.Steer;
		}
		for (int P : M.Wheels)
		{
			const Part& Wh = M.Parts[static_cast<size_t>(P)];
			const double Run = Wh.Side < 0 ? K.RunL : K.RunR;
			S[static_cast<size_t>(P)].Turn = std::fmod(Run / std::max(Wh.Radius, 0.05), 2.0 * Pi) / Rad;
		}
		// (an age on the battle's clock: the clip's own, life's seconds, Life times as many)
		auto PlayAge = [this, &M, &S](const char* ClipName, double Age, double Turned)
		{
			if (Age < 0.0)
			{
				return;
			}
			if (const Clip* C = M.FindClip(ClipName))
			{
				if (Age * Life <= C->Long)
				{
					M.Play(*C, Age * Life, 1.0, S, Turned);
				}
			}
		};
		if (!bDeadNow)
		{
			const bool bRolling = Latest(MoveOffs, T) > Latest(Stops, T);
			if (Track.Role == "gun")
			{
				if (bRolling)
				{
					if (const Clip* C = M.FindClip("towed"))
					{
						M.Play(*C, T * Life + Phase, 1.0, S); // trails closed and lifted to the hook, the carriage tipped
					}
				}
			}
			else
			{
				if (const Clip* C = M.FindClip("idle"))
				{
					M.Play(*C, T * Life + Phase, 1.0 - K.Drive, S);
				}
				if (K.Drive > 0.0f)
				{
					if (const Clip* C = M.FindClip("drive"))
					{
						M.Play(*C, T * Life + Phase, K.Drive, S);
					}
				}
				PlayAge("start", T, 0.0);
				PlayAge("move_off", T - Latest(MoveOffs, T), 0.0);
				PlayAge("stop", T - Latest(Stops, T), 0.0);
			}
			const double Shot = T - Latest(Shots, T);
			PlayAge("fire", Shot, 0.0);
			PlayAge("fire.rock", Shot, K.Turret); // the hull rocks along the gun, wherever the turret is trained
			PlayAge("hit", T - Latest(HeavyHits, T), 0.0);
		}
		if (!Hatch.empty() && !bShutLid)
		{
			if (const Clip* Open = M.FindClip("open_up"))
			{
				const size_t J = static_cast<size_t>(std::upper_bound(Hatch.begin(), Hatch.end(), T) - Hatch.begin());
				const size_t Last = J > 0 ? J - 1 : 0;
				const double Age = (T - Hatch[Last]) * Life; // (the clip's own seconds are life's)
				M.Play(*Open, HatchOpens[Last] ? Age : std::max(0.0, Open->Long - Age), 1.0, S);
			}
		}
		// (Men in lorries: her tailboard down from the first man getting down, and up again as she next moves off)
		if (!Boards.empty() && !bDeadNow)
		{
			if (const Clip* Board = M.FindClip("dismount"))
			{
				const auto Next = std::upper_bound(Boards.begin(), Boards.end(), T);
				if (Next != Boards.begin())
				{
					const double Opened = *(Next - 1);
					const auto Off = std::upper_bound(MoveOffs.begin(), MoveOffs.end(), Opened);
					const double Age = Off != MoveOffs.end() && *Off <= T ? Board->Long - (T - *Off) * Life : (T - Opened) * Life;
					M.Play(*Board, std::clamp(Age, 0.0, Board->Long), 1.0, S);
				}
			}
		}
		if (bDeadNow)
		{
			// (Effects (R2): a brew-up that waits, BrewWait, is knocked out until her ammunition goes)
			const bool bBlownNow = bBrewUp && T >= Died + BrewWait;
			if (const Clip* C = M.FindClip(bBlownNow ? "brew_up" : "knocked_out"))
			{
				PlayDeath(M, *C, (T - Died - (bBlownNow ? BrewWait : 0.0)) * Life, S); // (life's seconds, as her death's events are planned)
			}
			if (BurnFrom >= 0.0 && T >= BurnFrom)
			{
				if (const Clip* C = M.FindClip("burn"))
				{
					M.Play(*C, (T - BurnFrom) * Life, 1.0, S);
				}
			}
		}
		M.Solve(RootXf, S, OutParts);
		if (OutRoot)
		{
			*OutRoot = RootXf;
		}
	}

	void Vehicle::PosePinned(std::vector<Xf>& OutParts, Xf* OutRoot, double* OutPitch, double* OutRoll) const
	{
		const Model& M = *Shape;
		const Pin& P = Pinned;
		const Xf RootXf = Seat(P.X, P.Y, P.Heading, OutPitch, OutRoll);
		std::vector<PartState>& S = Scratch;
		S.assign(M.Parts.size(), PartState());
		if (M.Turret >= 0)
		{
			S[static_cast<size_t>(M.Turret)].Turn = P.Turret;
		}
		if (M.Gun >= 0)
		{
			S[static_cast<size_t>(M.Gun)].Turn = P.Gun;
		}
		if (M.Traverse >= 0)
		{
			S[static_cast<size_t>(M.Traverse)].Turn = P.Traverse;
		}
		for (int I : M.Steer)
		{
			S[static_cast<size_t>(I)].Turn = P.Steer;
		}
		for (int I : M.Trails)
		{
			S[static_cast<size_t>(I)].Turn = P.Trail;
		}
		for (int I : M.Hatches)
		{
			const Part& H = M.Parts[static_cast<size_t>(I)];
			S[static_cast<size_t>(I)].Turn = Clamp(P.Hatches, 0.0, 1.0) * (H.bLimits && H.Hi > 0.0 ? H.Hi : 90.0);
		}
		if (P.bOpenUp)
		{
			if (const Clip* C = M.FindClip("open_up"))
			{
				M.Play(*C, C->Long, 1.0, S);
			}
		}
		if (P.FireAge >= 0.0)
		{
			if (const Clip* C = M.FindClip("fire"))
			{
				M.Play(*C, P.FireAge, 1.0, S);
			}
			if (const Clip* C = M.FindClip("fire.rock"))
			{
				M.Play(*C, P.FireAge, 1.0, S, P.Turret);
			}
		}
		if (P.DeathAge >= 0.0)
		{
			if (const Clip* C = M.FindClip(P.bBrewUp ? "brew_up" : "knocked_out"))
			{
				PlayDeath(M, *C, P.DeathAge, S);
			}
		}
		M.Solve(RootXf, S, OutParts);
		if (OutRoot)
		{
			*OutRoot = RootXf;
		}
	}

	void Vehicle::Finish(const Xf& RootXf)
	{
		const Model& M = *Shape;
		Root.At = Swap(RootXf.T);
		Root.Q = RootXf.Q;
		M.Places(PartXf, BodyPlaces);
		HatchOpen = 0.0;
		if (M.CommanderHatch >= 0 && static_cast<size_t>(M.CommanderHatch) < Scratch.size())
		{
			const Part& H = M.Parts[static_cast<size_t>(M.CommanderHatch)];
			HatchOpen = Clamp(Scratch[static_cast<size_t>(M.CommanderHatch)].Turn / (H.bLimits && H.Hi > 0.0 ? H.Hi : 90.0), 0.0, 1.0);
		}
		Recoil = M.Barrel >= 0 && static_cast<size_t>(M.Barrel) < Scratch.size() ? Scratch[static_cast<size_t>(M.Barrel)].Slide : 0.0;
		V3 Way;
		if (!SocketNow("dust.left", DustLeft, Way))
		{
			DustLeft = Root.At;
		}
		if (!SocketNow("dust.right", DustRight, Way))
		{
			DustRight = Root.At;
		}
		// (the middles of her two tracks' length on the ground, at her dust's height: her marks start under her, and where she
		// turns they turn as she does. At her front corners they swung out sideways, and a turn on the spot drew a kite)
		const bool bFoot = M.Foot[0].X > 0.0 && M.Foot[1].X > 0.0 && M.Foot[0].Y < M.Foot[1].Y;
		TreadLeft = bFoot ? Root.Point(V3(0.5 * (M.Foot[0].X + M.Foot[2].X), M.Foot[0].Y, 0.05)) : DustLeft;
		TreadRight = bFoot ? Root.Point(V3(0.5 * (M.Foot[1].X + M.Foot[3].X), M.Foot[1].Y, 0.05)) : DustRight;
		TreadBehind = bFoot ? std::max(0.5, 0.25 * (M.Foot[0].X - M.Foot[2].X + M.Foot[1].X - M.Foot[3].X)) : 1.7;
	}

	void Vehicle::Update(double T, std::vector<Event>* Out)
	{
		if (!Shape)
		{
			return;
		}
		Show(T);
		if (bPinned)
		{
			return;
		}
		const Model& M = *Shape;

		// What happened since the last Update: each event at its own time, she posed then.
		if (T < LastT)
		{
			// (a seek back: nothing is replayed; play on from here)
			NextEvent = static_cast<size_t>(std::upper_bound(Timeline.begin(), Timeline.end(), T,
				[](double Value, const Timed& Ti) { return Value < Ti.T; }) - Timeline.begin());
		}
		else
		{
			std::vector<Xf> Then;
			while (NextEvent < Timeline.size() && Timeline[NextEvent].T <= T)
			{
				const Timed& Ti = Timeline[NextEvent++];
				if (!Out || Ti.T <= LastT)
				{
					continue;
				}
				Event E;
				E.T = Ti.T;
				E.Vehicle = Index;
				E.Fx = Ti.Fx;
				E.Cue = Ti.Cue;
				E.bLoop = Ti.bLoop;
				E.Until = Ti.Until;
				E.Round = Ti.Round;
				E.Weapon = Ti.Weapon;
				E.Result = Ti.Result;
				E.Face = Ti.Face;
				E.Socket = Ti.E ? Ti.E->Socket : std::string();
				E.Speed = std::fabs(TickAt(Ti.T).V);
				const std::vector<Xf>* Parts = &PartXf;
				if (std::fabs(Ti.T - T) > 1e-6)
				{
					Pose(Ti.T, Then, nullptr);
					Parts = &Then;
				}
				E.At = Swap((*Parts)[0].T);
				E.Facing = V3(0.0, 0.0, 1.0);
				bool bPlaced = false;
				if (Ti.Round > 0)
				{
					for (const Strike& S : Strikes)
					{
						if (S.N == Ti.Round && S.Body >= 0)
						{
							const Body& Bo = M.Bodies[static_cast<size_t>(S.Body)];
							const Xf& X = (*Parts)[static_cast<size_t>(Bo.Part)];
							E.At = Swap(X.Apply(Bo.Pivot + S.Local));
							E.Facing = Swap(X.Q.Rotate(S.Normal));
							bPlaced = true;
							break;
						}
					}
				}
				if (!bPlaced && !E.Socket.empty())
				{
					const int SocketNumber = M.SocketIndex(E.Socket);
					if (SocketNumber >= 0)
					{
						const Socket& So = M.Sockets[static_cast<size_t>(SocketNumber)];
						const Xf& X = (*Parts)[static_cast<size_t>(So.Part)];
						E.At = Swap(X.Apply(So.At));
						E.Facing = Swap(X.Q.Rotate(So.Facing));
					}
				}
				const uint64_t Where = std::hash<std::string>()(E.Socket.empty() && Ti.Round > 0 ? std::to_string(Ti.Round) : E.Socket);
				E.Key = static_cast<int>(Mix(static_cast<uint64_t>(Index), Where, std::hash<std::string>()(E.Fx)) & 0x7FFFFFFF);
				Out->push_back(E);
			}
		}
		LastT = T;
	}

	void Vehicle::Show(double T)
	{
		const Model& M = *Shape;
		Now = T;
		Xf RootXf;
		if (bPinned)
		{
			PosePinned(PartXf, &RootXf, &Pitch, &Roll);
			Heading = Pinned.Heading;
			TurretDeg = Pinned.Turret;
			GunDeg = Pinned.Gun;
			TraverseDeg = Pinned.Traverse;
			SteerDeg = Pinned.Steer;
			Speed = 0.0;
			Velocity = V3();
			bMoving = false;
			bDead = Pinned.DeathAge >= 0.0;
			bBurning = false;
			Load = bDead ? 0.0 : 0.1;
			Finish(RootXf);
			return;
		}
		Pose(T, PartXf, &RootXf, &Pitch, &Roll);
		const Tick K = TickAt(T);
		bDead = Died >= 0.0 && T >= Died;
		Heading = K.F;
		Speed = bDead ? 0.0 : K.V;
		Velocity = V3(std::sin(Heading) * Speed, std::cos(Heading) * Speed, 0.0);
		bMoving = !bDead && Latest(MoveOffs, T) > Latest(Stops, T);
		RunLeft = K.RunL;
		RunRight = K.RunR;
		TurretDeg = K.Turret;
		GunDeg = K.Gun;
		TraverseDeg = K.Traverse;
		SteerDeg = K.Steer;
		bBurning = BurnFrom >= 0.0 && T >= BurnFrom && T <= BurnUntil;
		Soot = BurnFrom >= 0.0 ? Clamp((T - BurnFrom) / 30.0, 0.0, 1.0) : 0.0;
		Fade = Track.Out >= 0.0 ? 1.0 - Clamp(T - Track.Out, 0.0, 1.0) : 1.0;
		// How hard her engine works (the exhaust's smoke): idling, driving by her speed, and hardest pulling away.
		Load = 0.0;
		EngineCue.clear();
		if (!bDead && Track.Role != "gun")
		{
			Load = 0.1;
			if (bMoving)
			{
				Load = 0.35 + 0.4 * std::min(1.0, std::fabs(Speed) / 8.0);
				const double Away = T - Latest(MoveOffs, T);
				if (Away < 1.5)
				{
					Load = std::max(Load, 1.0 - 0.4 * Away / 1.5);
				}
			}
			EngineCue = EngineLoop(M, bMoving ? "drive" : "idle");
		}
		Finish(RootXf);
	}

	void Vehicle::PinPose(const Model& InModel, const Pin& P, const GroundFn& InGround)
	{
		Shape = &InModel;
		Ground = InGround;
		Track = TrackWords();
		Ticks.clear();
		Timeline.clear();
		Strikes.clear();
		ScarList.clear();
		Hatch.clear();
		HatchOpens.clear();
		NextEvent = 0;
		LastT = -1.0;
		Nation = InModel.Dressed.Nation;
		Died = -1.0;
		BurnFrom = -1.0;
		bBrewUp = P.bBrewUp;
		bPinned = true;
		Pinned = P;
		Update(0.0, nullptr);
	}

	void Vehicle::OpenBoard(double T)
	{
		if (!Shape || !Shape->FindClip("dismount") || (!Boards.empty() && T <= Boards.back()))
		{
			return;
		}
		// (still open from the last time: she has not moved off since)
		if (!Boards.empty())
		{
			const auto Off = std::upper_bound(MoveOffs.begin(), MoveOffs.end(), Boards.back());
			if (Off == MoveOffs.end() || *Off > T)
			{
				return;
			}
		}
		Boards.push_back(T);
	}

	bool Vehicle::SocketNow(const std::string& Name, V3& OutAt, V3& OutFacing) const
	{
		if (!Shape || PartXf.empty())
		{
			return false;
		}
		const int I = Shape->SocketIndex(Name);
		if (I < 0)
		{
			return false;
		}
		const Socket& S = Shape->Sockets[static_cast<size_t>(I)];
		const Xf& X = PartXf[static_cast<size_t>(S.Part)];
		OutAt = Swap(X.Apply(S.At));
		OutFacing = Swap(X.Q.Rotate(S.Facing));
		return true;
	}

	bool BenchesNow(const Vehicle& V, Benches& Out)
	{
		const Model& M = V.Look();
		if (M.Kind != "carrier" || M.SocketIndex("rider.1") < 0)
		{
			return false;
		}
		Out = Benches();
		Out.Block = V.Words().Block;
		Out.K = V.Words().K;
		Out.At = V.Root.At;
		const V3 Up = V.Root.Way(V3(0.0, 0.0, 1.0)).Unit();
		const V3 Ahead = V.Root.Way(V3(1.0, 0.0, 0.0));
		Out.Forward = (Ahead - Up * Ahead.Dot(Up)).Unit(V3(std::sin(V.Heading), std::cos(V.Heading), 0.0));
		Out.Right = Out.Forward.Cross(Up);
		// (each side's seats front to back, whatever her model's numbering)
		struct One { double Along; V3 At, Way; };
		std::vector<One> Left, Right;
		static const char* const Names[10] = { "rider.1", "rider.2", "rider.3", "rider.4", "rider.5", "rider.6", "rider.7", "rider.8", "rider.9", "rider.10" };
		for (const char* Name : Names)
		{
			One S;
			if (!V.SocketNow(Name, S.At, S.Way))
			{
				continue;
			}
			const V3 D = S.At - Out.At;
			S.Along = D.Dot(Out.Forward);
			(D.Dot(Out.Right) >= 0.0 ? Right : Left).push_back(S);
		}
		const auto Front = [](const One& A, const One& B) { return A.Along > B.Along; };
		std::sort(Left.begin(), Left.end(), Front);
		std::sort(Right.begin(), Right.end(), Front);
		for (const One& S : Left)
		{
			Out.Seat[Out.Left] = S.At;
			Out.Way[Out.Left] = S.Way;
			++Out.Left;
		}
		for (const One& S : Right)
		{
			Out.Seat[Out.Left + Out.Righted] = S.At;
			Out.Way[Out.Left + Out.Righted] = S.Way;
			++Out.Righted;
		}
		return Out.Left + Out.Righted > 0;
	}

	bool BenchFor(const std::vector<Benches>& All, double X, double Y, int Block, int SeatOn, int Seat, BenchSeat& Out, bool bFarAft)
	{
		const Benches* Best = nullptr;
		double BestD = 1e18, Along = 0.0, Across = 0.0;
		int Row = -1;
		bool bRightSide = false;
		// (the rules' own word: her, and his seat)
		if (SeatOn >= 0 && Seat >= 0)
		{
			for (const Benches& B : All)
			{
				if (B.Block == Block && B.K == SeatOn)
				{
					Best = &B;
					break;
				}
			}
			if (Best)
			{
				Row = Seat / 2;
				bRightSide = Seat % 2 == 1;
				const double Dx = X - Best->At.X, Dy = Y - Best->At.Y;
				Across = Dx * Best->Right.X + Dy * Best->Right.Y;
			}
		}
		// (Release 2 assembly) Only a man with no named seat is put on the nearest carrier: a man the rules seat on a
		// named vehicle that is not among the carriers (a lorry RideLorries draws, with Men in lorries on, or a vehicle
		// hidden or faded) is never moved onto another one.
		if (!Best && (SeatOn < 0 || Seat < 0)) for (const Benches& B : All)
		{
			const double Dx = X - B.At.X, Dy = Y - B.At.Y, D = Dx * Dx + Dy * Dy;
			// (bFarAft, to 8 m aft of her root: an overfull lorry's last men stand that far back in the rules, a row each
			// 1.1 m, and had no seat; the nearest carrier's still, so a lorry close behind her keeps her own men)
			if (D > (bFarAft ? 67.0 : 36.0) || D >= BestD)
			{
				continue;
			}
			const double A = Dx * B.Forward.X + Dy * B.Forward.Y, R = Dx * B.Right.X + Dy * B.Right.Y;
			if (std::fabs(R) > 1.6 || A < (bFarAft ? -8.0 : -5.0) || A > 3.0)
			{
				continue;
			}
			Best = &B;
			BestD = D;
			Along = A;
			Across = R;
		}
		if (!Best)
		{
			return false;
		}
		// (by his place: the drill's seat, two abreast 0.55 m either side, rows 0.6 m apart from 1.4 m forward of her root;
		// a far block's men a row each 1.1 m from 0.5 m sit as near their rows as these give)
		const bool bByPlace = Row < 0;
		if (bByPlace)
		{
			Row = std::max(0, static_cast<int>(std::lround((1.4 - Along) / 0.6)));
			bRightSide = Across >= 0.0;
		}
		const bool bRight = bRightSide ? Best->Righted > 0 : Best->Left == 0;
		const int First = bRight ? Best->Left : 0, Count = bRight ? Best->Righted : Best->Left;
		if (Row < Count)
		{
			const V3& At = Best->Seat[First + Row];
			const V3& Way = Best->Way[First + Row];
			Out.At = At;
			Out.Floor = At.Z - 0.5;
			Out.Heading = std::atan2(Way.X, Way.Y);
			Out.bBench = true;
			return true;
		}
		// (no bench left for him: kneeling in the bed's middle at her front, facing aft, a little to his own side)
		const V3& Front = Best->Seat[0];
		const double FrontAlong = (Front - Best->At).Dot(Best->Forward);
		double Back = 0.55 * static_cast<double>(Row - Count);
		if (bByPlace && bFarAft)
		{
			// (by his place, the men past her benches stand from her last bench's row to 8 m aft of her root: down the
			// bed's middle in that order, the whole of them fitted between her first bench and her last, so none kneels
			// in the air behind her tail and no two on one spot)
			double RearAlong = FrontAlong;
			for (int I = 0; I < Best->Left + Best->Righted; ++I)
			{
				RearAlong = std::min(RearAlong, (Best->Seat[I] - Best->At).Dot(Best->Forward));
			}
			const double From = 1.4 - 0.6 * (static_cast<double>(Count) - 0.5);
			Back = (FrontAlong - RearAlong) * std::clamp((From - Along) / (From + 8.0), 0.0, 1.0);
		}
		const V3 At = Best->At + Best->Forward * (FrontAlong - Back) + Best->Right * (bRightSide ? 0.22 : -0.22);
		Out.Floor = Front.Z - 0.5;
		Out.At = V3(At.X, At.Y, Out.Floor);
		Out.Heading = std::atan2(-Best->Forward.X, -Best->Forward.Y);
		Out.bBench = false;
		return true;
	}

	bool Vehicle::SocketAt(const std::string& Name, double T, V3& OutAt, V3& OutFacing) const
	{
		if (!Shape)
		{
			return false;
		}
		const int I = Shape->SocketIndex(Name);
		if (I < 0)
		{
			return false;
		}
		std::vector<Xf> Then;
		if (bPinned)
		{
			PosePinned(Then, nullptr);
		}
		else
		{
			Pose(T, Then, nullptr);
		}
		const Socket& S = Shape->Sockets[static_cast<size_t>(I)];
		const Xf& X = Then[static_cast<size_t>(S.Part)];
		OutAt = Swap(X.Apply(S.At));
		OutFacing = Swap(X.Q.Rotate(S.Facing));
		return true;
	}

	void Vehicle::ScarNow(size_t I, V3& OutAt, V3& OutNormal) const
	{
		OutAt = Root.At;
		OutNormal = V3(0.0, 0.0, 1.0);
		if (I >= ScarList.size())
		{
			return;
		}
		const Scar& S = ScarList[I];
		if (S.Body < 0 || static_cast<size_t>(S.Body) >= BodyPlaces.size())
		{
			return;
		}
		const Place& P = BodyPlaces[static_cast<size_t>(S.Body)];
		OutAt = P.Point(S.Local);
		OutNormal = P.Way(S.Normal);
	}

	bool Vehicle::StruckNow(int RoundN, V3& OutAt, V3& OutNormal) const
	{
		for (const Strike& S : Strikes)
		{
			if (S.N == RoundN && S.Body >= 0 && static_cast<size_t>(S.Body) < BodyPlaces.size())
			{
				const Place& P = BodyPlaces[static_cast<size_t>(S.Body)];
				OutAt = P.Point(S.Local);
				OutNormal = P.Way(S.Normal);
				return true;
			}
		}
		return false;
	}

	void Vehicle::MarksNow(std::vector<MarkPlace>& Out) const
	{
		Out.clear();
		if (!Shape || PartXf.empty())
		{
			return;
		}
		for (const Mark& K : Shape->Painted.empty() ? Shape->Marks : Shape->Painted)
		{
			const Part& P = Shape->Parts[static_cast<size_t>(K.Part)];
			if (!P.bShown)
			{
				continue;
			}
			const Xf& X = PartXf[static_cast<size_t>(K.Part)];
			MarkPlace Mp;
			Mp.Tag = K.Tag;
			Mp.bOwner = K.Tag == "_" || K.Tag == Nation;
			Mp.At = Swap(X.Apply(K.At));
			Mp.Facing = Swap(X.Q.Rotate(K.Facing));
			Mp.Radius = K.Radius;
			Out.push_back(Mp);
		}
	}

	void Vehicle::PoseLinks(int TrackSide, float* Out) const
	{
		if (Shape)
		{
			Shape->PoseLinks(TrackSide, TrackSide < 0 ? RunLeft : RunRight, Out);
		}
	}

	// ---------------------------------------------------------------------------------------------------------------
	// The battle.

	namespace
	{
		int MonthOf(const std::string& Date, int Otherwise)
		{
			static const char* Names[12] = { "jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec" };
			std::string Low;
			for (char C : Date)
			{
				Low += static_cast<char>(std::tolower(static_cast<unsigned char>(C)));
			}
			for (int I = 0; I < 12; ++I)
			{
				if (Low.find(Names[I]) != std::string::npos)
				{
					return I + 1;
				}
			}
			return Otherwise;
		}

		int YearOf(const std::string& Date, int Otherwise)
		{
			auto IsDigit = [&Date](size_t I) { return I < Date.size() && Date[I] >= '0' && Date[I] <= '9'; };
			for (size_t I = 0; I + 4 <= Date.size(); ++I)
			{
				if (IsDigit(I) && IsDigit(I + 1) && IsDigit(I + 2) && IsDigit(I + 3) && !IsDigit(I + 4) && (I == 0 || !IsDigit(I - 1)))
				{
					return std::atoi(Date.substr(I, 4).c_str());
				}
			}
			return Otherwise;
		}

		/** How fast a track was going a moment before T (m/s), from its kept points. */
		double SpeedBefore(const TrackWords& W, double T)
		{
			const size_t N = W.At.size() / 4;
			const double When = T - 0.3;
			for (size_t I = 1; I < N; ++I)
			{
				const double T0 = W.At[(I - 1) * 4], T1 = W.At[I * 4];
				if (T0 <= When && When < T1)
				{
					const double Span = T1 - T0;
					const double D = std::hypot(W.At[I * 4 + 1] - W.At[(I - 1) * 4 + 1], W.At[I * 4 + 2] - W.At[(I - 1) * 4 + 2]);
					return Span > 1e-6 && D < 25.0 * Span ? D / Span : 0.0;
				}
			}
			return 0.0;
		}

		/** The Fates table's word for what struck: a tank's or a gun's calibre is its block's. */
		std::string WeaponWord(const std::string& W, const Block* Shooter)
		{
			if (W == "tank" || W == "gun")
			{
				return Shooter && !Shooter->Cal.empty() ? Shooter->Cal : (W == "gun" ? "howitzer" : "field");
			}
			if (W == "at")
			{
				return "light";
			}
			if (W == "mortar")
			{
				return "mortar";
			}
			return "smallarms";
		}
	}

	namespace
	{
		bool IsVehicle(const std::string& Role) { return Role == "tank" || Role == "gun" || Role == "lorry"; }

		/** A track's swaps the rules picked (release 2, "sw": {swap: choice}); none where it says none. */
		void ReadSwaps(const Json::Value& Sw, std::map<std::string, std::string>& Out)
		{
			Out.clear();
			for (size_t I = 0; Sw.IsObject() && I < Sw.Count(); ++I)
			{
				Out[Sw.Name(I)] = Sw.At(I).Str("");
			}
		}

		/** A change of a track: [t, pose, cover, aimX | null, aimY | null, hidden, buttoned]. */
		Change ReadChange(const Json::Value& C)
		{
			Change Out;
			Out.T = C.At(0).Num();
			Out.Pose = C.At(1).Str();
			Out.Cover = C.At(2).Str();
			Out.bAim = C.At(3).IsNumber() && C.At(4).IsNumber();
			if (Out.bAim)
			{
				Out.AimX = C.At(3).Num();
				Out.AimY = C.At(4).Num();
			}
			Out.bHidden = C.At(5).Truth();
			Out.bButtoned = C.At(6).Truth();
			return Out;
		}

		/** A scar: [face, u, h, kind, from]. */
		ScarWord ReadScar(const Json::Value& S)
		{
			ScarWord Out;
			Out.Face = S.At(0).Str();
			Out.U = S.At(1).Num();
			Out.H = S.At(2).Num();
			Out.Kind = S.At(3).Str();
			Out.From = S.At(4).Num();
			return Out;
		}

		Round ReadRound(const Json::Value& V)
		{
			Round Out;
			Out.N = V["n"].Int();
			Out.T = V["t"].Num();
			Out.L = V["l"].Num(Out.T);
			Out.By = V["by"].Int(-1);
			Out.K = V["k"].Int(-1);
			Out.J = std::max(0, V["j"].Int(0));
			Out.W = V["w"].Str();
			Out.R = V["r"].Str();
			Out.Face = V["fc"].Str("");
			Out.On = V["on"].Int(-1);
			Out.Ok = V["ok"].Int(-1);
			Out.Oj = std::max(0, V["oj"].Int(0));
			Out.X = V["x"].Num();
			Out.Y = V["y"].Num();
			Out.U = V["u"].Num();
			Out.H = V["h"].Num();
			Out.Fate = V["fate"].Str("");
			return Out;
		}

		/** A wreck laid where it was hit: the recording's last point jumps 14 to 22 m in a tenth of a second at her death
		 * (as LandFeed reads it too); from that jump on she keeps the place before it. */
		void PinWreck(TrackWords& W)
		{
			for (size_t P = 4; P + 3 < W.At.size(); P += 4)
			{
				if (W.At[P] < W.Died - 0.15 || W.At[P] - W.At[P - 4] > 0.6 || std::hypot(W.At[P + 1] - W.At[P - 3], W.At[P + 2] - W.At[P - 2]) < 3.0)
				{
					continue;
				}
				for (size_t K = P; K + 3 < W.At.size(); K += 4)
				{
					W.At[K + 1] = W.At[P - 3];
					W.At[K + 2] = W.At[P - 2];
				}
				break;
			}
		}

		const Block* FindBlock(const std::vector<Block>& Blocks, int Id)
		{
			for (const Block& B : Blocks)
			{
				if (B.Id == Id)
				{
					return &B;
				}
			}
			return nullptr;
		}

		void SkipSpace(const std::string& S, size_t& I)
		{
			while (I < S.size() && std::isspace(static_cast<unsigned char>(S[I])))
			{
				++I;
			}
		}

		/** Where the JSON value that begins at I (after any spaces) ends, its brackets matched and its strings passed over
		 * whole, unread; npos on a fault. */
		size_t PastValue(const std::string& S, size_t I)
		{
			SkipSpace(S, I);
			const char* const Start = S.data();
			const char* const End = Start + S.size();
			const char* P = Start + I;
			// (past a string: to its closing quote, one not escaped)
			auto PastString = [End](const char* Q)
			{
				for (++Q;;)
				{
					Q = static_cast<const char*>(std::memchr(Q, '"', static_cast<size_t>(End - Q)));
					if (!Q)
					{
						return End + 1;
					}
					const char* Back = Q;
					while (Back[-1] == '\\')
					{
						--Back;
					}
					if ((Q - Back) % 2 == 0)
					{
						return Q + 1;
					}
					++Q;
				}
			};
			if (P >= End)
			{
				return std::string::npos;
			}
			if (*P == '"')
			{
				P = PastString(P);
				return P > End ? std::string::npos : static_cast<size_t>(P - Start);
			}
			if (*P != '[' && *P != '{')
			{
				// (a bare number or word: to the comma, close or space after it)
				while (P < End && *P != ',' && *P != ']' && *P != '}' && !std::isspace(static_cast<unsigned char>(*P)))
				{
					++P;
				}
				return static_cast<size_t>(P - Start);
			}
			// A list or an object: to its own close, the brackets of strings passed over. (A table of the characters that
			// matter, so the numbers that are most of a piece go by at a look-up each; the text's closing nought is one.)
			static const struct Marks
			{
				bool bMark[256] = {};
				Marks()
				{
					for (const unsigned char C : { '"', '[', ']', '{', '}', '\0' })
					{
						bMark[C] = true;
					}
				}
			} Table;
			int Depth = 0;
			for (; P < End; ++P)
			{
				while (!Table.bMark[static_cast<unsigned char>(*P)])
				{
					++P;
				}
				if (P >= End)
				{
					break;
				}
				if (*P == '\0')
				{
					continue;
				}
				if (*P == '"')
				{
					P = PastString(P) - 1;
					if (P >= End)
					{
						break;
					}
				}
				else if (*P == '[' || *P == '{')
				{
					++Depth;
				}
				else if (--Depth == 0)
				{
					return static_cast<size_t>(P - Start) + 1;
				}
			}
			return std::string::npos;
		}

		/** A live piece with only what the vehicles read in it. Most of a piece is the news of men on foot (LandMen's):
		 * a track already known not to be a vehicle's is passed over here by its brackets, unread, and so is its
		 * provisional point, and the views, events and phases. A new track is kept (its n counts), and so is a man's
		 * news that does not begin with his n. Empty when the text is not laid out as a piece is (it is read whole). */
		std::string SkimPiece(const std::string& S, const std::vector<int>& TrackVehicle)
		{
			struct Field
			{
				std::string Name;
				size_t From = 0, To = 0;
				bool bMen = false; // the men's list, read a man at a time
			};
			std::vector<Field> Fields;
			std::vector<std::pair<size_t, size_t>> Men; // each man's news, where it stands in the text
			bool bMenRead = false;
			size_t I = 0;
			SkipSpace(S, I);
			if (I >= S.size() || S[I] != '{')
			{
				return std::string();
			}
			++I;
			for (bool bMore = true; bMore;)
			{
				SkipSpace(S, I);
				if (I >= S.size() || S[I] != '"')
				{
					return std::string();
				}
				const size_t NameEnd = PastValue(S, I);
				if (NameEnd == std::string::npos)
				{
					return std::string();
				}
				Field F;
				F.Name = S.substr(I + 1, NameEnd - I - 2);
				I = NameEnd;
				SkipSpace(S, I);
				if (I >= S.size() || S[I] != ':')
				{
					return std::string();
				}
				++I;
				SkipSpace(S, I);
				F.From = I;
				if (F.Name == "men" && S[I] == '[' && !bMenRead)
				{
					// (the men's news a man at a time: the list read through once)
					bMenRead = true;
					F.bMen = true;
					for (size_t J = I + 1;;)
					{
						SkipSpace(S, J);
						if (J < S.size() && S[J] == ']' && Men.empty())
						{
							F.To = J + 1;
							break;
						}
						const size_t E = PastValue(S, J);
						if (E == std::string::npos)
						{
							return std::string();
						}
						Men.emplace_back(J, E);
						J = E;
						SkipSpace(S, J);
						if (J < S.size() && S[J] == ']')
						{
							F.To = J + 1;
							break;
						}
						if (J >= S.size() || S[J] != ',')
						{
							return std::string();
						}
						++J;
					}
				}
				else
				{
					F.To = PastValue(S, I);
				}
				if (F.To == std::string::npos || F.To <= F.From)
				{
					return std::string();
				}
				I = F.To;
				Fields.push_back(std::move(F));
				SkipSpace(S, I);
				if (I >= S.size() || (S[I] != ',' && S[I] != '}'))
				{
					return std::string();
				}
				bMore = S[I] == ',';
				++I;
			}
			// (a reset makes every track a new one)
			bool bReset = false;
			for (const Field& F : Fields)
			{
				bReset = bReset || (F.Name == "reset" && S.compare(F.From, 4, "true") == 0);
			}
			const size_t Known = bReset ? 0 : TrackVehicle.size();
			auto Wanted = [&TrackVehicle, Known](const char* At)
			{
				char* Past = nullptr;
				const long N = std::strtol(At, &Past, 10);
				return Past == At || N < 0 || static_cast<size_t>(N) >= Known || TrackVehicle[static_cast<size_t>(N)] >= 0;
			};
			std::string Out;
			Out.reserve(S.size() / 8);
			Out += '{';
			for (const Field& F : Fields)
			{
				if (F.Name == "views" || F.Name == "events" || F.Name == "phases")
				{
					continue;
				}
				Out += Out.size() > 1 ? ",\"" : "\"";
				Out += F.Name;
				Out += "\":";
				const bool bList = S[F.From] == '[' && S[F.To - 1] == ']';
				if (F.bMen)
				{
					Out += '[';
					bool bFirst = true;
					for (const auto& [J, E] : Men)
					{
						if (S[J] != '{' || S.compare(J + 1, 4, "\"n\":") != 0 || Wanted(S.c_str() + J + 5))
						{
							Out += bFirst ? "" : ",";
							Out.append(S, J, E - J);
							bFirst = false;
						}
					}
					Out += ']';
				}
				else if (F.Name == "tails" && bList && std::find(S.begin() + static_cast<std::ptrdiff_t>(F.From) + 1, S.begin() + static_cast<std::ptrdiff_t>(F.To), '[')
					== S.begin() + static_cast<std::ptrdiff_t>(F.To))
				{
					// (four numbers a man: n, x, y, f)
					Out += '[';
					bool bFirst = true;
					const size_t Close = F.To - 1;
					for (size_t J = F.From + 1; J < Close;)
					{
						size_t E = J;
						for (int Commas = 0; E < Close; ++E)
						{
							if (S[E] == ',' && ++Commas == 4)
							{
								break;
							}
						}
						if (Wanted(S.c_str() + J))
						{
							Out += bFirst ? "" : ",";
							Out.append(S, J, E - J);
							bFirst = false;
						}
						J = E + 1;
					}
					Out += ']';
				}
				else
				{
					Out.append(S, F.From, F.To - F.From);
				}
			}
			Out += '}';
			return Out;
		}
	}

	bool ReadRecording(const Json& Doc, std::vector<Block>& OutBlocks, std::vector<TrackWords>& OutTracks,
		std::vector<Round>& OutRounds, double& OutEnd, int& OutYear, int& OutMonth, std::string& OutError)
	{
		OutBlocks.clear();
		OutTracks.clear();
		OutRounds.clear();
		const Json::Value R = Doc.Root();
		if (!R.IsObject() || !R["men"].IsArray() || !R["blocks"].IsArray())
		{
			OutError = "not a land battle recording (no blocks or men)";
			return false;
		}
		OutEnd = R["end"].Num(0.0);
		const std::string Date = R["date"].Str("");
		OutYear = YearOf(Date, 1944);
		OutMonth = MonthOf(Date, 7);
		const Json::Value Blocks = R["blocks"];
		for (size_t I = 0; I < Blocks.Count(); ++I)
		{
			const Json::Value V = Blocks.At(I);
			Block B;
			B.Id = V["id"].Int();
			B.Side = V["side"].Str();
			B.Nation = V["nat"].Str();
			B.Kind = V["kind"].Str();
			B.Model = V["model"].Str("");
			B.Cal = V["cal"].Str("");
			B.Captured = V["captured"].Str("");
			B.Coat = V["coat"].Str("");
			const Json::Value Mls = V["mls"];
			for (size_t J = 0; Mls.IsArray() && J < Mls.Count(); ++J)
			{
				B.Extra.push_back(Mls.At(J).Str(""));
			}
			OutBlocks.push_back(B);
		}
		const Json::Value Men = R["men"];
		std::vector<double> Row;
		for (size_t I = 0; I < Men.Count(); ++I)
		{
			const Json::Value Man = Men.At(I);
			const std::string Role = Man["r"].Str();
			if (!IsVehicle(Role))
			{
				continue;
			}
			TrackWords W;
			W.Block = Man["b"].Int();
			W.K = Man["k"].Int();
			W.J = std::max(0, Man["j"].Int(0));
			W.Role = Role;
			W.Model = Man["ml"].Str("");
			ReadSwaps(Man["sw"], W.Swaps);
			const Json::Value At = Man["at"];
			for (size_t J = 0; J < At.Count(); ++J)
			{
				if (At.At(J).Numbers(Row) && Row.size() >= 4)
				{
					W.At.insert(W.At.end(), Row.begin(), Row.begin() + 4);
				}
			}
			const Json::Value Ch = Man["ch"];
			for (size_t J = 0; J < Ch.Count(); ++J)
			{
				W.Changes.push_back(ReadChange(Ch.At(J)));
			}
			Man["s"].Numbers(W.Shots);
			std::sort(W.Shots.begin(), W.Shots.end());
			if (Man["d"].IsNumber())
			{
				W.Died = Man["d"].Num();
				PinWreck(W);
			}
			if (Man["out"].IsNumber())
			{
				W.Out = Man["out"].Num();
			}
			const Json::Value Mk = Man["mk"];
			for (size_t J = 0; J < Mk.Count(); ++J)
			{
				W.Scars.push_back(ReadScar(Mk.At(J)));
			}
			if (OutEnd <= 0.0 && W.At.size() >= 4)
			{
				OutEnd = std::max(OutEnd, W.At[W.At.size() - 4]);
			}
			OutTracks.push_back(std::move(W));
		}
		const Json::Value Rs = R["rounds"];
		for (size_t I = 0; I < Rs.Count(); ++I)
		{
			OutRounds.push_back(ReadRound(Rs.At(I)));
		}
		return true;
	}

	const Block* Battle::BlockOf(int Id) const
	{
		return FindBlock(BlockList, Id);
	}

	bool Battle::LoadLook(const Block& B, const std::string& Role, std::string& OutKey, std::string& OutError, const std::string& Carrier,
		const std::map<std::string, std::string>& Choose)
	{
		// (the lorry stands in for both sides': the real ones were the GMC two-and-a-half-ton truck and the Opel Blitz;
		// she wears her owner's coat. Release 2: where the recording names a vehicle's own model (ml), she is drawn as
		// that: an armoured infantry's carrier, a half-track of her army's or the lorry; a battery's self-propelled gun;
		// an armoured block's tank destroyer)
		const std::string ModelName = !Carrier.empty() ? Carrier : Role == "lorry" ? std::string("Truck") : B.Model;
		if (ModelName.empty())
		{
			OutError = "block " + std::to_string(B.Id) + " has a " + Role + " but names no model";
			return false;
		}
		// (captured kit, on its switch: the captor's coat over the maker's, a look of her own)
		const std::string Captured = Role != "lorry" && Carrier.empty() && (bCapturedLook || bCapturedTest) ? B.Captured : std::string();
		OutKey = ModelName + "|" + B.Nation + (Captured.empty() ? "" : "|from " + Captured) + (B.Coat.empty() ? "" : "|coat " + B.Coat);
		for (const auto& Sw : Choose)
		{
			OutKey += "|" + Sw.first + "=" + Sw.second; // (her swaps the rules picked: a look of her own)
		}
		if (Looks.count(OutKey))
		{
			return true;
		}
		std::string Text, File = ModelName;
		// (release 2, the country's own machines: the stand-in of that name as a type her army had; a captured one as the
		// type of the army she was taken from. Her file, her sheet and her looks alone: her name stays the rules')
		bool bOwnMachine = false;
		if (OwnMachine && Role != "lorry" && Carrier.empty())
		{
			const std::string Hers = OwnMachine(ModelName, B.Captured.empty() ? B.Nation : B.Captured);
			if (!Hers.empty() && Hers != ModelName && Reader && Reader(Hers + ".json", Text))
			{
				File = Hers;
				bOwnMachine = true;
			}
		}
		if (!bOwnMachine && (!Reader || !Reader(ModelName + ".json", Text)))
		{
			// (a model not in the game yet: the nearest generic already here, by kind and nation, in her own nation's coat,
			// said once: StandIns. A gun by her side's field gun; a light machine as the light tank; a tank as her side's
			// medium: the German's Panzer IV, the Soviet's T-34, the rest the Sherman)
			const std::string& N = B.Nation;
			const bool bAxis = N == "GER" || N == "HUN" || N == "ROM" || N == "FIN" || N == "ITA";
			static const char* const Light[] = { "Light", "L3", "L6", "Stuart", "M3L", "HaGo", "Type95", "BT", "T26", "T60", "T70", "222", "Pz38", "PzII", "Tankette" };
			bool bLight = false;
			for (const char* L : Light)
			{
				bLight = bLight || ModelName.find(L) != std::string::npos;
			}
			std::vector<std::string> Near;
			if (Role == "lorry") Near = { "Truck" }; // (a carrier not in the game yet: the lorry)
			else if (B.Kind == "art" && Carrier.empty()) Near = { N == "SOV" ? "ZiS3" : bAxis ? "leFH18" : "Howitzer105" };
			else if (bLight || N == "JAP") Near = { "LightTank" };
			else Near = { N == "SOV" ? "T34" : bAxis ? "PanzerIV" : "Sherman" };
			for (const char* Any : { "LightTank", "PanzerIV", "Sherman", "T34" })
			{
				Near.push_back(Any);
			}
			std::string Drawn;
			for (const std::string& M : Near)
			{
				if (M != ModelName && Reader && Reader(M + ".json", Text))
				{
					Drawn = M;
					break;
				}
			}
			if (Drawn.empty())
			{
				OutError = "cannot read the model " + ModelName + ".json";
				return false;
			}
			File = Drawn;
			StandInLines.push_back("the " + N + " " + ModelName + " drawn as the " + Drawn + " in her own coat (no " + ModelName + ".json in Content/Models/Battle)");
		}
		Dress D;
		D.Nation = B.Nation;
		D.Year = Year;
		D.Month = Month;
		D.Terrain = Terrain;
		D.Captured = Captured;
		if (bOpenLorries)
		{
			D.Force["tilt"] = "off";
		}
		D.Coat = B.Coat;
		D.Choose = Choose;
		D.bMarks = bMarks;
		for (int I = 0; I < 3; ++I)
		{
			D.FieldDust[I] = FieldDust[I];
		}
		D.bBurntCoat = bBurntCoat;
		D.bAnyYear = bAnyYear;
		D.bAllMarks = bAllMarks;
		D.bNewMarks = bNewMarks;
		D.bRealMarks = bRealMarks;
		D.bOpenHatches = bOpenHatches;
		D.ColourKept = ColourKept;
		if (OwnCoat)
		{
			D.Own = OwnCoat(B.Nation);
			D.bOwnMachine = bOwnMachine;
		}
		std::string Why, SkinBytes;
		const bool bHasSkin = Skins && Skins(File, SkinBytes);
		std::string FarBytes;
		const bool bHasFar = bHasSkin && FarSkins && FarSkins(File, FarBytes);
		Model& Look = Looks[OutKey];
		if (Asking)
		{
			AskedLook& Its = Asking->emplace_back();
			Its.Key = OutKey;
			Its.Called = ModelName;
			Its.Text = std::move(Text);
			Its.Skin = std::move(SkinBytes);
			Its.Far = std::move(FarBytes);
			Its.Wants = D;
			Its.Into = &Look; // (a map's entries stay where they are)
			Its.bSkin = bHasSkin;
			Its.bFar = bHasFar;
			Look.File = File;
			return true;
		}
		if (!Look.Load(Text, D, Why, bHasSkin ? &SkinBytes : nullptr, bHasFar ? &FarBytes : nullptr))
		{
			Looks.erase(OutKey);
			OutError = ModelName + ".json: " + Why;
			return false;
		}
		Look.File = File;
		if (Look.bSkin && Skinned)
		{
			Skinned(Look);
		}
		return true;
	}

	bool Battle::ReadAsked(std::vector<AskedLook>& Them, std::string& OutError)
	{
		const std::function<void(int)> ReadOne = [this, &Them](int K)
		{
			AskedLook& Its = Them[static_cast<size_t>(K)];
			const std::string File = Its.Into->File; // (Model::Load begins her anew)
			Its.bRead = Its.Into->Load(Its.Text, Its.Wants, Its.Why, Its.bSkin ? &Its.Skin : nullptr, Its.bFar ? &Its.Far : nullptr);
			std::string().swap(Its.Text);
			if (!Its.bRead)
			{
				return;
			}
			Its.Into->File = File;
			if (Its.Into->bSkin && Skinned)
			{
				Skinned(*Its.Into);
			}
		};
		if (!Them.empty())
		{
			Run(static_cast<int>(Them.size()), ReadOne);
		}
		for (size_t K = 0; K < Them.size(); ++K)
		{
			if (!Them[K].bRead)
			{
				OutError = Them[K].Called + ".json: " + Them[K].Why;
				for (; K < Them.size(); ++K)
				{
					Looks.erase(Them[K].Key);
				}
				return false;
			}
		}
		return true;
	}

	void Battle::LetGoFlat(const Model& Look)
	{
		for (auto& Each : Looks)
		{
			if (&Each.second == &Look)
			{
				for (std::vector<uint8_t>* Picture : { &Each.second.Flat.Paint, &Each.second.Flat.Dirt, &Each.second.Flat.Lean })
				{
					std::vector<uint8_t>().swap(*Picture);
				}
			}
		}
	}

	bool ReadFireOdds(const std::string& Text, std::map<std::string, FireOdds>& Out, std::string& OutError)
	{
		Json Doc;
		if (!Doc.Parse(Text, OutError))
		{
			OutError = "the performance file: " + OutError;
			return false;
		}
		const Json::Value List = Doc.Root()["vehicles"];
		if (!List.IsObject())
		{
			OutError = "the performance file has no vehicles";
			return false;
		}
		for (size_t I = 0; I < List.Count(); ++I)
		{
			const Json::Value V = List.At(I);
			const Json::Value F = V["fire_when_pierced"];
			if (!F.IsObject())
			{
				continue;
			}
			FireOdds O;
			O.Front = Clamp(F["front"].Num(), 0.0, 1.0);
			O.Side = Clamp(F["side"].Num(), 0.0, 1.0);
			O.Rear = Clamp(F["rear"].Num(), 0.0, 1.0);
			O.Explodes = Clamp(V["explodes_of_fires"].Num(), 0.0, 1.0);
			Out[List.Name(I)] = O;
		}
		return true;
	}

	std::string Battle::PickLook(const TrackWords& W, const Model& M, const std::vector<Round>& Rounds, int Index, uint8_t& OutBrew)
	{
		if (!Picker)
		{
			const bool bBrew = W.Role == "tank" && Unit01(Mix(FateSeed, static_cast<uint64_t>(W.Block), static_cast<uint64_t>(W.K))) < 0.25;
			OutBrew = bBrew ? 1 : 0;
			return bBrew ? "brew_up" : "knocked_out";
		}
		const Round* Kill = nullptr;
		for (const Round& R : Rounds)
		{
			if (R.On == W.Block && R.Ok == W.K && R.Oj == W.J && R.R == "kill")
			{
				Kill = &R;
			}
		}
		Fates::Blow Bl;
		Bl.Domain = "land";
		Bl.Family = W.Role == "lorry" ? "truck" : W.Role == "gun" ? "gun" : M.Name.find("Tiger") != std::string::npos ? "tank_heavy" : "tank_medium";
		Bl.Weapon = Kill ? WeaponWord(Kill->W, BlockOf(Kill->By)) : "field";
		Bl.Result = "lost";
		const std::string Face = Kill ? Kill->Face : std::string();
		Bl.Aspect = Face == "left" || Face == "right" ? "side" : Face;
		Bl.Year = Year;
		// (the Sherman's, the Tiger's and the Panzer IV's engines all ran on petrol, as did both lorries')
		Bl.Fuel = "petrol";
		Bl.Ground = "earth";
		Bl.bMoving = SpeedBefore(W, W.Died) > 0.5;
		Bl.Unit = W.Block;
		Bl.Model = W.K;
		// Her end: the rules' own where her killing round names it (fate: out, burn or blow, from her measured odds for
		// the face struck, so a dispatch's "blew up" is what the scene shows); else drawn here by the same odds (a tank or
		// a self-propelled gun: the fates' tank ways name theirs, blow, burn or still). The table then picks how that end
		// looks.
		const Block* Of = BlockOf(W.Block);
		// (by the model's file name, as performance-land.json keys it: her own where the recording names it, a tank
		// destroyer's or a self-propelled gun's, else her block's)
		const std::string Named = !W.Model.empty() && W.Role != "lorry" ? W.Model : Of ? Of->Model : M.Name;
		const auto Odds = Fires.find(Named);
		if (Kill && (Kill->Fate == "out" || Kill->Fate == "burn" || Kill->Fate == "blow"))
		{
			Bl.How = Kill->Fate == "out" ? "still" : Kill->Fate;
		}
		else if (Odds != Fires.end() && (Bl.Family.compare(0, 5, "tank_") == 0 || Bl.Family == "spgun"))
		{
			const uint64_t H = Mix(FateSeed ^ 0xF17Eull, static_cast<uint64_t>(W.Block) * 977u + static_cast<uint64_t>(W.K), static_cast<uint64_t>(W.J) + 1u);
			Bl.How = FireEnd(Odds->second, Bl.Aspect, Unit01(H), Unit01(Mix(H, 0xB10Bull)));
		}
		const std::string Drawn = Bl.How;
		Fates::Fate F = Picker->Choose(Bl);
		// (a self-propelled gun has no turret to throw: her ammunition going up burns her out instead; a table with no
		// ways for the end drawn shows any)
		if (F.Key.empty() && Bl.How == "blow")
		{
			Bl.How = "burn";
			F = Picker->Choose(Bl);
		}
		if (F.Key.empty() && !Bl.How.empty())
		{
			Bl.How.clear();
			F = Picker->Choose(Bl);
		}
		Ends.push_back({ Index, Named, Bl.Aspect, Drawn, F.Key });
		OutBrew = F.Key == "tank.brew_up" || F.Key == "tank.turret_off" ? 1 : 0;
		return F.Key;
	}


	double Battle::BrewWaitOf(size_t V) const
	{
		// Effects (R2): her own wait between the least and the most, by her number (life's seconds, made the battle's)
		if (!(BrewWaitMost > 0.0) || !(Life > 0.0))
		{
			return 0.0;
		}
		const double U = Unit01(Mix(FateSeed ^ 0xB5E3A17ull, static_cast<uint64_t>(V) + 1u, 0x5EC5u));
		return std::max(0.0, BrewWaitLeast + (BrewWaitMost - BrewWaitLeast) * U) / Life;
	}

	std::string FireEnd(const FireOdds& O, const std::string& Aspect, double U1, double U2)
	{
		// (a plunging shot through her roof or her engine deck: as through her side)
		const double Fire = Aspect == "front" ? O.Front : Aspect == "rear" ? O.Rear : Aspect == "side" || Aspect == "top" ? O.Side
			: (O.Front + O.Side + O.Rear) / 3.0;
		if (U1 >= Fire)
		{
			return "still";
		}
		return U2 < O.Explodes ? "blow" : "burn";
	}

	bool Battle::AskLooks(const std::vector<TrackWords>& Tracks, std::string& OutError)
	{
		KeyOf.resize(Tracks.size());
		for (size_t I = 0; I < Tracks.size(); ++I)
		{
			const Block* B = BlockOf(Tracks[I].Block);
			if (!B)
			{
				OutError = "a vehicle of block " + std::to_string(Tracks[I].Block) + ", which the recording does not list";
				return false;
			}
			if (!LoadLook(*B, Tracks[I].Role, KeyOf[I], OutError, Tracks[I].Model, Tracks[I].Swaps))
			{
				return false;
			}
		}
		if (bLive)
		{
			// A live battle's header has no men yet: the models its blocks name are read now (and the lorry of a side
			// with guns to tow; release 2: the half-tracks, self-propelled guns and tank destroyers its men are drawn
			// with, "mls"), so its first pieces do not wait on them.
			for (const Block& B : BlockList)
			{
				std::string Key;
				if (!B.Model.empty() && (!LoadLook(B, "tank", Key, OutError) || (B.Kind == "art" && !LoadLook(B, "lorry", Key, OutError))))
				{
					return false;
				}
				for (const std::string& Look : B.Extra)
				{
					// ("Jeep|mg=off": the model and the swaps the rules pick for her)
					std::map<std::string, std::string> Choose;
					size_t Bar = Look.find('|');
					const std::string Ml = Look.substr(0, Bar);
					while (Bar != std::string::npos)
					{
						const size_t Next = Look.find('|', Bar + 1), Eq = Look.find('=', Bar + 1);
						if (Eq != std::string::npos && Eq < Next)
						{
							Choose[Look.substr(Bar + 1, Eq - Bar - 1)] = Look.substr(Eq + 1, Next == std::string::npos ? std::string::npos : Next - Eq - 1);
						}
						Bar = Next;
					}
					if (!Ml.empty() && !LoadLook(B, Ml == "Truck" ? "lorry" : "tank", Key, OutError, Ml, Choose))
					{
						return false;
					}
				}
			}
		}
		return true;
	}

	bool Battle::Load(const std::string& RecordingText, const ReadFn& Read, const GroundFn& InGround,
		const Fates::Table* FatesTable, uint64_t Seed, std::string& OutError)
	{
		Ends.clear();
		All.clear();
		Looks.clear();
		Events.clear();
		Reader = Read;
		Ground = InGround;
		FateTable = FatesTable;
		FateSeed = Seed;
		Picker = FatesTable ? std::make_shared<Fates::Director>(*FatesTable, Seed) : nullptr;
		KeyOf.clear();
		Grown.clear();
		Tailed.clear();
		Picked.clear();
		Brew.clear();
		Own.clear();
		WorkedTo.clear();
		TrackVehicle.clear();
		ByWho.clear();
		bLive = false;
		bOver = false;
		Shown = -1.0;
		Json Doc;
		if (!Doc.Parse(RecordingText, OutError))
		{
			OutError = "the recording: " + OutError;
			return false;
		}
		std::vector<TrackWords> Tracks;
		if (!ReadRecording(Doc, BlockList, Tracks, RoundList, End, Year, Month, OutError))
		{
			return false;
		}
		Terrain = Doc.Root()["field"]["place"]["terrain"].Str("plains");
		{
			// (the coat goes by the ground she stands on, not by the campaign's word for the province: Cairo is "urban",
			// Tripoli "plains" and Derna "hills", and all three are sand)
			const Json::Value Place = Doc.Root()["sky"]["latLon"];
			if (Place.IsArray() && Place.Count() >= 2 && WorldClimate::Sand(Place.At(0).Num(), Place.At(1).Num(), Terrain == "desert", Terrain == "mountain" || Terrain == "hills"))
				Terrain = "desert";
		}
		bLive = Doc.Root()["live"].Truth(false);
		Limit = Doc.Root()["limit"].Num(0.0);
		// (captured kit's off/on line on the Mac: every other tank block of the attacker drawn as the defender's first
		// tank, taken from them, in the attacker's coat; the recording's own fight, only the look changed)
		if (bCapturedTest)
		{
			const Block* Theirs = nullptr;
			for (const Block& B : BlockList)
			{
				if (B.Side == "def" && B.Kind == "arm" && !B.Model.empty() && B.Model != "LightTank") { Theirs = &B; break; }
			}
			int Nth = 0;
			for (Block& B : BlockList)
			{
				if (!Theirs || B.Side != "att" || B.Kind != "arm" || B.Model.empty() || B.Model == "LightTank" || Nth++ % 2) continue;
				B.Model = Theirs->Model;
				B.Captured = Theirs->Nation;
			}
		}

		// The models, each once a nation (the lorry stands in for both sides'); with cores to give (SetRun) asked for first and
		// then read all at once.
		std::vector<AskedLook> Ahead;
		Asking = Run ? &Ahead : nullptr;
		const bool bAsked = AskLooks(Tracks, OutError);
		Asking = nullptr;
		if (!ReadAsked(Ahead, OutError) || !bAsked)
		{
			return false;
		}

		// How each kill looks, picked in the order they fell (the picker remembers what it has just shown).
		std::vector<size_t> Order;
		for (size_t I = 0; I < Tracks.size(); ++I)
		{
			if (Tracks[I].Died >= 0.0)
			{
				Order.push_back(I);
			}
		}
		std::stable_sort(Order.begin(), Order.end(), [&Tracks](size_t A, size_t B) { return Tracks[A].Died < Tracks[B].Died; });
		Brew.assign(Tracks.size(), 0);
		Picked.assign(Tracks.size(), 0);
		std::vector<std::string> FateOf(Tracks.size());
		for (size_t I : Order)
		{
			FateOf[I] = PickLook(Tracks[I], Looks[KeyOf[I]], RoundList, static_cast<int>(I), Brew[I]);
			Picked[I] = 1;
		}

		All.resize(Tracks.size());
		for (size_t I = 0; I < Tracks.size(); ++I)
		{
			const Block* B = BlockOf(Tracks[I].Block);
			All[I].Life = Life;
			All[I].BrewWait = BrewWaitOf(I); // (Effects (R2))
			All[I].SmoothTanks = SmoothTanks;
			All[I].Build(Looks[KeyOf[I]], Tracks[I], RoundList, End, InGround, Brew[I] != 0, static_cast<int>(I), B->Side, B->Nation);
			All[I].FateKey = FateOf[I];
		}
		WorkedTo.assign(All.size(), End);
		return true;
	}

	bool Battle::Extend(const std::string& DeltaText, std::string& OutError)
	{
		if (!bLive)
		{
			OutError = "not a live battle (Load its header first)";
			return false;
		}
		// (read skimmed of the men on foot; read whole when the skim cannot be, so a fault is named as in the text)
		Json Doc;
		const std::string Skimmed = SkimPiece(DeltaText, TrackVehicle);
		if ((Skimmed.empty() || !Doc.Parse(Skimmed, OutError)) && !Doc.Parse(DeltaText, OutError))
		{
			OutError = "a piece of the live battle: " + OutError;
			return false;
		}
		const Json::Value R = Doc.Root();
		if (!R.IsObject() || !R["t"].IsNumber() || !R["men"].IsArray())
		{
			OutError = "not a live ground battle's piece (no t or no men)";
			return false;
		}
		const double T = R["t"].Num();
		if (R["reset"].Truth(false))
		{
			// The men placed again before the clock ran: every track begins again (the rules' numbers with them), and the
			// picker with them (nothing has fallen yet).
			All.clear();
			KeyOf.clear();
			Grown.clear();
			Tailed.clear();
			Picked.clear();
			Brew.clear();
			Own.clear();
			WorkedTo.clear();
			TrackVehicle.clear();
			ByWho.clear();
			RoundList.clear();
			Events.clear();
			Picker = FateTable ? std::make_shared<Fates::Director>(*FateTable, FateSeed) : nullptr;
		}
		const size_t Before = All.size();
		std::vector<uint8_t> Moved(All.size(), 0);
		std::vector<double> Row;

		// The tracks' news. A track's n is its place in the order first seen: the next new one is the next number. A man
		// on foot is the men's (LandMen); a tank, gun or lorry is a vehicle, her words grown here.
		const Json::Value Men = R["men"];
		for (size_t I = 0; I < Men.Count(); ++I)
		{
			const Json::Value Man = Men.At(I);
			const int N = Man["n"].Int(-1);
			if (N < 0 || N > static_cast<int>(TrackVehicle.size()))
			{
				OutError = "a piece names track " + std::to_string(N) + " of " + std::to_string(TrackVehicle.size());
				return false;
			}
			if (N == static_cast<int>(TrackVehicle.size()))
			{
				if (!Man["b"].IsNumber())
				{
					OutError = "a new track " + std::to_string(N) + " without who it is";
					return false;
				}
				const std::string Role = Man["r"].Str();
				int Made = -1;
				if (IsVehicle(Role))
				{
					TrackWords W;
					W.Block = Man["b"].Int();
					W.K = Man["k"].Int();
					W.J = std::max(0, Man["j"].Int(0));
					W.Role = Role;
					W.Model = Man["ml"].Str("");
					ReadSwaps(Man["sw"], W.Swaps);
					const Block* B = BlockOf(W.Block);
					if (!B)
					{
						OutError = "a vehicle of block " + std::to_string(W.Block) + ", which the recording does not list";
						return false;
					}
					std::string Key;
					if (!LoadLook(*B, Role, Key, OutError, W.Model, W.Swaps))
					{
						return false;
					}
					Made = static_cast<int>(All.size());
					All.emplace_back();
					KeyOf.push_back(Key);
					ByWho[std::make_tuple(W.Block, W.K, W.J)] = Made;
					Grown.push_back(std::move(W));
					Tailed.push_back(0);
					Picked.push_back(0);
					Brew.push_back(0);
					Own.emplace_back();
					WorkedTo.push_back(0.0);
					Moved.push_back(1);
				}
				TrackVehicle.push_back(Made);
			}
			if (TrackVehicle[static_cast<size_t>(N)] < 0)
			{
				continue;
			}
			const size_t V = static_cast<size_t>(TrackVehicle[static_cast<size_t>(N)]);
			TrackWords& W = Grown[V];
			Moved[V] = 1;
			const Json::Value At = Man["at"];
			if (At.Count() > 0)
			{
				// (her provisional point gives way to the kept ones; it stays only while it is still later than them)
				double Tail[4] = { 0.0, 0.0, 0.0, 0.0 };
				const bool bTail = Tailed[V] && W.At.size() >= 4;
				if (bTail)
				{
					std::copy(W.At.end() - 4, W.At.end(), Tail);
					W.At.resize(W.At.size() - 4);
				}
				Tailed[V] = 0;
				for (size_t J = 0; J < At.Count(); ++J)
				{
					if (At.At(J).Numbers(Row) && Row.size() >= 4)
					{
						W.At.insert(W.At.end(), Row.begin(), Row.begin() + 4);
					}
				}
				if (bTail && (W.At.size() < 4 || Tail[0] > W.At[W.At.size() - 4]))
				{
					W.At.insert(W.At.end(), Tail, Tail + 4);
					Tailed[V] = 1;
				}
			}
			const Json::Value Ch = Man["ch"];
			for (size_t J = 0; J < Ch.Count(); ++J)
			{
				W.Changes.push_back(ReadChange(Ch.At(J)));
			}
			if (Man["s"].Numbers(Row) && !Row.empty())
			{
				W.Shots.insert(W.Shots.end(), Row.begin(), Row.end());
				std::sort(W.Shots.begin(), W.Shots.end());
			}
			if (Man["d"].IsNumber())
			{
				W.Died = Man["d"].Num();
			}
			if (Man["out"].IsNumber())
			{
				const double Out = Man["out"].Num();
				W.Out = Out < 0.0 ? -1.0 : Out; // (-1: back on the field's list)
			}
			const Json::Value Mk = Man["mk"];
			if (Mk.IsArray())
			{
				W.Scars.clear();
				for (size_t J = 0; J < Mk.Count(); ++J)
				{
					W.Scars.push_back(ReadScar(Mk.At(J)));
				}
			}
		}
		// Where each moving vehicle stands now, [n, x, y, f] at t: her provisional last point, in place of the one before.
		if (R["tails"].Numbers(Row))
		{
			for (size_t K = 0; K + 3 < Row.size(); K += 4)
			{
				const int N = static_cast<int>(Row[K]);
				if (N < 0 || N >= static_cast<int>(TrackVehicle.size()))
				{
					OutError = "a piece's provisional point names track " + std::to_string(N);
					return false;
				}
				if (TrackVehicle[static_cast<size_t>(N)] < 0)
				{
					continue;
				}
				const size_t V = static_cast<size_t>(TrackVehicle[static_cast<size_t>(N)]);
				TrackWords& W = Grown[V];
				if (Tailed[V] && W.At.size() >= 4)
				{
					W.At.resize(W.At.size() - 4);
				}
				const double Point[4] = { T, Row[K + 1], Row[K + 2], Row[K + 3] };
				W.At.insert(W.At.end(), Point, Point + 4);
				Tailed[V] = 1;
				Moved[V] = 1;
			}
		}
		// The new rounds: each to the vehicle that fired it (a tank's or a gun's) and the one it struck.
		const Json::Value Rs = R["rounds"];
		for (size_t I = 0; I < Rs.Count(); ++I)
		{
			RoundList.push_back(ReadRound(Rs.At(I)));
			const Round& Rd = RoundList.back();
			int By = -1;
			if (Rd.W == "tank" || Rd.W == "gun")
			{
				const auto Found = ByWho.find(std::make_tuple(Rd.By, Rd.K, Rd.J));
				if (Found != ByWho.end())
				{
					By = Found->second;
					Own[static_cast<size_t>(By)].push_back(Rd);
					Moved[static_cast<size_t>(By)] = 1;
				}
			}
			if (!Rd.R.empty() && Rd.R != "miss")
			{
				const auto Found = ByWho.find(std::make_tuple(Rd.On, Rd.Ok, Rd.Oj));
				if (Found != ByWho.end() && Found->second != By)
				{
					Own[static_cast<size_t>(Found->second)].push_back(Rd);
					Moved[static_cast<size_t>(Found->second)] = 1;
				}
			}
		}
		bOver = !R["over"].IsNull();
		End = bOver && R["end"].Num(0.0) > 0.0 ? R["end"].Num(0.0) : T;

		// How each new kill looks, picked as her death comes in, in the order they fell (as Load picks them).
		auto Laid = [](const TrackWords& W)
		{
			TrackWords Out = W;
			PinWreck(Out);
			return Out;
		};
		std::vector<size_t> Order;
		for (size_t V = 0; V < All.size(); ++V)
		{
			if (!Picked[V] && Grown[V].Died >= 0.0)
			{
				Order.push_back(V);
			}
		}
		std::stable_sort(Order.begin(), Order.end(), [this](size_t A, size_t B) { return Grown[A].Died < Grown[B].Died; });
		for (size_t V : Order)
		{
			All[V].FateKey = PickLook(Laid(Grown[V]), Looks[KeyOf[V]], Own[V], static_cast<int>(V), Brew[V]);
			Picked[V] = 1;
			Moved[V] = 1;
		}

		// Each vehicle worked out to the new End: a new one whole (and caught up with the screen: what is past for it is
		// not given out), one whose words grew from a little before the change, and every other one at least every three
		// quarters of a battle second (the screen keeps a second or more behind the pieces: never past what she is worked
		// out to). A fire to the battle's end burns to its limit until the end is known.
		const double Loops = bOver ? 0.0 : std::max(Limit, End);
		const auto GrowOne = [this](size_t V, const TrackWords& Words)
		{
			All[V].Grow(Words, Own[V], End, Brew[V] != 0);
		};
		Due.clear();
		for (size_t V = 0; V < All.size(); ++V)
		{
			const bool bNew = V >= Before;
			if (!bNew && !Moved[V] && !bOver && End - WorkedTo[V] < 0.75)
			{
				continue;
			}
			Vehicle& Ve = All[V];
			Ve.Life = Life;
			Ve.LoopsUntil = Loops;
			Ve.BrewWait = BrewWaitOf(V); // (Effects (R2))
			Ve.SmoothTanks = SmoothTanks;
			WorkedTo[V] = End;
			if (!bNew && Run)
			{
				Due.push_back(V); // (over the cores, below)
				continue;
			}
			TrackWords Wreck;
			const TrackWords* W = &Grown[V];
			if (W->Died >= 0.0)
			{
				Wreck = Laid(*W);
				W = &Wreck;
			}
			if (bNew)
			{
				const Block* B = BlockOf(W->Block);
				Ve.Build(Looks[KeyOf[V]], *W, Own[V], End, Ground, Brew[V] != 0, static_cast<int>(V), B->Side, B->Nation);
				if (Shown >= 0.0)
				{
					Ve.Update(Shown, nullptr);
				}
			}
			else
			{
				GrowOne(V, *W);
			}
		}
		if (!Due.empty())
		{
			// (SetRun: a few vehicles a stretch. Each reads her own words, rounds and kept steps, her model, which nobody
			// writes, and the ground)
			const int Count = static_cast<int>(Due.size());
			const int Runs = (Count + 3) / 4;
			Run(Runs, [this, &GrowOne, &Laid, Count, Runs](int Go)
			{
				for (int K = Count * Go / Runs; K < Count * (Go + 1) / Runs; ++K)
				{
					const size_t V = Due[static_cast<size_t>(K)];
					const TrackWords& W = Grown[V];
					if (W.Died >= 0.0)
					{
						GrowOne(V, Laid(W));
					}
					else
					{
						GrowOne(V, W);
					}
				}
			});
		}
		return true;
	}

	void Battle::Update(double T)
	{
		Shown = T;
		const int Count = static_cast<int>(All.size());
		if (Run && Count > 16)
		{
			// (SetRun: eight vehicles or so a stretch, what they did put together in the vehicles' order)
			const int Runs = (Count + 7) / 8;
			if (RunOut.size() < static_cast<size_t>(Runs))
			{
				RunOut.resize(static_cast<size_t>(Runs));
			}
			Run(Runs, [this, T, Count, Runs](int R)
			{
				std::vector<Event>& Out = RunOut[static_cast<size_t>(R)];
				Out.clear();
				for (int V = Count * R / Runs; V < Count * (R + 1) / Runs; ++V)
				{
					All[static_cast<size_t>(V)].Update(T, &Out);
				}
			});
			for (int R = 0; R < Runs; ++R)
			{
				std::vector<Event>& Out = RunOut[static_cast<size_t>(R)];
				Events.insert(Events.end(), std::make_move_iterator(Out.begin()), std::make_move_iterator(Out.end()));
			}
			return;
		}
		for (Vehicle& V : All)
		{
			V.Update(T, &Events);
		}
	}

	// ---------------------------------------------------------------------------------------------------------------
	// TK1: the far level merged, for drawing far vehicles as instances.

	namespace
	{
		/** A body flag the scene hides a body by while her vehicle stands (bWhileManned: a roof gun's cradle shown only
		 * while it is manned), read where the model's bodies carry it, and false where they do not. */
		template <typename TBody>
		bool HiddenAtTimes(const TBody& B)
		{
			if constexpr (requires(const TBody& X) { static_cast<bool>(X.bWhileManned); })
			{
				return static_cast<bool>(B.bWhileManned);
			}
			else
			{
				(void)B;
				return false;
			}
		}
	}

	bool MayHide(const Body& B)
	{
		return HiddenAtTimes(B);
	}

	void SplitFar(const Model& M, FarSplit& Out, const std::vector<uint8_t>* KeepOut)
	{
		Out = FarSplit();
		const size_t N = M.Bodies.size();
		Out.PieceOf.assign(N, -1);
		Out.Kept.assign(N, 0);
		Out.StandIn.assign(N, 0);
		Out.Reach.assign(N, 0.0);
		Out.Loose.assign(N, 0);
		auto Under = [&M](int P, int Top)
		{
			for (; P >= 0 && Top >= 0; P = M.Parts[static_cast<size_t>(P)].Parent)
			{
				if (P == Top)
				{
					return true;
				}
			}
			return false;
		};
		const int TurretBody = M.Turret >= 0 ? M.Parts[static_cast<size_t>(M.Turret)].Body : -1;
		for (size_t B = 0; B < N; ++B)
		{
			if (M.Bodies[B].Parent < 0)
			{
				Out.Pieces[FarSplit::HullPiece].Anchor = static_cast<int>(B);
				break;
			}
		}
		Out.Pieces[FarSplit::TurretPiece].Anchor = TurretBody;
		// (a body the scene may hide, and every body hanging on one, stays out of the pieces: bodies come after the body
		// they hang on)
		std::vector<uint8_t> Hides(N, 0);
		for (size_t B = 0; B < N; ++B)
		{
			const Body& Bo = M.Bodies[B];
			Hides[B] = MayHide(Bo) || (KeepOut && B < KeepOut->size() && (*KeepOut)[B])
				|| (Bo.Parent >= 0 && static_cast<size_t>(Bo.Parent) < B && Hides[static_cast<size_t>(Bo.Parent)]);
			// What moves near only and is drawn at rest from afar: a hatch and what hangs on it, the barrel's recoil (and
			// the breech on it) passed by; a spinning wheel's turn passed by, its shift not.
			bool bHatch = false;
			for (int H : M.Hatches)
			{
				bHatch = bHatch || Under(Bo.Part, H);
			}
			if (bHatch || Under(Bo.Part, M.Barrel))
			{
				Out.Loose[B] = 2;
			}
			else if (M.Parts[static_cast<size_t>(Bo.Part)].Kind == PartKind::Spin)
			{
				Out.Loose[B] = 1;
			}
			const bool bFar = !Bo.Far.Triangles.empty(), bNear = !Bo.Near.Triangles.empty();
			if (!bFar && !bNear)
			{
				continue; // (nothing drawn)
			}
			const int Piece = TurretBody >= 0 && Under(Bo.Part, M.Turret) ? FarSplit::TurretPiece : FarSplit::HullPiece;
			// (a body with no near level is drawn far at every distance, by its own mesh; one with no far level, which the
			// scene draws at its near level at every distance (the Panzer IV's suspension arms, the StuG's root), stands
			// in at its near level, so the piece looks as the far bodies looked)
			if (Hides[B] || !bNear || Out.Pieces[Piece].Anchor < 0)
			{
				Out.Kept[B] = bFar ? 1 : 0;
				continue;
			}
			Out.StandIn[B] = bFar ? 0 : 1;
			Out.PieceOf[B] = Piece;
			Out.Pieces[Piece].Bodies.push_back(static_cast<int>(B));
			const Mesh& Drawn = Out.Level(M, static_cast<int>(B));
			for (size_t K = 0; K + 2 < Drawn.Points.size(); K += 3)
			{
				const V3 At(Drawn.Points[K], Drawn.Points[K + 1], Drawn.Points[K + 2]);
				Out.Reach[B] = std::max(Out.Reach[B], At.Length());
			}
		}
		// Each piece: its bodies' meshes one after another, carried from each pivot to the anchor's (at rest every part
		// stands unturned, so a body's points are its pivot's offset from the anchor's away).
		for (FarPiece& Piece : Out.Pieces)
		{
			if (Piece.Bodies.empty())
			{
				continue;
			}
			const V3 Origin = M.Bodies[static_cast<size_t>(Piece.Anchor)].Pivot;
			size_t Points = 0, Indices = 0;
			for (int B : Piece.Bodies)
			{
				Points += Out.Level(M, B).Count();
				Indices += Out.Level(M, B).Triangles.size();
			}
			Mesh& To = Piece.Merged;
			To.Points.reserve(Points * 3);
			To.Normals.reserve(Points * 3);
			To.Colours.reserve(Points * 4);
			To.Soot.reserve(Points);
			To.Triangles.reserve(Indices);
			for (int B : Piece.Bodies)
			{
				const Body& Bo = M.Bodies[static_cast<size_t>(B)];
				const Mesh& From = Out.Level(M, B);
				const uint32_t Base = static_cast<uint32_t>(To.Count());
				Piece.FirstPoint.push_back(Base);
				Piece.FirstTriangle.push_back(static_cast<uint32_t>(To.Triangles.size() / 3));
				const V3 Off = Bo.Pivot - Origin;
				const size_t Count = From.Count();
				for (size_t K = 0; K < Count; ++K)
				{
					To.Points.push_back(static_cast<float>(From.Points[K * 3] + Off.X));
					To.Points.push_back(static_cast<float>(From.Points[K * 3 + 1] + Off.Y));
					To.Points.push_back(static_cast<float>(From.Points[K * 3 + 2] + Off.Z));
					To.Normals.insert(To.Normals.end(), From.Normals.begin() + static_cast<std::ptrdiff_t>(K * 3),
						From.Normals.begin() + static_cast<std::ptrdiff_t>(K * 3 + 3));
					To.Colours.insert(To.Colours.end(), From.Colours.begin() + static_cast<std::ptrdiff_t>(K * 4),
						From.Colours.begin() + static_cast<std::ptrdiff_t>(K * 4 + 4));
					To.Soot.push_back(From.Soot[K]);
					if (M.bBurntCoat)
					{
						const uint8_t* Own = From.BurntOf(K, M.BurntColour);
						To.Burnt.insert(To.Burnt.end(), Own, Own + 3);
					}
				}
				for (uint32_t I : From.Triangles)
				{
					To.Triangles.push_back(Base + I);
				}
			}
			Piece.FirstPoint.push_back(static_cast<uint32_t>(To.Count()));
			Piece.FirstTriangle.push_back(static_cast<uint32_t>(To.Triangles.size() / 3));
		}

		// The commander's lid up: the piece that holds it once more, every body of it as it stands at the end of her
		// open_up clip (each part's turn and slide from the clip, the rest at rest), carried into the anchor's frame as
		// the anchor stands then (it does not move: the clip moves the lid and what hangs on it).
		const Clip* OpenUp = M.FindClip("open_up");
		if (M.CommanderHatch < 0 || !OpenUp)
		{
			return;
		}
		for (size_t B = 0; B < N && Out.OpenOf < 0; ++B)
		{
			if (Out.PieceOf[B] >= 0 && Under(M.Bodies[B].Part, M.CommanderHatch))
			{
				Out.OpenOf = Out.PieceOf[B];
			}
		}
		if (Out.OpenOf < 0)
		{
			return;
		}
		for (const ClipTrack& T : OpenUp->Tracks)
		{
			for (size_t B = 0; B < N; ++B)
			{
				if (Out.PieceOf[B] >= 0 && Out.PieceOf[B] != Out.OpenOf && Under(M.Bodies[B].Part, T.Part))
				{
					Out.OpenOf = -1; // (the clip moves a body of the other piece too: no lid piece, she shows it shut)
					return;
				}
			}
		}
		std::vector<PartState> S(M.Parts.size());
		M.Play(*OpenUp, OpenUp->Long, 1.0, S);
		std::vector<Xf> Posed;
		M.Solve(Xf(), S, Posed);
		const FarPiece& Shut = Out.Pieces[Out.OpenOf];
		FarPiece& Up = Out.Open;
		Up.Anchor = Shut.Anchor;
		Up.Bodies = Shut.Bodies;
		Up.FirstPoint = Shut.FirstPoint;
		Up.FirstTriangle = Shut.FirstTriangle;
		Up.Merged = Shut.Merged;
		const Body& AnchorBody = M.Bodies[static_cast<size_t>(Up.Anchor)];
		const Xf& A = Posed[static_cast<size_t>(AnchorBody.Part)];
		const Quat Back = A.Q.Unit().Conj();
		for (size_t K = 0; K < Up.Bodies.size(); ++K)
		{
			const Body& Bo = M.Bodies[static_cast<size_t>(Up.Bodies[K])];
			const Xf& X = Posed[static_cast<size_t>(Bo.Part)];
			const Mesh& From = Out.Level(M, Up.Bodies[K]);
			const size_t Base = Up.FirstPoint[K];
			for (size_t P = 0; P < From.Count(); ++P)
			{
				const V3 Local(From.Points[P * 3], From.Points[P * 3 + 1], From.Points[P * 3 + 2]);
				const V3 At = Back.Rotate(X.Apply(Bo.Pivot + Local) - A.T) - AnchorBody.Pivot;
				const V3 Way = Back.Rotate(X.Q.Rotate(V3(From.Normals[P * 3], From.Normals[P * 3 + 1], From.Normals[P * 3 + 2])));
				const size_t I = (Base + P) * 3;
				Up.Merged.Points[I] = static_cast<float>(At.X);
				Up.Merged.Points[I + 1] = static_cast<float>(At.Y);
				Up.Merged.Points[I + 2] = static_cast<float>(At.Z);
				Up.Merged.Normals[I] = static_cast<float>(Way.X);
				Up.Merged.Normals[I + 1] = static_cast<float>(Way.Y);
				Up.Merged.Normals[I + 2] = static_cast<float>(Way.Z);
			}
		}
	}

	double FarOff(const Model& M, const FarSplit& Split, const std::vector<Place>& Now, std::vector<double>* PerBody)
	{
		if (PerBody)
		{
			PerBody->assign(M.Bodies.size(), 0.0);
		}
		double Worst = 0.0;
		for (const FarPiece& Piece : Split.Pieces)
		{
			if (Piece.Empty() || Piece.Anchor < 0 || static_cast<size_t>(Piece.Anchor) >= Now.size())
			{
				continue;
			}
			const Place& A = Now[static_cast<size_t>(Piece.Anchor)];
			const Quat Back = A.Q.Unit().Conj();
			const V3 Origin = M.Bodies[static_cast<size_t>(Piece.Anchor)].Pivot;
			for (int B : Piece.Bodies)
			{
				const size_t Bi = static_cast<size_t>(B);
				if (Bi >= Now.size() || Split.Loose[Bi] == 2)
				{
					continue;
				}
				// Its pivot on the anchor's frame against where the piece has it, and its turn against none (a point
				// Reach from the pivot moves by at most 2 sin(turn / 2) Reach).
				const Place& P = Now[Bi];
				const V3 Shift = Back.Rotate(Swap(P.At - A.At)) - (M.Bodies[Bi].Pivot - Origin);
				double Off = Shift.Length();
				if (Split.Loose[Bi] == 0)
				{
					const Quat Turn = Back * P.Q.Unit();
					Off += 2.0 * std::sqrt(Turn.X * Turn.X + Turn.Y * Turn.Y + Turn.Z * Turn.Z) * Split.Reach[Bi];
				}
				if (PerBody)
				{
					(*PerBody)[Bi] = Off;
				}
				Worst = std::max(Worst, Off);
			}
		}
		return Worst;
	}
}
