// A small stand-in for a part of Unreal, only to compile and run our own code without the engine. Written from the public documentation of its names.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
#include <climits>
#include <cstring>
#include <chrono>
#include <deque>
#include <set>
#include <limits>
using int8 = int8_t; using uint8 = uint8_t; using int16 = int16_t; using uint16 = uint16_t; using int32 = int32_t; using uint32 = uint32_t; using int64 = long long; using uint64 = unsigned long long;
using UPTRINT = uintptr_t; using TCHAR = char; using ANSICHAR = char;
#define TEXT(x) x
#define UTF8_TO_TCHAR(x) (x)
#define TCHAR_TO_UTF8(x) (x)
#define MAX_int32 INT32_MAX
#define MAX_uint32 UINT32_MAX
#define INDEX_NONE (-1)
#define PI 3.1415926535897932f
#define UE_PI 3.1415926535897932f
#define UE_DOUBLE_PI 3.141592653589793238462643383279502884
#define UE_DOUBLE_TWO_PI 6.28318530717958647692
#define UE_DOUBLE_HALF_PI 1.57079632679489661923
#define UE_KINDA_SMALL_NUMBER 1e-4f
#define UE_ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define UE_LOG(c, v, f, ...) std::printf(f "\n", ##__VA_ARGS__)
#define UPROPERTY(...)
#define UFUNCTION(...)
#define UCLASS(...)
#define USTRUCT(...)
#define GENERATED_BODY()
#define FORCEINLINE inline
template <class T> T &&MoveTemp(T &t) { return static_cast<T &&>(t); }
template <class T> void Swap(T &a, T &b) { std::swap(a, b); }
enum EForceInit { ForceInit };
enum class EAllowShrinking { No, Yes };
struct FMath {
	template <class A, class B> requires (std::is_floating_point_v<A> && std::is_floating_point_v<B>) static auto Max(A a, B b) { using C = std::common_type_t<A, B>; static_assert(std::is_same_v<A, B> || std::is_convertible_v<A, B>); return C(a) > C(b) ? C(a) : C(b); }
	template <class A, class B> requires (std::is_floating_point_v<A> && std::is_floating_point_v<B>) static auto Min(A a, B b) { using C = std::common_type_t<A, B>; return C(a) < C(b) ? C(a) : C(b); }
	template <class T> static T Max(T a, T b) { return a > b ? a : b; }
	template <class T> static T Min(T a, T b) { return a < b ? a : b; }
	template <class T> static T Max3(T a, T b, T c) { return Max(Max(a, b), c); }
	template <class T, class L, class H> requires (std::is_floating_point_v<T> && std::is_floating_point_v<L> && std::is_floating_point_v<H>) static auto Clamp(T v, L l, H h) { using C = std::common_type_t<T, L, H>; return C(v) < C(l) ? C(l) : C(v) > C(h) ? C(h) : C(v); }
	template <class T> static T Clamp(T v, T l, T h) { return v < l ? l : v > h ? h : v; }
	template <class T> static T Abs(T v) { return v < 0 ? -v : v; }
	template <class T> static T Square(T v) { return v * v; }
	template <class T> static auto Sqrt(T v) { return std::sqrt(v); }
	template <class T> static auto Sin(T v) { return std::sin(v); }
	template <class T> static auto Cos(T v) { return std::cos(v); }
	template <class T> static auto Tan(T v) { return std::tan(v); }
	template <class T> static auto Acos(T v) { return std::acos(v); }
	template <class T> static auto Exp(T v) { return std::exp(v); }
	template <class T> static auto Floor(T v) { return std::floor(v); }
	static double FloorToDouble(double v) { return std::floor(v); }
	template <class A, class B> static auto Atan2(A a, B b) { return std::atan2(a, b); }
	template <class A, class B> static auto Pow(A a, B b) { return std::pow(a, b); }
	template <class A, class B> static auto Fmod(A a, B b) { return std::fmod(a, b); }
	template <class T> static int32 FloorToInt(T v) { return int32(std::floor(v)); }
	template <class T> static int32 FloorToInt32(T v) { return int32(std::floor(v)); }
	template <class T> static int32 CeilToInt(T v) { return int32(std::ceil(v)); }
	template <class T> static int32 CeilToInt32(T v) { return int32(std::ceil(v)); }
	template <class T> static int32 RoundToInt(T v) { return int32(std::floor(v + T(0.5))); }
	template <class T> static int32 RoundToInt32(T v) { return int32(std::floor(v + T(0.5))); }
	template <class T> static T DivideAndRoundUp(T a, T b) { return (a + b - 1) / b; }
	template <class A, class B, class C> static auto Lerp(A a, B b, C c) { return a + (b - a) * c; }
	template <class T> static T SmoothStep(T a, T b, T x) { if (x < a) return 0; if (x >= b) return 1; const T f = (x - a) / (b - a); return f * f * (T(3) - T(2) * f); }
	template <class T> static T RadiansToDegrees(T v) { return v * T(57.29577951308232); }
	template <class T> static T DegreesToRadians(T v) { return v / T(57.29577951308232); }
	static float FInterpConstantTo(float c, float t, float d, float s) { const float x = t - c; return c + Clamp(x, -s * d, s * d); }
	static float FInterpTo(float c, float t, float d, float s) { return c + (t - c) * Clamp(d * s, 0.f, 1.f); }
	static float FRand() { return float(std::rand()) / float(RAND_MAX); }
	template <class A, class B> static auto FRandRange(A a, B b) { return a + (b - a) * FRand(); }
	static int32 RandRange(int32 a, int32 b) { return a + std::rand() % (b - a + 1); }
	template <class T> static bool IsNearlyZero(T v, T e = T(1e-8)) { return std::abs(v) < e; }
};
inline uint32 HashCombineFast(uint32 a, uint32 b) { return a ^ (b + 0x9e3779b9 + (a << 6) + (a >> 2)); }
inline uint32 HashCombine(uint32 a, uint32 b) { return HashCombineFast(a, b); }
template <class T> requires std::is_arithmetic_v<T> || std::is_enum_v<T> uint32 GetTypeHash(T v) { return uint32(std::hash<T>()(v) * 2654435761u >> 3); }

