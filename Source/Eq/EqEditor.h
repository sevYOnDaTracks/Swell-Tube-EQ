#pragma once
#include "Common/AnalogEditor.h"
#include "EqProcessor.h"

class EqEditor : public swell::analog::AnalogEditor
{
public:
    explicit EqEditor (EqProcessor&);
    ~EqEditor() override { sliderAttachments.clear(); }   // les boutons meurent avant la classe de base

private:
    void drawFacePlate (juce::Graphics&);
    void selector (swell::analog::Knob&, const juce::String& id, juce::Point<int> centre, float halfArc);
    void tick();

    using Knob = swell::analog::Knob;
    Knob lowFreq { Knob::Style::ChickenHead }, lowBoost { Knob::Style::OptoLarge }, lowAtten { Knob::Style::OptoLarge };
    Knob highBoost { Knob::Style::OptoLarge }, bandwidth { Knob::Style::OptoSmall }, highFreq { Knob::Style::ChickenHead };
    Knob highAtten { Knob::Style::OptoLarge }, attenSel { Knob::Style::ChickenHead };
    Knob lowMidFreq { Knob::Style::ChickenHead }, lowMid { Knob::Style::OptoLarge };
    Knob dipFreq { Knob::Style::ChickenHead }, dip { Knob::Style::OptoLarge };
    Knob highMidFreq { Knob::Style::ChickenHead }, highMid { Knob::Style::OptoLarge };
    Knob drive { Knob::Style::OptoSmall }, output { Knob::Style::OptoSmall }, mix { Knob::Style::OptoSmall };
    swell::analog::BatToggle power;
    swell::analog::PilotLamp lamp { juce::Colour (0xffe8321e) };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAttach;
    swell::LicenceBadge badge { juce::Colour (0x8cf0ead8), juce::Colour (0xfff0ead8), juce::Justification::centred };
    swell::analog::PresetBar presets { proc, true };
    juce::VBlankAttachment vblank;
};
