// Not Unreal: a small stand-in for its names, only to let a compiler READ our files. Nothing here does anything.
// Written by us from the public documentation. It is strict where Unreal is strict: numbers of two kinds in Max and Clamp, texts
// in Printf, references that are not pointers, and classes that are only known after their own header.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <tuple>
#include <type_traits>
#include <vector>

typedef int32_t int32; typedef uint32_t uint32; typedef uint8_t uint8; typedef int8_t int8; typedef int16_t int16; typedef uint16_t uint16;
typedef std::int64_t int64; typedef std::uint64_t uint64; typedef wchar_t TCHAR; typedef char ANSICHAR; typedef uintptr_t UPTRINT; typedef size_t SIZE_T;
#define TEXT(x) L##x
#define INDEX_NONE (-1)
#define MAX_int32 0x7fffffff
#define MAX_uint32 0xffffffffu
#define PI 3.1415926535897932f
#define UE_PI 3.1415926535897932f
#define UE_TWO_PI 6.2831853f
#define UE_HALF_PI 1.57079632f
#define UE_DOUBLE_PI 3.141592653589793238462643383279502884
#define UE_DOUBLE_TWO_PI 6.283185307179586
#define UE_DOUBLE_HALF_PI 1.57079632679489661923
#define UE_KINDA_SMALL_NUMBER 1e-4f
#define UE_SMALL_NUMBER 1e-8f
#define UE_ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define FORCEINLINE inline
#define check(x) { (void)(x); }
#define checkf(x, ...) { (void)(x); }
#define ensure(x) (bool(x))
#define UCLASS(...)
#define USTRUCT(...)
#define UENUM(...)
#define UPROPERTY(...)
#define UFUNCTION(...)
#define RIVERFOLD_API
#define RV_JOIN2(a, b, c) a##b##c
#define RV_JOIN(a, b, c) RV_JOIN2(a, b, c)
#define GENERATED_BODY() RV_JOIN(CURRENT_FILE_ID, _, __LINE__)
#define DEFINE_LOG_CATEGORY_STATIC(...)
#define UE_LOG(a, b, ...) { RvLog(__VA_ARGS__); } // A block, as in the engine: "if (x) UE_LOG(...); else" does not compile there.
template <class A> constexpr bool RvPrints = std::is_arithmetic_v<A> || std::is_enum_v<A> || std::is_pointer_v<A> || std::is_array_v<A>;
/* Unreal reads the text of Printf and UE_LOG while compiling: it must be a literal, and each %d and %s must get its own kind of value. */
template <class A> constexpr char RvKindOf()
{
	typedef std::decay_t<A> T;
	if constexpr (std::is_same_v<T, const wchar_t*> || std::is_same_v<T, wchar_t*>) return 's';
	else if constexpr (std::is_same_v<T, const char*> || std::is_same_v<T, char*>) return 'h';
	else if constexpr (std::is_floating_point_v<T>) return 'f';
	else if constexpr (std::is_integral_v<T> || std::is_enum_v<T>) return sizeof(T) == 8 ? 'l' : 'd';
	else return 'p';
}
void RvWrongKind(); void RvWrongCount();
template <class... A> struct RvFormat
{
	const wchar_t* Text;
	template <size_t N> consteval RvFormat(const wchar_t (&T)[N]) : Text(T)
	{
		const char Kinds[] = {RvKindOf<A>()..., 0};
		size_t Next = 0;
		for (size_t i = 0; i + 1 < N; i++) if (T[i] == L'%')
		{
			i++;
			if (T[i] == L'%') continue;
			while (T[i] == L'-' || T[i] == L'+' || T[i] == L' ' || T[i] == L'0' || T[i] == L'#' || T[i] == L'.' || T[i] == L'*' || (T[i] >= L'1' && T[i] <= L'9')) { if (T[i] == L'*') if (Kinds[Next++] != 'd') RvWrongKind(); i++; }
			int Long = 0; bool bNarrow = false;
			while (T[i] == L'l' || T[i] == L'h') { if (T[i] == L'l') Long++; else bNarrow = true; i++; }
			if (Next >= sizeof...(A)) RvWrongCount();
			const char Has = Kinds[Next++];
			const char Wants = T[i] == L's' ? (bNarrow ? 'h' : 's') : T[i] == L'f' || T[i] == L'g' || T[i] == L'e' ? 'f' : T[i] == L'p' ? 'p' : Long == 2 ? 'l' : 'd';
			if (Has != Wants) RvWrongKind();
		}
		if (Next != sizeof...(A)) RvWrongCount();
	}
};
template <class... A> void RvLog(RvFormat<std::type_identity_t<A>...>, const A&...) { static_assert((... && RvPrints<A>), "only numbers and *Text in a printed text"); }

enum EForceInit { ForceInit, ForceInitToZero };
enum class EAllowShrinking : uint8 { No, Yes, Default = Yes };
template <class T> std::remove_reference_t<T>&& MoveTemp(T&& t) { return static_cast<std::remove_reference_t<T>&&>(t); }
template <class T> T&& Forward(std::remove_reference_t<T>& t) { return static_cast<T&&>(t); }
template <class T> void Swap(T& a, T& b) { std::swap(a, b); }

