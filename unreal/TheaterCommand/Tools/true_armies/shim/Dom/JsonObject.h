#pragma once
#include "CoreMinimal.h"
struct FJsonObject;
enum class EJson
{
	None,
	Number,
	Boolean,
	String,
	Array,
	Object,
	Null
};
struct FJsonValue
{
	int K = 0;
	struct FKind
	{
		const FJsonValue* V = nullptr;
		bool operator==(EJson E) const { return V->K == (int)E; }
		bool operator!=(EJson E) const { return V->K != (int)E; }
	};
	FKind Type{this};
	FJsonValue() {}
	FJsonValue(const FJsonValue& O) : K(O.K), N(O.N), B(O.B), Str(O.Str), Arr(O.Arr), Obj(O.Obj) {}
	bool TryGetNumber(double& O) const
	{
		if (K != 1) return false;
		O = N;
		return true;
	}
	bool TryGetNumber(int32& O) const
	{
		if (K != 1) return false;
		O = (int32)N;
		return true;
	}
	bool TryGetString(FString& O) const
	{
		if (K != 3) return false;
		O = Str;
		return true;
	}
	bool TryGetBool(bool& O) const
	{
		if (K != 2) return false;
		O = B;
		return true;
	}
	bool IsNull() const { return K == 0; }
	double N = 0;
	bool B = false;
	FString Str;
	TArray<TSharedPtr<FJsonValue>> Arr;
	TSharedPtr<FJsonObject> Obj;
	double AsNumber() const { return K == 1 ? N : K == 3 ? atof(*Str) : B; }
	FString AsString() const { return K == 1 ? FString::Printf("%g", N) : Str; }
	bool AsBool() const { return B; }
	const TArray<TSharedPtr<FJsonValue>>& AsArray() const { return Arr; }
	const TSharedPtr<FJsonObject>& AsObject() const { return Obj; }
	bool TryGetArray(const TArray<TSharedPtr<FJsonValue>>*& O) const
	{
		if (K != 4) return false;
		O = &Arr;
		return true;
	}
	bool TryGetObject(const TSharedPtr<FJsonObject>*& O) const
	{
		if (K != 5) return false;
		O = &Obj;
		return true;
	}
};
struct FJsonObject
{
	TMap<FString, TSharedPtr<FJsonValue>> Values;
	const FJsonValue* F(const FString& N) const
	{
		auto* V = Values.Find(N);
		return V ? V->Get() : nullptr;
	}
	bool HasField(const FString& N) const { return F(N); }
	double GetNumberField(const FString& N) const
	{
		auto* V = F(N);
		return V ? V->AsNumber() : 0;
	}
	int32 GetIntegerField(const FString& N) const { return (int32)GetNumberField(N); }
	FString GetStringField(const FString& N) const
	{
		auto* V = F(N);
		return V ? V->AsString() : FString();
	}
	bool GetBoolField(const FString& N) const
	{
		auto* V = F(N);
		return V && V->B;
	}
	const TArray<TSharedPtr<FJsonValue>>& GetArrayField(const FString& N) const
	{
		static TArray<TSharedPtr<FJsonValue>> E;
		auto* V = F(N);
		return V ? V->Arr : E;
	}
	TSharedPtr<FJsonObject> GetObjectField(const FString& N) const
	{
		auto* V = F(N);
		return V ? V->Obj : nullptr;
	}
	bool TryGetObjectField(const FString& N, const TSharedPtr<FJsonObject>*& O) const
	{
		auto* V = F(N);
		return V && V->TryGetObject(O);
	}
	bool TryGetArrayField(const FString& N, const TArray<TSharedPtr<FJsonValue>>*& O) const
	{
		auto* V = F(N);
		return V && V->TryGetArray(O);
	}
	bool TryGetStringField(const FString& N, FString& O) const
	{
		auto* V = F(N);
		if (!V || V->K != 3) return false;
		O = V->Str;
		return true;
	}
	bool TryGetBoolField(const FString& N, bool& O) const
	{
		auto* V = F(N);
		if (!V || V->K != 2) return false;
		O = V->B;
		return true;
	}
	bool TryGetStringArrayField(const FString& N, TArray<FString>& O) const
	{
		auto* V = F(N);
		if (!V || V->K != 4) return false;
		O.Reset();
		for (auto& E : V->Arr) O.Add(E->AsString());
		return true;
	}
	template <class T> bool TryGetNumberField(const FString& N, T& O) const
	{
		auto* V = F(N);
		if (!V || V->K != 1) return false;
		O = (T)V->N;
		return true;
	}
};
template <class T = char> struct TJsonReader
{
	FString Text;
};
template <class T = char> struct TJsonReaderFactory
{
	static TSharedPtr<TJsonReader<>> Create(const FString& S)
	{
		auto R = MakeShared<TJsonReader<>>();
		R->Text = S;
		return R;
	}
};
struct FJsonSerializer
{
	static bool Deserialize(const TSharedPtr<TJsonReader<>>& R, TSharedPtr<FJsonObject>& Out);
};
