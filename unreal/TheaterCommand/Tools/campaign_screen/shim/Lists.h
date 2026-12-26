// Lists: the parts of Unreal's containers the campaign's screens use.
#pragma once
struct FDefaultAllocator
{
};
template <int N> struct TInlineAllocator
{
};
template <class T> struct ArrStore
{
	using V = std::vector<T>;
};
template <> struct ArrStore<bool>
{
	using V = std::basic_string<uint8>;
};
// (a list of yes and no keeps a byte for each, as Unreal's does)
struct FByteBool
{
	uint8 V;
	FByteBool(bool B = false) : V(B) {}
	operator bool() const { return V != 0; }
};
template <class T> struct ElemOf
{
	using E = T;
};
template <> struct ElemOf<bool>
{
	using E = FByteBool;
};
template <class T_, class A = FDefaultAllocator> struct TArray
{
	using T = typename ElemOf<T_>::E;
	std::vector<T> D;
	TArray() {}
	TArray(std::initializer_list<T> L) : D(L) {}
	template <class B> TArray(const TArray<T_, B>& O) : D(O.D) {}
	int32 Num() const { return (int32)D.size(); }
	bool IsEmpty() const { return D.empty(); }
	bool IsValidIndex(int32 I) const { return I >= 0 && I < Num(); }
	T* GetData() { return D.data(); }
	const T* GetData() const { return D.data(); }
	T& operator[](int64 I) { return D[(size_t)I]; }
	const T& operator[](int64 I) const { return D[(size_t)I]; }
	void SetNumUninitialized(int64 N) { D.resize((size_t)N); }
	void SetNum(int64 N) { D.resize((size_t)N); }
	void SetNumZeroed(int64 N) { D.resize((size_t)N); }
	void Init(const T& V, int64 N) { D.assign((size_t)N, V); }
	int32 Add(const T& V)
	{
		D.push_back(V);
		return Num() - 1;
	}
	int32 Add(T&& V)
	{
		D.push_back(std::move(V));
		return Num() - 1;
	}
	template <class... X> int32 Emplace(X&&... V)
	{
		D.emplace_back(std::forward<X>(V)...);
		return Num() - 1;
	}
	template <class... X> T& Emplace_GetRef(X&&... V)
	{
		D.emplace_back(std::forward<X>(V)...);
		return D.back();
	}
	T& AddDefaulted_GetRef()
	{
		D.emplace_back();
		return D.back();
	}
	int32 IndexOfByKey(const T& V) const
	{
		for (int32 I = 0; I < Num(); ++I)
			if (D[I] == V) return I;
		return INDEX_NONE;
	}
	template <class P> int32 IndexOfByPredicate(P Q) const
	{
		for (int32 I = 0; I < Num(); ++I)
			if (Q(D[I])) return I;
		return INDEX_NONE;
	}
	template <class P> const T* FindByPredicate(P Q) const
	{
		for (const T& V : D)
			if (Q(V)) return &V;
		return nullptr;
	}
	template <class P> T* FindByPredicate(P Q)
	{
		for (T& V : D)
			if (Q(V)) return &V;
		return nullptr;
	}
	template <class P> bool ContainsByPredicate(P Q) const { return FindByPredicate(Q) != nullptr; }
	void RemoveAt(int32 I, int32 N = 1) { D.erase(D.begin() + I, D.begin() + I + N); }
	void RemoveAtSwap(int32 I, EAllowShrinking = EAllowShrinking::Yes)
	{
		D[I] = D.back();
		D.pop_back();
	}
	int32 AddDefaulted(int32 N = 1)
	{
		D.resize(D.size() + N);
		return Num() - N;
	}
	int32 AddUninitialized(int32 N = 1) { return AddDefaulted(N); }
	int32 AddZeroed(int32 N = 1) { return AddDefaulted(N); }
	void Append(const T* From, int64 N) { D.insert(D.end(), From, From + N); }
	int32 Remove(const T& V)
	{
		const auto E = std::remove(D.begin(), D.end(), V);
		const int32 N = (int32)(D.end() - E);
		D.erase(E, D.end());
		return N;
	}
	void Append(std::initializer_list<T> L) { D.insert(D.end(), L.begin(), L.end()); }
	void Insert(const T& V, int32 I) { D.insert(D.begin() + I, V); }
	void Insert(const TArray& V, int32 I) { D.insert(D.begin() + I, V.D.begin(), V.D.end()); }
	template <class P> int32 RemoveAll(P Q)
	{
		const auto E = std::remove_if(D.begin(), D.end(), Q);
		const int32 N = (int32)(D.end() - E);
		D.erase(E, D.end());
		return N;
	}
	int64 GetAllocatedSize() const { return (int64)(D.capacity() * sizeof(T)); }
	void Shrink() {}
	int32 Max() const { return (int32)D.capacity(); }
	template <class Q> void Append(const Q& O)
	{
		for (const auto& V : O) D.push_back(V);
	}
	int32 Add_(const TArray& O)
	{
		Append(O);
		return Num() - 1;
	}
	int32 AddUnique(const T& V)
	{
		for (int32 I = 0; I < Num(); ++I)
			if (D[I] == V) return I;
		return Add(V);
	}
	void Append(const TArray& O) { D.insert(D.end(), O.D.begin(), O.D.end()); }
	void Reset(int32 = 0) { D.clear(); }
	void Empty(int32 = 0)
	{
		D.clear();
		D.shrink_to_fit();
	}
	void Reserve(int64 N) { D.reserve((size_t)N); }
	bool Contains(const T& V) const { return std::find(D.begin(), D.end(), V) != D.end(); }
	T& Last(int32 I = 0) { return D[D.size() - 1 - I]; }
	const T& Last(int32 I = 0) const { return D[D.size() - 1 - I]; }
	T Pop(EAllowShrinking) { return Pop(); }
	T Pop(bool = false)
	{
		T V = std::move(D.back());
		D.pop_back();
		return V;
	}
	// (as the engine: a list of pointers is put in order by what they point at)
	template <class P> static auto By(P Pred)
	{
		if constexpr (std::is_pointer_v<T> && !std::is_invocable_v<P, const T&, const T&>) return [Pred](const T& One, const T& Two) { return Pred(*One, *Two); };
		else return Pred;
	}
	template <class P> void Sort(P Pred) { std::stable_sort(D.begin(), D.end(), By(Pred)); }
	void Sort() { std::stable_sort(D.begin(), D.end()); }
	template <class P> void StableSort(P Pred) { Sort(Pred); }
	template <class P> TArray FilterByPredicate(P Q) const
	{
		TArray O;
		for (const T& V : D)
			if (Q(V)) O.Add(V);
		return O;
	}
	template <class P> void HeapPush(const T& V, P Pred)
	{
		D.push_back(V);
		std::push_heap(D.begin(), D.end(), [&](const T& X_, const T& Y_) { return Pred(Y_, X_); });
	}
	void HeapPush(const T& V)
	{
		D.push_back(V);
		std::push_heap(D.begin(), D.end(), [](const T& X_, const T& Y_) { return Y_ < X_; });
	}
	template <class P> void HeapPop(T& Out, P Pred, ...)
	{
		std::pop_heap(D.begin(), D.end(), [&](const T& X_, const T& Y_) { return Pred(Y_, X_); });
		Out = D.back();
		D.pop_back();
	}
	void HeapPop(T& Out)
	{
		std::pop_heap(D.begin(), D.end(), [](const T& X_, const T& Y_) { return Y_ < X_; });
		Out = D.back();
		D.pop_back();
	}
	auto begin() { return D.begin(); }
	auto end() { return D.end(); }
	auto begin() const { return D.begin(); }
	auto end() const { return D.end(); }
	bool operator==(const TArray& O) const { return D == O.D; }
};
template <class T> struct TConstArrayView
{
	const T* P = nullptr;
	int32 N = 0;
	TConstArrayView() {}
	TConstArrayView(const T* A, int32 B) : P(A), N(B) {}
	template <size_t K> TConstArrayView(const T (&A)[K]) : P(A), N((int32)K) {}
	template <class A> TConstArrayView(const TArray<T, A>& O) : P(O.GetData()), N(O.Num()) {}
	int32 Num() const { return N; }
	const T& operator[](int32 I) const { return P[I]; }
	const T* begin() const { return P; }
	const T* end() const { return P + N; }
	bool IsValidIndex(int32 I) const { return I >= 0 && I < N; }
};
template <class T> struct TArrayView
{
	T* P = nullptr;
	int32 N = 0;
	TArrayView() {}
	TArrayView(T* A, int32 B) : P(A), N(B) {}
	template <class A> TArrayView(TArray<std::remove_const_t<T>, A>& O) : P(O.GetData()), N(O.Num()) {}
	template <class A> TArrayView(const TArray<std::remove_const_t<T>, A>& O)
		requires std::is_const_v<T>
		: P(O.GetData()), N(O.Num())
	{
	}
	T* GetData() const { return P; }
	int32 Num() const { return N; }
	T& operator[](int32 I) const { return P[I]; }
	T* begin() const { return P; }
	T* end() const { return P + N; }
};

template <class T> using TArrayView64 = TArrayView<T>;