template <class A, class B> concept RvBothFloats = std::is_floating_point_v<A> && std::is_floating_point_v<B>;
/* Unreal mixes float with double, and signed whole numbers of different sizes, but nothing else. */
template <class A, class B> concept RvBothSigned = std::is_integral_v<A> && std::is_integral_v<B> && std::is_signed_v<A> && std::is_signed_v<B>;
template <class A, class B> struct RvMix { static_assert(std::is_same_v<A, B> || RvBothFloats<A, B> || RvBothSigned<A, B>, "two kinds of numbers"); typedef std::common_type_t<A, B> T; };
struct FMath
{
	template <class A, class B> static typename RvMix<A, B>::T Max(A a, B b) { return a > b ? a : b; }
	template <class A, class B> static typename RvMix<A, B>::T Min(A a, B b) { return a < b ? a : b; }
	template <class A, class B, class C> static auto Max3(A a, B b, C c) { return Max(Max(a, b), c); }
	template <class A, class B, class C> static auto Min3(A a, B b, C c) { return Min(Min(a, b), c); }
	template <class A, class B, class C> static auto Clamp(A a, B b, C c) { return Min(Max(a, b), c); }
	template <class T> static T Abs(T a) { return a < 0 ? -a : a; }
	template <class T> static T Square(T a) { return a * a; }
	template <class T> static T Sign(T a) { return a; }
	static float Sin(float a) { return a; } static double Sin(double a) { return a; } static float Cos(float a) { return a; } static double Cos(double a) { return a; } static float Tan(float a) { return a; } static double Tan(double a) { return a; }
	static float Acos(float a) { return a; } static double Acos(double a) { return a; } static float Asin(float a) { return a; } static double Asin(double a) { return a; } static float Atan(float a) { return a; } static double Atan(double a) { return a; }
	static float Exp(float a) { return a; } static double Exp(double a) { return a; } static float Loge(float a) { return a; } static double Loge(double a) { return a; } static float Log2(float a) { return a; } static double Log2(double a) { return a; }
	static float Sqrt(float a) { return a; } static double Sqrt(double a) { return a; } static float Frac(float a) { return a; } static double Frac(double a) { return a; }
	template <class A, class B> static auto Atan2(A a, B) -> typename RvMix<A, B>::T { return a; }
	static float Pow(float a, float) { return a; } static double Pow(double a, double) { return a; } template <class A, class B> requires (!std::is_same_v<A, B> && RvBothFloats<A, B>) static double Pow(A a, B) { return a; }
	template <class A, class B> static auto Fmod(A a, B) -> typename RvMix<A, B>::T { return a; }
	static float Floor(float a) { return a; } static double Floor(double a) { return a; }
	static int32 CeilToInt(float) { return 0; } static int64 CeilToInt(double) { return 0; } static int32 FloorToInt(float) { return 0; } static int64 FloorToInt(double) { return 0; } static int32 RoundToInt(float) { return 0; } static int64 RoundToInt(double) { return 0; }
	static int64 FloorToInt64(double) { return 0; } static int64 CeilToInt64(double) { return 0; } static int32 CeilToInt32(float) { return 0; } static int32 CeilToInt32(double) { return 0; } static int32 FloorToInt32(float) { return 0; } static int32 FloorToInt32(double) { return 0; } static int32 RoundToInt32(float) { return 0; } static int32 RoundToInt32(double) { return 0; }
	static float RoundToFloat(float a) { return a; } static double RoundToFloat(double a) { return a; } static float FloorToFloat(float a) { return a; } static double FloorToFloat(double a) { return a; } static float CeilToFloat(float a) { return a; } static double CeilToFloat(double a) { return a; }
	static double RoundToDouble(double a) { return a; } static double FloorToDouble(double a) { return a; } static double CeilToDouble(double a) { return a; }
	template <class T, class U> static T Lerp(const T& a, const T&, const U&) { return a; }
	template <class A, class B, class C> requires (!std::is_same_v<A, B> && RvBothFloats<A, B>) static std::common_type_t<A, B> Lerp(A a, B, C) { return a; }
	template <class A, class B, class C> static auto SmoothStep(A a, B b, C c) { return Max3(a, b, c); }
	template <class T> static T DivideAndRoundUp(T a, T) { return a; }
	template <class T> static T DegreesToRadians(T a) { return a; } template <class T> static T RadiansToDegrees(T a) { return a; }
	template <class T> static bool IsNearlyZero(T, T = T(1e-8)) { return true; }
	template <class A, class B> static bool IsNearlyEqual(A, B, double = 1e-8) { return true; }
	template <class A, class B, class C, class D> static auto FInterpTo(A a, B b, C, D) { return Max(a, b); }
	template <class A, class B, class C, class D> static auto FInterpConstantTo(A a, B b, C, D) { return Max(a, b); }
	static int32 RandRange(int32 a, int32) { return a; } static float FRand() { return 0; } static float FRandRange(float a, float) { return a; } static double FRandRange(double a, double) { return a; }
	static uint32 RoundUpToPowerOfTwo(uint32 a) { return a; } static uint32 CeilLogTwo(uint32 a) { return a; } static uint32 FloorLog2(uint32 a) { return a; }
};
inline uint32 HashCombineFast(uint32 a, uint32 b) { return a ^ b; }
inline uint32 HashCombine(uint32 a, uint32 b) { return a ^ b; }
template <class T> requires (std::is_arithmetic_v<T> || std::is_enum_v<T> || std::is_pointer_v<T>) uint32 GetTypeHash(T) { return 0; }

