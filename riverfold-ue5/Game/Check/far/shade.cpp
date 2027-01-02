// The materials of the ground, run on the processor: shaders.inc is the text of the game, made by shaders.py.
#include "shade.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <type_traits>
float WeatherPicture[128][128][4]; float ShaderTime = 3, WhichWorld = 0;
float PlainStreets = 0; ///< 1: as with -RvNoStreetWear.
float AllLand = 0; ///< 1: everything is worked out, as with -RvAllLand.
/* The year. */ static float Env(const char *n, float or_else) { const char *v = std::getenv(n); return v ? float(std::atof(v)) : or_else; }
float Autumn = Env("AUTUMN", 0), Bare = Env("BARE", 0), GrassNow = Env("GRASS", -std::max(Autumn * .55f, Bare)); float Grit = Env("GRIT", 0), Reach = Env("REACH", 1), PlainMeadows = Env("PLAINMEADOWS", 0); long Hashes = 0; ///< How often a random number was asked.
namespace {
typedef float float2 __attribute__((ext_vector_type(2))); typedef float float3 __attribute__((ext_vector_type(3))); typedef float float4 __attribute__((ext_vector_type(4)));
typedef int int2 __attribute__((ext_vector_type(2))); typedef uint32_t uint2 __attribute__((ext_vector_type(2))); using uint = uint32_t;
float2 mk2(float a, float b) { float2 v = {a, b}; return v; } float2 mk2(float a) { return mk2(a, a); }
float3 mk3(float a, float b, float c) { float3 v = {a, b, c}; return v; } float3 mk3(float2 a, float b) { return mk3(a.x, a.y, b); } float3 mk3(float a) { return mk3(a, a, a); }
float4 mk4(float a, float b, float c, float d) { float4 v = {a, b, c, d}; return v; } float4 mk4(float3 a, float b) { return mk4(a.x, a.y, a.z, b); }
int2 mki(float2 a) { int2 v = {int(a.x), int(a.y)}; return v; } uint2 mku(int2 a) { uint2 v = {uint32_t(a.x), uint32_t(a.y)}; return v; }
#define EACH(name, one) float name(float a) { return one(a); } float2 name(float2 a) { return mk2(one(a.x), one(a.y)); } float3 name(float3 a) { return mk3(one(a.x), one(a.y), one(a.z)); } float4 name(float4 a) { return mk4(one(a.x), one(a.y), one(a.z), one(a.w)); }
float Sat(float a) { return a < 0 ? 0 : a > 1 ? 1 : a; } float Frac(float a) { return a - std::floor(a); }
EACH(floor, std::floor) EACH(saturate, Sat) EACH(abs, std::fabs) EACH(frac, Frac) EACH(round, std::round)
float sin(float a) { return std::sin(a); } float cos(float a) { return std::cos(a); } float exp(float a) { return std::exp(a); } float sqrt(float a) { return std::sqrt(a); }
float max(float a, float b) { return a > b ? a : b; } float min(float a, float b) { return a < b ? a : b; } float3 max(float3 a, float3 b) { return mk3(max(a.x, b.x), max(a.y, b.y), max(a.z, b.z)); } float3 max(float3 a, float b) { return mk3(max(a.x, b), max(a.y, b), max(a.z, b)); }
float pow(float a, float b) { return std::pow(a, b); } float3 pow(float3 a, float b) { return mk3(pow(a.x, b), pow(a.y, b), pow(a.z, b)); }
float clamp(float a, float b, float c) { return a < b ? b : a > c ? c : a; }
float dot(float2 a, float2 b) { return a.x * b.x + a.y * b.y; } float dot(float3 a, float3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float length(float2 a) { return std::sqrt(dot(a, a)); } float length(float3 a) { return std::sqrt(dot(a, a)); } float3 normalize(float3 a) { return a / max(length(a), 1e-12f); }
float step(float e, float x) { return x >= e ? 1 : 0; } float smoothstep(float a, float b, float x) { const float t = Sat((x - a) / (b - a)); return t * t * (3 - 2 * t); }
float lerp(float a, float b, float t) { return a + (b - a) * t; } float2 lerp(float2 a, float2 b, float t) { return a + (b - a) * t; } float3 lerp(float3 a, float3 b, float t) { return a + (b - a) * t; } float3 lerp(float3 a, float3 b, float3 t) { return a + (b - a) * t; } float3 lerp(float a, float3 b, float t) { return a + (b - a) * t; }
/* A value beside this pixel and below it is worked out first, then fwidth knows the difference. */
thread_local int Pass, Asked; thread_local float Beside[2][32];
float fwidth(float a) { const int k = std::min(Asked++, 31); if (Pass < 2) { Beside[Pass][k] = a; return 1; } return std::fabs(Beside[0][k] - a) + std::fabs(Beside[1][k] - a); }
struct { float GameTime; } View;
int Map, MapSampler;
float4 Texture2DSampleLevel(int, int, float2 uv, int) { const float x = clamp(uv.x * 128 - .5f, 0, 126.999f), y = clamp(uv.y * 128 - .5f, 0, 126.999f); const int i = int(x), j = int(y); float4 v; for (int k = 0; k < 4; k++) v[k] = lerp(lerp(WeatherPicture[j][i][k], WeatherPicture[j][i + 1][k], x - i), lerp(WeatherPicture[j + 1][i][k], WeatherPicture[j + 1][i + 1][k], x - i), y - j); return v; }
#define float2(...) mk2(__VA_ARGS__)
#define float3(...) mk3(__VA_ARGS__)
#define float4(...) mk4(__VA_ARGS__)
#define int2(...) mki(__VA_ARGS__)
#define uint2(...) mku(__VA_ARGS__)
#define All AllLand
#define Plain PlainStreets
#include "shaders.inc"
#undef All
#undef Plain
#undef float2
#undef float3
#undef float4
}
Shaded Shade(Look look, const Point p[3], const float cam[3])
{
	View.GameTime = ShaderTime;
	Shaded out{};
	const float3 Cam = mk3(cam[0], cam[1], cam[2]);
	for (Pass = 0; Pass < 3; Pass++) {
		const Point &q = p[(Pass + 1) % 3]; Asked = 0;
		const float3 WP = mk3(q.at[0], q.at[1], q.at[2]), N = mk3(q.n[0], q.n[1], q.n[2]); const float4 VC = mk4(q.colour[0], q.colour[1], q.colour[2], q.colour[3]);
		const float2 a = mk2(q.uv0[0], q.uv0[1]), b = mk2(q.uv1[0], q.uv1[1]), c = mk2(q.uv2[0], q.uv2[1]);
		float3 Bump = N, col = VC.xyz; float Rough = .8f, Metal = 0, Spec = .5f, Op = 1; const float White = SnowHere(WP), Wet = 0;
		switch (look) {
#define ONE(k, f) case k: col = f(WP, Cam, VC, N, a, b, c, Wet, White, WhichWorld, GrassNow, Bump, Rough, Metal, Spec, Op); break;
			ONE(LAND, Land) ONE(WATER, River) ONE(RIVER, River) ONE(SHORE, Shore) ONE(ROAD, Road) ONE(SHOULDER, Shoulder) ONE(PAVING, Pavement) ONE(BALLAST, Ballast) ONE(RAIL, Rail) ONE(FIELD, Field) ONE(VERGE, Verge)
			case PLAIN: { const float lying = White * smoothstep(.45f, .8f, N.z); col = lerp(col, mk3(.72f, .76f, .82f), lying); break; }
			case LEAF: { const float lying = White * Sat(.4f + .9f * N.z) * .85f; col = lerp(col, mk3(.72f, .76f, .82f), lying); break; }
		}
		if (Pass == 2) for (int k = 0; k < 3; k++) { out.rgb[k] = col[k]; out.n[k] = Bump[k]; }
		out.rough = Rough; out.metal = Metal; out.opacity = Op;
	}
	return out;
}
