// The stand-in for Unreal's JSON: read, asked after and written as the game does.
#pragma once
#include "CoreMinimal.h"
enum class EJson { None, Null, String, Number, Boolean, Array, Object };
struct FJsonObject;
struct FJsonValue
{
	EJson Type = EJson::Null;
	FString S;
	double N = 0;
	bool B = false;
	TArray<TSharedPtr<FJsonValue>> A;
	TSharedPtr<FJsonObject> O;
	virtual ~FJsonValue() {}
	bool IsNull() const { return Type == EJson::Null || Type == EJson::None; }
	double AsNumber() const
	{
		double V = 0;
		TryGetNumber(V);
		return V;
	}
	FString AsString() const
	{
		FString V;
		TryGetString(V);
		return V;
	}
	bool AsBool() const
	{
		bool V = false;
		TryGetBool(V);
		return V;
	}
	const TArray<TSharedPtr<FJsonValue>>& AsArray() const { return A; }
	const TSharedPtr<FJsonObject>& AsObject() const { return O; }
	bool TryGetNumber(double& V) const
	{
		if (Type == EJson::Number) V = N;
		else if (Type == EJson::Boolean) V = B ? 1 : 0;
		else if (Type == EJson::String && S.IsNumeric()) V = FCString::Atod(*S);
		else return false;
		return true;
	}
	template <class T>
		requires(std::is_arithmetic_v<T> && !std::is_same_v<T, double> && !std::is_same_v<T, bool>)
	bool TryGetNumber(T& V) const
	{
		double D = 0;
		if (!TryGetNumber(D)) return false;
		V = std::is_integral_v<T> ? (T)std::llround(D) : (T)D;
		return true;
	}
	bool TryGetString(FString& V) const
	{
		if (Type == EJson::String) V = S;
		else if (Type == EJson::Number) V = FString::SanitizeFloat(N, 0);
		else if (Type == EJson::Boolean) V = B ? TEXT("true") : TEXT("false");
		else return false;
		return true;
	}
	bool TryGetBool(bool& V) const
	{
		if (Type == EJson::Boolean) V = B;
		else if (Type == EJson::Number) V = N != 0;
		else if (Type == EJson::String) V = S.ToBool();
		else return false;
		return true;
	}
	bool TryGetArray(const TArray<TSharedPtr<FJsonValue>>*& V) const
	{
		if (Type != EJson::Array) return false;
		V = &A;
		return true;
	}
	bool TryGetObject(const TSharedPtr<FJsonObject>*& V) const
	{
		if (Type != EJson::Object) return false;
		V = &O;
		return true;
	}
};
struct FJsonValueNumber : FJsonValue
{
	explicit FJsonValueNumber(double V) { Type = EJson::Number; N = V; }
};
struct FJsonValueString : FJsonValue
{
	explicit FJsonValueString(const FString& V) { Type = EJson::String; S = V; }
};
struct FJsonValueBoolean : FJsonValue
{
	explicit FJsonValueBoolean(bool V) { Type = EJson::Boolean; B = V; }
};
struct FJsonValueNull : FJsonValue
{
};
struct FJsonValueArray : FJsonValue
{
	explicit FJsonValueArray(const TArray<TSharedPtr<FJsonValue>>& V) { Type = EJson::Array; A = V; }
};
struct FJsonValueObject : FJsonValue
{
	explicit FJsonValueObject(const TSharedPtr<FJsonObject>& V) { Type = EJson::Object; O = V; }
};
struct FJsonObject
{
	TMap<FString, TSharedPtr<FJsonValue>> Values;
	// (the names are looked up as they are written, and the first of two alike wins no more than in Unreal)
	const FJsonValue* At(const FStringView& K) const
	{
		const TSharedPtr<FJsonValue>* V = Values.Find(FString(K));
		return V ? V->Get() : nullptr;
	}
	const FJsonValue* Of(const FStringView& K, EJson T) const
	{
		const FJsonValue* V = At(K);
		return V && V->Type == T ? V : nullptr;
	}
	bool HasField(const FStringView& K) const { return At(K) != nullptr; }
	template <EJson T> bool HasTypedField(const FStringView& K) const { return Of(K, T) != nullptr; }
	TSharedPtr<FJsonValue> TryGetField(const FStringView& K) const { return Values.FindRef(FString(K)); }
	double GetNumberField(const FStringView& K) const { const FJsonValue* V = At(K); return V ? V->AsNumber() : 0; }
	int32 GetIntegerField(const FStringView& K) const { return (int32)GetNumberField(K); }
	FString GetStringField(const FStringView& K) const { const FJsonValue* V = At(K); return V ? V->AsString() : FString(); }
	bool GetBoolField(const FStringView& K) const { const FJsonValue* V = At(K); return V && V->AsBool(); }
	const TArray<TSharedPtr<FJsonValue>>& GetArrayField(const FStringView& K) const
	{
		static const TArray<TSharedPtr<FJsonValue>> None;
		const FJsonValue* V = At(K);
		return V ? V->A : None;
	}
	const TSharedPtr<FJsonObject>& GetObjectField(const FStringView& K) const
	{
		static const TSharedPtr<FJsonObject> None;
		const FJsonValue* V = At(K);
		return V ? V->O : None;
	}
	template <class T> bool TryGetNumberField(const FStringView& K, T& O) const { const FJsonValue* V = At(K); return V && V->TryGetNumber(O); }
	bool TryGetStringField(const FStringView& K, FString& O) const { const FJsonValue* V = At(K); return V && V->TryGetString(O); }
	bool TryGetBoolField(const FStringView& K, bool& O) const { const FJsonValue* V = At(K); return V && V->TryGetBool(O); }
	bool TryGetArrayField(const FStringView& K, const TArray<TSharedPtr<FJsonValue>>*& O) const { const FJsonValue* V = At(K); return V && V->TryGetArray(O); }
	bool TryGetObjectField(const FStringView& K, const TSharedPtr<FJsonObject>*& O) const { const FJsonValue* V = At(K); return V && V->TryGetObject(O); }
	bool TryGetStringArrayField(const FStringView& K, TArray<FString>& O) const
	{
		const FJsonValue* V = Of(K, EJson::Array);
		if (!V) return false;
		O.Reset();
		for (const TSharedPtr<FJsonValue>& E : V->A)
		{
			FString T;
			if (!E.IsValid() || !E->TryGetString(T)) return false;
			O.Add(T);
		}
		return true;
	}
	void SetField(const FString& K, const TSharedPtr<FJsonValue>& V) { Values.Add(K, V); }
	void SetNumberField(const FString& K, double V) { Values.Add(K, MakeShared<FJsonValueNumber>(V)); }
	void SetStringField(const FString& K, const FString& V) { Values.Add(K, MakeShared<FJsonValueString>(V)); }
	void SetBoolField(const FString& K, bool V) { Values.Add(K, MakeShared<FJsonValueBoolean>(V)); }
	void SetArrayField(const FString& K, const TArray<TSharedPtr<FJsonValue>>& V) { Values.Add(K, MakeShared<FJsonValueArray>(V)); }
	void SetObjectField(const FString& K, const TSharedPtr<FJsonObject>& V) { Values.Add(K, MakeShared<FJsonValueObject>(V)); }
	void RemoveField(const FStringView& K) { Values.Remove(FString(K)); }
};
template <class C = TCHAR> struct TPrettyJsonPrintPolicy
{
};
template <class C = TCHAR> struct TCondensedJsonPrintPolicy
{
};
struct FJsonReader
{
	FString Text, Error;
	const FString& GetErrorMessage() const { return Error; }
};
template <class C = TCHAR> using TJsonReader = FJsonReader;
template <class C = TCHAR> struct TJsonReaderFactory
{
	static TSharedRef<FJsonReader> Create(const FString& S)
	{
		TSharedRef<FJsonReader> R = MakeShared<FJsonReader>();
		R->Text = S;
		return R;
	}
};
struct FJsonWriter
{
	FString* Out;
	bool Close() { return true; }
};
template <class C = TCHAR, class P = TPrettyJsonPrintPolicy<C>> using TJsonWriter = FJsonWriter;
template <class C = TCHAR, class P = TPrettyJsonPrintPolicy<C>> struct TJsonWriterFactory
{
	static TSharedRef<FJsonWriter> Create(FString* S, int32 = 0)
	{
		TSharedRef<FJsonWriter> R = MakeShared<FJsonWriter>();
		R->Out = S;
		return R;
	}
};
struct FJsonSerializer
{
	static TSharedPtr<FJsonValue> Read(const FString& S, FString& Error);
	static void Write(const FJsonValue& V, std::wstring& Out);
	static bool Deserialize(const TSharedRef<FJsonReader>& R, TSharedPtr<FJsonObject>& O)
	{
		const TSharedPtr<FJsonValue> V = Read(R->Text, R->Error);
		if (!V.IsValid() || V->Type != EJson::Object) return false;
		O = V->O;
		return true;
	}
	static bool Deserialize(const TSharedRef<FJsonReader>& R, TSharedPtr<FJsonValue>& O)
	{
		O = Read(R->Text, R->Error);
		return O.IsValid();
	}
	static bool Deserialize(const TSharedRef<FJsonReader>& R, TArray<TSharedPtr<FJsonValue>>& O)
	{
		const TSharedPtr<FJsonValue> V = Read(R->Text, R->Error);
		if (!V.IsValid() || V->Type != EJson::Array) return false;
		O = V->A;
		return true;
	}
	static bool Serialize(const TSharedRef<FJsonObject>& O, const TSharedRef<FJsonWriter>& W)
	{
		std::wstring T;
		Write(FJsonValueObject(O), T);
		*W->Out = FString(T.c_str());
		return true;
	}
	static bool Serialize(const TArray<TSharedPtr<FJsonValue>>& A, const TSharedRef<FJsonWriter>& W)
	{
		std::wstring T;
		Write(FJsonValueArray(A), T);
		*W->Out = FString(T.c_str());
		return true;
	}
};
