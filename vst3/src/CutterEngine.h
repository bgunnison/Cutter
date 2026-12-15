// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#pragma once
#include "CutterParams.h"

namespace cutter {
struct Timing {
    bool valid = false;
    bool playing = false;
    double tempo = 0.0;
    int numerator = 0;
    int denominator = 0;
    double quarterPosition = 0.0;
};
struct Meter {
    double level = 0.0, time = 0.5, levelProgress = 0.0, timeProgress = 0.0;
    double rateQuarterNotes = 1.0, rateMilliseconds = 500.0, rateProgress = 0.0;
    Status status = Status::Waiting;
    int midiNote = -1;
    uint32_t midiCount = 0;
};
class CutterEngine {
public:
    bool prepare(double sampleRate);
    void reset();
    void setParameter(uint32_t id, double value);
    const Parameters& parameters() const { return params_; }
    void setParameters(const Parameters& parameters);
    void beginBlock(const Timing& timing);
    void trigger();
    void noteOn(int pitch = 60, int channel = 0, int noteId = -1);
    void noteOff(int pitch, int channel = 0, int noteId = -1);
    double nextGain();
    const Meter& meter() const { return meter_; }
private:
    void startTransition();
    void rewindFades();
    void stopFades();
    void clearActiveNote();
    void updateRate(double progress);
    Parameters params_ = kDefaults;
    Meter meter_;
    Timing timing_;
    double sampleRate_ = 0.0, phase_ = 0.0, elapsedBars_ = 0.0;
    double barsPerSample_ = 0.0, beatsPerSample_ = 0.0, gain_ = 1.0;
    double expectedQuarterPosition_ = 0.0, transitionFrom_ = 1.0;
    int transitionSample_ = 0, transitionLength_ = 0;
    bool started_ = false, wasPlaying_ = false, hasPosition_ = false;
    bool pendingPlaybackStart_ = false;
    int activePitch_ = -1, activeChannel_ = -1, activeNoteId_ = -1;
};
} // namespace cutter
