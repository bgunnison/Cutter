// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#include "CutterController.h"
#include "CutterProcessor.h"
#include "CutterIDs.h"
#include "public.sdk/source/main/pluginfactory.h"
using namespace Steinberg;
using namespace Steinberg::Vst;
using namespace cutter;
BEGIN_FACTORY_DEF(kVendor, "https://ableplugs.local/cutter", "support@ableplugs.local")
    DEF_CLASS2(INLINE_UID_FROM_FUID(kProcessorUID), PClassInfo::kManyInstances,
        kVstAudioEffectClass, kPluginName, Vst::kDistributable, "Fx|Modulation",
        kVersion, kVstVersionString, CutterProcessor::createInstance)
    DEF_CLASS2(INLINE_UID_FROM_FUID(kControllerUID), PClassInfo::kManyInstances,
        kVstComponentControllerClass, "Cutter Controller", 0, "",
        kVersion, kVstVersionString, CutterController::createInstance)
END_FACTORY
