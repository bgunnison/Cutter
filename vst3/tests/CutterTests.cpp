// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#include "CutterEngine.h"
#include "CutterProcessor.h"
#include "CutterState.h"
#include "public.sdk/source/common/memorystream.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "public.sdk/source/vst/hosting/eventlist.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include <iostream>
#include <stdexcept>
#include <vector>
#include <limits>

using namespace cutter;
using namespace Steinberg;
using namespace Steinberg::Vst;
void check(bool condition, const char* message) { if (!condition) throw std::runtime_error(message); }
void near(double actual, double expected, double tolerance, const char* message) {
    if (std::abs(actual-expected) > tolerance) {
        std::cerr << message << ": actual " << actual << ", expected " << expected << '\n';
        throw std::runtime_error(message);
    }
}
Timing timing(double bpm = 120, int n = 4, int d = 4, bool playing = true) {
    return {true, playing, bpm, n, d, 0.0};
}
void run(CutterEngine& e, int samples) { for (int i = 0; i < samples; ++i) e.nextGain(); }
CutterEngine engine(Parameters p = kDefaults) {
    CutterEngine e; check(e.prepare(48000), "prepare"); e.setParameters(p); return e;
}
void waveform() {
    constexpr double pi = 3.14159265358979323846;
    for (int i = 0; i < 1000; ++i) {
        const double phase = i/1000.0;
        near(muteWave(phase,0.5,1), 0.5-0.5*std::cos(2*pi*phase), 1e-12, "sine endpoint");
        near(muteWave(phase,0,0.5), 0, 0, "zero duty");
        near(muteWave(phase,1,0.5), 1, 0, "full duty");
        for (double duty : {0.01,0.2,0.5,0.9,0.99}) {
            const double v = muteWave(phase,duty,0.4);
            check(std::isfinite(v) && v >= 0 && v <= 1, "wave bounded");
            near(v,0.6*muteWave(phase,duty,0)+0.4*muteWave(phase,duty,1),1e-12,"continuous morph");
        }
    }
    int muted = 0;
    for (int i = 0; i < 10000; ++i) muted += muteWave((i+0.5)/10000,0.3,0) > 0.5;
    check(muted == 3000, "duty gives correct muted fraction");
}
void fades() {
    auto p=kDefaults; p[kLevelBars]=barsNormalized(1); p[kTimeBars]=barsNormalized(2);
    p[kTimeStart]=0.8; p[kTimeEnd]=0.2;
    auto e=engine(p); e.beginBlock(timing());
    run(e,48000); e.nextGain();
    near(e.meter().level,0.5,1e-9,"half-bar level");
    near(e.meter().time,0.65,1e-9,"independent falling duty");
    run(e,144000); e.nextGain();
    near(e.meter().level,1,1e-9,"one-shot holds level end");
    near(e.meter().time,0.2,1e-9,"one-shot holds time end");
    check(e.meter().status==Status::Holding,"one-shot complete");
    e.trigger(); e.nextGain(); near(e.meter().level,0,0,"manual restart");
}
void looping() {
    auto p=kDefaults; p[kRetrigger]=1; p[kLevelBars]=barsNormalized(1); p[kTimeBars]=barsNormalized(2);
    p[kTimeStart]=0; p[kTimeEnd]=1;
    auto e=engine(p); e.beginBlock(timing()); run(e,96000); e.nextGain();
    near(e.meter().level,0,1e-9,"level loop resets at one bar");
    near(e.meter().time,0.5,1e-9,"time loop still halfway");
    check(e.meter().status==Status::Running,"loop remains active");
    run(e,96000); e.nextGain(); near(e.meter().time,0,1e-4,"time loops after two bars");
}
void musicalTime() {
    auto p=kDefaults; p[kLevelBars]=barsNormalized(1);
    auto e=engine(p); e.beginBlock(timing(120,3,4)); run(e,72000); e.nextGain();
    near(e.meter().level,1,1e-8,"three-four bar length");
    e.reset(); e.beginBlock(timing(120,7,8)); run(e,84000); e.nextGain();
    near(e.meter().level,1,1e-8,"seven-eight bar length");
    e.reset(); e.beginBlock(timing(120)); run(e,24000);
    e.beginBlock(timing(60)); run(e,48000); e.nextGain();
    near(e.meter().level,0.5,1e-8,"tempo changes preserve elapsed musical time");
    auto invalid=timing(); invalid.valid=false; e.beginBlock(invalid); run(e,1000);
    check(e.meter().status==Status::NoTiming,"missing host timing reported");
    near(e.nextGain(),1,0,"missing timing returns dry");
}
void activation() {
    auto p=kDefaults; p[kTriggerSource]=0.5;
    auto e=engine(p); e.beginBlock(timing()); run(e,100);
    check(e.meter().status==Status::Waiting,"MIDI Note mode waits for first note after play");
    e.noteOn(72); e.nextGain(); near(e.meter().levelProgress,0,0,"MIDI retriggers");
    check(e.meter().midiNote==72 && e.meter().midiCount==1,"MIDI reception visible");
    p[kTriggerSource]=1; e=engine(p); e.beginBlock(timing()); run(e,100); e.noteOn(); e.nextGain();
    check(e.meter().levelProgress>0,"manual mode counts MIDI without retrigger");
    e.setParameter(kTrigger,1); run(e,100); e.setParameter(kTrigger,0); e.nextGain();
    check(e.meter().levelProgress>0,"trigger release does not restart");
    e.setParameter(kTrigger,1); e.nextGain(); near(e.meter().levelProgress,0,0,"second button press restarts");
    e=engine(); e.beginBlock(timing()); run(e,1000);
    e.beginBlock(timing(120,4,4,false)); run(e,100);
    check(e.meter().status==Status::Stopped,"transport stops effect");
    e.beginBlock(timing()); e.nextGain(); near(e.meter().levelProgress,0,0,"playback restart resets fade");
}
void transportAllModes() {
    for(double source : {0.0,0.5,1.0}) {
        auto p=kDefaults; p[kTriggerSource]=source; p[kRetrigger]=1;
        p[kLevelStart]=p[kLevelEnd]=1; p[kTimeStart]=p[kTimeEnd]=1;
        auto e=engine(p); e.beginBlock(timing(120,4,4,false));
        e.noteOn(67); e.setParameter(kTrigger,1); run(e,1000);
        near(e.nextGain(),1,0,"stopped transport remains dry despite notes/button");
        near(e.meter().levelProgress,0,0,"stopped triggers do not run fade clocks");
        check(e.meter().midiCount==1,"stopped note receipt is still visible");
        e.beginBlock(timing()); run(e,1000);
        if (source==0.5) {
            near(e.nextGain(),1,0,"play arms MIDI Note mode without starting fades");
            e.noteOn(67); run(e,1000);
        }
        near(e.nextGain(),0,0,"play enables effect in all source modes");
        e.beginBlock(timing(120,4,4,false)); run(e,1000);
        near(e.nextGain(),1,0,"stop returns dry in every source mode");
        near(e.meter().rateProgress,0,0,"stop rewinds all fade clocks");
        auto missing=timing(); missing.valid=false; e.beginBlock(missing); run(e,1000);
        check(e.meter().status==Status::NoTiming,"missing timing visible on playback start");
        e.beginBlock(timing()); e.nextGain();
        near(e.meter().levelProgress,0,0,"start waits for valid timing without losing activation");
        run(e,1000); missing.playing=false; e.beginBlock(missing); run(e,1000);
        check(e.meter().status==Status::Stopped,"stop honored when musical timing invalid");
        e.beginBlock(timing()); e.nextGain(); near(e.meter().levelProgress,0,0,"restart after invalid stopped context");
    }
}
void midiNoteLifecycle() {
    auto p=kDefaults; p[kTriggerSource]=0.5; p[kRetrigger]=1;
    p[kTimeStart]=0.2; p[kTimeEnd]=0.8;
    p[kRate]=12.0/15.0; p[kRateEnd]=4.0/15.0;
    p[kLevelBars]=p[kTimeBars]=p[kRateBars]=barsNormalized(0.25);
    p[kLevelPingPong]=p[kTimePingPong]=p[kRatePingPong]=1;
    auto e=engine(p); e.beginBlock(timing()); run(e,1000);
    check(e.meter().status==Status::Waiting,"play waits for MIDI note");
    e.setParameter(kTrigger,1); run(e,1000);
    near(e.meter().levelProgress,0,0,"manual button cannot open closed MIDI note gate");
    e.noteOn(60,0,10); e.nextGain();
    near(e.meter().levelProgress,0,0,"first note starts level at beginning");
    near(e.meter().timeProgress,0,0,"first note starts time at beginning");
    near(e.meter().rateProgress,0,0,"first note starts rate at beginning");
    run(e,12000); e.noteOn(62,0,11); e.nextGain();
    near(e.meter().levelProgress,0,0,"next note restarts level");
    near(e.meter().timeProgress,0,0,"next note restarts time");
    near(e.meter().rateProgress,0,0,"next note restarts rate");
    run(e,1000); e.noteOff(60,0,10); e.nextGain();
    check(e.meter().levelProgress>0,"older overlapping note-off does not reset newer note");
    e.noteOff(62,1,11); e.nextGain(); check(e.meter().levelProgress>0,"wrong channel note-off ignored");
    e.noteOff(62,0,12); e.nextGain(); check(e.meter().levelProgress>0,"wrong note ID ignored");
    e.noteOff(62,0,11); e.nextGain();
    near(e.meter().level,0,0,"active note end resets level start value");
    near(e.meter().time,0.2,0,"active note end resets time start value");
    near(e.meter().rateQuarterNotes,4,0,"active note end resets rate start value");
    check(e.meter().status==Status::Waiting,"active note end waits for next note");
    run(e,1000); near(e.nextGain(),1,0,"note end returns dry with click suppression");
    near(e.meter().rateProgress,0,0,"loop and Ping-Pong cannot run between notes");
    e.noteOn(62,1,12); run(e,1000); e.noteOn(62,1,13); run(e,1000);
    e.noteOff(62,1,12); e.nextGain(); check(e.meter().levelProgress>0,"older repeated-pitch ID does not release newest note");
    e.noteOff(62,1,13); e.nextGain(); check(e.meter().status==Status::Waiting,"newest repeated-pitch note-off resets");
    e.noteOn(64); run(e,1000); e.noteOff(64); e.nextGain();
    check(e.meter().status==Status::Waiting,"pitch/channel matching works without optional note IDs");
    e.noteOn(65); run(e,1000); e.beginBlock(timing(120,4,4,false)); run(e,1000);
    e.beginBlock(timing()); run(e,1000);
    check(e.meter().status==Status::Waiting,"transport restart discards the old MIDI gate");
    e.noteOff(65); e.nextGain(); check(e.meter().status==Status::Waiting,"late release after stop ignored");
    p[kRetrigger]=0; e=engine(p); e.beginBlock(timing()); e.noteOn(60); run(e,30000); e.nextGain();
    check(e.meter().status==Status::Holding,"one-shot can hold end while a note remains held");
    e.noteOff(60); e.nextGain(); near(e.meter().levelProgress,0,0,"one-shot held endpoint resets at note end");
}
void pingPongFades() {
    auto p=kDefaults; p[kRetrigger]=1;
    p[kLevelPingPong]=p[kTimePingPong]=p[kRatePingPong]=1;
    p[kLevelStart]=0.2; p[kLevelEnd]=0.8; p[kLevelBars]=barsNormalized(0.25);
    p[kTimeStart]=0.8; p[kTimeEnd]=0.2; p[kTimeBars]=barsNormalized(0.5);
    p[kRate]=12.0/15.0; p[kRateEnd]=4.0/15.0; p[kRateBars]=barsNormalized(0.75);
    auto e=engine(p); e.beginBlock(timing());
    int rendered=0;
    auto at=[&](int sample) { while(rendered<=sample) { e.nextGain(); ++rendered; } };
    at(24000); near(e.meter().level,0.8,1e-8,"level ping-pong reaches end after one leg");
    near(e.meter().time,0.5,1e-8,"independent duty still going forward");
    at(36000); near(e.meter().level,0.5,1e-8,"level ping-pong returns");
    near(e.meter().rateQuarterNotes,1,1e-8,"rate halfway forward");
    at(48000); near(e.meter().level,0.2,1e-8,"level round trip uses twice fade bars");
    near(e.meter().time,0.2,1e-8,"opposite-direction duty reaches its end");
    at(72000); near(e.meter().time,0.5,1e-8,"duty returns independently");
    near(e.meter().rateQuarterNotes,0.25,1e-8,"rate reaches fast endpoint");
    at(108000); near(e.meter().rateQuarterNotes,1,1e-8,"rate returns logarithmically");
    at(144000); near(e.meter().rateQuarterNotes,4,1e-8,"rate completes full round trip");
    p[kRetrigger]=0; e=engine(p); e.beginBlock(timing()); run(e,200000); e.nextGain();
    near(e.meter().level,0.8,0,"one-shot ignores ping-pong repeat");
    near(e.meter().time,0.2,1e-12,"one-shot duty holds end");
    near(e.meter().rateQuarterNotes,0.25,0,"one-shot rate holds end");
    p=kDefaults; p[kRetrigger]=p[kLevelPingPong]=1; p[kLevelBars]=barsNormalized(0.25);
    p[kTimeStart]=p[kTimeEnd]=1;
    e=engine(p); e.beginBlock(timing()); run(e,24100);
    near(e.nextGain(),100.0/24000.0,1e-8,"return leg does not restart smoothing every sample");
    p[kLevelPingPong]=0; p[kTimePingPong]=1;
    p[kTimeStart]=0.2; p[kTimeEnd]=0.8; p[kTimeBars]=barsNormalized(0.25);
    e=engine(p); e.beginBlock(timing()); run(e,36000); e.nextGain();
    near(e.meter().levelProgress,0.5,1e-8,"unselected level keeps restart loop");
    near(e.meter().timeProgress,0.5,1e-8,"selected duty has independent return leg");
}
void gainBounds() {
    auto p=kDefaults; p[kLevelStart]=p[kLevelEnd]=1; p[kTimeStart]=p[kTimeEnd]=1;
    auto e=engine(p); e.beginBlock(timing()); run(e,1000);
    near(e.nextGain(),0,0,"full mute reaches actual silence");
    e.setParameter(kBypass,1); run(e,100); near(e.nextGain(),1,0,"bypass dry");
    e.setParameter(kBypass,0); e.setParameter(kWetDry,0); run(e,100); near(e.nextGain(),1,0,"zero wet dry");
    e.setParameter(kWetDry,1); e.setParameter(kTimeStart,0.5); e.setParameter(kTimeEnd,0.5);
    double prev=e.nextGain();
    for (int i=0;i<96000;++i) { const double g=e.nextGain(); check(g>=0 && g<=1,"gain bounds");
        check(std::abs(g-prev)<=1.0/48.0+1e-12,"click suppression slew bound"); prev=g; }
}
void rateFades() {
    auto p=kDefaults;
    p[kRate]=12.0/15.0; p[kRateEnd]=4.0/15.0; p[kRateBars]=barsNormalized(1);
    auto e=engine(p); e.beginBlock(timing()); e.nextGain();
    near(e.meter().rateQuarterNotes,4,0,"rate begins at whole note");
    run(e,47999); e.nextGain();
    near(e.meter().rateQuarterNotes,1,1e-8,"rate midpoint has equal musical ratios");
    run(e,48000); e.nextGain();
    near(e.meter().rateQuarterNotes,0.25,0,"rate reaches sixteenth note");
    run(e,48000); e.nextGain(); near(e.meter().rateQuarterNotes,0.25,0,"one-shot rate holds end");
    p[kRetrigger]=1; e=engine(p); e.beginBlock(timing()); run(e,96000); e.nextGain();
    near(e.meter().rateProgress,0,1e-9,"rate loops at its own bar duration");
    near(e.meter().rateQuarterNotes,4,1e-8,"rate loop returns to start");
    near(e.meter().levelProgress,0.25,1e-8,"rate loop leaves level fade independent");
    std::swap(p[kRate],p[kRateEnd]); p[kRetrigger]=0;
    e=engine(p); e.beginBlock(timing(120,3,4)); run(e,36000); e.nextGain();
    near(e.meter().rateQuarterNotes,1,1e-8,"slowing rate uses host three-four bars");
    for (double q : {0.0625, 1.0/3.0, 1.0, 4.0, 32.0})
        near(rateMeterPeriod(rateMeterNormalized(q)),q,1e-12,"rate meter round trip");
    // Count audible gain cycles as well as checking the parameter meter.
    for (bool slowing : {false,true}) {
        p=kDefaults; p[kShape]=1; p[kLevelStart]=p[kLevelEnd]=1;
        p[kRate]=slowing ? 4.0/15.0 : 12.0/15.0;
        p[kRateEnd]=slowing ? 12.0/15.0 : 4.0/15.0;
        p[kRateBars]=barsNormalized(1);
        e=engine(p); e.beginBlock(timing());
        int early=0, late=0; double previous=1;
        for(int i=0;i<120000;++i) {
            const double g=e.nextGain();
            if(previous<=0.5 && g>0.5) {
                if(i>=480 && i<24480) ++early;
                if(i>=96000) ++late;
            }
            previous=g;
        }
        check(slowing ? early>=2 && late<=1 : early<=1 && late>=3,
            "audio tremolo frequency follows the rate fade in both directions");
    }
}
void phaseAcrossBlocks() {
    auto p=kDefaults; p[kShape]=1; p[kLevelStart]=p[kLevelEnd]=1;
    p[kRate]=12.0/15.0; p[kRateEnd]=4.0/15.0; p[kRateBars]=barsNormalized(0.25); p[kRetrigger]=1;
    auto reference=engine(p), blocked=engine(p); reference.beginBlock(timing());
    constexpr int blockSize=137;
    for (int i=0;i<100000;++i) {
        if (i%blockSize==0) { auto t=timing(); t.quarterPosition=i/24000.0; blocked.beginBlock(t); }
        near(blocked.nextGain(),reference.nextGain(),1e-12,"rate sweep is independent of host block size");
    }
}
void timeRates() {
    auto p=kDefaults; p[kRateMode]=1; p[kShape]=1; p[kLevelStart]=p[kLevelEnd]=1;
    p[kRateTimeStart]=p[kRateTimeEnd]=rateTimeNormalized(250);
    auto slow=engine(p), fast=engine(p);
    auto low=timing(60), high=timing(180); low.quarterPosition=13.25; high.quarterPosition=87.5;
    slow.beginBlock(low); fast.beginBlock(high);
    double previous=1; int cycles=0;
    for(int i=0;i<96000;++i) {
        if(i==48000) { high.tempo=95; high.quarterPosition=800; fast.beginBlock(high); }
        const double gain=slow.nextGain();
        near(fast.nextGain(),gain,1e-12,"TIME frequency and phase ignore tempo changes and musical seeks");
        if(previous<0.5 && gain>=0.5) ++cycles;
        previous=gain;
    }
    check(cycles==8,"250 ms rate produces eight audible cycles in two seconds");
    near(slow.meter().rateMilliseconds,250,1e-10,"TIME meter uses milliseconds");
    p=kDefaults; p[kRateMode]=1; p[kRateBars]=barsNormalized(1);
    p[kRateTimeStart]=rateTimeNormalized(1000); p[kRateTimeEnd]=rateTimeNormalized(250);
    auto e=engine(p); e.beginBlock(timing()); run(e,48000); e.nextGain();
    near(e.meter().rateMilliseconds,500,1e-7,"TIME fade midpoint has equal frequency ratios");
    run(e,48000); e.nextGain(); near(e.meter().rateMilliseconds,250,1e-10,"TIME one-shot reaches end");
    run(e,1000); e.nextGain(); near(e.meter().rateMilliseconds,250,1e-10,"TIME one-shot holds end");
    p[kRetrigger]=p[kRatePingPong]=1; e=engine(p); e.beginBlock(timing());
    int rendered=0;
    auto at=[&](int sample) { while(rendered<=sample) { e.nextGain(); ++rendered; } };
    at(96000); near(e.meter().rateMilliseconds,250,1e-7,"TIME ping-pong reaches end after one bar");
    at(144000); near(e.meter().rateMilliseconds,500,1e-7,"TIME ping-pong return midpoint");
    at(192000); near(e.meter().rateMilliseconds,1000,1e-7,"TIME ping-pong returns to start");
    near(e.meter().levelProgress,0.5,1e-8,"TIME rate loop leaves level fade independent");
    p[kRatePingPong]=0; e=engine(p); e.beginBlock(timing()); run(e,96000); e.nextGain();
    near(e.meter().rateMilliseconds,1000,1e-7,"TIME retrigger loop resets to start");
    p[kShape]=1; p[kLevelStart]=p[kLevelEnd]=1; p[kRateBars]=barsNormalized(0.25); p[kRatePingPong]=1;
    auto reference=engine(p), blocked=engine(p); reference.beginBlock(timing());
    for(int i=0;i<100000;++i) {
        if(i%137==0) { auto t=timing(); t.quarterPosition=i/24000.0; blocked.beginBlock(t); }
        near(blocked.nextGain(),reference.nextGain(),1e-12,"TIME sweep is independent of audio block size");
    }
    p[kTriggerSource]=0.5; e=engine(p); e.beginBlock(timing()); e.noteOn(60); run(e,12000); e.nextGain();
    near(e.meter().rateMilliseconds,500,1e-7,"MIDI starts TIME fade");
    e.noteOn(62); e.nextGain(); near(e.meter().rateMilliseconds,1000,1e-10,"next MIDI note restarts TIME rate");
    run(e,1000); e.noteOff(62); e.nextGain();
    near(e.meter().rateMilliseconds,1000,1e-10,"MIDI release resets TIME start");
    check(e.meter().status==Status::Waiting,"TIME MIDI mode waits after release");
    e=engine(p); e.beginBlock(timing()); e.noteOn(); run(e,1000);
    const double before=e.nextGain(); e.setParameter(kRateMode,0);
    near(e.nextGain(),before,1e-12,"rate mode switch starts with continuous gain");
    for(double ms : {10.0,250.0,500.0,16000.0})
        near(rateTimeMs(rateTimeNormalized(ms)),ms,1e-10,"TIME parameter conversion round trip");
}
void minimumTimeAudio() {
    // Exercise the exact normalized-zero endpoint, including an edit made
    // while the waveform is fully muted, rather than only testing the meter.
    for (double sampleRate : {44100.0,48000.0,96000.0}) {
        for (double shape : {0.0,1.0}) {
            for (bool midi : {false,true}) {
                for (bool sweep : {false,true}) {
                    auto p=kDefaults;
                    p[kRateMode]=1; p[kShape]=shape; p[kLevelStart]=p[kLevelEnd]=1;
                    p[kTriggerSource]=midi ? 0.5 : 0.0;
                    p[kRateTimeStart]=p[kRateTimeEnd]=rateTimeNormalized(500);
                    p[kRateBars]=barsNormalized(0.25);
                    p[kRetrigger]=p[kRatePingPong]=sweep ? 1.0 : 0.0;
                    CutterEngine e; check(e.prepare(sampleRate),"minimum TIME prepare");
                    e.setParameters(p); e.beginBlock(timing());
                    if (midi) e.noteOn(60);
                    run(e,static_cast<int>(sampleRate*0.25));
                    check(e.nextGain()<0.01,"edit begins in the muted part of the cycle");
                    e.setParameter(kRateTimeStart,0);
                    if (!sweep) e.setParameter(kRateTimeEnd,0);
                    double lowestRms=1;
                    for (int second=0;second<4;++second) {
                        double energy=0; int cycles=0; double previous=1;
                        for (int sample=0;sample<static_cast<int>(sampleRate);++sample) {
                            const double gain=e.nextGain();
                            check(std::isfinite(gain) && gain>=0 && gain<=1,"minimum TIME gain finite and bounded");
                            energy+=gain*gain;
                            if (previous<0.5 && gain>=0.5) ++cycles;
                            previous=gain;
                        }
                        const double rms=std::sqrt(energy/sampleRate);
                        lowestRms=std::min(lowestRms,rms);
                        check(rms>0.3,"10 ms fixed or looping TIME fade must remain audible");
                        if (!sweep) check(cycles>=99 && cycles<=101,"10 ms produces 100 audible cycles per second");
                    }
                    std::cout<<"10 ms "<<sampleRate<<" Hz, shape "<<shape<<", MIDI "<<midi
                        <<", sweep "<<sweep<<": minimum RMS "<<lowestRms<<'\n';
                }
            }
        }
    }
}
void retriggerTransitions() {
    auto p=kDefaults; p[kShape]=1; p[kLevelStart]=p[kLevelEnd]=1; p[kTriggerSource]=1;
    auto e=engine(p); e.beginBlock(timing()); e.trigger(); run(e,12000);
    double previous=e.nextGain(); check(previous<1e-6,"sine at deepest point before retrigger");
    e.trigger(); near(e.nextGain(),previous,1e-12,"manual retrigger has no gain jump");
    double maxStep=0;
    for (int i=0;i<600;++i) { const double g=e.nextGain(); maxStep=std::max(maxStep,std::abs(g-previous)); previous=g; }
    check(maxStep<0.004,"retrigger slope reduced beyond old 1 ms ramp");
    e.trigger(); run(e,200); previous=e.nextGain(); e.trigger();
    near(e.nextGain(),previous,1e-12,"retrigger during handover stays continuous");
    // A full-depth level reset occurs while the LFO would otherwise be muted.
    p=kDefaults; p[kRetrigger]=1; p[kLevelBars]=barsNormalized(0.25);
    p[kTimeStart]=p[kTimeEnd]=1;
    e=engine(p); e.beginBlock(timing()); run(e,23999); previous=e.nextGain();
    near(e.nextGain(),previous,1e-12,"loop boundary has no gain jump");
    maxStep=0;
    for (int i=0;i<600;++i) { const double g=e.nextGain(); maxStep=std::max(maxStep,std::abs(g-previous)); previous=g; }
    check(maxStep<0.004,"loop reset uses the curved 10 ms handover");
    std::cout<<"Loop reset maximum gain step: "<<maxStep<<" (old full-scale 1 ms ramp: "<<1.0/48.0<<")\n";
    for (bool rateLane : {false,true}) {
        p=kDefaults; p[kRetrigger]=1; p[kShape]=1; p[kLevelStart]=p[kLevelEnd]=1;
        if(rateLane) { p[kRate]=12.0/15.0; p[kRateEnd]=4.0/15.0; p[kRateBars]=barsNormalized(0.25); }
        else { p[kTimeStart]=0.1; p[kTimeEnd]=0.9; p[kTimeBars]=barsNormalized(0.25); }
        e=engine(p); e.beginBlock(timing()); run(e,23999); previous=e.nextGain();
        near(e.nextGain(),previous,1e-12,"independent duty/rate loop reset is continuous");
    }
}
void state() {
    Parameters p=kDefaults; p[kLevelStart]=0.73; p[kRetrigger]=1; p[kTrigger]=1;
    p[kRateEnd]=4.0/15.0; p[kRateBars]=barsNormalized(8);
    p[kLevelPingPong]=p[kRatePingPong]=1;
    p[kRateMode]=1; p[kRateTimeStart]=rateTimeNormalized(35); p[kRateTimeEnd]=rateTimeNormalized(3200);
    MemoryStream stream; check(writeState(&stream,p),"write state");
    stream.seek(0,IBStream::kIBSeekSet,nullptr); Parameters restored {};
    check(readState(&stream,restored),"read state"); p[kTrigger]=0;
    check(restored==p,"state round trip and trigger not persisted");
    stream.setSize(stream.getSize()-1); stream.seek(0,IBStream::kIBSeekSet,nullptr);
    Parameters untouched=kDefaults; check(!readState(&stream,untouched),"truncated state rejected");
    check(untouched==kDefaults,"invalid state commits nothing");
    MemoryStream bad; IBStreamer writer(&bad,kLittleEndian);
    writer.writeInt32(kStateMagic); writer.writeInt32(999);
    bad.seek(0,IBStream::kIBSeekSet,nullptr); check(!readState(&bad,untouched),"future version rejected");
    MemoryStream legacy; IBStreamer legacyWriter(&legacy,kLittleEndian);
    legacyWriter.writeInt32(kStateMagic); legacyWriter.writeInt32(1);
    auto old=kDefaults; old[kRate]=7.0/15.0; old[kLevelEnd]=0.63;
    for(uint32_t i=0;i<13;++i) legacyWriter.writeDouble(old[i]);
    legacy.seek(0,IBStream::kIBSeekSet,nullptr); check(readState(&legacy,restored),"version 1 loads");
    near(restored[kRate],old[kRate],0,"legacy rate start preserved");
    near(restored[kRateEnd],old[kRate],0,"legacy constant rate preserved");
    near(restored[kLevelEnd],0.63,0,"legacy fade settings preserved");
    near(restored[kLevelPingPong],0,0,"version 1 does not enable new ping-pong");
    MemoryStream v2; IBStreamer v2Writer(&v2,kLittleEndian);
    v2Writer.writeInt32(kStateMagic); v2Writer.writeInt32(2);
    old[kRateEnd]=4.0/15.0; old[kRateBars]=barsNormalized(8);
    for(uint32_t i=0;i<15;++i) v2Writer.writeDouble(old[i]);
    v2.seek(0,IBStream::kIBSeekSet,nullptr); check(readState(&v2,restored),"version 2 loads");
    near(restored[kRateEnd],old[kRateEnd],0,"version 2 rate sweep preserved");
    near(restored[kRatePingPong],0,0,"version 2 rate ping-pong disabled");
    near(restored[kRateMode],0,0,"version 2 opens in SYNC");
    MemoryStream v3; IBStreamer v3Writer(&v3,kLittleEndian);
    v3Writer.writeInt32(kStateMagic); v3Writer.writeInt32(3);
    old[kRatePingPong]=1;
    for(uint32_t i=0;i<18;++i) v3Writer.writeDouble(old[i]);
    v3.seek(0,IBStream::kIBSeekSet,nullptr); check(readState(&v3,restored),"version 3 loads");
    near(restored[kRatePingPong],1,0,"version 3 ping-pong preserved");
    near(restored[kRateEnd],old[kRateEnd],0,"version 3 rate sweep preserved");
    near(restored[kRateMode],0,0,"version 3 preserves original SYNC sound");
    near(rateTimeMs(restored[kRateTimeStart]),500,1e-10,"legacy TIME defaults to 500 ms");
}
void addParam(ParameterChanges& changes, ParamID id, int32 offset, double value) {
    int32 queueIndex=0, pointIndex=0;
    changes.addParameterData(id,queueIndex)->addPoint(offset,value,pointIndex);
}
template<typename Sample> void processorAudio(int sampleSize) {
    CutterProcessor p; check(p.initialize(nullptr)==kResultOk,"processor initialize");
    BusInfo midiBus {}; check(p.getBusInfo(kEvent,kInput,0,midiBus)==kResultOk && midiBus.channelCount==16,
        "MIDI input advertises all sixteen channels");
    ProcessSetup setup {}; setup.sampleRate=48000; setup.maxSamplesPerBlock=1024; setup.symbolicSampleSize=sampleSize;
    check(p.setupProcessing(setup)==kResultOk,"processor setup"); p.setActive(true); p.setProcessing(true);
    ProcessContext context {}; context.state=ProcessContext::kPlaying|ProcessContext::kTempoValid|
        ProcessContext::kTimeSigValid|ProcessContext::kProjectTimeMusicValid;
    context.tempo=120; context.timeSigNumerator=4; context.timeSigDenominator=4; context.sampleRate=48000;
    std::array<Sample,1024> left, right, resultL {}, resultR {}; left.fill(1); right.fill(-0.5);
    Sample* ins[]={left.data(),right.data()}; Sample* outs[]={resultL.data(),resultR.data()};
    AudioBusBuffers input {}, output {}; input.numChannels=output.numChannels=2;
    if constexpr (std::is_same_v<Sample,float>) { input.channelBuffers32=ins; output.channelBuffers32=outs; }
    else { input.channelBuffers64=ins; output.channelBuffers64=outs; }
    ParameterChanges changes;
    addParam(changes,kTriggerSource,0,0.5); addParam(changes,kLevelStart,0,1); addParam(changes,kLevelEnd,0,1);
    addParam(changes,kTimeStart,0,1); addParam(changes,kTimeEnd,0,1);
    EventList events; Event note {}; note.type=Event::kNoteOnEvent; note.sampleOffset=100;
    note.noteOn.velocity=1; note.noteOn.pitch=60; note.noteOn.channel=15; note.noteOn.noteId=7; events.addEvent(note);
    Event second=note; second.sampleOffset=700; second.noteOn.pitch=62; second.noteOn.noteId=8; events.addEvent(second);
    Event off {}; off.type=Event::kNoteOffEvent; off.sampleOffset=900; off.noteOff.pitch=60;
    off.noteOff.channel=15; off.noteOff.noteId=7; events.addEvent(off);
    ProcessData data {}; data.numSamples=1024; data.symbolicSampleSize=sampleSize; data.numInputs=data.numOutputs=1;
    ParameterChanges meterChanges;
    auto meterValue=[&](ParamID id) {
        for(int32 i=0;i<meterChanges.getParameterCount();++i) {
            auto* queue=meterChanges.getParameterData(i); if(queue->getParameterId()!=id) continue;
            int32 offset=0; double value=0; check(queue->getPoint(queue->getPointCount()-1,offset,value)==kResultOk,"read meter");
            return value;
        }
        throw std::runtime_error("missing processor meter");
    };
    data.inputs=&input; data.outputs=&output; data.processContext=&context; data.inputParameterChanges=&changes; data.inputEvents=&events;
    data.outputParameterChanges=&meterChanges;
    check(p.process(data)==kResultOk,"processor render");
    for(int i=0;i<100;++i) near(resultL[i],1,1e-7,"MIDI Note waits dry until first note sample");
    near(resultL[100],resultL[99],1e-7,"MIDI handover begins without gain jump at note sample");
    check(resultL[101]<resultL[100],"MIDI handover continues on time");
    near(resultL[600],0,1e-7,"MIDI mute reaches silence while note held");
    near(meterValue(kLevelProgress),323.0/384000.0,1e-12,"next note at sample 700 restarts exactly; older note-off ignored");
    near(meterValue(kMidiNote),63.0/128.0,0,"MIDI pitch receipt published");
    near(meterValue(kMidiCount),2.0/9999.0,0,"MIDI note count published");
    for(int i=0;i<1024;++i) near(resultR[i],-0.5*resultL[i],1e-7,"stereo gain linked");
    changes.clearQueue(); events.clear(); off.sampleOffset=400; off.noteOff.pitch=62; off.noteOff.noteId=8; events.addEvent(off);
    meterChanges.clearQueue(); p.process(data);
    near(resultL[399],0,1e-7,"held note still active before release sample");
    near(resultL[400],resultL[399],1e-7,"note-off transition begins exactly without gain jump");
    check(resultL[401]>resultL[400],"release starts returning dry after exact note-off sample");
    near(resultL[1000],1,1e-7,"note end returns dry");
    near(meterValue(kLevelProgress),0,0,"note end rewinds level fade");
    near(meterValue(kTimeProgress),0,0,"note end rewinds time fade");
    near(meterValue(kRateProgress),0,0,"note end rewinds rate fade");
    events.clear(); note.noteOn.noteId=9; events.addEvent(note);
    Event zero=note; zero.sampleOffset=700; zero.noteOn.velocity=0; events.addEvent(zero);
    meterChanges.clearQueue(); p.process(data);
    near(meterValue(kLevelProgress),0,0,"zero-velocity note-on resets as note-off");
    near(meterValue(kMidiCount),3.0/9999.0,0,"zero-velocity note-on not counted as new note");
    events.clear(); note.noteOn.noteId=10; events.addEvent(note);
    context.state &= ~ProcessContext::kPlaying; data.inputEvents=&events; meterChanges.clearQueue();
    p.process(data); near(resultL[600],1,1e-7,"processor stops MIDI mode on transport stop");
    near(meterValue(kLevelProgress),0,0,"stopped note cannot start clocks");
    near(meterValue(kMidiCount),4.0/9999.0,0,"stopped note receipt remains observable");
    context.state |= ProcessContext::kPlaying; data.inputEvents=nullptr; meterChanges.clearQueue();
    p.process(data); near(resultL[600],1,1e-7,"processor waits for a new note after play");
    data.inputEvents=&events; meterChanges.clearQueue(); p.process(data);
    near(resultL[600],0,1e-7,"first new note starts fades after play");
    data.inputEvents=nullptr;
    addParam(changes,kBypass,128,1); p.process(data);
    near(resultL[127],0,1e-7,"automation waits until offset"); check(resultL[128]>0,"automation applies at offset");
    near(resultL[200],1,1e-7,"automated bypass returns dry");
    changes.clearQueue(); input.silenceFlags=3; p.process(data);
    check(output.silenceFlags==3,"silent input honors host flags"); near(resultL[0],0,0,"stale silent buffer not read");
    data.numSamples=0; data.inputs=nullptr; data.outputs=nullptr; data.numInputs=data.numOutputs=0;
    changes.clearQueue(); addParam(changes,kLevelEnd,0,0.27);
    addParam(changes,kRateMode,0,1); addParam(changes,kRateTimeStart,0,rateTimeNormalized(250));
    addParam(changes,kRateTimeEnd,0,rateTimeNormalized(250));
    check(p.process(data)==kResultOk,"zero sample parameter flush");
    MemoryStream saved; p.getState(&saved); saved.seek(0,IBStream::kIBSeekSet,nullptr); Parameters restored;
    check(readState(&saved,restored),"processor state valid"); near(restored[kLevelEnd],0.27,0,"flush persisted");
    near(restored[kRateMode],1,0,"TIME mode persists through processor flush");
    near(rateTimeMs(restored[kRateTimeStart]),250,1e-10,"TIME endpoint persists through processor flush");
    changes.clearQueue(); addParam(changes,kTriggerSource,0,0); addParam(changes,kBypass,0,0);
    addParam(changes,kLevelStart,0,0); addParam(changes,kLevelEnd,0,1); p.process(data);
    p.setProcessing(false); p.setProcessing(true);
    data.numSamples=256; data.inputs=&input; data.outputs=&output; data.numInputs=data.numOutputs=1;
    input.silenceFlags=0; changes.clearQueue(); meterChanges.clearQueue(); p.process(data);
    near(resultL[0],1,1e-7,"processing restart arms playback without stopped block");
    near(meterValue(kCurrentRateTime),rateTimeNormalized(250),1e-12,"processor publishes TIME rate meter");
    changes.clearQueue();
    addParam(changes,kLevelStart,0,1); addParam(changes,kLevelEnd,0,1);
    addParam(changes,kTimeStart,0,0.5); addParam(changes,kTimeEnd,0,0.5);
    addParam(changes,kRateTimeStart,0,0); addParam(changes,kRateTimeEnd,0,0);
    data.numSamples=1024;
    double minimumEnergy=1024;
    for (int block=0;block<64;++block) {
        context.projectTimeMusic+=data.numSamples/24000.0;
        check(p.process(data)==kResultOk,"minimum TIME processor render");
        changes.clearQueue();
        double energy=0;
        for (int sample=0;sample<data.numSamples;++sample) {
            check(std::isfinite(resultL[sample]),"minimum TIME audio finite");
            energy+=resultL[sample]*resultL[sample];
            near(resultR[sample],-0.5*resultL[sample],1e-7,"minimum TIME stereo gain linked");
        }
        check(output.silenceFlags==0,"10 ms output must not be flagged silent");
        check(energy>100,"10 ms processor output must remain audible");
        minimumEnergy=std::min(minimumEnergy,energy);
    }
    std::cout<<"10 ms "<<sampleSize<<"-format processor: minimum block RMS "
        <<std::sqrt(minimumEnergy/1024)<<'\n';
    SpeakerArrangement mono=SpeakerArr::kMono; check(p.setBusArrangements(&mono,1,&mono,1)==kResultOk,"mono supported");
    p.setProcessing(false); p.setActive(false); p.terminate();
}
int main() {
    try {
        waveform(); fades(); looping(); musicalTime(); activation(); transportAllModes(); midiNoteLifecycle(); pingPongFades(); gainBounds();
        rateFades(); phaseAcrossBlocks(); timeRates(); minimumTimeAudio(); retriggerTransitions(); state();
        processorAudio<float>(kSample32); processorAudio<double>(kSample64);
        std::cout<<"PASS: MIDI Note start/restart/end reset, overlap IDs, zero-velocity release, sample offsets, transport, ping-pong, rate fades, phase, state, 32/64-bit audio, automation and silence.\n";
        return 0;
    } catch(const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<'\n'; return 1; }
}
