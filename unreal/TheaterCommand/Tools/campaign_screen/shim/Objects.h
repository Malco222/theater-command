// What every object of the game's is, and the pointers to them.
#pragma once
class UWorld;
class AActor;
class UActorComponent;
class UClass;
struct FObjectInitializer
{
	static const FObjectInitializer& Get()
	{
		static FObjectInitializer I;
		return I;
	}
};
/** What makes one more object of a kind (a pawn's, a screen's), as the game's rules name it. */
class UClass
{
public:
	std::function<class UObject*()> Make;
	FString Name;
};
template <class T> UClass* ClassOf()
{
	static UClass C;
	if constexpr (std::is_default_constructible_v<T>)
		if (!C.Make) C.Make = []() -> class UObject* { return new T; };
	return &C;
}
struct FReferenceCollector
{
	template <class... X> void AddReferencedObject(X&&...) {}
	template <class... X> void AddReferencedObjects(X&&...) {}
};
struct FGCObject
{
	virtual ~FGCObject() {}
	virtual void AddReferencedObjects(FReferenceCollector&) {}
	virtual FString GetReferencerName() const { return FString(); }
};
class UObject
{
public:
	virtual ~UObject() {}
	UObject* Outer = nullptr;
	FName Named;
	UObject* GetOuter() const { return Outer; }
	virtual UWorld* GetWorld() const { return nullptr; }
	FString GetName() const { return Named.ToString(); }
	FString GetPathName() const { return Named.ToString(); }
	FName GetFName() const { return Named; }
	bool bGone = false;
	void MarkAsGarbage() { bGone = true; }
	void AddToRoot() {}
	void RemoveFromRoot() {}
	bool IsRooted() const { return true; }
	virtual void BeginDestroy() {}
	virtual void PostLoad() {}
	void ConditionalBeginDestroy() {}
	template <class... X> void Rename(X...) {}
	uint32 GetUniqueID() const { return (uint32)(size_t)this; }
	static UClass* StaticClass() { return ClassOf<UObject>(); }
};
template <class T> struct TObjectPtr
{
	T* P = nullptr;
	TObjectPtr() {}
	TObjectPtr(T* A) : P(A) {}
	TObjectPtr(std::nullptr_t) {}
	template <class U> TObjectPtr(const TObjectPtr<U>& O) : P(O.P) {}
	T* Get() const { return P; }
	operator T*() const { return P; }
	T* operator->() const { return P; }
	T& operator*() const { return *P; }
};
template <class T> struct TWeakObjectPtr
{
	T* P = nullptr;
	TWeakObjectPtr() {}
	TWeakObjectPtr(T* A) : P(A) {}
	TWeakObjectPtr(const TObjectPtr<T>& A) : P(A.P) {}
	T* Get() const { return P && !reinterpret_cast<const UObject*>(P)->bGone ? P : nullptr; } // (every kind here stands on UObject alone, first in it)
	bool IsValid() const { return Get() != nullptr; }
	T* operator->() const { return P; }
	T& operator*() const { return *P; }
	explicit operator bool() const { return IsValid(); }
	void Reset() { P = nullptr; }
	bool operator==(const TWeakObjectPtr& O) const { return P == O.P; }
	bool operator<(const TWeakObjectPtr& O) const { return P < O.P; }
};

template <class T> uint32 GetTypeHash(const TWeakObjectPtr<T>& A) { return (uint32)((size_t)A.P >> 4); }
/** A name for an object that outlives it (UObject/ObjectKey.h). */
struct FObjectKey
{
	const void* P = nullptr;
	FObjectKey() = default;
	FObjectKey(const void* A) : P(A) {}
	bool operator==(const FObjectKey& B) const { return P == B.P; }
	bool operator<(const FObjectKey& B) const { return P < B.P; }
	UObject* ResolveObjectPtr() const { return (UObject*)P; } // (nothing is ever put away here)
};
inline uint32 GetTypeHash(const FObjectKey& A) { return (uint32)((size_t)A.P >> 4); }
template <class T> uint32 GetTypeHash(const TObjectPtr<T>& A) { return (uint32)((size_t)A.P >> 4); }
template <class T> struct TStrongObjectPtr : TObjectPtr<T>
{
	using TObjectPtr<T>::TObjectPtr;
	bool IsValid() const { return this->P != nullptr; }
	void Reset(T* A = nullptr) { this->P = A; }
};
template <class T> struct TSubclassOf
{
	UClass* P = nullptr;
	TSubclassOf() {}
	TSubclassOf(UClass* A) : P(A) {}
	operator UClass*() const { return P; }
	UClass* operator->() const { return P; }
};
template <class T> struct TSoftObjectPtr : TObjectPtr<T>
{
	using TObjectPtr<T>::TObjectPtr;
};
template <class T> bool IsValid(T* P) { return P && !P->bGone; }
template <class T> bool IsValid(const TObjectPtr<T>& P) { return IsValid(P.P); }
template <class T> T* ToRawPtr(const TObjectPtr<T>& P) { return P.P; }
template <class T, class U> T* Cast(U* P) { return dynamic_cast<T*>(const_cast<std::remove_const_t<U>*>(P)); }
template <class T, class U> T* Cast(const TObjectPtr<U>& P) { return dynamic_cast<T*>(P.P); }
template <class T, class U> T* CastChecked(U* P) { return dynamic_cast<T*>(P); }