/* ---------------------------------------------------------------- Places and colours */
template <class T> struct TIntPoint { T X = 0, Y = 0; TIntPoint() = default; TIntPoint(T a, T b) : X(a), Y(b) {} bool operator==(const TIntPoint&) const = default; };
typedef TIntPoint<int32> FIntPoint;
inline uint32 GetTypeHash(const FIntPoint&) { return 0; }
struct FIntVector { int32 X = 0, Y = 0, Z = 0; FIntVector() = default; FIntVector(int32 a, int32 b, int32 c) : X(a), Y(b), Z(c) {} bool operator==(const FIntVector&) const = default; };
inline uint32 GetTypeHash(const FIntVector&) { return 0; }
struct FString;
template <class T> struct RvVec3;
template <class T> struct RvVec2
{
	T X = 0, Y = 0;
	RvVec2() = default; RvVec2(T a, T b) : X(a), Y(b) {} explicit RvVec2(T a) : X(a), Y(a) {} explicit RvVec2(EForceInit) {} RvVec2(const FIntPoint& p) : X(T(p.X)), Y(T(p.Y)) {}
	explicit RvVec2(const RvVec3<T>& v); explicit RvVec2(const struct FVector4& v); template <class U> requires (!std::is_same_v<U, T>) explicit RvVec2(const RvVec2<U>& v) : X(T(v.X)), Y(T(v.Y)) {}
	static const RvVec2 ZeroVector;
	RvVec2 operator+(const RvVec2&) const { return *this; } RvVec2 operator-(const RvVec2&) const { return *this; } RvVec2 operator*(const RvVec2&) const { return *this; } RvVec2 operator/(const RvVec2&) const { return *this; }
	RvVec2 operator+(T) const { return *this; } RvVec2 operator-(T) const { return *this; } RvVec2 operator*(T) const { return *this; } RvVec2 operator/(T) const { return *this; } RvVec2 operator-() const { return *this; }
	RvVec2& operator+=(const RvVec2&) { return *this; } RvVec2& operator-=(const RvVec2&) { return *this; } RvVec2& operator*=(T) { return *this; } RvVec2& operator/=(T) { return *this; }
	bool operator==(const RvVec2&) const = default; T operator|(const RvVec2&) const { return X; } T operator^(const RvVec2&) const { return X; }
	T Size() const { return X; } T Length() const { return X; } T SizeSquared() const { return X; } bool IsNearlyZero(T = 0) const { return true; } bool IsZero() const { return true; }
	RvVec2 GetRotated(T) const { return *this; } RvVec2 GetSafeNormal(T = 0) const { return *this; } bool Normalize(T = 0) { return true; }
	static T Distance(const RvVec2&, const RvVec2&) { return 0; } static T DistSquared(const RvVec2&, const RvVec2&) { return 0; } static T DotProduct(const RvVec2&, const RvVec2&) { return 0; } static T CrossProduct(const RvVec2&, const RvVec2&) { return 0; }
};
template <class T> const RvVec2<T> RvVec2<T>::ZeroVector{};
template <class T> RvVec2<T> operator*(T, const RvVec2<T>& v) { return v; }
struct FRotator;
template <class T> struct RvVec3
{
	T X = 0, Y = 0, Z = 0;
	RvVec3() = default; explicit RvVec3(const struct FVector4f&); explicit RvVec3(const struct FVector4&); explicit RvVec3(T a) : X(a), Y(a), Z(a) {} RvVec3(T a, T b, T c) : X(a), Y(b), Z(c) {} explicit RvVec3(EForceInit) {}
	explicit RvVec3(const RvVec2<T>& v, T z) : X(v.X), Y(v.Y), Z(z) {} template <class U> requires (!std::is_same_v<U, T>) explicit RvVec3(const RvVec3<U>& v) : X(T(v.X)), Y(T(v.Y)), Z(T(v.Z)) {}
	static const RvVec3 ZeroVector, UpVector, OneVector, ForwardVector, RightVector;
	RvVec3 operator+(const RvVec3&) const { return *this; } RvVec3 operator-(const RvVec3&) const { return *this; } RvVec3 operator*(const RvVec3&) const { return *this; } RvVec3 operator/(const RvVec3&) const { return *this; }
	RvVec3 operator*(T) const { return *this; } RvVec3 operator/(T) const { return *this; } RvVec3 operator+(T) const { return *this; } RvVec3 operator-(T) const { return *this; } RvVec3 operator-() const { return *this; }
	RvVec3& operator+=(const RvVec3&) { return *this; } RvVec3& operator-=(const RvVec3&) { return *this; } RvVec3& operator*=(T) { return *this; } RvVec3& operator/=(T) { return *this; }
	bool operator==(const RvVec3&) const = default; T operator|(const RvVec3&) const { return X; } RvVec3 operator^(const RvVec3&) const { return *this; }
	T Size() const { return X; } T Length() const { return X; } FString ToString() const; T GetAbsMax() const { return X; } T Size2D() const { return X; } T SizeSquared() const { return X; } T SizeSquared2D() const { return X; } bool IsZero() const { return true; } bool IsNearlyZero(T = 0) const { return true; } bool Normalize(T = 0) { return true; } bool Equals(const RvVec3&, T = 0) const { return true; }
	RvVec3 GetSafeNormal(T = 0, const RvVec3& = RvVec3()) const { return *this; } RvVec3 GetSafeNormal2D(T = 0) const { return *this; } RvVec3 GetUnsafeNormal() const { return *this; } RvVec3 RotateAngleAxis(T, const RvVec3&) const { return *this; } FRotator Rotation() const;
	static T Dist(const RvVec3&, const RvVec3&) { return 0; } static T Distance(const RvVec3&, const RvVec3&) { return 0; } static T Dist2D(const RvVec3&, const RvVec3&) { return 0; } static T DistSquared(const RvVec3&, const RvVec3&) { return 0; } static T DistSquared2D(const RvVec3&, const RvVec3&) { return 0; }
	static T DotProduct(const RvVec3&, const RvVec3&) { return 0; } static RvVec3 CrossProduct(const RvVec3& a, const RvVec3&) { return a; } RvVec3 Cross(const RvVec3&) const { return *this; } T Dot(const RvVec3&) const { return X; }
};
template <class T> const RvVec3<T> RvVec3<T>::ZeroVector{}; template <class T> const RvVec3<T> RvVec3<T>::UpVector{}; template <class T> const RvVec3<T> RvVec3<T>::OneVector{}; template <class T> const RvVec3<T> RvVec3<T>::ForwardVector{}; template <class T> const RvVec3<T> RvVec3<T>::RightVector{};
template <class T> RvVec3<T> operator*(T, const RvVec3<T>& v) { return v; }
template <class T> RvVec2<T>::RvVec2(const RvVec3<T>& v) : X(v.X), Y(v.Y) {}
typedef RvVec3<double> FVector; typedef RvVec3<float> FVector3f; typedef RvVec2<double> FVector2D; typedef RvVec2<float> FVector2f;
struct FVector4 { double X = 0, Y = 0, Z = 0, W = 0; FVector4() = default; FVector4(double a, double b, double c, double d) : X(a), Y(b), Z(c), W(d) {} };
template <class T> RvVec2<T>::RvVec2(const FVector4& v) : X(T(v.X)), Y(T(v.Y)) {} template <class T> RvVec3<T>::RvVec3(const FVector4& v) : X(T(v.X)), Y(T(v.Y)), Z(T(v.Z)) {}
struct FLinearColor; struct FVector4f { float X = 0, Y = 0, Z = 0, W = 0; FVector4f() = default; explicit FVector4f(const FLinearColor&) {} FVector4f(float a, float b, float c, float d) : X(a), Y(b), Z(c), W(d) {} };
struct FQuat;
struct FRotator { double Pitch = 0, Yaw = 0, Roll = 0; FRotator() = default; FRotator(double a, double b, double c) : Pitch(a), Yaw(b), Roll(c) {} static const FRotator ZeroRotator; FVector Vector() const { return {}; } FVector RotateVector(const FVector&) const { return {}; } FQuat Quaternion() const; bool operator==(const FRotator&) const = default; };
inline const FRotator FRotator::ZeroRotator;
template <class T> FRotator RvVec3<T>::Rotation() const { return {}; }
namespace EAxis { enum Type { None, X, Y, Z }; }
struct FQuat; struct FMatrix { FQuat ToQuat() const; FMatrix() = default; FMatrix(const FVector&, const FVector&, const FVector&, const FVector&) {} FRotator Rotator() const { return {}; } FVector GetScaledAxis(EAxis::Type) const { return {}; } };
struct FQuat { double X = 0, Y = 0, Z = 0, W = 1; FQuat() = default; explicit FQuat(const FMatrix&) {} explicit FQuat(const FRotator&) {} FQuat(FVector, double) {} static const FQuat Identity; FVector RotateVector(const FVector& v) const { return v; } FQuat operator*(const FQuat&) const { return *this; } bool operator==(const FQuat&) const = default; };
inline const FQuat FQuat::Identity; inline FQuat FMatrix::ToQuat() const { return {}; } inline FQuat FRotator::Quaternion() const { return {}; }
struct FRotationMatrix : FMatrix { explicit FRotationMatrix(const FRotator&) {} static FMatrix MakeFromX(const FVector&) { return {}; } static FMatrix MakeFromXZ(const FVector&, const FVector&) { return {}; } static FMatrix MakeFromYZ(const FVector&, const FVector&) { return {}; } static FMatrix MakeFromZX(const FVector&, const FVector&) { return {}; } };
struct FTransform { FTransform() = default; explicit FTransform(const FVector&) {} explicit FTransform(const FQuat&) {} explicit FTransform(const FRotator&) {} FTransform(const FQuat&, const FVector&, const FVector& = FVector::OneVector) {} FTransform(const FRotator&, const FVector&, const FVector& = FVector::OneVector) {} static const FTransform Identity; FVector GetLocation() const { return {}; } FVector GetTranslation() const { return {}; } FVector GetScale3D() const { return {}; } bool ContainsNaN() const { return false; } void Blend(const FTransform&, const FTransform&, double) {} FString ToHumanReadableString() const; void SetLocation(const FVector&) {} FQuat GetRotation() const { return {}; } void SetRotation(const FQuat&) {} FTransform GetRelativeTransform(const FTransform&) const { return {}; } FTransform operator*(const FTransform&) const { return {}; } FVector InverseTransformPosition(const FVector& v) const { return v; } bool Equals(const FTransform&, double = 1e-4) const { return true; } FVector TransformPosition(const FVector& v) const { return v; } };
inline const FTransform FTransform::Identity;
template <class T> RvVec3<T>::RvVec3(const FVector4f& v) : X(T(v.X)), Y(T(v.Y)), Z(T(v.Z)) {}
struct FMatrix44f { static const FMatrix44f Identity; FVector4f TransformPosition(const FVector3f&) const { return {}; } FVector4f TransformVector(const FVector3f&) const { return {}; } }; inline const FMatrix44f FMatrix44f::Identity;
struct FRandomStream { explicit FRandomStream(int32) {} FVector GetUnitVector() const { return {}; } float FRand() const { return 0; } float FRandRange(float a, float) const { return a; } int32 RandRange(int32 a, int32) const { return a; } };
template <class E> struct TEnumAsByte { E v; TEnumAsByte() = default; TEnumAsByte(E e) : v(e) {} operator E() const { return v; } };
struct FGuid { FGuid() = default; FGuid(uint32, uint32, uint32, uint32) {} bool IsValid() const { return true; } bool operator==(const FGuid&) const = default; };
struct FBox3f { FVector3f Min, Max; FBox3f() = default; explicit FBox3f(EForceInit) {} FBox3f(const FVector3f&, const FVector3f&) {} FBox3f ExpandBy(float) const { return *this; } bool Intersect(const FBox3f&) const { return true; } FBox3f& operator+=(const FVector3f&) { return *this; } FBox3f& operator+=(const FBox3f&) { return *this; } };
struct FBox { FVector Min, Max; FBox() = default; explicit FBox(EForceInit) {} FBox(const FVector&, const FVector&) {} explicit FBox(const FBox3f&) {} FBox& operator+=(const FVector&) { return *this; } FBox ShiftBy(const FVector&) const { return *this; } FBox ExpandBy(double) const { return *this; } FVector GetCenter() const { return {}; } };
struct FBox2D { FVector2D Min, Max; bool bIsValid = false; FBox2D() = default; explicit FBox2D(EForceInit) {} FBox2D(const FVector2D&, const FVector2D&) {} bool IsInside(const FVector2D&) const { return true; } FVector2D GetSize() const { return {}; } FVector2D GetCenter() const { return {}; } FBox2D ExpandBy(double) const { return *this; } bool Intersect(const FBox2D&) const { return true; } double ComputeSquaredDistanceToPoint(const FVector2D&) const { return 0; } FBox2D operator+(const FBox2D&) const { return *this; } FBox2D& operator+=(const FBox2D&) { return *this; } FBox2D& operator+=(const FVector2D&) { return *this; } };
struct FBoxSphereBounds { FVector Origin, BoxExtent; double SphereRadius = 0; FBoxSphereBounds() = default; explicit FBoxSphereBounds(const FBox&) {} FBoxSphereBounds TransformBy(const FTransform&) const { return *this; } };
struct FColor { uint8 B = 0, G = 0, R = 0, A = 0; FColor() = default; FColor(uint8, uint8, uint8, uint8 = 255) {} bool operator==(const FColor&) const { return true; } static const FColor White, Black; };
inline const FColor FColor::White, FColor::Black;
struct FLinearColor { float R = 0, G = 0, B = 0, A = 1; FLinearColor() = default; constexpr FLinearColor(float r, float g, float b, float a = 1) : R(r), G(g), B(b), A(a) {} FLinearColor(const FColor&) {} FLinearColor operator*(float) const { return *this; } FLinearColor operator*(const FLinearColor&) const { return *this; } FLinearColor operator+(const FLinearColor&) const { return *this; } FLinearColor CopyWithNewOpacity(float) const { return *this; } static FLinearColor FromSRGBColor(const FColor&) { return {}; } FColor ToFColor(bool) const { return {}; } FColor ToFColorSRGB() const { return {}; } bool operator==(const FLinearColor&) const { return true; } static const FLinearColor White, Black, Gray; };
inline const FLinearColor FLinearColor::White, FLinearColor::Black, FLinearColor::Gray;

