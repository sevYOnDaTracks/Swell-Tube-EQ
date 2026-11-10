// Tests audio : stabilite, courbes de l'egaliseur (gain mesure sur sinus), transparence (mix 0 et bypass,
// latence compensee), trois facteurs de surechantillonnage, reglages extremes, sauvegarde d'etat, presets.
#include "Eq/EqProcessor.h"
using Proc = EqProcessor;
static const char* name = "Tube EQ";

static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    std::printf ("  [%s] %s\n", ok ? " ok " : "FAIL", what.toRawUTF8());
    if (! ok) ++failures;
}

static void setParam (Proc& p, const char* id, float value)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

struct Result { float maxAbs = 0, maxDiff = 0; bool finite = true; };

static Result run (Proc& p, float amplitude, bool noise, double seconds = 1.5)
{
    constexpr int bs = 256;
    constexpr double sr = 48000;
    p.prepareToPlay (sr, bs);
    juce::AudioBuffer<float> b (2, bs);
    juce::MidiBuffer midi;
    juce::Random rng (11);
    Result r;
    const int latency = p.getLatencySamples();
    std::vector<float> history;
    const int blocks = (int) (seconds * sr / bs);
    for (int k = 0; k < blocks; ++k)
    {
        for (int n = 0; n < bs; ++n)
        {
            const int t = k * bs + n;
            const float s = amplitude * (noise ? rng.nextFloat() * 2 - 1 : std::sin (6.2831853f * 1000.0f * (float) t / (float) sr));
            history.push_back (s);
            b.setSample (0, n, s);
            b.setSample (1, n, s);
        }
        p.processBlock (b, midi);
        for (int n = 0; n < bs; ++n)
        {
            const float y = b.getSample (0, n);
            r.finite &= std::isfinite (y);
            r.maxAbs = juce::jmax (r.maxAbs, std::abs (y));
            const int src = k * bs + n - latency;
            if (k > blocks / 2 && src >= 0) r.maxDiff = juce::jmax (r.maxDiff, std::abs (y - history[(size_t) src]));
        }
    }
    return r;
}

