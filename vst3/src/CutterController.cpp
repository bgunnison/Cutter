// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#include "CutterController.h"
#include "CutterIDs.h"
#include "CutterState.h"
#include "pluginterfaces/base/ustring.h"
#include "vstgui/lib/cdrawcontext.h"
#include "vstgui/lib/controls/cautoanimation.h"
#include "vstgui/lib/controls/ctextlabel.h"
#include "vstgui/lib/cviewcontainer.h"
#include <cstring>
#include <cstdio>

namespace cutter {
using namespace Steinberg;
using namespace Steinberg::Vst;
namespace {
class RateInputs final : public VSTGUI::CViewContainer {
public:
    explicit RateInputs(CutterController& controller) : CViewContainer(VSTGUI::CRect(0,0,255,62)), controller_(controller) {
        setWantsIdle(true);
        setTransparency(true);
    }
    void onIdle() override {
        const int mode = controller_.getParamNormalized(kRateMode) >= 0.5;
        if (mode == lastMode_) return;
        lastMode_ = mode;
        for (const auto& child : getChildren()) {
            if (auto* control = dynamic_cast<VSTGUI::CControl*>(child.get())) {
                const auto tag = control->getTag();
                if (tag == kRate || tag == kRateEnd || tag == kCurrentRate) child->setVisible(mode == 0);
                else if (tag == kRateTimeStart || tag == kRateTimeEnd || tag == kCurrentRateTime ||
                    dynamic_cast<VSTGUI::CTextLabel*>(control)) child->setVisible(mode == 1);
            }
        }
    }
private:
    CutterController& controller_;
    int lastMode_ = -1;
};
class RatePreviewHeading final : public VSTGUI::CView {
public:
    explicit RatePreviewHeading(CutterController& controller) : CView(VSTGUI::CRect(0,0,500,18)), controller_(controller) {
        setWantsIdle(true); setMouseEnabled(false);
    }
    void onIdle() override { invalid(); }
    void draw(VSTGUI::CDrawContext* context) override {
        using namespace VSTGUI;
        const bool time = controller_.getParamNormalized(kRateMode) >= 0.5;
        context->setFillColor(CColor(0,10,255)); context->drawRect(getViewSize(),kDrawFilled);
        context->setFont(kNormalFontSmall,11); context->setFontColor(CColor(230,236,245));
        context->drawString(time ? "WAVEFORM: 4 SECONDS" : "WAVEFORM: 4 QUARTER NOTES",getViewSize(),kLeftText);
        setDirty(false);
    }
private:
    CutterController& controller_;
};
class RateMeterParameter final : public Parameter {
public:
    RateMeterParameter() : Parameter(STR16("Current Mute Rate"), kCurrentRate, nullptr,
        rateMeterNormalized(1.0), 0, ParameterInfo::kIsReadOnly) {}
    ParamValue toPlain(ParamValue value) const override { return rateMeterPeriod(value); }
    ParamValue toNormalized(ParamValue value) const override { return rateMeterNormalized(value); }
    void toString(ParamValue value, String128 string) const override {
        const double period = rateMeterPeriod(value);
        for (const auto& rate : kRates) {
            if (std::abs(period-rate.quarterNotes) < 1e-6) {
                UString(string, 128).fromAscii(rate.name); return;
            }
        }
        char text[32];
        if (period <= 4.0) std::snprintf(text, sizeof(text), "1/%.2f", 4.0/period);
        else std::snprintf(text, sizeof(text), "%.2f/1", period/4.0);
        UString(string, 128).fromAscii(text);
    }
};
class MidiMonitor final : public VSTGUI::CView {
public:
    explicit MidiMonitor(CutterController& controller) : CView(VSTGUI::CRect(0,0,376,30)), controller_(controller) {
        setWantsIdle(true); setMouseEnabled(false);
    }
    void onIdle() override { invalid(); }
    void draw(VSTGUI::CDrawContext* context) override {
        using namespace VSTGUI;
        const int pitch = static_cast<int>(std::round(controller_.getParamNormalized(kMidiNote)*128.0))-1;
        const int count = static_cast<int>(std::round(controller_.getParamNormalized(kMidiCount)*9999.0));
        const bool enabled = triggerSource(controller_.getParamNormalized(kTriggerSource)) == TriggerSource::Midi;
        const bool stopped = std::round(controller_.getParamNormalized(kStatus)*4.0) == static_cast<int>(Status::Stopped);
        const char* action = !enabled ? "select MIDI Note" : stopped ? "transport stopped" : "MIDI Note enabled";
        char text[120];
        if (pitch < 0) std::snprintf(text,sizeof(text),"MIDI: no notes received | %s",action);
        else std::snprintf(text,sizeof(text),"MIDI: note %d | %d received | %s",pitch,count,action);
        context->setFillColor(CColor(0,10,255)); context->drawRect(getViewSize(),kDrawFilled);
        context->setFont(kNormalFontSmall); context->setFontColor(enabled ? CColor(84,255,234) : CColor(230,236,245));
        context->drawString(text,getViewSize(),kLeftText);
        setDirty(false);
    }
private:
    CutterController& controller_;
};
class TriggerHelp final : public VSTGUI::CView {
public:
    explicit TriggerHelp(CutterController& controller) : CView(VSTGUI::CRect(0,0,950,54)), controller_(controller) {
        setWantsIdle(true); setMouseEnabled(false);
    }
    void onIdle() override {
        const auto source = controller_.getParamNormalized(kTriggerSource);
        if (source != lastSource_) { lastSource_ = source; invalid(); }
    }
    void draw(VSTGUI::CDrawContext* context) override {
        using namespace VSTGUI;
        const auto source = triggerSource(controller_.getParamNormalized(kTriggerSource));
        std::array<const char*, 3> lines;
        if (source == TriggerSource::Midi) {
            lines = {{
                "Separate MIDI track (no instrument): MIDI To upper = Cutter's track; lower = 1-Cutter. Monitor Auto for clips.",
                "Press Play and launch both clips. Note-on starts/restarts fades; note-off resets. Check the MIDI count above.",
                "Live keyboard: arm the MIDI track or use Monitor In. Retrigger loops while held; Ping-Pong reverses each fade."
            }};
        } else {
            lines = {{
                source == TriggerSource::Manual
                    ? "Play + Manual: press Play to start the fades; TRIGGER restarts them. Stop resets the fades and returns dry."
                    : "Playback: press Play to start all fades. TRIGGER restarts them while playing. Stop resets the fades and returns dry.",
                "To use notes, select MIDI Note. Route another MIDI track (no instrument) to Cutter's track, then 1-Cutter.",
                "Press Play and launch its note clip. Retrigger repeats fades; Ping-Pong alternates each fade Start > End > Start."
            }};
        }
        const auto r = getViewSize();
        context->setFillColor(CColor(0,10,255)); context->drawRect(r,kDrawFilled);
        context->setFont(kNormalFontSmall,11); context->setFontColor(CColor(230,236,245));
        for (size_t i = 0; i < lines.size(); ++i) {
            const double y = r.top+18.0*i;
            context->drawString(lines[i],CRect(r.left,y,r.right,y+18),kLeftText);
        }
        setDirty(false);
    }
private:
    CutterController& controller_;
    double lastSource_ = -1.0;
};
class CutterPreview final : public VSTGUI::CView {
public:
    explicit CutterPreview(CutterController& controller) : CView(VSTGUI::CRect(0,0,700,130)), controller_(controller) {
        setWantsIdle(true);
        setMouseEnabled(false);
    }
    void onIdle() override { invalid(); }
    void draw(VSTGUI::CDrawContext* context) override {
        using namespace VSTGUI;
        const auto r = getViewSize();
        context->setFillColor(CColor(10,14,24));
        context->drawRect(r, kDrawFilled);
        const auto val = [&](uint32_t id) { return controller_.getParamNormalized(id); };
        const int state = std::clamp(static_cast<int>(std::round(val(kStatus)*4)), 0, 4);
        const bool live = state == static_cast<int>(Status::Running) || state == static_cast<int>(Status::Holding);
        const double duty = val(live ? kCurrentTime : kTimeStart);
        const double level = val(live ? kCurrentLevel : kLevelStart);
        const bool timeRate = val(kRateMode) >= 0.5;
        const double period = timeRate
            ? rateTimeMs(val(live ? kCurrentRateTime : kRateTimeStart))/1000.0
            : live ? rateMeterPeriod(val(kCurrentRate)) : ratePeriod(val(kRate));
        const double left = r.left+16, top = r.top+14, width = r.getWidth()-32, height = r.getHeight()-52;
        context->setFrameColor(CColor(42,53,72));
        context->setLineWidth(1);
        for (int i = 0; i <= 8; ++i) {
            const double x = left+width*i/8;
            context->drawLine(CPoint(x,top), CPoint(x,top+height));
        }
        context->setFrameColor(CColor(84,255,234));
        context->setLineWidth(2);
        CPoint previous;
        for (int i = 0; i <= 660; ++i) {
            const double phase = static_cast<double>(i)/660.0*4.0/period;
            const double gain = 1.0-level*muteWave(phase, duty, val(kShape));
            const CPoint point(left+width*i/660.0, top+(1.0-gain)*height);
            if (i > 0) context->drawLine(previous, point);
            previous = point;
        }
        static const char* status[] = {"Waiting for playback", "Fading", "Holding end settings", "Host timing unavailable", "Playback stopped"};
        context->setFont(kNormalFontSmall);
        context->setFontColor(CColor(230,236,245));
        const bool midiWaiting = state == static_cast<int>(Status::Waiting) && triggerSource(val(kTriggerSource)) == TriggerSource::Midi;
        context->drawString(midiWaiting ? "Waiting for MIDI note" : status[state], CRect(left,r.bottom-30,left+230,r.bottom-8), kLeftText);
        auto bar = [&](double x, const char* title, double progress, CColor color) {
            context->setFontColor(color);
            context->drawString(title, CRect(x,r.bottom-30,x+45,r.bottom-8), kLeftText);
            x += 48;
            context->setFillColor(CColor(42,53,72));
            context->drawRect(CRect(x,r.bottom-23,x+130,r.bottom-15), kDrawFilled);
            context->setFillColor(color);
            context->drawRect(CRect(x,r.bottom-23,x+130*progress,r.bottom-15), kDrawFilled);
        };
        bar(left+260, "LEVEL", val(kLevelProgress), CColor(84,255,234));
        bar(left+470, "DUTY", val(kTimeProgress), CColor(255,162,76));
        bar(left+680, "RATE", val(kRateProgress), CColor(186,156,255));
        setDirty(false);
    }
private:
    CutterController& controller_;
};
}
tresult PLUGIN_API CutterController::initialize(FUnknown* context) {
    const auto result = EditControllerEx1::initialize(context);
    if (result != kResultOk) return result;
    for (auto id : {kRate, kRateEnd}) {
        auto* rate = new StringListParameter(id == kRate ? STR16("Mute Rate Start") : STR16("Mute Rate End"), id);
        for (const auto& item : kRates) { UString128 text; text.fromAscii(item.name); rate->appendString(text); }
        rate->setNormalized(kDefaults[id]);
        rate->getInfo().defaultNormalizedValue = kDefaults[id];
        parameters.addParameter(rate);
    }
    const auto range = [&](const TChar* name, uint32_t id, const TChar* unit, double lo, double hi, double def) {
        auto* param = new RangeParameter(name, id, unit, lo, hi, def);
        param->setPrecision(2);
        parameters.addParameter(param);
    };
    auto* rateMode = new StringListParameter(STR16("Rate Mode"), kRateMode);
    rateMode->appendString(STR16("SYNC")); rateMode->appendString(STR16("TIME"));
    parameters.addParameter(rateMode);
    range(STR16("Rate Time Start"), kRateTimeStart, STR16("ms"), kMinRateMs, kMaxRateMs, 500);
    range(STR16("Rate Time End"), kRateTimeEnd, STR16("ms"), kMinRateMs, kMaxRateMs, 500);
    range(STR16("Shape: Square to Sine"), kShape, STR16("%"), 0, 100, 0);
    range(STR16("Mute Level Start"), kLevelStart, STR16("%"), 0, 100, 0);
    range(STR16("Mute Level End"), kLevelEnd, STR16("%"), 0, 100, 100);
    range(STR16("Level Fade"), kLevelBars, STR16("bars"), kMinFadeBars, kMaxFadeBars, 4);
    range(STR16("Mute Time Start"), kTimeStart, STR16("%"), 0, 100, 50);
    range(STR16("Mute Time End"), kTimeEnd, STR16("%"), 0, 100, 50);
    range(STR16("Time Fade"), kTimeBars, STR16("bars"), kMinFadeBars, kMaxFadeBars, 4);
    range(STR16("Rate Fade"), kRateBars, STR16("bars"), kMinFadeBars, kMaxFadeBars, 4);
    parameters.addParameter(STR16("Level Ping-Pong"), nullptr, 1, 0, ParameterInfo::kCanAutomate, kLevelPingPong);
    parameters.addParameter(STR16("Mute Time Ping-Pong"), nullptr, 1, 0, ParameterInfo::kCanAutomate, kTimePingPong);
    parameters.addParameter(STR16("Rate Ping-Pong"), nullptr, 1, 0, ParameterInfo::kCanAutomate, kRatePingPong);
    parameters.addParameter(STR16("Retrigger (Loop Fades)"), nullptr, 1, 0, ParameterInfo::kCanAutomate, kRetrigger);
    auto* source = new StringListParameter(STR16("Trigger Source"), kTriggerSource);
    source->appendString(STR16("Playback")); source->appendString(STR16("MIDI Note")); source->appendString(STR16("Play + Manual"));
    parameters.addParameter(source);
    parameters.addParameter(STR16("Trigger"), nullptr, 1, 0, ParameterInfo::kCanAutomate, kTrigger);
    range(STR16("Wet/Dry"), kWetDry, STR16("%"), 0, 100, 100);
    parameters.addParameter(STR16("Bypass"), nullptr, 1, 0, ParameterInfo::kCanAutomate | ParameterInfo::kIsBypass, kBypass);
    constexpr int32 meterFlags = ParameterInfo::kIsReadOnly;
    auto* levelMeter = new RangeParameter(STR16("Current Mute Level"), kCurrentLevel, STR16("%"), 0, 100, 0, 0, meterFlags);
    auto* timeMeter = new RangeParameter(STR16("Current Mute Time"), kCurrentTime, STR16("%"), 0, 100, 50, 0, meterFlags);
    levelMeter->setPrecision(1); timeMeter->setPrecision(1);
    parameters.addParameter(levelMeter); parameters.addParameter(timeMeter);
    parameters.addParameter(STR16("Level Fade Progress"), nullptr, 0, 0, meterFlags, kLevelProgress);
    parameters.addParameter(STR16("Time Fade Progress"), nullptr, 0, 0, meterFlags, kTimeProgress);
    parameters.addParameter(STR16("Status"), nullptr, 4, 0, meterFlags, kStatus);
    parameters.addParameter(new RateMeterParameter);
    parameters.addParameter(STR16("Rate Fade Progress"), nullptr, 0, 0, meterFlags, kRateProgress);
    parameters.addParameter(STR16("MIDI Note Received"), nullptr, 128, 0, meterFlags, kMidiNote);
    parameters.addParameter(STR16("MIDI Notes Received"), nullptr, 9999, 0, meterFlags, kMidiCount);
    auto* rateTimeMeter = new RangeParameter(STR16("Current Rate Time"), kCurrentRateTime, STR16("ms"),
        kMinRateMs, kMaxRateMs, 500, 0, meterFlags);
    rateTimeMeter->setPrecision(2); parameters.addParameter(rateTimeMeter);
    return kResultOk;
}
IPlugView* PLUGIN_API CutterController::createView(FIDString name) {
    return FIDStringsEqual(name, ViewType::kEditor) ? new VSTGUI::VST3Editor(this, "view", "cutter.uidesc") : nullptr;
}
tresult PLUGIN_API CutterController::setComponentState(IBStream* stream) {
    Parameters loaded;
    if (!readState(stream, loaded)) return kResultFalse;
    for (uint32_t id = 0; id < kParameterCount; ++id) setParamNormalized(id, loaded[id]);
    return kResultOk;
}
VSTGUI::CView* CutterController::createCustomView(VSTGUI::UTF8StringPtr name, const VSTGUI::UIAttributes&,
    const VSTGUI::IUIDescription*, VSTGUI::VST3Editor*) {
    if (std::strcmp(name, "CutterPreview") == 0) return new CutterPreview(*this);
    if (std::strcmp(name, "MidiMonitor") == 0) return new MidiMonitor(*this);
    if (std::strcmp(name, "TriggerHelp") == 0) return new TriggerHelp(*this);
    if (std::strcmp(name, "RateInputs") == 0) return new RateInputs(*this);
    if (std::strcmp(name, "RatePreviewHeading") == 0) return new RatePreviewHeading(*this);
    return nullptr;
}
VSTGUI::CView* CutterController::verifyView(VSTGUI::CView* view, const VSTGUI::UIAttributes& attributes,
    const VSTGUI::IUIDescription* description, VSTGUI::VST3Editor* editor) {
    if (auto* animation = dynamic_cast<VSTGUI::CAutoAnimation*>(view)) {
        animation->openWindow(); animation->setMouseEnabled(false);
    }
    return VSTGUI::VST3EditorDelegate::verifyView(view, attributes, description, editor);
}
} // namespace cutter