template <class T> struct TVec2;
template <class T> struct TVec {
	T X = 0, Y = 0, Z = 0;
	TVec() = default; explicit TVec(EForceInit) {} explicit TVec(T v) : X(v), Y(v), Z(v) {} TVec(T x, T y, T z) : X(x), Y(y), Z(z) {}
	template <class U> explicit TVec(const TVec<U> &o) : X(T(o.X)), Y(T(o.Y)), Z(T(o.Z)) {}
	explicit TVec(const TVec2<T> &o, T z = 0);
	static const TVec ZeroVector, UpVector, OneVector;
	TVec operator+(const TVec &o) const { return {X + o.X, Y + o.Y, Z + o.Z}; } TVec operator-(const TVec &o) const { return {X - o.X, Y - o.Y, Z - o.Z}; } TVec operator-() const { return {-X, -Y, -Z}; }
	TVec operator*(T s) const { return {X * s, Y * s, Z * s}; } TVec operator*(const TVec &o) const { return {X * o.X, Y * o.Y, Z * o.Z}; } TVec operator/(T s) const { return {X / s, Y / s, Z / s}; }
	friend TVec operator*(T s, const TVec &v) { return v * s; }
	TVec &operator+=(const TVec &o) { X += o.X; Y += o.Y; Z += o.Z; return *this; } TVec &operator-=(const TVec &o) { X -= o.X; Y -= o.Y; Z -= o.Z; return *this; } TVec &operator*=(T s) { X *= s; Y *= s; Z *= s; return *this; }
	T operator|(const TVec &o) const { return X * o.X + Y * o.Y + Z * o.Z; } TVec operator^(const TVec &o) const { return {Y * o.Z - Z * o.Y, Z * o.X - X * o.Z, X * o.Y - Y * o.X}; }
	bool operator==(const TVec &) const = default;
	static T DotProduct(const TVec &a, const TVec &b) { return a | b; } static TVec CrossProduct(const TVec &a, const TVec &b) { return a ^ b; }
	T Length() const { return std::sqrt(*this | *this); } T Size() const { return Length(); } T Size2D() const { return std::sqrt(X * X + Y * Y); } T SizeSquared() const { return *this | *this; }
	static T Dist(const TVec &a, const TVec &b) { return (a - b).Length(); } static T Distance(const TVec &a, const TVec &b) { return (a - b).Length(); } static T DistSquared(const TVec &a, const TVec &b) { return (a - b) | (a - b); } static T Dist2D(const TVec &a, const TVec &b) { return (a - b).Size2D(); }
	TVec GetSafeNormal(T e = T(1e-8), const TVec &z = TVec()) const { const T l = *this | *this; return l < e ? z : *this / std::sqrt(l); } TVec GetUnsafeNormal() const { return *this / Length(); }
	bool Equals(const TVec &o, T e = T(1e-4)) const { return std::abs(X - o.X) <= e && std::abs(Y - o.Y) <= e && std::abs(Z - o.Z) <= e; }
};
template <class T> const TVec<T> TVec<T>::ZeroVector{}; template <class T> const TVec<T> TVec<T>::UpVector{0, 0, 1}; template <class T> const TVec<T> TVec<T>::OneVector{1, 1, 1};
template <class T> struct TVec2 {
	T X = 0, Y = 0;
	TVec2() = default; TVec2(T x, T y) : X(x), Y(y) {} explicit TVec2(EForceInit) {} explicit TVec2(const TVec<T> &v) : X(v.X), Y(v.Y) {}
	template <class U> explicit TVec2(const TVec2<U> &o) : X(T(o.X)), Y(T(o.Y)) {}
	static const TVec2 ZeroVector;
	TVec2 operator+(const TVec2 &o) const { return {X + o.X, Y + o.Y}; } TVec2 operator-(const TVec2 &o) const { return {X - o.X, Y - o.Y}; } TVec2 operator*(T s) const { return {X * s, Y * s}; } TVec2 operator/(T s) const { return {X / s, Y / s}; }
	TVec2 operator-(T s) const { return {X - s, Y - s}; } TVec2 operator+(T s) const { return {X + s, Y + s}; }
	T operator|(const TVec2 &o) const { return X * o.X + Y * o.Y; } bool operator==(const TVec2 &) const = default;
	T Length() const { return std::sqrt(X * X + Y * Y); } T Size() const { return Length(); } T SizeSquared() const { return X * X + Y * Y; }
	static T Distance(const TVec2 &a, const TVec2 &b) { return (a - b).Length(); } static T DistSquared(const TVec2 &a, const TVec2 &b) { return (a - b).SizeSquared(); } static T DotProduct(const TVec2 &a, const TVec2 &b) { return a | b; }
	TVec2 GetSafeNormal() const { const T l = Length(); return l < T(1e-8) ? TVec2() : *this / l; }
};
template <class T> const TVec2<T> TVec2<T>::ZeroVector{};
template <class T> TVec<T>::TVec(const TVec2<T> &o, T z) : X(o.X), Y(o.Y), Z(z) {}
using FVector = TVec<double>; using FVector3f = TVec<float>; using FVector2D = TVec2<double>; using FVector2f = TVec2<float>;
struct FVector4f { float X = 0, Y = 0, Z = 0, W = 0; };
template <class T> struct TIPoint { T X = 0, Y = 0; TIPoint() = default; TIPoint(T x, T y) : X(x), Y(y) {} bool operator==(const TIPoint &) const = default; };
using FIntPoint = TIPoint<int32>; inline uint32 GetTypeHash(const FIntPoint &p) { return HashCombineFast(uint32(p.X), uint32(p.Y)); }
struct FIntVector { int32 X, Y, Z; bool operator==(const FIntVector &) const = default; }; inline uint32 GetTypeHash(const FIntVector &p) { return HashCombineFast(HashCombineFast(uint32(p.X), uint32(p.Y)), uint32(p.Z)); }
struct FMatrix { FVector A[4]; FMatrix(FVector x, FVector y, FVector z, FVector o) : A{x, y, z, o} {} };
struct FRotator { double Pitch = 0, Yaw = 0, Roll = 0; FRotator() = default; FRotator(double p, double y, double r) : Pitch(p), Yaw(y), Roll(r) {} FVector Vector() const { return {1, 0, 0}; } };
struct FRotationMatrix { FRotator R; static FRotationMatrix MakeFromXZ(const FVector &, const FVector &) { return {}; } static FRotationMatrix MakeFromX(const FVector &) { return {}; } FRotator Rotator() const { return R; } };
/** Keeps the three axes, so that our tests get back exactly what our code gave. */
struct FQuat { FVector X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1}; FQuat() = default; explicit FQuat(const FMatrix &m) : X(m.A[0]), Y(m.A[1]), Z(m.A[2]) {} FQuat(FVector, double) {} static const FQuat Identity; bool operator==(const FQuat &) const = default; };
inline const FQuat FQuat::Identity{};
struct FTransform { FQuat Q; FVector T, S{1, 1, 1}; FTransform() = default; explicit FTransform(FVector t) : T(t) {} FTransform(FQuat q, FVector t, FVector s = {1, 1, 1}) : Q(q), T(t), S(s) {} FTransform(FRotator, FVector t, FVector s = {1, 1, 1}) : T(t), S(s) {} FVector GetLocation() const { return T; } FVector GetScale3D() const { return S; } FQuat GetRotation() const { return Q; } bool Equals(const FTransform &o, double e = 1e-4) const { return T.Equals(o.T, e) && S.Equals(o.S, e) && Q.X.Equals(o.Q.X, e) && Q.Y.Equals(o.Q.Y, e); } static const FTransform Identity; };
inline const FTransform FTransform::Identity{};
struct FColor { uint8 B = 0, G = 0, R = 0, A = 255; FColor() = default; FColor(uint8 r, uint8 g, uint8 b, uint8 a = 255) : B(b), G(g), R(r), A(a) {} static const FColor White; bool operator==(const FColor &) const = default; };
inline const FColor FColor::White{255, 255, 255};
struct FLinearColor { float R = 0, G = 0, B = 0, A = 1;  FLinearColor() = default; constexpr FLinearColor(float r, float g, float b, float a = 1) : R(r), G(g), B(b), A(a) {} FLinearColor(const FColor &c) : R(c.R / 255.f), G(c.G / 255.f), B(c.B / 255.f) {} FColor ToFColor(bool s) const { auto f = [s](float v) { v = FMath::Clamp(v, 0.f, 1.f); return uint8((s ? std::pow(v, 1 / 2.2f) : v) * 255 + .5f); }; return {f(R), f(G), f(B), f(A)}; } FColor ToFColorSRGB() const { return ToFColor(true); } static const FLinearColor White; FLinearColor operator*(float s) const { return {R * s, G * s, B * s, A * s}; }  FLinearColor operator-(const FLinearColor& o) const { return {R - o.R, G - o.G, B - o.B, A - o.A}; } FLinearColor operator+(const FLinearColor& o) const { return {R + o.R, G + o.G, B + o.B, A + o.A}; } };
inline const FLinearColor FLinearColor::White{1, 1, 1};
struct FDelegateHandle { bool IsValid() const { return false; } void Reset() {} };
struct FBox3f { FVector3f Min{1e30f, 1e30f, 1e30f}, Max{-1e30f, -1e30f, -1e30f}; FBox3f() = default; explicit FBox3f(EForceInit) {} FBox3f &operator+=(const FVector3f &p) { Min = {std::min(Min.X, p.X), std::min(Min.Y, p.Y), std::min(Min.Z, p.Z)}; Max = {std::max(Max.X, p.X), std::max(Max.Y, p.Y), std::max(Max.Z, p.Z)}; return *this; } };
struct FBox2D { FVector2D Min, Max; FBox2D() = default; FBox2D(FVector2D a, FVector2D b) : Min(a), Max(b) {} explicit FBox2D(EForceInit) {} FVector2D GetCenter() const { return (Min + Max) * .5; } bool IsInside(const FVector2D &p) const { return p.X > Min.X && p.X < Max.X && p.Y > Min.Y && p.Y < Max.Y; } double ComputeSquaredDistanceToPoint(const FVector2D &p) const { const double x = std::max({Min.X - p.X, 0.0, p.X - Max.X}), y = std::max({Min.Y - p.Y, 0.0, p.Y - Max.Y}); return x * x + y * y; } };
struct FBoxSphereBounds {};

