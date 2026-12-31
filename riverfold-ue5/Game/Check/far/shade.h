// The materials of the ground, run on the processor. See README.md.
#pragma once
enum Look { LAND, WATER, RIVER, SHORE, ROAD, SHOULDER, PAVING, BALLAST, RAIL, FIELD, VERGE, PLAIN, LEAF };
struct Point { float at[3], n[3], colour[4], uv0[2], uv1[2], uv2[2]; }; ///< Centimetres.
struct Shaded { float rgb[3], n[3], rough, metal, opacity; };
extern float WeatherPicture[128][128][4]; ///< T_Weather.
extern float AllLand, PlainStreets;
extern float ShaderTime, WhichWorld;
/** p: of this pixel, and of those beside and below it, for fwidth. */
Shaded Shade(Look look, const Point p[3], const float cam[3]);
