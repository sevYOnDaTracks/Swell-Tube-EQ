#include "EqProcessor.h"
#include "EqEditor.h"
#include "SwellLang.h"

using namespace juce;
using swell::EqEngine;

EqProcessor::Layout EqProcessor::createLayout()
{
    Layout l;
    auto knob = [&l] (const char* id, const String& name, float def, std::function<float (float)> toDb)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction ([toDb] (float v, int)
                                                      {
                                                          auto s = String (v, 1);
                                                          if (toDb) { const float d = toDb (v); s << "  (" << (d > 0.05f ? "+" : "") << String (d, 1) << " dB)"; }
                                                          return s;
                                                      })));
    };
    auto choice = [&l] (const char* id, const String& name, StringArray values, int def)
    {
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, values, def));
    };

    choice ("lowFreq", swell::tr ("Low Frequency", "Fréquence basse", "Frecuencia grave"), { "20 Hz", "30 Hz", "60 Hz", "100 Hz" }, 2);
    knob ("lowBoost", swell::tr ("Low Boost", "Boost basses", "Realce graves"), 0.0f, EqEngine::lowBoostDb);
    knob ("lowAtten", swell::tr ("Low Atten", "Atténuation basses", "Atenuación graves"), 0.0f, EqEngine::lowAttenDb);
    choice ("highFreq", swell::tr ("High Frequency", "Fréquence aiguë", "Frecuencia aguda"), { "3 kHz", "4 kHz", "5 kHz", "8 kHz", "10 kHz", "12 kHz", "16 kHz" }, 4);
    knob ("highBoost", swell::tr ("High Boost", "Boost aigus", "Realce agudos"), 0.0f, EqEngine::highBoostDb);
    knob ("bandwidth", swell::tr ("Bandwidth", "Largeur de bande", "Ancho de banda"), 5.0f, nullptr);
    choice ("attenSel", swell::tr ("High Atten Frequency", "Fréquence d'atténuation aiguë", "Frecuencia de atenuación aguda"), { "5 kHz", "10 kHz", "20 kHz" }, 1);
    knob ("highAtten", swell::tr ("High Atten", "Atténuation aigus", "Atenuación agudos"), 0.0f, EqEngine::highAttenDb);
    choice ("lowMidFreq", swell::tr ("Low Peak Frequency", "Fréquence du pic bas", "Frecuencia del pico grave"), { "200 Hz", "300 Hz", "500 Hz", "700 Hz", "1 kHz" }, 2);
    knob ("lowMid", swell::tr ("Low Peak", "Pic bas", "Pico grave"), 0.0f, EqEngine::midDb);
    choice ("dipFreq", swell::tr ("Dip Frequency", "Fréquence du creux", "Frecuencia del corte"), { "200 Hz", "300 Hz", "500 Hz", "700 Hz", "1 kHz", "1.5 kHz", "2 kHz", "3 kHz", "4 kHz", "5 kHz", "7 kHz" }, 4);
    knob ("dip", swell::tr ("Dip", "Creux", "Corte"), 0.0f, [] (float v) { return -EqEngine::midDb (v); });
    choice ("highMidFreq", swell::tr ("High Peak Frequency", "Fréquence du pic haut", "Frecuencia del pico agudo"), { "1.5 kHz", "2 kHz", "3 kHz", "4 kHz", "5 kHz" }, 2);
    knob ("highMid", swell::tr ("High Peak", "Pic haut", "Pico agudo"), 0.0f, EqEngine::midDb);
    knob ("drive", swell::tr ("Tube Drive", "Saturation lampe", "Saturación de válvula"), 2.0f, nullptr);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, swell::tr ("Output", "Sortie", "Salida"), NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                                                  { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));
    addCommonParameters (l);
    return l;
}

EqProcessor::EqProcessor() : AnalogProcessorBase (createLayout())
{
    auto p = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    lowFreq = p ("lowFreq"); lowBoost = p ("lowBoost"); lowAtten = p ("lowAtten");
    highFreq = p ("highFreq"); highBoost = p ("highBoost"); bandwidth = p ("bandwidth");
    attenSel = p ("attenSel"); highAtten = p ("highAtten");
    lowMidFreq = p ("lowMidFreq"); lowMid = p ("lowMid"); dipFreq = p ("dipFreq"); dip = p ("dip");
    highMidFreq = p ("highMidFreq"); highMid = p ("highMid"); drive = p ("drive"); output = p ("output");
}

