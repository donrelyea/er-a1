#pragma once

#include <string>

namespace eraid {

inline constexpr const char* portamento = "portamento";
inline constexpr const char* balance = "balance";
inline constexpr const char* osc2 = "osc2";
inline constexpr const char* wave1 = "wave1";
inline constexpr const char* wave2 = "wave2";
inline constexpr const char* oscmod = "oscmod";
inline constexpr const char* cutoff = "cutoff";
inline constexpr const char* resonance = "resonance";
inline constexpr const char* eg = "eg";
inline constexpr const char* decay = "decay";
inline constexpr const char* distort = "distort";
inline constexpr const char* level = "level";
inline constexpr const char* vel = "vel";
inline constexpr const char* pan = "pan";
inline constexpr const char* fxtype = "fxtype";
inline constexpr const char* fxdepth = "fxdepth";
inline constexpr const char* fxtime = "fxtime";
inline constexpr const char* modtype = "modtype";
inline constexpr const char* moddest = "moddest";
inline constexpr const char* modspeed = "modspeed";
inline constexpr const char* moddepth = "moddepth";
inline constexpr const char* modsync = "modsync";
inline constexpr const char* motion = "motion";
inline constexpr const char* motiontarget = "motiontarget";

inline constexpr const char* playmode = "playmode";
inline constexpr const char* route = "route";
inline constexpr const char* layerch = "layerch";
inline constexpr const char* master = "master";
inline constexpr const char* swing = "swing";
inline constexpr const char* length = "length";
inline constexpr const char* tempo = "tempo";
inline constexpr const char* bend = "bend";
inline constexpr const char* run = "run";

inline std::string pid (int part, const char* leaf)
{
    std::string s = part == 0 ? "p1_" : "p2_";
    s += leaf;
    return s;
}

} // namespace eraid
