// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#pragma once
#include "public.sdk/source/vst/vsteditcontroller.h"
#include "vstgui/plugin-bindings/vst3editor.h"
namespace cutter {
class CutterController final : public Steinberg::Vst::EditControllerEx1, public VSTGUI::VST3EditorDelegate {
public:
    static Steinberg::FUnknown* createInstance(void*) {
        return static_cast<Steinberg::Vst::IEditController*>(new CutterController);
    }
    Steinberg::tresult PLUGIN_API initialize(Steinberg::FUnknown*) SMTG_OVERRIDE;
    Steinberg::IPlugView* PLUGIN_API createView(Steinberg::FIDString) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setComponentState(Steinberg::IBStream*) SMTG_OVERRIDE;
    VSTGUI::CView* createCustomView(VSTGUI::UTF8StringPtr, const VSTGUI::UIAttributes&,
        const VSTGUI::IUIDescription*, VSTGUI::VST3Editor*) SMTG_OVERRIDE;
    VSTGUI::CView* verifyView(VSTGUI::CView*, const VSTGUI::UIAttributes&,
        const VSTGUI::IUIDescription*, VSTGUI::VST3Editor*) SMTG_OVERRIDE;
};
} // namespace cutter
