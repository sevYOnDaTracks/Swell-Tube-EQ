#pragma once
#include "Common/AnalogProcessorBase.h"
#include "EqEngine.h"

class EqProcessor : public swell::AnalogProcessorBase
{
public:
    EqProcessor();
    const juce::String getName() const override { return "Swell Tube EQ"; }

    const std::vector<FactoryPreset>& factoryPresets() const override;
    juce::String productName() const override { return getName(); }

protected:
    void prepareEngine (double rate, int channels) override { engine.prepare (rate, channels); }
    void resetEngine() override { engine.reset(); }
    float processEngine (juce::dsp::AudioBlock<float>&) override;

private:
    juce::AudioProcessorEditor* createEditor() override;
    static Layout createLayout();

    swell::EqEngine engine;
    std::atomic<float> *lowFreq, *lowBoost, *lowAtten, *highFreq, *highBoost, *bandwidth, *attenSel, *highAtten,
        *lowMidFreq, *lowMid, *dipFreq, *dip, *highMidFreq, *highMid, *drive, *output;
};