/* ---------------------------------------------------------------- Lists and maps */
template <int N> struct TInlineAllocator {}; struct FDefaultAllocator {}; struct FDefaultAllocator64 {};
template <class T> struct RvRef { typedef T& Type; typedef const T& Const; };
/* Sort of a list of pointers gives the things themselves, not the pointers. */
template <class T> const T& RvThing(const T& t) { return t; } template <class T> const T& RvThing(T* const& t) { return *t; }
/* The real one is no pointer in builds with checks (TCheckedPointerIterator), and no iterator for the standard library: std::sort and a std::vector made of it do not compile. */
template <class T> struct RvStep { T* p; T& operator*() const { return *p; } T* operator->() const { return p; } RvStep& operator++() { ++p; return *this; } bool operator!=(const RvStep& o) const { return p != o.p; } bool operator==(const RvStep&) const = default; };
template <class T, class A = FDefaultAllocator> struct TArray
{
	typedef T ElementType; T* b = nullptr;
	TArray() = default; TArray(std::initializer_list<T>) {} TArray(const T*, int32) {} TArray(const TArray&) = default; TArray(TArray&&) = default; TArray& operator=(const TArray&) = default; TArray& operator=(TArray&&) = default; template <class B> TArray(const TArray<T, B>&) {}
	RvStep<T> begin() { return {b}; } RvStep<T> end() { return {b}; } RvStep<const T> begin() const { return {b}; } RvStep<const T> end() const { return {b}; }
	int32 Num() const { return 0; } int32 Max() const { return 0; } bool IsEmpty() const { return true; } bool IsValidIndex(int32) const { return true; } T* GetData() { return b; } const T* GetData() const { return b; } SIZE_T GetAllocatedSize() const { return 0; }
	int32 Add(const T&) { return 0; } int32 Add(T&&) { return 0; } T& Add_GetRef(const T&) { return *b; } T& AddDefaulted_GetRef() { return *b; } int32 AddDefaulted(int32 = 1) { return 0; } int32 AddZeroed(int32 = 1) { return 0; } int32 AddUninitialized(int32 = 1) { return 0; } int32 AddUnique(const T&) { return 0; }
	template <class... X> int32 Emplace(X&&... x) { T t(std::forward<X>(x)...); (void)t; return 0; } template <class... X> T& Emplace_GetRef(X&&... x) { T t(std::forward<X>(x)...); (void)t; return *b; }
	template <class B> void Append(const TArray<T, B>&) {} void Append(std::initializer_list<T>) {} void Append(const T*, int32) {} void Insert(const T&, int32) {}
	T Pop(EAllowShrinking = EAllowShrinking::Default) { return MoveTemp(*b); } T& Last(int32 = 0) { return *b; } const T& Last(int32 = 0) const { return *b; } T& Top() { return *b; } void Push(const T&) {}
	void Reset(int32 = 0) {} void Empty(int32 = 0) {} void Reserve(int32) {} void Shrink() {} void Init(const T&, int32) {} void SetNum(int32, EAllowShrinking = EAllowShrinking::Default) {} void SetNumZeroed(int32, EAllowShrinking = EAllowShrinking::Default) {} void SetNumUninitialized(int32, EAllowShrinking = EAllowShrinking::Default) {}
	T& operator[](int32) { return *b; } const T& operator[](int32) const { return *b; } bool operator==(const TArray&) const { return true; }
	void RemoveAt(int32) {} void RemoveAt(int32, int32, EAllowShrinking = EAllowShrinking::Default) {} void RemoveAtSwap(int32) {} void RemoveAtSwap(int32, EAllowShrinking) {} void RemoveAtSwap(int32, int32, EAllowShrinking = EAllowShrinking::Default) {} int32 Remove(const T&) { return 0; } int32 RemoveSingle(const T&) { return 0; } int32 RemoveSingleSwap(const T&, EAllowShrinking = EAllowShrinking::Default) { return 0; } int32 RemoveSwap(const T&) { return 0; }
	template <class F> int32 RemoveAll(const F& f) { return f(*b) ? 1 : 0; } template <class F> int32 RemoveAllSwap(const F& f) { return f(*b) ? 1 : 0; }
	int32 Find(const T&) const { return 0; } bool Find(const T&, int32&) const { return true; } bool Contains(const T&) const { return true; } int32 IndexOfByKey(const T&) const { return 0; }
	template <class F> TArray<T> FilterByPredicate(F f) const { (void)f(*b); return {}; } template <class F> T* FindByPredicate(F f) { return f(*b) ? b : nullptr; } template <class F> const T* FindByPredicate(F f) const { return f(*b) ? b : nullptr; } template <class F> bool ContainsByPredicate(F f) const { return f(*b); } template <class F> int32 IndexOfByPredicate(F f) const { return f(*b) ? 0 : -1; }
	template <class F> void Sort(const F& f) { (void)bool(f(RvThing(*b), RvThing(*b))); } void Sort() { (void)bool(RvThing(*b) < RvThing(*b)); } template <class F> void StableSort(const F& f) { Sort(f); } template <class F> void HeapPush(const T&, const F&) {}
};
template <class T> struct TArray64 { T* b = nullptr; void SetNumUninitialized(int64) {} T* GetData() { return b; } const T* GetData() const { return b; } void Append(const T*, int64) {} int64 Num() const { return 0; } bool IsEmpty() const { return true; } };
template <class K, class V> struct TTuple2 { K Key; V Value; TTuple2() = default; template <class A, class B> requires (std::is_convertible_v<A, K> && std::is_convertible_v<B, V>) TTuple2(A&& a, B&& b) : Key(std::forward<A>(a)), Value(std::forward<B>(b)) {} bool operator==(const TTuple2&) const = default; };
template <class K, class V> using TPair = TTuple2<K, V>;
template <class... T> struct TTuple : std::tuple<T...> { using std::tuple<T...>::tuple; template <int N> auto& Get() { return std::get<N>(*this); } template <int N> const auto& Get() const { return std::get<N>(*this); } };
namespace std { template <class... T> struct tuple_size<TTuple<T...>> : integral_constant<size_t, sizeof...(T)> {}; template <size_t I, class... T> struct tuple_element<I, TTuple<T...>> : tuple_element<I, tuple<T...>> {}; }
template <class... T> TTuple<std::decay_t<T>...> MakeTuple(T&&... t) { return {std::forward<T>(t)...}; }
template <class T> concept RvHashed = requires(const T& t) { { GetTypeHash(t) } -> std::convertible_to<uint32>; };
template <class K, class V> struct TMap
{
	typedef TPair<K, V> Pair; Pair* b = nullptr;
	Pair* begin() { return b; } Pair* end() { return b; } const Pair* begin() const { return b; } const Pair* end() const { return b; }
	V* Find(const K&) { static_assert(RvHashed<K>, "no GetTypeHash for this key"); return &b->Value; } const V* Find(const K&) const { return &b->Value; } V FindRef(const K&) const { return b->Value; } V& FindChecked(const K&) { return b->Value; } const V& FindChecked(const K&) const { return b->Value; } const K* FindKey(const V&) const { return &b->Key; }
	V& Add(const K&) { return b->Value; } V& Add(const K&, const V&) { return b->Value; } V& Add(const K&, V&&) { return b->Value; } template <class A, class... X> V& Emplace(A&&, X&&... x) { V v(std::forward<X>(x)...); (void)v; return b->Value; } V& operator[](const K&) { return b->Value; } const V& operator[](const K&) const { return b->Value; } V& FindOrAdd(const K&) { return b->Value; } V& FindOrAdd(const K&, const V&) { return b->Value; }
	int32 Num() const { return 0; } bool IsEmpty() const { return true; } void Reset() {} void Empty(int32 = 0) {} bool Contains(const K&) const { return true; } int32 Remove(const K&) { return 0; } bool RemoveAndCopyValue(const K&, V&) { return true; } void Append(const TMap&) {} void GetKeys(TArray<K>&) const {} void GenerateKeyArray(TArray<K>&) const {} void Reserve(int32) {}
	template <class F> void ValueSort(const F& f) { (void)bool(f(RvThing(b->Value), RvThing(b->Value))); } template <class F> void KeySort(const F& f) { (void)bool(f(RvThing(b->Key), RvThing(b->Key))); }
	struct TIterator { Pair* p; explicit operator bool() const { return true; } TIterator& operator++() { return *this; } Pair& operator*() const { return *p; } Pair* operator->() const { return p; } K& Key() const { return p->Key; } V& Value() const { return p->Value; } void RemoveCurrent() {} }; TIterator CreateIterator() { return {b}; }
};
template <class K> struct TSet
{
	K* b = nullptr; TSet() = default; TSet(std::initializer_list<K>) {} explicit TSet(const TArray<K>&) {}
	const K* begin() const { return b; } const K* end() const { return b; } bool Contains(const K&) const { static_assert(RvHashed<K>, "no GetTypeHash for this key"); return true; } void Add(const K&, bool* = nullptr) {} int32 Remove(const K&) { return 0; } int32 Num() const { return 0; } bool IsEmpty() const { return true; } void Reset() {} void Empty(int32 = 0) {} void Append(const TSet&) {} void Append(const TArray<K>&) {} TArray<K> Array() const { return {}; } K* Find(const K&) { return b; }
	struct TIterator { K* p; explicit operator bool() const { return true; } TIterator& operator++() { return *this; } const K& operator*() const { return *p; } void RemoveCurrent() {} }; TIterator CreateIterator() { return {b}; }
};
struct FBitReference { operator bool() const { return true; } FBitReference& operator=(bool) { return *this; } FBitReference& operator=(const FBitReference&) = default; };
template <class A = FDefaultAllocator> struct TBitArray { bool IsValidIndex(int32) const { return true; } TBitArray() = default; TBitArray(bool, int32) {} void Init(bool, int32) {} int32 Num() const { return 0; } FBitReference operator[](int32) { return {}; } bool operator[](int32) const { return true; } int32 Add(bool) { return 0; } void Empty(int32 = 0) {} void Reset() {} int32 CountSetBits() const { return 0; } };
namespace Algo { template <class R, class F> void Sort(R&& r, F f) { (void)bool(f(*std::begin(r), *std::begin(r))); } template <class R, class F> void SortBy(R&& r, F f) { (void)bool(f(*std::begin(r)) < f(*std::begin(r))); } }

