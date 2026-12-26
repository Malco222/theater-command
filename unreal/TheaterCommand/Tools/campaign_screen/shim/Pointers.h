#pragma once
template <class T> struct TFunction;
template <class R, class... A> struct TFunction<R(A...)> : std::function<R(A...)>
{
	using B = std::function<R(A...)>;
	using B::B;
	TFunction() {}
	TFunction(std::nullptr_t) {}
	bool IsSet() const { return (bool)static_cast<const B&>(*this); }
	void Reset() { *this = TFunction(); }
};
template <class T> using TFunctionRef = TFunction<T>;
template <class T> using TUniqueFunction = TFunction<T>;
enum class ESPMode
{
	NotThreadSafe,
	ThreadSafe
};
template <class T, ESPMode M = ESPMode::ThreadSafe> struct TSharedPtr;
template <class T, ESPMode M = ESPMode::ThreadSafe> struct TWeakPtr;
template <class T, ESPMode M = ESPMode::ThreadSafe> struct TSharedRef
{
	std::shared_ptr<T> P;
	TSharedRef(const std::shared_ptr<T>& A) : P(A) {}
	template <class U, class = std::enable_if_t<std::is_convertible_v<U*, T*>>> TSharedRef(const TSharedRef<U, M>& A) : P(A.P) {}
	T& Get() const { return *P; }
	T* operator->() const { return P.get(); }
	T& operator*() const { return *P; }
	bool operator==(const TSharedRef& O) const { return P == O.P; }
	bool operator!=(const TSharedRef& O) const { return P != O.P; }
	bool operator<(const TSharedRef& O) const { return P < O.P; }
	TWeakPtr<T, M> ToWeakPtr() const;
	TSharedPtr<T, M> ToSharedPtr() const { return *this; }
	int32 GetSharedReferenceCount() const { return (int32)P.use_count(); }
};
template <class T, ESPMode M> struct TSharedPtr
{
	std::shared_ptr<T> P;
	TSharedPtr() {}
	TSharedPtr(std::nullptr_t) {}
	TSharedPtr(const std::shared_ptr<T>& A) : P(A) {}
	template <class U, class = std::enable_if_t<std::is_convertible_v<U*, T*>>> TSharedPtr(const TSharedPtr<U, M>& A) : P(A.P) {}
	template <class U, class = std::enable_if_t<std::is_convertible_v<U*, T*>>> TSharedPtr(const TSharedRef<U, M>& A) : P(A.P) {}
	T* Get() const { return P.get(); }
	T* operator->() const { return P.get(); }
	std::add_lvalue_reference_t<T> operator*() const { return *P; }
	explicit operator bool() const { return (bool)P; }
	bool IsValid() const { return (bool)P; }
	void Reset() { P.reset(); }
	TSharedRef<T, M> ToSharedRef() const { return TSharedRef<T, M>(P); }
	bool IsUnique() const { return P.use_count() == 1; }
	int32 GetSharedReferenceCount() const { return (int32)P.use_count(); }
	template <class U> bool operator==(const TSharedPtr<U, M>& O) const { return P == O.P; }
	template <class U> bool operator!=(const TSharedPtr<U, M>& O) const { return P != O.P; }
	template <class U> bool operator==(const TSharedRef<U, M>& O) const { return P == O.P; }
	template <class U> bool operator!=(const TSharedRef<U, M>& O) const { return P != O.P; }
	bool operator==(std::nullptr_t) const { return !P; }
	bool operator!=(std::nullptr_t) const { return (bool)P; }
	bool operator<(const TSharedPtr& O) const { return P < O.P; }
};
template <class T, ESPMode M> struct TWeakPtr
{
	std::weak_ptr<T> P;
	TWeakPtr() {}
	TWeakPtr(std::nullptr_t) {}
	template <class U, class = std::enable_if_t<std::is_convertible_v<U*, T*>>> TWeakPtr(const TSharedPtr<U, M>& A) : P(A.P) {}
	template <class U, class = std::enable_if_t<std::is_convertible_v<U*, T*>>> TWeakPtr(const TSharedRef<U, M>& A) : P(A.P) {}
	template <class U, class = std::enable_if_t<std::is_convertible_v<U*, T*>>> TWeakPtr(const TWeakPtr<U, M>& A) : P(A.P) {}
	TSharedPtr<T, M> Pin() const { return TSharedPtr<T, M>(P.lock()); }
	bool IsValid() const { return !P.expired(); }
	void Reset() { P.reset(); }
	bool operator==(const TWeakPtr& O) const { return P.lock() == O.P.lock(); }
	template <class U> bool operator==(const TSharedPtr<U, M>& O) const { return P.lock() == O.P; }
	bool HasSameObject(const void* O) const { return P.lock().get() == O; }
};
template <class T, ESPMode M> TWeakPtr<T, M> TSharedRef<T, M>::ToWeakPtr() const { return TWeakPtr<T, M>(*this); }
template <class T, ESPMode M> uint32 GetTypeHash(const TSharedPtr<T, M>& A) { return (uint32)(size_t)A.Get(); }
template <class T, ESPMode M = ESPMode::ThreadSafe> struct TSharedFromThis : std::enable_shared_from_this<T>
{
	TSharedRef<T, M> AsShared() { return TSharedRef<T, M>(this->shared_from_this()); }
	TSharedRef<const T, M> AsShared() const { return TSharedRef<const T, M>(this->shared_from_this()); }
	TWeakPtr<T, M> AsWeak() { return TWeakPtr<T, M>(AsShared()); }
	template <class O> static TSharedRef<O, M> SharedThis(O* Me) { return TSharedRef<O, M>(std::static_pointer_cast<O>(Me->shared_from_this())); }
	template <class O> static TSharedRef<const O, M> SharedThis(const O* Me) { return TSharedRef<const O, M>(std::static_pointer_cast<const O>(Me->shared_from_this())); }
	bool DoesSharedInstanceExist() const { return !this->weak_from_this().expired(); }
};
template <class T, ESPMode M = ESPMode::ThreadSafe, class... A> TSharedRef<T, M> MakeShared(A&&... V) { return TSharedRef<T, M>(std::make_shared<T>(std::forward<A>(V)...)); }
template <class T> TSharedPtr<T> MakeShareable(T* P) { return TSharedPtr<T>(std::shared_ptr<T>(P)); }
template <class T, class D> TSharedPtr<T> MakeShareable(T* P, D Del) { return TSharedPtr<T>(std::shared_ptr<T>(P, Del)); }
template <class T, class U, ESPMode M> TSharedPtr<T, M> StaticCastSharedPtr(const TSharedPtr<U, M>& A) { return TSharedPtr<T, M>(std::static_pointer_cast<T>(A.P)); }
template <class T, class U, ESPMode M> TSharedRef<T, M> StaticCastSharedRef(const TSharedRef<U, M>& A) { return TSharedRef<T, M>(std::static_pointer_cast<T>(A.P)); }
template <class T, class U, ESPMode M> TSharedPtr<T, M> ConstCastSharedPtr(const TSharedPtr<U, M>& A) { return TSharedPtr<T, M>(std::const_pointer_cast<T>(A.P)); }
template <class T, class U, ESPMode M> TSharedRef<T, M> ConstCastSharedRef(const TSharedRef<U, M>& A) { return TSharedRef<T, M>(std::const_pointer_cast<T>(A.P)); }
template <class T, class D = std::default_delete<T>> struct TUniquePtr : std::unique_ptr<T, D>
{
	using std::unique_ptr<T, D>::unique_ptr;
	TUniquePtr() {}
	TUniquePtr(std::unique_ptr<T, D>&& A) : std::unique_ptr<T, D>(std::move(A)) {}
	T* Get() const { return this->get(); }
	bool IsValid() const { return this->get() != nullptr; }
	void Reset(T* A = nullptr) { this->reset(A); }
	T* Release() { return this->release(); }
};
template <class T, class... A> TUniquePtr<T> MakeUnique(A&&... V) { return TUniquePtr<T>(new T(std::forward<A>(V)...)); }
struct FNullOpt {};
inline constexpr FNullOpt NullOpt;
template <class T> struct TOptional : std::optional<T>
{
	using std::optional<T>::optional;
	TOptional() {}
	TOptional(FNullOpt) {}
	template <class U = T, class = std::enable_if_t<std::is_convertible_v<U, T>>> TOptional(U&& V) : std::optional<T>(std::forward<U>(V)) {}
	bool IsSet() const { return this->has_value(); }
	T& GetValue() { return this->value(); }
	const T& GetValue() const { return this->value(); }
	T Get(const T& D) const { return this->value_or(D); }
	void Reset() { this->reset(); }
	template <class... A> T& Emplace(A&&... V) { return this->emplace(std::forward<A>(V)...); }
};
enum class EQueueMode
{
	Spsc,
	Mpsc
};
template <class T, EQueueMode M = EQueueMode::Spsc> struct TQueue
{
	std::deque<T> D;
	std::mutex G;
	bool Enqueue(const T& V)
	{
		std::lock_guard<std::mutex> L(G);
		D.push_back(V);
		return true;
	}
	bool Dequeue(T& V)
	{
		std::lock_guard<std::mutex> L(G);
		if (D.empty()) return false;
		V = D.front();
		D.pop_front();
		return true;
	}
	bool IsEmpty() const { return D.empty(); }
	void Empty() { D.clear(); }
};
// ---- delegates ----
struct FDelegateHandle
{
	int32 Id = 0;
	bool IsValid() const { return Id != 0; }
	void Reset() { Id = 0; }
};
template <class S> struct TDelegate;
template <class R, class... A> struct TDelegate<R(A...)>
{
	std::function<R(A...)> F;
	TDelegate() {}
	bool IsBound() const { return (bool)F; }
	void Unbind() { F = nullptr; }
	R Execute(A... V) const { return F(V...); }
	R operator()(A... V) const { return F(V...); }
	bool ExecuteIfBound(A... V) const
	{
		if (!F) return false;
		F(V...);
		return true;
	}
	template <class... X> static TDelegate CreateStatic(R (*Fn)(A..., X...), X... E)
	{
		return CreateLambda([Fn, E...](A... V) -> R { return Fn(V..., E...); });
	}
	template <class L, class... X> static TDelegate CreateLambda(L Fn, X... E)
	{
		TDelegate D;
		D.F = [Fn, E...](A... V) mutable -> R { return Fn(V..., E...); };
		return D;
	}
	template <class C, class O, class... P, class... X> static TDelegate CreateRaw(O* Me, R (C::*M)(P...), X... E)
	{
		return CreateLambda([Me, M, E...](A... V) -> R { return (Me->*M)(V..., E...); });
	}
	template <class C, class O, class... P, class... X> static TDelegate CreateRaw(const O* Me, R (C::*M)(P...) const, X... E)
	{
		return CreateLambda([Me, M, E...](A... V) -> R { return (Me->*M)(V..., E...); });
	}
	template <class O, class Q, class... X> static TDelegate CreateSP(O* Me, Q M, X... E) { return CreateRaw(Me, M, E...); }
	template <class O, ESPMode Mo, class Q, class... X> static TDelegate CreateSP(const TSharedRef<O, Mo>& Me, Q M, X... E) { return CreateRaw(&Me.Get(), M, E...); }
	template <class O, class Q, class... X> static TDelegate CreateUObject(O* Me, Q M, X... E) { return CreateRaw(Me, M, E...); }
	template <class L, class... X> static TDelegate CreateWeakLambda(const void*, L Fn, X... E) { return CreateLambda(Fn, E...); }
	template <class L, class... X> void BindLambda(L Fn, X... E) { *this = CreateLambda(Fn, E...); }
	template <class... X> void BindRaw(X... E) { *this = CreateRaw(E...); }
	template <class... X> void BindSP(X... E) { *this = CreateSP(E...); }
	template <class... X> void BindUObject(X... E) { *this = CreateUObject(E...); }
};
template <class... A> struct TMulticastDelegate
{
	std::map<int32, std::function<void(A...)>> L;
	int32 Next = 0;
	template <class F> FDelegateHandle AddLambda(F Fn)
	{
		L[++Next] = Fn;
		return {Next};
	}
	template <class O, class C> FDelegateHandle AddRaw(O* Me, void (C::*M)(A...)) { return AddLambda([Me, M](A... V) { (Me->*M)(V...); }); }
	template <class O, class C> FDelegateHandle AddUObject(O* Me, void (C::*M)(A...)) { return AddRaw(Me, M); }
	template <class O, class C> FDelegateHandle AddSP(O* Me, void (C::*M)(A...)) { return AddRaw(Me, M); }
	template <class F> FDelegateHandle AddWeakLambda(const void*, F Fn) { return AddLambda(Fn); }
	FDelegateHandle Add(const TDelegate<void(A...)>& D) { return AddLambda(D.F); }
	void Remove(FDelegateHandle H) { L.erase(H.Id); }
	bool IsBound() const { return !L.empty(); }
	void Clear() { L.clear(); }
	void Broadcast(A... V) const
	{
		auto All = L;
		for (auto& E : All) E.second(V...);
	}
};
#define DECLARE_DELEGATE(N) typedef TDelegate<void()> N;
#define DECLARE_DELEGATE_OneParam(N, A) typedef TDelegate<void(A)> N;
#define DECLARE_DELEGATE_TwoParams(N, A, B) typedef TDelegate<void(A, B)> N;
#define DECLARE_DELEGATE_ThreeParams(N, A, B, C) typedef TDelegate<void(A, B, C)> N;
#define DECLARE_DELEGATE_RetVal(R, N) typedef TDelegate<R()> N;
#define DECLARE_DELEGATE_RetVal_OneParam(R, N, A) typedef TDelegate<R(A)> N;
#define DECLARE_DELEGATE_RetVal_TwoParams(R, N, A, B) typedef TDelegate<R(A, B)> N;
#define DECLARE_MULTICAST_DELEGATE(N) typedef TMulticastDelegate<> N;
#define DECLARE_MULTICAST_DELEGATE_OneParam(N, A) typedef TMulticastDelegate<A> N;
#define DECLARE_MULTICAST_DELEGATE_TwoParams(N, A, B) typedef TMulticastDelegate<A, B> N;
typedef TDelegate<void()> FSimpleDelegate;
typedef TDelegate<void()> FTimerDelegate;
typedef TDelegate<bool(float)> FTickerDelegate;
typedef TMulticastDelegate<> FSimpleMulticastDelegate;
