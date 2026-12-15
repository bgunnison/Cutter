// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#include "CutterEngine.h"

namespace cutter {
namespace {
double progress(double elapsed, double duration, bool loop, bool pingPong) {
    const double p = elapsed/duration;
    if (!loop) return std::min(p, 1.0);
    // Avoid a floating-point accumulation leaving a lane at its endpoint
    // for one sample when the next repetition should have started.
    const double nearest = std::round(p);
    const double snapped = std::abs(p-nearest) < 1e-10 ? nearest : p;
    if (pingPong) {
        const double leg = std::fmod(snapped, 2.0);
        return leg <= 1.0 ? leg : 2.0-leg;
    }
    return snapped-std::floor(snapped);
}
}
bool CutterEngine::prepare(double sampleRate) {
    if (!std::isfinite(sampleRate) || sampleRate <= 0.0) return false;
    sampleRate_ = sampleRate;
    reset();
    return true;
}
void CutterEngine::reset() {
    timing_ = {};
    elapsedBars_ = phase_ = barsPerSample_ = beatsPerSample_ = 0.0;
    gain_ = 1.0;
    started_ = wasPlaying_ = hasPosition_ = pendingPlaybackStart_ = false;
    expectedQuarterPosition_ = 0.0;
    transitionFrom_ = 1.0;
    transitionLength_ = std::max(1, static_cast<int>(std::round(sampleRate_*0.010)));
    transitionSample_ = transitionLength_;
    meter_ = {};
    clearActiveNote();
    rewindFades();
}
void CutterEngine::clearActiveNote() {
    activePitch_ = activeChannel_ = activeNoteId_ = -1;
}
void CutterEngine::stopFades() {
    if (started_) startTransition();
    started_ = false;
    clearActiveNote();
    rewindFades();
    meter_.status = timing_.playing ? Status::Waiting : Status::Stopped;
}
void CutterEngine::rewindFades() {
    elapsedBars_ = phase_ = 0.0;
    meter_.level = params_[kLevelStart];
    meter_.time = params_[kTimeStart];
    updateRate(0.0);
    meter_.levelProgress = meter_.timeProgress = meter_.rateProgress = 0.0;
}
void CutterEngine::updateRate(double progress) {
    meter_.rateQuarterNotes = fadedRatePeriod(params_[kRate],params_[kRateEnd],progress);
    meter_.rateMilliseconds = fadedTimePeriod(params_[kRateTimeStart],params_[kRateTimeEnd],progress);
}
void CutterEngine::setParameters(const Parameters& values) {
    for (uint32_t i = 0; i < kParameterCount; ++i) params_[i] = clamp01(values[i]);
    reset();
}
void CutterEngine::setParameter(uint32_t id, double value) {
    if (id >= kParameterCount) return;
    value = clamp01(value);
    const auto previous = params_[id];
    params_[id] = value;
    if (id == kTriggerSource && triggerSource(previous) != triggerSource(value)) {
        // Entering MIDI Note mode arms the note gate rather than leaving a
        // transport-started fade running before the first note arrives.
        stopFades();
        if (triggerSource(value) != TriggerSource::Midi) trigger();
    }
    if (started_ && previous != value && (id == kRetrigger || id == kLevelPingPong ||
        id == kTimePingPong || id == kRatePingPong || id == kRateMode)) startTransition();
    // A momentary trigger acts on its rising edge; release is harmless.
    if (id == kTrigger && previous < 0.5 && value >= 0.5) trigger();
}
void CutterEngine::beginBlock(const Timing& timing) {
    timing_ = timing;
    timing_.valid = timing.valid && sampleRate_ > 0.0 &&
        std::isfinite(timing.tempo) && timing.tempo > 0.0 &&
        timing.numerator > 0 && timing.denominator > 0 && std::isfinite(timing.quarterPosition);
    const bool starting = timing.playing && !wasPlaying_;
    if (!timing.playing) {
        if (wasPlaying_ || started_) startTransition();
        wasPlaying_ = started_ = hasPosition_ = pendingPlaybackStart_ = false;
        clearActiveNote();
        rewindFades();
        meter_.status = Status::Stopped;
        return;
    }
    wasPlaying_ = true;
    if (starting) pendingPlaybackStart_ = true;
    if (!timing_.valid) { meter_.status = Status::NoTiming; hasPosition_ = false; return; }
    beatsPerSample_ = timing.tempo / (60.0*sampleRate_);
    const double beatsPerBar = timing.numerator * 4.0/timing.denominator;
    barsPerSample_ = beatsPerSample_/beatsPerBar;
    if (pendingPlaybackStart_) {
        // Playback arms MIDI Note mode; its first note starts the fades.
        if (triggerSource(params_[kTriggerSource]) == TriggerSource::Midi) stopFades();
        else {
            trigger();
            phase_ = params_[kRateMode] >= 0.5 ? 0.0 : timing.quarterPosition/ratePeriod(params_[kRate]);
            phase_ -= std::floor(phase_);
        }
        pendingPlaybackStart_ = false;
    } else if (triggerSource(params_[kTriggerSource]) == TriggerSource::Playback && params_[kRateMode] < 0.5) {
        const bool jumped = hasPosition_ && timing.playing &&
            std::abs(timing.quarterPosition-expectedQuarterPosition_) > beatsPerSample_*2.0+1e-7;
        const bool constantRate = rateIndex(params_[kRate]) == rateIndex(params_[kRateEnd]);
        // Anchor on playback start. Constant-rate seeks can realign to the
        // grid; rate sweeps integrate phase continuously across host blocks.
        if (jumped && constantRate) {
            startTransition();
            phase_ = timing.quarterPosition/ratePeriod(params_[kRate]);
            phase_ -= std::floor(phase_);
        }
    }
    expectedQuarterPosition_ = timing.quarterPosition;
    hasPosition_ = true;
}
void CutterEngine::trigger() {
    if (!timing_.valid || !timing_.playing) return;
    if (triggerSource(params_[kTriggerSource]) == TriggerSource::Midi && activePitch_ < 0) return;
    startTransition();
    started_ = true;
    rewindFades();
    meter_.status = Status::Running;
}
void CutterEngine::startTransition() {
    // Preserve the last audible gain. A raised-cosine handover has zero slope
    // at both ends, unlike the old 1 ms linear catch-up at envelope resets.
    transitionFrom_ = gain_;
    transitionSample_ = 0;
}
void CutterEngine::noteOn(int pitch, int channel, int noteId) {
    if (pitch < 0 || pitch > 127 || channel < 0 || channel > 15) return;
    meter_.midiNote = pitch;
    ++meter_.midiCount;
    if (triggerSource(params_[kTriggerSource]) == TriggerSource::Midi && timing_.playing && timing_.valid) {
        activePitch_ = pitch; activeChannel_ = channel; activeNoteId_ = noteId;
        trigger();
    }
}
void CutterEngine::noteOff(int pitch, int channel, int noteId) {
    if (triggerSource(params_[kTriggerSource]) != TriggerSource::Midi || activePitch_ < 0) return;
    if (pitch != activePitch_ || channel != activeChannel_) return;
    // The newest note owns the fade. An older note ending must not cut it off,
    // including repeated pitches when the host supplies distinct VST3 IDs.
    if (activeNoteId_ >= 0 && noteId >= 0 && activeNoteId_ != noteId) return;
    stopFades();
}
double CutterEngine::nextGain() {
    if (timing_.valid && timing_.playing) expectedQuarterPosition_ += beatsPerSample_;
    const bool stopped = !timing_.playing;
    double target = 1.0;
    if (stopped) meter_.status = Status::Stopped;
    else if (!timing_.valid) meter_.status = Status::NoTiming;
    else if (!started_) {
        rewindFades();
        meter_.status = Status::Waiting;
    }
    else {
        const bool loop = params_[kRetrigger] >= 0.5;
        const double levelProgress = progress(elapsedBars_, fadeBars(params_[kLevelBars]), loop, params_[kLevelPingPong] >= 0.5);
        const double timeProgress = progress(elapsedBars_, fadeBars(params_[kTimeBars]), loop, params_[kTimePingPong] >= 0.5);
        const double rateProgress = progress(elapsedBars_, fadeBars(params_[kRateBars]), loop, params_[kRatePingPong] >= 0.5);
        const bool timeRate = params_[kRateMode] >= 0.5;
        const bool constantRate = timeRate ? params_[kRateTimeStart] == params_[kRateTimeEnd]
            : rateIndex(params_[kRate]) == rateIndex(params_[kRateEnd]);
        const bool levelWrap = params_[kLevelPingPong] < 0.5 && levelProgress < meter_.levelProgress && params_[kLevelStart] != params_[kLevelEnd];
        const bool timeWrap = params_[kTimePingPong] < 0.5 && timeProgress < meter_.timeProgress && params_[kTimeStart] != params_[kTimeEnd];
        const bool rateWrap = params_[kRatePingPong] < 0.5 && rateProgress < meter_.rateProgress && !constantRate;
        if (loop && (levelWrap || timeWrap || rateWrap)) startTransition();
        meter_.levelProgress = levelProgress;
        meter_.timeProgress = timeProgress;
        meter_.rateProgress = rateProgress;
        meter_.level = params_[kLevelStart] + (params_[kLevelEnd]-params_[kLevelStart])*meter_.levelProgress;
        meter_.time = params_[kTimeStart] + (params_[kTimeEnd]-params_[kTimeStart])*meter_.timeProgress;
        updateRate(rateProgress);
        const bool rateDone = constantRate || rateProgress >= 1.0;
        meter_.status = !loop && levelProgress >= 1.0 && timeProgress >= 1.0 && rateDone ? Status::Holding : Status::Running;
        if (params_[kBypass] < 0.5)
            target = 1.0 - params_[kWetDry]*meter_.level*muteWave(phase_, meter_.time, params_[kShape]);
        elapsedBars_ += barsPerSample_;
        phase_ += timeRate ? 1000.0/(sampleRate_*meter_.rateMilliseconds) : beatsPerSample_/meter_.rateQuarterNotes;
        phase_ -= std::floor(phase_);
    }
    if (transitionSample_ < transitionLength_) {
        constexpr double pi = 3.14159265358979323846;
        const double x = static_cast<double>(transitionSample_)/transitionLength_;
        const double blend = 0.5-0.5*std::cos(pi*x);
        target = transitionFrom_ + blend*(target-transitionFrom_);
        ++transitionSample_;
    }
    // Preserve the short edge slew for the intentionally sharp square chop.
    const double step = sampleRate_ > 0.0 ? 1.0/(sampleRate_*0.001) : 1.0;
    gain_ += std::clamp(target-gain_, -step, step);
    return gain_;
}
} // namespace cutter