/* ---------------------------------------------------------------- Texts */
struct FString
{
	FString() = default; FString(const TCHAR*) {} FString(int32, const TCHAR*) {} explicit FString(const ANSICHAR*) {}
	static FString Chr(TCHAR) { return {}; } static FString FromInt(int32) { return {}; } static FString FormatAsNumber(int32) { return {}; } static FString SanitizeFloat(double, int32 = 1) { return {}; } template <class R> static FString Join(const R&, const TCHAR*) { return {}; }
	template <class... A> static FString Printf(RvFormat<std::type_identity_t<A>...>, const A&...) { static_assert((... && RvPrints<A>), "only numbers and *Text in a printed text"); return {}; }
	int32 Len() const { return 0; } bool IsEmpty() const { return true; } void Empty(int32 = 0) {} void Reset(int32 = 0) {} void Reserve(int32) {} const TCHAR* operator*() const { return L""; } TCHAR& operator[](int32) { static TCHAR c; return c; } const TCHAR& operator[](int32) const { static TCHAR c; return c; }
	FString Left(int32) const { return *this; } FString LeftChop(int32) const { return *this; } void LeftChopInline(int32, EAllowShrinking = EAllowShrinking::Default) {} FString Right(int32) const { return *this; } FString RightChop(int32) const { return *this; } FString Mid(int32, int32 = MAX_int32) const { return *this; } FString TrimEnd() const { return *this; } FString TrimStart() const { return *this; } FString TrimStartAndEnd() const { return *this; } FString ToLower() const { return *this; } FString ToUpper() const { return *this; }
	FString Replace(const TCHAR*, const TCHAR*) const { return *this; } int32 ReplaceInline(const TCHAR*, const TCHAR*) { return 0; } FString& ReplaceCharInline(TCHAR, TCHAR) { return *this; } FString& AppendChar(TCHAR) { return *this; } FString& Append(const FString&) { return *this; } FString& Append(const TCHAR*, int32) { return *this; } FString& operator+=(const FString&) { return *this; } FString& operator+=(TCHAR) { return *this; }
	bool operator==(const FString&) const { return true; } bool operator==(const TCHAR*) const { return true; } bool operator<(const FString&) const { return true; } bool Equals(const FString&) const { return true; }
	bool Contains(const FString&) const { return true; } bool IsNumeric() const { return true; } bool StartsWith(const FString&) const { return true; } bool EndsWith(const FString&) const { return true; } bool FindChar(TCHAR, int32&) const { return true; } bool FindLastChar(TCHAR, int32&) const { return true; } int32 Find(const TCHAR*) const { return 0; } int32 ParseIntoArray(TArray<FString>&, const TCHAR*, bool = true) const { return 0; } int32 ParseIntoArrayLines(TArray<FString>&, bool = true) const { return 0; } bool Split(const FString&, FString*, FString*) const { return true; }
};
inline FString operator+(const FString& a, const FString&) { return a; } inline FString operator+(const TCHAR*, const FString& a) { return a; } inline FString operator+(const FString& a, const TCHAR*) { return a; } inline FString operator+(const FString& a, TCHAR) { return a; } inline FString operator/(const FString& a, const FString&) { return a; } inline FString operator/(const FString& a, const TCHAR*) { return a; }
inline uint32 GetTypeHash(const FString&) { return 0; }
#define UTF8_TO_TCHAR(x) ((void)std::strlen(x), (const TCHAR*)L"")
#define TCHAR_TO_UTF8(x) ((void)std::char_traits<TCHAR>::length(x), (const char*)"")
#define ANSI_TO_TCHAR(x) UTF8_TO_TCHAR(x)
struct FTCHARToUTF8 { explicit FTCHARToUTF8(const TCHAR*) {} const ANSICHAR* Get() const { return ""; } int32 Length() const { return 0; } };
struct FName { FName() = default; FName(const TCHAR*) {} FName(const ANSICHAR*) {} bool operator==(const FName&) const { return true; } FString ToString() const { return {}; } bool IsNone() const { return true; } }; inline uint32 GetTypeHash(const FName&) { return 0; }
struct FText { static FText FromString(const FString&) { return {}; } FString ToString() const { return {}; } };
struct FChar { static TCHAR ToLower(TCHAR c) { return c; } static TCHAR ToUpper(TCHAR c) { return c; } static bool IsPrint(TCHAR) { return true; } static bool IsControl(TCHAR) { return true; } static bool IsDigit(TCHAR) { return true; } static bool IsAlpha(TCHAR) { return true; } static bool IsWhitespace(TCHAR) { return true; } };
struct FCString { static const TCHAR* Strifind(const TCHAR* a, const TCHAR*) { return a; } static int32 Atoi(const TCHAR*) { return 0; } static int64 Atoi64(const TCHAR*) { return 0; } static float Atof(const TCHAR*) { return 0; } static double Atod(const TCHAR*) { return 0; } static int32 Strcmp(const TCHAR*, const TCHAR*) { return 0; } static int32 Stricmp(const TCHAR*, const TCHAR*) { return 0; } static int32 Strncmp(const TCHAR*, const TCHAR*, SIZE_T) { return 0; } static int32 Strlen(const TCHAR*) { return 0; } };
struct FCStringAnsi { static int32 Strcmp(const char* a, const char* b) { return std::strcmp(a, b); } static int32 Strlen(const char*) { return 0; } };
struct FCommandLine { static const TCHAR* Get() { return L""; } };
struct FParse { static bool Param(const TCHAR*, const TCHAR*) { return true; } static bool Value(const TCHAR*, const TCHAR*, int32&) { return true; } static bool Value(const TCHAR*, const TCHAR*, uint32&) { return true; } static bool Value(const TCHAR*, const TCHAR*, float&) { return true; } static bool Value(const TCHAR*, const TCHAR*, double&) { return true; } static bool Value(const TCHAR*, const TCHAR*, FString&, bool = true) { return true; } };

