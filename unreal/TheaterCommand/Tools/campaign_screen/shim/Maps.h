#pragma once
struct FStrLess
{
	bool operator()(const FString& A, const FString& B) const { return A < B; }
};
template <class K> struct TKeyLess
{
	using T = std::less<K>;
};
template <> struct TKeyLess<FString>
{
	using T = FStrLess;
};
template <class K, class V> struct TPair
{
	K Key;
	V Value;
	bool operator==(const TPair& O) const
		requires requires(const K& A, const V& B) { A == A; B == B; }
	{
		return Key == O.Key && Value == O.Value;
	}
};
// (keeps the order things were added in, as Unreal's does while nothing is removed)
template <class K, class V> struct TMap
{
	std::vector<TPair<K, V>> D;
	std::map<K, size_t, typename TKeyLess<K>::T> At;
	TMap() {}
	TMap(std::initializer_list<TPair<K, V>> L)
	{
		for (const auto& E : L) Add(E.Key, E.Value);
	}
	V& Add(const K& Key, const V& Val)
	{
		auto I = At.find(Key);
		if (I != At.end())
		{
			D[I->second].Value = Val;
			return D[I->second].Value;
		}
		At[Key] = D.size();
		D.push_back({Key, Val});
		return D.back().Value;
	}
	V& Add(const K& Key) { return Add(Key, V()); }
	template <class P> void ValueSort(P Pred)
	{
		std::stable_sort(D.begin(), D.end(), [&](const auto& A, const auto& B) { return Pred(A.Value, B.Value); });
		for (size_t I = 0; I < D.size(); ++I) At[D[I].Key] = I;
	}
	template <class P> void KeySort(P Pred)
	{
		std::stable_sort(D.begin(), D.end(), [&](const auto& A, const auto& B) { return Pred(A.Key, B.Key); });
		for (size_t I = 0; I < D.size(); ++I) At[D[I].Key] = I;
	}
	bool OrderIndependentCompareEqual(const TMap& O) const
	{
		if (D.size() != O.D.size()) return false;
		for (const auto& E : D)
		{
			const V* Theirs = O.Find(E.Key);
			if (!Theirs || !(*Theirs == E.Value)) return false;
		}
		return true;
	}
	V* Find(const K& Key)
	{
		auto I = At.find(Key);
		return I == At.end() ? nullptr : &D[I->second].Value;
	}
	const V* Find(const K& Key) const
	{
		auto I = At.find(Key);
		return I == At.end() ? nullptr : &D[I->second].Value;
	}
	V& FindOrAdd(const K& Key)
	{
		V* F = Find(Key);
		return F ? *F : Add(Key, V());
	}
	bool Contains(const K& Key) const { return At.count(Key) > 0; }
	V& operator[](const K& Key) { return *Find(Key); }
	const V& operator[](const K& Key) const { return *Find(Key); }
	int32 Num() const { return (int32)D.size(); }
	void GetKeys(TArray<K>& O) const
	{
		O.Reset();
		for (auto& E : D) O.Add(E.Key);
	}
	template <class S> void GetKeys(S& O) const
	{
		O.Reset();
		for (auto& E : D) O.Add(E.Key);
	}
	struct TWalk
	{
		TMap* Of;
		size_t P = 0;
		bool bTaken = false; // (what stood here is out, and the next stands in its place)
		explicit operator bool() const { return P < Of->D.size(); }
		const K& Key() const { return Of->D[P].Key; }
		V& Value() const { return Of->D[P].Value; }
		TWalk& operator++()
		{
			P += bTaken ? 0 : 1;
			bTaken = false;
			return *this;
		}
		void RemoveCurrent()
		{
			Of->Remove(K(Key()));
			bTaken = true;
		}
	};
	TWalk CreateIterator() { return TWalk{this}; }
	const V& FindChecked(const K& Key) const { return *Find(Key); }
	V& FindChecked(const K& Key) { return *Find(Key); }
	V FindRef(const K& Key) const
	{
		const V* F = Find(Key);
		return F ? *F : V();
	}
	bool RemoveAndCopyValue(const K& Key, V& O)
	{
		V* F = Find(Key);
		if (!F) return false;
		O = *F;
		Remove(Key);
		return true;
	}
	int32 Remove(const K& Key)
	{
		auto I = At.find(Key);
		if (I == At.end()) return 0;
		const size_t P = I->second;
		At.erase(I);
		D.erase(D.begin() + P);
		for (auto& E : At)
			if (E.second > P) --E.second;
		return 1;
	}
	void Empty(int32 = 0) { Reset(); }
	bool IsEmpty() const { return D.empty(); }
	void Reserve(int32) {}
	void Reset()
	{
		D.clear();
		At.clear();
	}
	auto begin() { return D.begin(); }
	auto end() { return D.end(); }
	auto begin() const { return D.begin(); }
	auto end() const { return D.end(); }
};
// (keeps the order things were added in, as TMap above)
template <class K> struct DefaultKeyFuncs
{
};
template <int N> struct TInlineSetAllocator
{
};
struct FDefaultSetAllocator
{
};
template <class K, class Funcs = DefaultKeyFuncs<K>, class Where = FDefaultSetAllocator> struct TSet
{
	std::vector<K> D;
	std::map<K, size_t, typename TKeyLess<K>::T> At;
	TSet() {}
	TSet(std::initializer_list<K> L)
	{
		for (const K& V : L) Add(V);
	}
	explicit TSet(const TArray<K>& L) { Append(L); }
	explicit TSet(TArray<K>&& L) { Append(L); }
	void Add(const K& V)
	{
		if (At.emplace(V, D.size()).second) D.push_back(V);
	}
	void Add(const K& V, bool* bWas)
	{
		const bool b = Contains(V);
		Add(V);
		if (bWas) *bWas = b;
	}
	template <class... A> void Emplace(A&&... a) { Add(K(std::forward<A>(a)...)); }
	template <class L> void Append(const L& O)
	{
		for (const K& V : O) Add(V);
	}
	bool Contains(const K& V) const { return At.count(V) > 0; }
	const K* Find(const K& V) const
	{
		auto I = At.find(V);
		return I == At.end() ? nullptr : &D[I->second];
	}
	int32 Remove(const K& V)
	{
		auto I = At.find(V);
		if (I == At.end()) return 0;
		const size_t P = I->second;
		At.erase(I);
		D.erase(D.begin() + P);
		for (auto& E : At)
			if (E.second > P) --E.second;
		return 1;
	}
	TArray<K> Array() const
	{
		TArray<K> O;
		for (const K& V : D) O.Add(V);
		return O;
	}
	template <class F> void Sort(F f)
	{
		std::stable_sort(D.begin(), D.end(), f);
		for (size_t I = 0; I < D.size(); ++I) At[D[I]] = I;
	}
	int32 Num() const { return (int32)D.size(); }
	bool IsEmpty() const { return D.empty(); }
	void Reserve(int32) {}
	void Empty(int32 = 0) { Reset(); }
	void Reset()
	{
		D.clear();
		At.clear();
	}
	TSet Difference(const TSet& O) const
	{
		TSet R;
		for (const K& V : D)
			if (!O.Contains(V)) R.Add(V);
		return R;
	}
	TSet Intersect(const TSet& O) const
	{
		TSet R;
		for (const K& V : D)
			if (O.Contains(V)) R.Add(V);
		return R;
	}
	TSet Union(const TSet& O) const
	{
		TSet R = *this;
		R.Append(O);
		return R;
	}
	bool Includes(const TSet& O) const
	{
		for (const K& V : O)
			if (!Contains(V)) return false;
		return true;
	}
	bool operator==(const TSet& O) const { return Num() == O.Num() && Includes(O); }
	auto begin() const { return D.begin(); }
	auto end() const { return D.end(); }
};
