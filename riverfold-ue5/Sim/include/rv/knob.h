// Trial copy only: numbers to try, from the environment. Not for the game.
#pragma once
#include <cstdlib>
namespace rv { inline double Knob(const char *name, double usual) { const char *t = std::getenv(name); return t ? std::atof(t) : usual; }
inline double KTrack() { static const double v = Knob("K_TRACK", 100) / 100; return v; }
inline double KRoad() { static const double v = Knob("K_ROAD", 100) / 100; return v; }
inline double KEarth() { static const double v = Knob("K_EARTH", 100) / 100; return v; }
inline double KBridge() { static const double v = Knob("K_BRIDGE", 100) / 100; return v; }
inline double KRoadBridge() { static const double v = Knob("K_ROADBRIDGE", 100) / 100; return v; }
inline double KStation() { static const double v = Knob("K_STATION", 100) / 100; return v; }
inline double KPay() { static const double v = Knob("K_PAY", 100) / 100; return v; }
}