/* ---------------------------------------------------------------- Who keeps what */
enum class ESPMode : uint8 { NotThreadSafe, ThreadSafe }; enum class EQueueMode { Spsc, Mpsc };
template <class T, ESPMode M> struct TSharedPtr;
template <class T, ESPMode M = ESPMode::ThreadSafe> struct TSharedRef { std::shared_ptr<T> p; explicit TSharedRef(std::shared_ptr<T> q) : p(std::move(q)) {} explicit TSharedRef(T* t) : p(t) {} template <class U> requires std::is_convertible_v<U*, T*> TSharedRef(const TSharedRef<U, M>& o) : p(o.p) {} T& Get() const { return *p; } T* operator->() const { return p.get(); } T& operator*() const { return *p; } TSharedPtr<T, M> ToSharedPtr() const; };
template <class T, ESPMode M = ESPMode::ThreadSafe> struct TSharedPtr
{
	std::shared_ptr<T> p; TSharedPtr() = default; TSharedPtr(std::nullptr_t) {} explicit TSharedPtr(T* t) : p(t) {} template <class U> requires std::is_convertible_v<U*, T*> TSharedPtr(const TSharedPtr<U, M>& o) : p(o.p) {} template <class U> requires std::is_convertible_v<U*, T*> TSharedPtr(const TSharedRef<U, M>& o) : p(o.p) {}
	T* Get() const { return p.get(); } T* operator->() const { return p.get(); } T& operator*() const { return *p; } explicit operator bool() const { return bool(p); } bool IsValid() const { return bool(p); } void Reset() { p.reset(); } TSharedRef<T, M> ToSharedRef() const { return TSharedRef<T, M>(p); } bool IsUnique() const { return true; } int32 GetSharedReferenceCount() const { return 0; }
	template <class U> bool operator==(const TSharedPtr<U, M>& o) const { return p == o.p; } bool operator==(std::nullptr_t) const { return !p; }
};
template <class T, ESPMode M> TSharedPtr<T, M> TSharedRef<T, M>::ToSharedPtr() const { return *this; }
template <class T, ESPMode M> uint32 GetTypeHash(const TSharedPtr<T, M>&) { return 0; }
template <class T, ESPMode M = ESPMode::ThreadSafe, class... A> TSharedRef<T, M> MakeShared(A&&... a) { return TSharedRef<T, M>(std::make_shared<T>(std::forward<A>(a)...)); }
template <class T> TSharedPtr<T> MakeShareable(T* t) { return TSharedPtr<T>(t); }
template <class T, ESPMode M = ESPMode::ThreadSafe> struct TWeakPtr { std::weak_ptr<T> p; TWeakPtr() = default; TWeakPtr(std::nullptr_t) {} template <class U> TWeakPtr(const TSharedPtr<U, M>& o) : p(o.p) {} template <class U> TWeakPtr(const TSharedRef<U, M>& o) : p(o.p) {} TSharedPtr<T, M> Pin() const { return {}; } bool IsValid() const { return true; } void Reset() {} };
template <class T, ESPMode M = ESPMode::ThreadSafe> struct TSharedFromThis { TSharedRef<T, M> AsShared() { return TSharedRef<T, M>(static_cast<T*>(this)); } };
template <class T, EQueueMode M = EQueueMode::Spsc> struct TQueue { TQueue() = default; TQueue(const TQueue&) = delete; bool Enqueue(T&&) { return true; } bool Enqueue(const T&) { return true; } bool Dequeue(T&) { return true; } bool IsEmpty() const { return true; } bool Pop() { return true; } T* Peek() { return nullptr; } void Empty() {} };
template <class T> struct TUniquePtr { T* p = nullptr; TUniquePtr() = default; explicit TUniquePtr(T* t) : p(t) {} TUniquePtr(TUniquePtr&&) = default; TUniquePtr& operator=(TUniquePtr&&) = default; T* Get() const { return p; } T* operator->() const { return p; } T& operator*() const { return *p; } explicit operator bool() const { return true; } bool IsValid() const { return true; } void Reset(T* = nullptr) {} T* Release() { return p; } };
template <class T, class... A> TUniquePtr<T> MakeUnique(A&&... a) { return TUniquePtr<T>(new T(std::forward<A>(a)...)); }
template <class T> struct TOptional { std::optional<T> o; TOptional() = default; TOptional(const T& t) : o(t) {} TOptional(T&& t) : o(std::move(t)) {} explicit operator bool() const { return bool(o); } T& operator*() { return *o; } const T& operator*() const { return *o; } T* operator->() { return &*o; } const T* operator->() const { return &*o; } bool IsSet() const { return bool(o); } void Reset() { o.reset(); } T& GetValue() { return *o; } const T& GetValue() const { return *o; } T Get(const T& d) const { return o ? *o : d; } template <class... A> T& Emplace(A&&... a) { return o.emplace(std::forward<A>(a)...); } };
template <class F> using TFunction = std::function<F>; template <class F> using TUniqueFunction = std::function<F>;
template <class F> struct TFunctionRef; template <class R, class... A> struct TFunctionRef<R(A...)> { template <class F> requires (std::is_invocable_r_v<R, F&, A...>) TFunctionRef(F&&) {} R operator()(A...) const { if constexpr (!std::is_void_v<R>) return *static_cast<std::remove_reference_t<R>*>(nullptr); } };
struct FDelegateHandle { bool IsValid() const { return true; } void Reset() {} };
template <class... A> struct RvEvent { FDelegateHandle AddStatic(void (*)(A...)) { return {}; } template <class F> FDelegateHandle AddLambda(F f) { static_assert(std::is_invocable_v<F&, A...>); return {}; } template <class U, class F> FDelegateHandle AddUObject(U*, F) { return {}; } template <class U, class F> FDelegateHandle AddWeakLambda(U*, F f) { static_assert(std::is_invocable_v<F&, A...>); return {}; } bool Remove(FDelegateHandle) { return true; } };