template <class K, class V> struct TPair { K Key{}; V Value{}; TPair() = default; template <class A, class B> TPair(A &&a, B &&b) : Key(std::forward<A>(a)), Value(std::forward<B>(b)) {} bool operator==(const TPair &) const = default; };
template <int N> struct TInlineAllocator {}; struct FDefaultAllocator {};
template <class T, class A = FDefaultAllocator> class TArray {
public:
	using Store = std::conditional_t<std::is_same_v<T, bool>, std::deque<bool>, std::vector<T>>; Store v;
	TArray() = default; TArray(std::initializer_list<T> l) : v(l) {} template <class B> TArray(const TArray<T, B> &o) : v(o.v) {}
	int32 Num() const { return int32(v.size()); } bool IsEmpty() const { return v.empty(); } bool IsValidIndex(int32 i) const { return i >= 0 && i < Num(); }
	T &operator[](int32 i) { Check(i); return v[size_t(i)]; } const T &operator[](int32 i) const { Check(i); return v[size_t(i)]; } void Check(int32 i) const { if (i < 0 || i >= Num()) { std::printf("Array index %d of %d\n", i, Num()); std::abort(); } }
	int32 Add(const T &t) { v.push_back(t); return Num() - 1; } int32 Add(T &&t) { v.push_back(std::move(t)); return Num() - 1; } int32 AddUnique(const T &t) { int32 i = Find(t); return i >= 0 ? i : Add(t); }
	T &AddDefaulted_GetRef() { v.emplace_back(); return v.back(); } T &Add_GetRef(const T &t) { v.push_back(t); return v.back(); } template <class... X> int32 Emplace(X &&...x) { v.push_back(T(std::forward<X>(x)...)); return Num() - 1; }
	void Append(const TArray &o) { v.insert(v.end(), o.v.begin(), o.v.end()); } void Append(std::initializer_list<T> l) { v.insert(v.end(), l); }
	void Reset(int32 = 0) { v.clear(); } void Empty(int32 = 0) { v.clear(); } void Reserve(int32 n) { if constexpr (!std::is_same_v<T, bool>) v.reserve(size_t(n)); } void SetNum(int32 n) { v.resize(size_t(n)); } void SetNumZeroed(int32 n) { v.assign(size_t(n), T{}); } void Init(const T &t, int32 n) { v.assign(size_t(n), t); }
	T Pop(EAllowShrinking = EAllowShrinking::Yes) { T t = std::move(v.back()); v.pop_back(); return t; } T &Last(int32 i = 0) { return v[v.size() - 1 - size_t(i)]; } const T &Last(int32 i = 0) const { return v[v.size() - 1 - size_t(i)]; }
	void RemoveAt(int32 i, int32 n = 1) { v.erase(v.begin() + i, v.begin() + i + n); } void RemoveAtSwap(int32 i, EAllowShrinking = EAllowShrinking::Yes) { std::swap(v[size_t(i)], v.back()); v.pop_back(); } void Remove(const T &t) { v.erase(std::remove(v.begin(), v.end(), t), v.end()); } template <class F> void RemoveAll(F f) { v.erase(std::remove_if(v.begin(), v.end(), f), v.end()); }
	void Insert(const T &t, int32 i) { v.insert(v.begin() + i, t); }
	int32 Find(const T &t) const { for (int32 i = 0; i < Num(); i++) if (v[size_t(i)] == t) return i; return -1; } bool Contains(const T &t) const { return Find(t) >= 0; }
	template <class F> T *FindByPredicate(F f) { for (T &t : v) if (f(t)) return &t; return nullptr; } template <class F> const T *FindByPredicate(F f) const { for (const T &t : v) if (f(t)) return &t; return nullptr; } template <class F> int32 IndexOfByPredicate(F f) const { for (int32 i = 0; i < Num(); i++) if (f(v[size_t(i)])) return i; return -1; } template <class F> bool ContainsByPredicate(F f) const { return FindByPredicate(f) != nullptr; }
	template <class F> void Sort(F f) { std::sort(v.begin(), v.end(), f); } void Sort() { std::sort(v.begin(), v.end()); } T *GetData() { return v.data(); } const T *GetData() const { return v.data(); }
	auto begin() { return v.begin(); } auto end() { return v.end(); } auto begin() const { return v.begin(); } auto end() const { return v.end(); } bool operator==(const TArray &) const = default;
};
template <class K> struct RvHashOf { size_t operator()(const K &k) const { return GetTypeHash(k); } }; template <class T> struct RvHashOf<T *> { size_t operator()(T *p) const { return std::hash<T *>()(p); } };
template <class K, class V> class TMap {
public:
	using Pair = TPair<K, V>; std::vector<Pair> v; std::unordered_map<K, size_t, RvHashOf<K>> at;
	int32 Num() const { return int32(v.size()); } bool IsEmpty() const { return v.empty(); } void Empty(int32 = 0) { v.clear(); at.clear(); } void Reset() { Empty(); }
	V *Find(const K &k) { auto i = at.find(k); return i == at.end() ? nullptr : &v[i->second].Value; } const V *Find(const K &k) const { auto i = at.find(k); return i == at.end() ? nullptr : &v[i->second].Value; } bool Contains(const K &k) const { return at.contains(k); } V FindRef(const K &k) const { const V *p = Find(k); return p ? *p : V{}; }
	V &FindOrAdd(const K &k) { if (V *p = Find(k)) return *p; at[k] = v.size(); v.push_back(Pair(k, V{})); return v.back().Value; } V &FindOrAdd(const K &k, const V &d) { if (V *p = Find(k)) return *p; at[k] = v.size(); v.push_back(Pair(k, d)); return v.back().Value; }
	V &Add(const K &k, V x = V{}) { V &r = FindOrAdd(k); r = std::move(x); return r; } int32 Remove(const K &k) { auto i = at.find(k); if (i == at.end()) return 0; const size_t n = i->second; at.erase(i); if (n + 1 < v.size()) { v[n] = std::move(v.back()); at[v[n].Key] = n; } v.pop_back(); return 1; }
	bool RemoveAndCopyValue(const K &k, V &o) { V *p = Find(k); if (!p) return false; o = std::move(*p); Remove(k); return true; } V &operator[](const K &k) { return *Find(k); } const V &operator[](const K &k) const { return *Find(k); }
	auto begin() { return v.begin(); } auto end() { return v.end(); } auto begin() const { return v.begin(); } auto end() const { return v.end(); }
};
template <class K> class TSet {
public:
	std::vector<K> v; std::set<K> s; void Add(const K &k, bool *known = nullptr) { const bool fresh = s.insert(k).second; if (fresh) v.push_back(k); if (known) *known = !fresh; } bool Contains(const K &k) const { return s.contains(k); } int32 Num() const { return int32(v.size()); } bool IsEmpty() const { return v.empty(); } void Empty() { v.clear(); s.clear(); } void Reset() { Empty(); } int32 Remove(const K &k) { if (!s.erase(k)) return 0; v.erase(std::find(v.begin(), v.end(), k)); return 1; }
	auto begin() const { return v.begin(); } auto end() const { return v.end(); }
	struct TIterator { TSet &o; int32 i = 0; explicit operator bool() const { return i < o.Num(); } const K &operator*() const { return o.v[size_t(i)]; } TIterator &operator++() { ++i; return *this; } void RemoveCurrent() { o.Remove(K(o.v[size_t(i)])); --i; } }; TIterator CreateIterator() { return {*this}; }
};
class TBitArray_ { public: std::vector<bool> v; void Init(bool b, int32 n) { v.assign(size_t(n), b); } int32 Num() const { return int32(v.size()); } auto operator[](int32 i) { return v[size_t(i)]; } bool operator[](int32 i) const { return v[size_t(i)]; } }; template <class A = FDefaultAllocator> using TBitArray = TBitArray_;
enum class ESPMode { NotThreadSafe, ThreadSafe }; enum class EQueueMode { Spsc, Mpsc };
template <class T, ESPMode M = ESPMode::ThreadSafe> class TSharedPtr { public: std::shared_ptr<T> p; TSharedPtr() = default; TSharedPtr(std::nullptr_t) {} explicit TSharedPtr(T *t) : p(t) {} template <class D> TSharedPtr(T *t, D d) : p(t, d) {} TSharedPtr(std::shared_ptr<T> q) : p(std::move(q)) {} template <class U> requires std::is_convertible_v<U *, T *> TSharedPtr(const TSharedPtr<U, M> &o) : p(o.p) {} T *Get() const { return p.get(); } T *operator->() const { return p.get(); } T &operator*() const { return *p; } explicit operator bool() const { return bool(p); } bool IsValid() const { return bool(p); } void Reset() { p.reset(); } bool operator==(const TSharedPtr &o) const { return p == o.p; } bool operator==(std::nullptr_t) const { return !p; } };
template <class T, ESPMode M = ESPMode::ThreadSafe> using TSharedRef = TSharedPtr<T, M>;
template <class T, ESPMode M = ESPMode::ThreadSafe, class... A> TSharedPtr<T, M> MakeShared(A &&...a) { return TSharedPtr<T, M>(std::make_shared<T>(std::forward<A>(a)...)); }
template <class T> class TOptional { public: std::optional<T> o; TOptional() = default; TOptional(const T &t) : o(t) {} bool IsSet() const { return o.has_value(); } T &GetValue() { return *o; } const T &GetValue() const { return *o; } T &operator*() { return *o; } T *operator->() { return &*o; } const T *operator->() const { return &*o; } const T &operator*() const { return *o; } void Reset() { o.reset(); } explicit operator bool() const { return IsSet(); } TOptional &operator=(const T &t) { o = t; return *this; } void Emplace(const T &t) { o = t; } };
template <class T, EQueueMode M = EQueueMode::Spsc> class TQueue { public: std::deque<T> q; std::mutex m; bool Dequeue(T &t) { std::lock_guard g(m); if (q.empty()) return false; t = std::move(q.front()); q.pop_front(); return true; } void Enqueue(T t) { std::lock_guard g(m); q.push_back(std::move(t)); } };
template <class F> using TFunctionRef = std::function<F>; template <class F> using TFunction = std::function<F>; template <class T> using TObjectPtr = T *;
class FString { public: std::string s; FString() = default; FString(const char *c) : s(c ? c : "") {} FString(std::string t) : s(std::move(t)) {} int32 Len() const { return int32(s.size()); } bool IsEmpty() const { return s.empty(); } const char *operator*() const { return s.c_str(); } char operator[](int32 i) const { return s[size_t(i)]; } FString Left(int32 n) const { return s.substr(0, size_t(n)); } FString Mid(int32 a, int32 n = INT32_MAX) const { return s.substr(size_t(a), size_t(n)); } friend FString operator+(const FString &a, const FString &b) { return a.s + b.s; } FString &operator+=(const FString &o) { s += o.s; return *this; } bool operator==(const FString &) const = default; template <class... A> static FString Printf(const char *f, A... a) { char b[1024]; std::snprintf(b, sizeof b, f, a...); return b; } };
inline uint32 GetTypeHash(const FString &s) { return uint32(std::hash<std::string>()(s.s)); }
struct FText { FString s; static FText FromString(const FString &t) { return {t}; } };
struct FCommandLine { static inline std::string line; static const char *Get() { return line.c_str(); } };
struct FParse { static bool Param(const char *l, const char *n) { return (std::string(l) + " ").find(std::string("-") + n + " ") != std::string::npos; } template <class T> static bool Value(const char *l, const char *n, T &v) { const char *p = std::strstr(l, n); if (!p) return false; v = T(std::atof(p + std::strlen(n))); return true; } };
struct FCString { static const char *Strifind(const char *a, const char *b) { return std::strstr(a, b); } };
struct FPlatformTime { static double Seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); } };
struct FCriticalSection { std::mutex m; }; struct FScopeLock { std::lock_guard<std::mutex> g; explicit FScopeLock(FCriticalSection *c) : g(c->m) {} };
#include <cstring>
namespace UE::Tasks { enum class ETaskPriority { BackgroundNormal, BackgroundHigh, Normal }; template <class T> struct TTask { std::shared_ptr<T> r; bool IsValid() const { return bool(r); } bool IsCompleted() const { return true; } T &GetResult() { return *r; } void Wait() {} }; template <class F> auto Launch(const char *, F f, ETaskPriority = ETaskPriority::Normal) { return TTask<decltype(f())>{std::make_shared<decltype(f())>(f())}; } }
class UObject {}; class UMaterialInterface; class UStaticMesh;