// Presets d'usine. Index des sélecteurs :
//   lowFreq 20/30/60/100 Hz = 0..3 · highFreq 3/4/5/8/10/12/16 kHz = 0..6 · attenSel 5/10/20 kHz = 0..2
//   lowMidFreq 200/300/500/700/1k = 0..4 · dipFreq 200/300/500/700/1k/1.5k/2k/3k/4k/5k/7k = 0..10
//   highMidFreq 1.5/2/3/4/5 kHz = 0..4
const std::vector<EqProcessor::FactoryPreset>& EqProcessor::factoryPresets() const
{
    static const std::vector<FactoryPreset> list {
        { "Init",        "Default",               {} },
        { "Vocals",      "Vocal Air",             { { "highFreq", 5 }, { "highBoost", 4 }, { "bandwidth", 8 }, { "attenSel", 2 }, { "highAtten", 1 },
                                                    { "dipFreq", 1 }, { "dip", 2 }, { "drive", 3 } } },
        { "Vocals",      "Vocal Presence",        { { "lowFreq", 3 }, { "lowAtten", 3 }, { "dipFreq", 2 }, { "dip", 2 }, { "highMidFreq", 2 }, { "highMid", 3 },
                                                    { "highFreq", 4 }, { "highBoost", 3 }, { "bandwidth", 7 }, { "drive", 3 } } },
        { "Vocals",      "Rap Vocal Upfront",     { { "lowFreq", 3 }, { "lowAtten", 4 }, { "dipFreq", 1 }, { "dip", 3 }, { "highMidFreq", 3 }, { "highMid", 4 },
                                                    { "highFreq", 3 }, { "highBoost", 3 }, { "bandwidth", 6 }, { "drive", 4 }, { "output", -1.5f } } },
        { "Vocals",      "Vocal De-Mud",          { { "lowFreq", 3 }, { "lowAtten", 5 }, { "dipFreq", 1 }, { "dip", 4 }, { "highFreq", 4 }, { "highBoost", 2 },
                                                    { "bandwidth", 8 }, { "drive", 2 } } },
        { "Vocals",      "Warm Vocal",            { { "lowMidFreq", 1 }, { "lowMid", 2 }, { "dipFreq", 7 }, { "dip", 1.5f }, { "attenSel", 1 }, { "highAtten", 2 },
                                                    { "drive", 5 } } },
        { "Drums",       "Kick Low End Trick",    { { "lowFreq", 2 }, { "lowBoost", 6 }, { "lowAtten", 4 }, { "dipFreq", 1 }, { "dip", 3 }, { "highMidFreq", 3 },
                                                    { "highMid", 2 }, { "drive", 3 }, { "output", -2 } } },
        { "Drums",       "Kick Thump",            { { "lowFreq", 1 }, { "lowBoost", 5 }, { "dipFreq", 2 }, { "dip", 3 }, { "drive", 3 }, { "output", -2 } } },
        { "Drums",       "Snare Crack",           { { "lowMidFreq", 0 }, { "lowMid", 3 }, { "dipFreq", 2 }, { "dip", 2 }, { "highMidFreq", 4 }, { "highMid", 3 },
                                                    { "highFreq", 4 }, { "highBoost", 2 }, { "bandwidth", 6 }, { "drive", 4 } } },
        { "Drums",       "Drum Bus Glow",         { { "lowFreq", 2 }, { "lowBoost", 3 }, { "lowAtten", 2 }, { "highFreq", 5 }, { "highBoost", 3 }, { "bandwidth", 9 },
                                                    { "drive", 5 }, { "output", -1 } } },
        { "Drums",       "Overheads Silk",        { { "lowFreq", 3 }, { "lowAtten", 4 }, { "dipFreq", 2 }, { "dip", 2 }, { "highFreq", 6 }, { "highBoost", 4 },
                                                    { "bandwidth", 9 }, { "drive", 2 } } },
        { "Bass",        "Bass Low End Trick",    { { "lowFreq", 2 }, { "lowBoost", 5 }, { "lowAtten", 3 }, { "dipFreq", 1 }, { "dip", 2 }, { "highMidFreq", 0 },
                                                    { "highMid", 2 }, { "drive", 4 }, { "output", -1.5f } } },
        { "Bass",        "808 Weight",            { { "lowFreq", 1 }, { "lowBoost", 4 }, { "attenSel", 0 }, { "highAtten", 2 }, { "drive", 3 }, { "output", -2 } } },
        { "Bass",        "Bass Growl",            { { "lowMidFreq", 4 }, { "lowMid", 2.5f }, { "dipFreq", 1 }, { "dip", 2 }, { "drive", 6 } } },
        { "Instruments", "Acoustic Sparkle",      { { "lowFreq", 3 }, { "lowAtten", 3 }, { "dipFreq", 1 }, { "dip", 2 }, { "highFreq", 5 }, { "highBoost", 3 },
                                                    { "bandwidth", 7 }, { "drive", 2 } } },
        { "Instruments", "Electric Guitar Bite",  { { "lowFreq", 3 }, { "lowAtten", 4 }, { "dipFreq", 2 }, { "dip", 2 }, { "highMidFreq", 2 }, { "highMid", 3 },
                                                    { "attenSel", 1 }, { "highAtten", 2 }, { "drive", 4 } } },
        { "Instruments", "Piano Open",            { { "lowFreq", 2 }, { "lowBoost", 2 }, { "dipFreq", 1 }, { "dip", 1.5f }, { "highFreq", 4 }, { "highBoost", 2.5f },
                                                    { "bandwidth", 8 }, { "drive", 2 } } },
        { "Instruments", "Keys Warm",             { { "lowMidFreq", 1 }, { "lowMid", 2 }, { "attenSel", 1 }, { "highAtten", 3 }, { "drive", 4 } } },
        { "Bus",         "Mix Bus Sheen",         { { "lowFreq", 1 }, { "lowBoost", 2 }, { "highFreq", 6 }, { "highBoost", 2 }, { "bandwidth", 10 }, { "drive", 3 } } },
        { "Bus",         "Master Smile",          { { "lowFreq", 2 }, { "lowBoost", 2.5f }, { "lowAtten", 1 }, { "dipFreq", 4 }, { "dip", 1 }, { "highFreq", 5 },
                                                    { "highBoost", 2.5f }, { "bandwidth", 9 }, { "drive", 2 }, { "output", -1 } } },
        { "Bus",         "Tube Warmth",           { { "attenSel", 2 }, { "highAtten", 2 }, { "drive", 8 }, { "output", -1 } } },
        { "Bus",         "Lo-Fi Radio",           { { "lowFreq", 3 }, { "lowAtten", 10 }, { "attenSel", 0 }, { "highAtten", 8 }, { "highMidFreq", 0 },
                                                    { "highMid", 5 }, { "drive", 7 } } },
    };
    return list;
}

float EqProcessor::processEngine (dsp::AudioBlock<float>& block)
{
    EqEngine::Settings s;
    s.lowFreq = (int) lowFreq->load();   s.lowBoost = lowBoost->load();   s.lowAtten = lowAtten->load();
    s.highFreq = (int) highFreq->load(); s.highBoost = highBoost->load(); s.bandwidth = bandwidth->load();
    s.attenSel = (int) attenSel->load(); s.highAtten = highAtten->load();
    s.lowMidFreq = (int) lowMidFreq->load(); s.lowMid = lowMid->load();
    s.dipFreq = (int) dipFreq->load(); s.dip = dip->load();
    s.highMidFreq = (int) highMidFreq->load(); s.highMid = highMid->load();
    s.drive = drive->load(); s.outputDb = output->load();
    engine.setSettings (s);
    engine.process (block);
    return 0.0f;
}

AudioProcessorEditor* EqProcessor::createEditor() { return swell::LicenceGuard::attach (new EqEditor (*this)); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EqProcessor(); }