/* ---------------------------------------------------------------- The computer */
struct FCriticalSection { void Lock() {} void Unlock() {} bool TryLock() { return true; } }; inline bool IsInGameThread() { return true; } struct FScopeLock { explicit FScopeLock(FCriticalSection*) {} ~FScopeLock() {} FScopeLock(const FScopeLock&) = delete; };
struct FPlatformTime { static double Seconds() { return 0; } static uint32 Cycles() { return 0; } static uint64 Cycles64() { return 0; } static double ToMilliseconds64(uint64) { return 0; } static float ToMilliseconds(uint32) { return 0; } static double ToSeconds64(uint64) { return 0; } };
struct FMemory { static void* Memmove(void* d, const void* s, SIZE_T n) { return std::memmove(d, s, n); } static void* Memcpy(void* d, const void* s, SIZE_T n) { return std::memcpy(d, s, n); } template <class T> static void Memcpy(T&, const T&) {} static void* Memset(void* d, uint8 c, SIZE_T n) { return std::memset(d, c, n); } static void* Memzero(void* d, SIZE_T n) { return std::memset(d, 0, n); } static int32 Memcmp(const void* a, const void* b, SIZE_T n) { return std::memcmp(a, b, n); } static void* Malloc(SIZE_T, uint32 = 0) { return nullptr; } static void Free(void*) {} };
namespace ETimespan { inline constexpr int64 TicksPerSecond = 10000000, TicksPerMillisecond = 10000; }
struct FTimespan { FTimespan() = default; explicit FTimespan(int64) {} int64 GetTicks() const { return 0; } double GetTotalSeconds() const { return 0; } double GetTotalDays() const { return 0; } static FTimespan FromSeconds(double) { return {}; } static FTimespan FromMilliseconds(double) { return {}; } static FTimespan MaxValue() { return {}; } };
struct FDateTime { static FDateTime UtcNow() { return {}; } static FDateTime Now() { return {}; } static FDateTime MinValue() { return {}; } static FDateTime FromUnixTimestamp(int64) { return {}; } int64 ToUnixTimestamp() const { return 0; } int64 GetTicks() const { return 0; } auto operator<=>(const FDateTime&) const = default; FString ToString(const TCHAR* = L"") const { return {}; } FTimespan operator-(const FDateTime&) const { return {}; } FDateTime operator+(const FTimespan&) const { return *this; } FDateTime operator-(const FTimespan&) const { return *this; } explicit FDateTime(int64) {} FDateTime() = default;  };
struct FPlatformMisc { static FString GetDefaultLanguage() { return FString(); } static FString GetCPUBrand() { return FString(); } static FString GetOSVersion() { return FString(); } static void RequestExit(bool, const TCHAR* = nullptr) {} static int32 NumberOfCoresIncludingHyperthreads() { return 0; } }; typedef FPlatformMisc FGenericPlatformMisc;
struct FPlatformAtomics {};
enum EObjectFlags { RF_NoFlags = 0, RF_Transient = 1, RF_ClassDefaultObject = 2, RF_Public = 4, RF_Standalone = 8 }; constexpr EObjectFlags operator|(EObjectFlags a, EObjectFlags b) { return EObjectFlags(int(a) | int(b)); }
enum ELoadFlags { LOAD_None = 0, LOAD_NoWarn = 1, LOAD_Quiet = 2 };

