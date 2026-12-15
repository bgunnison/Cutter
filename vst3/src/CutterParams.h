// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace cutter {
enum Param : uint32_t {
    kRate, kShape, kLevelStart, kLevelEnd, kLevelBars,
    kTimeStart, kTimeEnd, kTimeBars, kRetrigger, kTriggerSource,
    kTrigger, kWetDry, kBypass,
    // Keep the original IDs stable for saved sets and host automation.
    kRateEnd, kRateBars, kLevelPingPong, kTimePingPong, kRatePingPong,
    kRateMode, kRateTimeStart, kRateTimeEnd, kParameterCount,
    kCurrentLevel = 100, kCurrentTime, kLevelProgress, kTimeProgress, kStatus,
    kCurrentRate, kRateProgress, kMidiNote, kMidiCount, kCurrentRateTime
};
enum class TriggerSource { Playback, Midi, Manual };
enum class Status { Waiting, Running, Holding, NoTiming, Stopped };
constexpr double kMaxFadeBars = 64.0;
constexpr double kMinFadeBars = 0.25;
constexpr double kMinRateMs = 10.0;
constexpr double kMaxRateMs = 16000.0;
struct Rate { const char* name; double quarterNotes; };
inline constexpr std::array<Rate, 16> kRates {{
    {"1/64", 0.0625}, {"1/32 T", 1.0/12.0}, {"1/32", 0.125},
    {"1/16 T", 1.0/6.0}, {"1/16", 0.25}, {"1/8 T", 1.0/3.0},
    {"1/16 D", 0.375}, {"1/8", 0.5}, {"1/4 T", 2.0/3.0},
    {"1/8 D", 0.75}, {"1/4", 1.0}, {"1/2", 2.0},
    {"1/1", 4.0}, {"2/1", 8.0}, {"4/1", 16.0}, {"8/1", 32.0}
}};
inline double clamp01(double v) { return std::isfinite(v) ? std::clamp(v, 0.0, 1.0) : 0.0; }
inline int rateIndex(double v) { return static_cast<int>(std::round(clamp01(v) * (kRates.size()-1))); }
inline double fadeBars(double v) { return kMinFadeBars + clamp01(v) * (kMaxFadeBars-kMinFadeBars); }
inline double barsNormalized(double bars) { return clamp01((bars-kMinFadeBars)/(kMaxFadeBars-kMinFadeBars)); }
inline double rateTimeMs(double normalized) { return kMinRateMs+clamp01(normalized)*(kMaxRateMs-kMinRateMs); }
inline double rateTimeNormalized(double ms) { return clamp01((ms-kMinRateMs)/(kMaxRateMs-kMinRateMs)); }
inline TriggerSource triggerSource(double v) { return static_cast<TriggerSource>(static_cast<int>(std::round(clamp01(v)*2.0))); }
inline constexpr std::array<double, kParameterCount> kDefaults {{
    10.0/15.0, 0.0, 0.0, 1.0, (4.0-kMinFadeBars)/(kMaxFadeBars-kMinFadeBars),
    0.5, 0.5, (4.0-kMinFadeBars)/(kMaxFadeBars-kMinFadeBars),
    0.0, 0.0, 0.0, 1.0, 0.0,
    10.0/15.0, (4.0-kMinFadeBars)/(kMaxFadeBars-kMinFadeBars), 0.0, 0.0, 0.0,
    0.0, (500.0-kMinRateMs)/(kMaxRateMs-kMinRateMs), (500.0-kMinRateMs)/(kMaxRateMs-kMinRateMs)
}};
using Parameters = std::array<double, kParameterCount>;
inline double ratePeriod(double normalized) { return kRates[rateIndex(normalized)].quarterNotes; }
// Equal distances in the fade correspond to equal musical frequency ratios.
inline double interpolatePeriod(double a, double b, double progress) {
    if (a == b || progress <= 0.0) return a;
    if (progress >= 1.0) return b;
    return a*std::exp(std::log(b/a)*clamp01(progress));
}
inline double fadedRatePeriod(double start, double end, double progress) {
    return interpolatePeriod(ratePeriod(start),ratePeriod(end),progress);
}
inline double fadedTimePeriod(double start, double end, double progress) {
    return interpolatePeriod(rateTimeMs(start),rateTimeMs(end),progress);
}
// Read-only rate meter represents the period in quarter notes on a log scale.
inline double rateMeterNormalized(double period) { return clamp01(std::log2(period/0.0625)/9.0); }
inline double rateMeterPeriod(double normalized) { return 0.0625*std::exp2(9.0*clamp01(normalized)); }
// The 50% crossings follow the duty control. At 50% duty the rounded end
// is a complete sinusoid, while 0% and 100% duty remain useful limits.
inline double muteWave(double phase, double duty, double shape) {
    duty = clamp01(duty);
    if (duty <= 0.0) return 0.0;
    if (duty >= 1.0) return 1.0;
    phase -= std::floor(phase);
    const double a = (1.0-duty)*0.5;
    const double b = (1.0+duty)*0.5;
    const double square = phase >= a && phase < b ? 1.0 : 0.0;
    double warped;
    if (phase < a) warped = 0.25 * phase/a;
    else if (phase < b) warped = 0.25 + 0.5*(phase-a)/duty;
    else warped = 0.75 + 0.25*(phase-b)/a;
    constexpr double pi = 3.14159265358979323846;
    const double sine = 0.5 - 0.5*std::cos(2.0*pi*warped);
    return square + (sine-square)*clamp01(shape);
}
} // namespace cutter
