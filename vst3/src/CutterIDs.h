// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#pragma once
#include "pluginterfaces/base/funknown.h"
namespace cutter {
#ifdef CUTTER_DEBUG
inline const Steinberg::FUID kProcessorUID(0x783650C2, 0x740B4C64, 0x9A61B1C8, 0xE9C734ED);
inline const Steinberg::FUID kControllerUID(0x7D7FD1CA, 0xE3024965, 0xB48B2101, 0x627C6E8A);
inline constexpr const char* kPluginName = "Debug Cutter";
#else
inline const Steinberg::FUID kProcessorUID(0x5D271F89, 0x643D4988, 0xB2198F1C, 0x034A71E2);
inline const Steinberg::FUID kControllerUID(0xA2036D50, 0x732F4A1B, 0xA0C7E49E, 0x91FC385B);
inline constexpr const char* kPluginName = "Cutter";
#endif
inline constexpr const char* kVendor = "VirtualRobot";
inline constexpr const char* kVersion = "0.4.0";
} // namespace cutter