/* ---------------------------------------------------------------- Objects */
struct UClass;
template <class T> struct TObjectPtr { T* p = nullptr; TObjectPtr() = default; TObjectPtr(T* x) : p(x) {} TObjectPtr(std::nullptr_t) {} template <class U> requires std::is_convertible_v<U*, T*> TObjectPtr(const TObjectPtr<U>& u) : p(u.p) {} T* operator->() const { return p; } T& operator*() const { return *p; } operator T*() const { return p; } T* Get() const { return p; } };
template <class T> uint32 GetTypeHash(const TObjectPtr<T>&) { return 0; }
template <class T> struct TWeakObjectPtr { TWeakObjectPtr() = default; TWeakObjectPtr(T*) {} T* Get() const { return nullptr; } bool IsValid() const { return true; } T* operator->() const { return nullptr; } void Reset() {} };
template <class T> struct TStrongObjectPtr { TStrongObjectPtr() = default; explicit TStrongObjectPtr(T*) {} T* Get() const { return nullptr; } T* operator->() const { return nullptr; } void Reset(T* = nullptr) {} bool IsValid() const { return true; } };
class UObject { public: virtual ~UObject() {} bool HasAnyFlags(int) const { return true; } FString GetName() const { return {}; } bool Rename(const TCHAR* = nullptr, UObject* = nullptr) { return true; } void AddToRoot() {} void RemoveFromRoot() {} class UWorld* GetWorld() const { return nullptr; } bool IsTemplate() const { return true; } static UClass* StaticClass() { return nullptr; } class UPackage* GetPackage() const { return nullptr; } template <class T> bool IsA() const { return true; }
#ifdef RV_EDITOR
	virtual void PreEditChange(struct FProperty*) {} virtual void PostEditChange() {} bool MarkPackageDirty() const { return true; }
#endif
};
struct FSavePackageArgs; class UPackage : public UObject { public: void FullyLoad() {} static bool SavePackage(UPackage*, UObject*, const TCHAR*, const FSavePackageArgs&) { return true; } }; inline UPackage* CreatePackage(const TCHAR*) { return nullptr; }
class FFeedbackContext; inline FFeedbackContext* GWarn = nullptr;
inline bool IsValid(const UObject*) { return true; }
template <class T, class U> T* Cast(U* u) { return dynamic_cast<T*>(u); } template <class T, class U> T* Cast(const TObjectPtr<U>& u) { return dynamic_cast<T*>(u.p); }
UObject* GetTransientPackage_(); inline UObject* GetTransientPackage() { return nullptr; }
template <class T> T* NewObject(UObject* = nullptr) { static_assert(std::is_base_of_v<UObject, T>); return nullptr; } template <class T> T* NewObject(UObject*, FName, EObjectFlags = RF_NoFlags) { return nullptr; }
struct FSoftObjectPath;
template <class T> T* LoadObject(UObject*, const TCHAR*, const TCHAR* = nullptr, uint32 = 0) { static_assert(std::is_base_of_v<UObject, T>); return nullptr; }
template <class T> struct TSubclassOf { TSubclassOf() = default; TSubclassOf(UClass*) {} TSubclassOf& operator=(UClass*) { return *this; } };
template <class T> const T* GetDefault() { return nullptr; } template <class T> T* GetMutableDefault() { return nullptr; }
inline uint64 GFrameCounter = 0; inline double GStartTime = 0; inline bool GIsEditor = false;
