// A stand-in for Unreal's basic types, enough to compile the campaign's own screens (CampaignHUD, the session, the player
// controller) in the cloud and to draw them there: text, lists, arithmetic, files and threads. Not the engine. Slate.h has
// the widgets, Things.h the objects and actors, Json.h the reader and writer; gen.py writes the headers that forward to
// these.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <deque>
#include <fstream>
#include <functional>
#include <future>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <vector>
#include <strings.h>
typedef int8_t int8;
typedef int16_t int16;
typedef int32_t int32;
typedef int64_t int64;
typedef uint8_t uint8;
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef uint64_t uint64;
typedef size_t SIZE_T;
typedef intptr_t PTRINT;
typedef uintptr_t UPTRINT;
typedef wchar_t TCHAR;
typedef std::nullptr_t TYPE_OF_NULLPTR;
#define TEXT_(x) L##x
#define TEXT(x) TEXT_(x)
#define TEXTVIEW(x) FStringView(TEXT(x))
#define INDEX_NONE (-1)
#define MAX_int32 0x7fffffff
#define MIN_int32 (-0x7fffffff - 1)
#define MAX_uint32 0xffffffffu
#define MAX_uint8 0xffu
#define MAX_int64 0x7fffffffffffffffll
#define MIN_int64 (-0x7fffffffffffffffll - 1)
#define MAX_uint64 0xffffffffffffffffull
#define MAX_flt 3.402823466e+38F
#define MAX_dbl 1.7976931348623158e+308
#define UE_MAX_FLT 3.402823466e+38F
#define UE_PI 3.1415926535897932
#define PI 3.1415926535897932f
#define UE_DOUBLE_PI 3.14159265358979323846
#define UE_DOUBLE_TWO_PI 6.283185307179586476925286766559
#define UE_DOUBLE_SMALL_NUMBER 1.e-8
#define UE_DOUBLE_KINDA_SMALL_NUMBER 1.e-4
#define UE_TWO_PI 6.28318530717958647692
#define UE_SMALL_NUMBER 1.e-8f
#define UE_KINDA_SMALL_NUMBER 1.e-4f
#define SMALL_NUMBER 1.e-8f
#define KINDA_SMALL_NUMBER 1.e-4f
#define UE_BIG_NUMBER 3.4e+38f
#define BIG_NUMBER 3.4e+38f
#define UE_ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define ARRAY_COUNT(a) UE_ARRAY_COUNT(a)
#define FORCEINLINE inline
#define UE_JOIN2(a, b) a##b
#define UE_JOIN(a, b) UE_JOIN2(a, b)
#define FORCENOINLINE
#define RESTRICT
#define UE_NODISCARD
#define check(x) assert_(!!(x), #x, __FILE__, __LINE__)
#define checkf(x, ...) assert_(!!(x), #x, __FILE__, __LINE__)
#define verify(x) assert_(!!(x), #x, __FILE__, __LINE__)
#define checkSlow(x)
#define checkNoEntry() assert_(false, "no entry", __FILE__, __LINE__)
#define ensure(x) (x)
#define ensureMsgf(x, ...) (x)
inline void assert_(bool b, const char* W, const char* F, int L)
{
	if (!b)
	{
		fprintf(stderr, "CHECK FAILED %s (%s:%d)\n", W, F, L);
		abort();
	}
}
#define UE_BUILD_SHIPPING 0
#define UE_BUILD_TEST 0
#define UE_BUILD_DEBUG 0
#define WITH_EDITOR 0
#define PLATFORM_MAC 0
#define PLATFORM_WINDOWS 0
#define PLATFORM_LINUX 1
#define PLATFORM_APPLE 0
#define PLATFORM_CPU_X86_FAMILY 1
#define PLATFORM_ENABLE_VECTORINTRINSICS 0
#define TRACE_CPUPROFILER_EVENT_SCOPE(...)
#define TRACE_CPUPROFILER_EVENT_SCOPE_TEXT(...)
#define QUICK_SCOPE_CYCLE_COUNTER(...)
#define SCOPED_NAMED_EVENT(...)
#define CSV_SCOPED_TIMING_STAT(...)
#define CSV_DEFINE_CATEGORY(...)
#define CSV_DECLARE_CATEGORY_EXTERN(...)
#define CSV_DECLARE_CATEGORY_MODULE_EXTERN(...)
#define CSV_CUSTOM_STAT(...)
#define PRAGMA_DISABLE_DEPRECATION_WARNINGS
#define PRAGMA_ENABLE_DEPRECATION_WARNINGS
#define UE_NONCOPYABLE(T)                                                                                                                                      \
	T(const T&) = delete;                                                                                                                                      \
	T& operator=(const T&) = delete;
#define ENUM_CLASS_FLAGS(E)                                                                                                                                    \
	inline E operator|(E A, E B) { return (E)((std::underlying_type_t<E>)A | (std::underlying_type_t<E>)B); }                                                  \
	inline E operator&(E A, E B) { return (E)((std::underlying_type_t<E>)A & (std::underlying_type_t<E>)B); }                                                  \
	inline E& operator|=(E& A, E B) { return A = A | B; }
enum EForceInit
{
	ForceInit,
	ForceInitToZero
};
enum ENoInit
{
	NoInit
};
enum class EAllowShrinking
{
	No,
	Yes
};
template <class T> typename std::remove_reference<T>::type&& MoveTemp(T&& V) { return static_cast<typename std::remove_reference<T>::type&&>(V); }
template <class T> T&& Forward(std::remove_reference_t<T>& V) { return static_cast<T&&>(V); }
template <class T> constexpr bool EnumHasAnyFlags(T A, T B) { return ((std::underlying_type_t<T>)A & (std::underlying_type_t<T>)B) != 0; }
template <class T> constexpr bool EnumHasAllFlags(T A, T B) { return ((std::underlying_type_t<T>)A & (std::underlying_type_t<T>)B) == (std::underlying_type_t<T>)B; }
template <class T> void Swap(T& A, T& B) { std::swap(A, B); }
template <class T> T CopyTemp(const T& V) { return V; }
template <class T> constexpr std::underlying_type_t<T> ToUnderlying(T V) { return (std::underlying_type_t<T>)V; }
template <class T> struct TNumericLimits
{
	static constexpr T Max() { return std::numeric_limits<T>::max(); }
	static constexpr T Min() { return std::numeric_limits<T>::min(); }
	static constexpr T Lowest() { return std::numeric_limits<T>::lowest(); }
};
template <class A, class B> struct TIsSame { static constexpr bool Value = std::is_same_v<A, B>; };
template <class A> using TDecay = std::decay<A>;
#include "Lists.h"
#include "Words.h"
#include "Maps.h"
#include "Pointers.h"
#include "Maths.h"
#include "Platform.h"
#include "Objects.h"
