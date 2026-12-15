// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#include "CutterProcessor.h"
#include "CutterIDs.h"
#include "CutterState.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include <type_traits>

namespace cutter {
using namespace Steinberg;
using namespace Steinberg::Vst;
CutterProcessor::CutterProcessor() {
    setControllerClass(kControllerUID);
    processContextRequirements.needTempo().needTimeSignature().needProjectTimeMusic().needTransportState();
}
tresult PLUGIN_API CutterProcessor::initialize(FUnknown* context) {
    const auto result = AudioEffect::initialize(context);
    if (result != kResultOk) return result;
    addAudioInput(STR16("Main In"), SpeakerArr::kStereo);
    addAudioOutput(STR16("Main Out"), SpeakerArr::kStereo);
    addEventInput(STR16("Trigger MIDI"), 16);
    return kResultOk;
}
tresult PLUGIN_API CutterProcessor::setBusArrangements(SpeakerArrangement* in, int32 nIn,
    SpeakerArrangement* out, int32 nOut) {
    if (nIn != 1 || nOut != 1 || !in || !out || in[0] != out[0] ||
        (in[0] != SpeakerArr::kMono && in[0] != SpeakerArr::kStereo)) return kResultFalse;
    return AudioEffect::setBusArrangements(in, nIn, out, nOut);
}
tresult PLUGIN_API CutterProcessor::setupProcessing(ProcessSetup& setup) {
    if (!engine_.prepare(setup.sampleRate)) return kResultFalse;
    return AudioEffect::setupProcessing(setup);
}
tresult PLUGIN_API CutterProcessor::setActive(TBool state) {
    if (state) engine_.reset();
    return AudioEffect::setActive(state);
}
tresult PLUGIN_API CutterProcessor::setProcessing(TBool state) {
    // Hosts may suspend processing without ever sending a stopped block.
    // Starting a new processing run must still arm playback activation.
    if (state) engine_.reset();
    return AudioEffect::setProcessing(state);
}
tresult PLUGIN_API CutterProcessor::canProcessSampleSize(int32 size) {
    return size == kSample32 || size == kSample64 ? kResultOk : kResultFalse;
}
tresult PLUGIN_API CutterProcessor::process(ProcessData& data) {
    if (data.numSamples < 0) return kInvalidArgument;
    if (canProcessSampleSize(data.symbolicSampleSize) != kResultOk) return kResultFalse;
    if (data.numSamples > 0) {
        Timing timing;
        if (const auto* context = data.processContext) {
            constexpr uint32 required = ProcessContext::kTempoValid | ProcessContext::kTimeSigValid |
                ProcessContext::kProjectTimeMusicValid;
            timing.valid = (context->state & required) == required;
            timing.playing = (context->state & ProcessContext::kPlaying) != 0;
            timing.tempo = context->tempo;
            timing.numerator = context->timeSigNumerator;
            timing.denominator = context->timeSigDenominator;
            timing.quarterPosition = context->projectTimeMusic;
        }
        engine_.beginBlock(timing);
    }
    if (data.symbolicSampleSize == kSample32) render<float>(data);
    else render<double>(data);
    publishMeters(data);
    return kResultOk;
}
template <typename Sample> void CutterProcessor::render(ProcessData& data) {
    struct Cursor { IParamValueQueue* queue = nullptr; int32 index = 0, offset = 0; double value = 0.0; bool valid = false; };
    std::array<Cursor, kParameterCount> cursors {};
    auto advance = [](Cursor& cursor) {
        cursor.valid = cursor.queue && cursor.index < cursor.queue->getPointCount() &&
            cursor.queue->getPoint(cursor.index, cursor.offset, cursor.value) == kResultOk;
    };
    if (auto* changes = data.inputParameterChanges) {
        for (int32 q = 0; q < changes->getParameterCount(); ++q) {
            auto* queue = changes->getParameterData(q);
            if (!queue || queue->getParameterId() >= kParameterCount) continue;
            auto& cursor = cursors[queue->getParameterId()];
            cursor.queue = queue;
            advance(cursor);
        }
    }
    int32 eventIndex = 0;
    Event event {};
    const int32 eventCount = data.inputEvents ? data.inputEvents->getEventCount() : 0;
    auto advanceEvent = [&]() {
        while (eventIndex < eventCount) {
            if (data.inputEvents->getEvent(eventIndex, event) == kResultOk) return true;
            ++eventIndex;
        }
        return false;
    };
    bool hasEvent = advanceEvent();
    const bool hasOutput = data.outputs && data.numOutputs > 0;
    auto* out = hasOutput ? &data.outputs[0] : nullptr;
    const auto* in = data.inputs && data.numInputs > 0 ? &data.inputs[0] : nullptr;
    Sample** outputs = nullptr;
    Sample** inputs = nullptr;
    if constexpr (std::is_same_v<Sample, float>) {
        if (out) outputs = out->channelBuffers32;
        if (in) inputs = in->channelBuffers32;
    } else {
        if (out) outputs = out->channelBuffers64;
        if (in) inputs = in->channelBuffers64;
    }
    if (out) out->silenceFlags = 0;
    // Parameter-only flushes have no audio, but still deliver every change.
    const int32 iterations = std::max(data.numSamples, 1);
    for (int32 sample = 0; sample < iterations; ++sample) {
        for (uint32_t id = 0; id < kParameterCount; ++id) {
            auto& cursor = cursors[id];
            while (cursor.valid && (data.numSamples == 0 || cursor.offset <= sample)) {
                engine_.setParameter(id, cursor.value);
                ++cursor.index;
                advance(cursor);
            }
        }
        while (hasEvent && (data.numSamples == 0 || event.sampleOffset <= sample)) {
            if (event.type == Event::kNoteOnEvent) {
                if (event.noteOn.velocity > 0.0f)
                    engine_.noteOn(event.noteOn.pitch, event.noteOn.channel, event.noteOn.noteId);
                else engine_.noteOff(event.noteOn.pitch, event.noteOn.channel, event.noteOn.noteId);
            } else if (event.type == Event::kNoteOffEvent) {
                engine_.noteOff(event.noteOff.pitch, event.noteOff.channel, event.noteOff.noteId);
            }
            ++eventIndex;
            hasEvent = advanceEvent();
        }
        if (data.numSamples == 0) continue;
        const double gain = engine_.nextGain();
        if (!out || !outputs) continue;
        for (int32 channel = 0; channel < out->numChannels; ++channel) {
            if (!outputs[channel]) continue;
            const bool silent = in && channel < 64 && (in->silenceFlags & (uint64(1) << channel));
            const Sample input = !silent && inputs && in && channel < in->numChannels && inputs[channel]
                ? inputs[channel][sample] : Sample(0);
            outputs[channel][sample] = input * static_cast<Sample>(gain);
        }
    }
    if (out && outputs) {
        for (int32 channel = 0; channel < std::min(out->numChannels, 64); ++channel) {
            if (!outputs[channel] || std::all_of(outputs[channel], outputs[channel]+data.numSamples,
                [](Sample value) { return value == Sample(0); })) out->silenceFlags |= uint64(1) << channel;
        }
    }
}
void CutterProcessor::publishMeters(ProcessData& data) {
    if (!data.outputParameterChanges) return;
    const auto& meter = engine_.meter();
    const std::array<std::pair<ParamID, double>, 10> values {{
        {kCurrentLevel, meter.level}, {kCurrentTime, meter.time},
        {kLevelProgress, meter.levelProgress}, {kTimeProgress, meter.timeProgress},
        {kStatus, static_cast<double>(meter.status)/4.0},
        {kCurrentRate, rateMeterNormalized(meter.rateQuarterNotes)}, {kRateProgress, meter.rateProgress},
        {kMidiNote, (meter.midiNote+1)/128.0}, {kMidiCount, (meter.midiCount%10000)/9999.0},
        {kCurrentRateTime, rateTimeNormalized(meter.rateMilliseconds)}
    }};
    for (const auto& item : values) {
        int32 queueIndex = 0, pointIndex = 0;
        if (auto* queue = data.outputParameterChanges->addParameterData(item.first, queueIndex))
            queue->addPoint(std::max(0, data.numSamples-1), item.second, pointIndex);
    }
}
tresult PLUGIN_API CutterProcessor::setState(IBStream* stream) {
    Parameters loaded;
    if (!readState(stream, loaded)) return kResultFalse;
    engine_.setParameters(loaded);
    return kResultOk;
}
tresult PLUGIN_API CutterProcessor::getState(IBStream* stream) {
    return writeState(stream, engine_.parameters()) ? kResultOk : kResultFalse;
}
} // namespace cutter
