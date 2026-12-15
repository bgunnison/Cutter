// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#pragma once
#include "CutterParams.h"
#include "base/source/fstreamer.h"
namespace cutter {
inline constexpr Steinberg::int32 kStateMagic = 0x43555452; // CUTR
inline constexpr Steinberg::int32 kStateVersion = 4;
inline bool readState(Steinberg::IBStream* stream, Parameters& result) {
    if (!stream) return false;
    Steinberg::IBStreamer reader(stream, kLittleEndian);
    Steinberg::int32 magic = 0, version = 0;
    if (!reader.readInt32(magic) || magic != kStateMagic ||
        !reader.readInt32(version) || version < 1 || version > kStateVersion) return false;
    Parameters loaded = kDefaults;
    const uint32_t count = version == 1 ? 13u : version == 2 ? 15u : version == 3 ? 18u : kParameterCount;
    for (uint32_t i = 0; i < count; ++i)
        if (!reader.readDouble(loaded[i]) || !std::isfinite(loaded[i]) || loaded[i] < 0.0 || loaded[i] > 1.0) return false;
    // Version 1 had one fixed rate. Keep that sound when reopening old sets.
    if (version == 1) loaded[kRateEnd] = loaded[kRate];
    loaded[kTrigger] = 0.0;
    result = loaded; // Commit only after a complete, valid read.
    return true;
}
inline bool writeState(Steinberg::IBStream* stream, const Parameters& parameters) {
    if (!stream) return false;
    Steinberg::IBStreamer writer(stream, kLittleEndian);
    if (!writer.writeInt32(kStateMagic) || !writer.writeInt32(kStateVersion)) return false;
    for (uint32_t i = 0; i < kParameterCount; ++i)
        if (!writer.writeDouble(i == kTrigger ? 0.0 : parameters[i])) return false;
    return true;
}
} // namespace cutter