// Gain (dB) a la frequence f, petit niveau (lampe quasi lineaire), regime etabli.
static float gainAt (Proc& p, float f)
{
    constexpr int bs = 256;
    constexpr double sr = 48000;
    p.prepareToPlay (sr, bs);
    juce::AudioBuffer<float> b (2, bs);
    juce::MidiBuffer midi;
    const int blocks = (int) (1.2 * sr / bs);
    double in2 = 0, out2 = 0;
    for (int k = 0; k < blocks; ++k)
    {
        for (int n = 0; n < bs; ++n)
        {
            const float s = 0.01f * std::sin (6.2831853f * f * (float) (k * bs + n) / (float) sr);
            b.setSample (0, n, s); b.setSample (1, n, s);
            if (k > blocks / 2) in2 += (double) s * s;
        }
        p.processBlock (b, midi);
        if (k > blocks / 2)
            for (int n = 0; n < bs; ++n) out2 += (double) b.getSample (0, n) * b.getSample (0, n);
    }
    return (float) (10.0 * std::log10 (out2 / in2));
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::printf ("Swell %s\n", name);

    {
        // Sans fichier de licence (slug neuf sur cette machine) : silence total.
        Proc p;
        auto r = run (p, 0.5f, false, 0.2);
        const bool hasLicence = p.licence->isUnlocked();
        check (hasLicence || (r.maxAbs == 0.0f && r.finite), hasLicence ? juce::String ("licence presente sur cette machine : test du silence ignore")
                                                                         : juce::String ("sans licence : silence"));
    }
    swell::Licence::unlockForTesting(); // la suite teste l'audio, sans fichier de licence

    for (int os = 0; os < 3; ++os)
    {
        Proc p;
        setParam (p, "oversampling", (float) os);
        setParam (p, "drive", 5.0f); setParam (p, "lowBoost", 5.0f); setParam (p, "highBoost", 5.0f);
        auto r = run (p, 0.5f, false);
        check (r.finite && r.maxAbs < 4.0f, "oversampling " + juce::String (1 << os) + "x : sortie finie (crete " + juce::String (r.maxAbs, 2) + ")");
    }

    auto curve = [] (std::initializer_list<std::pair<const char*, float>> settings, float f)
    {
        Proc p;
        setParam (p, "drive", 0.0f);
        for (auto& [id, v] : settings) setParam (p, id, v);
        return gainAt (p, f);
    };
    {
        const float flat1k = curve ({}, 1000), flat100 = curve ({}, 100), flat10k = curve ({}, 10000);
        check (std::abs (flat1k) < 0.3f && std::abs (flat100) < 0.3f && std::abs (flat10k) < 0.5f,
               "a plat : neutre (" + juce::String (flat100, 2) + " / " + juce::String (flat1k, 2) + " / " + juce::String (flat10k, 2) + " dB)");
        const float boost = curve ({ { "lowFreq", 2 }, { "lowBoost", 10 } }, 40);
        check (boost > 11.0f, "Low Boost 10 a 60 Hz : +" + juce::String (boost, 1) + " dB a 40 Hz");
        const float atten = curve ({ { "lowFreq", 2 }, { "lowAtten", 10 } }, 40);
        check (atten < -6.0f, "Low Atten 10 a 60 Hz : " + juce::String (atten, 1) + " dB a 40 Hz");
        const float trickLow = curve ({ { "lowFreq", 2 }, { "lowBoost", 10 }, { "lowAtten", 10 } }, 50);
        const float trickDip = curve ({ { "lowFreq", 2 }, { "lowBoost", 10 }, { "lowAtten", 10 } }, 200);
        check (trickLow > 2.0f && trickDip < -0.8f, "Boost + Atten : bosse " + juce::String (trickLow, 1) + " dB a 50 Hz, creux " + juce::String (trickDip, 1) + " dB a 200 Hz");
        const float hb = curve ({ { "highFreq", 4 }, { "highBoost", 10 } }, 10000);
        check (hb > 13.0f, "High Boost 10 a 10 kHz : +" + juce::String (hb, 1) + " dB");
        const float ha = curve ({ { "attenSel", 0 }, { "highAtten", 10 } }, 15000);
        check (ha < -9.0f, "High Atten 10 a 5 kHz : " + juce::String (ha, 1) + " dB a 15 kHz");
        const float dp = curve ({ { "dipFreq", 4 }, { "dip", 10 } }, 1000);
        const float lm = curve ({ { "lowMidFreq", 1 }, { "lowMid", 10 } }, 300);
        const float hm = curve ({ { "highMidFreq", 2 }, { "highMid", 10 } }, 3000);
        check (dp < -9.0f && lm > 9.0f && hm > 9.0f, "mediums : dip " + juce::String (dp, 1) + ", low peak +" + juce::String (lm, 1) + ", high peak +" + juce::String (hm, 1) + " dB");
    }
    {
        // Drive : la lampe ajoute des harmoniques sans changer nettement le niveau.
        Proc a, b;
        setParam (a, "drive", 0.0f);
        setParam (b, "drive", 10.0f);
        auto ra = run (a, 0.5f, false), rb = run (b, 0.5f, false);
        check (rb.finite && rb.maxAbs > ra.maxAbs * 0.45f && rb.maxAbs < ra.maxAbs * 1.4f,
               "drive 10 : niveau compense (crete " + juce::String (ra.maxAbs, 2) + " -> " + juce::String (rb.maxAbs, 2) + ")");
    }

    {
        Proc p;
        setParam (p, "mix", 0.0f);
        setParam (p, "lowBoost", 10.0f); setParam (p, "drive", 10.0f);
        auto r = run (p, 0.3f, true);
        check (r.maxDiff < 1.0e-3f, "mix 0 % : signal sec aligne sur la latence (ecart " + juce::String (r.maxDiff, 6) + ")");
    }
    {
        Proc p;
        setParam (p, "power", 0.0f);
        setParam (p, "highBoost", 10.0f);
        auto r = run (p, 0.3f, true);
        check (r.maxDiff < 1.0e-3f, "alimentation coupee : transparent (ecart " + juce::String (r.maxDiff, 6) + ")");
    }
    {
        Proc p;
        for (auto* id : { "lowBoost", "highBoost", "lowMid", "highMid", "drive" }) setParam (p, id, 10.0f);
        setParam (p, "output", 12.0f); setParam (p, "bandwidth", 0.0f); setParam (p, "highFreq", 6.0f);
        setParam (p, "oversampling", 2.0f);
        auto r = run (p, 1.0f, true);
        check (r.finite && r.maxAbs < 30.0f, "reglages extremes + bruit plein niveau : stable (crete " + juce::String (r.maxAbs, 2) + ")");
    }
    {
        Proc a, b;
        setParam (a, "mix", 42.0f);
        juce::MemoryBlock state;
        a.getStateInformation (state);
        b.setStateInformation (state.getData(), (int) state.getSize());
        check (std::abs (b.apvts.getRawParameterValue ("mix")->load() - 42.0f) < 0.01f, "sauvegarde / rappel de l'etat");
    }

    {
        // Presets d'usine : chacun se charge, reste stable et ne touche ni Power ni le suréchantillonnage.
        Proc p;
        setParam (p, "oversampling", 2.0f);
        bool allOk = true;
        for (int i = 0; i < p.getNumPrograms(); ++i)
        {
            p.setCurrentProgram (i);
            auto r = run (p, 0.5f, true, 0.3);
            allOk &= r.finite && r.maxAbs < 6.0f && p.getPresetName() == p.getProgramName (i)
                     && p.apvts.getRawParameterValue ("oversampling")->load() > 1.5f;
        }
        check (allOk && p.getNumPrograms() >= 15, juce::String (p.getNumPrograms()) + " presets d'usine : chargement et stabilite");
    }
    {
        // Preset perso : enregistrer puis recharger rend les memes reglages.
        Proc a, b;
        a.setCurrentProgram (3);
        setParam (a, "mix", 63.0f);
        auto file = juce::File::createTempFile (swell::AnalogProcessorBase::presetExtension);
        const bool saved = a.saveUserPreset (file);
        const bool loaded = b.loadUserPreset (file);
        bool same = true;
        for (auto* prm : a.getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
                same &= std::abs (rp->getValue() - b.apvts.getParameter (rp->getParameterID())->getValue()) < 1.0e-4f;
        file.deleteFile();
        check (saved && loaded && same && b.getPresetName() == file.getFileNameWithoutExtension(), "preset perso : enregistrer / recharger");
    }

    std::printf (failures == 0 ? "Tout est bon.\n" : "%d echec(s).\n", failures);
    return failures == 0 ? 0 : 1;
}
