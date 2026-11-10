#pragma once
#include <juce_dsp/juce_dsp.h>

namespace swell
{
// Égaliseur passif à lampes, deux étages comme les vieux combinés de studio :
//  - Programme (haut) : grave Boost / Atten sur 20-30-60-100 Hz, aigu Boost en cloche 3 à 16 kHz avec largeur
//    réglable, aigu Atten en plateau 5-10-20 kHz. Boost et Atten du grave se combinent comme sur le matériel :
//    le boost est un plateau résonant, l'atténuation un plateau du premier ordre placé plus haut, d'où la bosse
//    dans l'extrême grave et le creux juste au-dessus quand on pousse les deux.
//  - Médiums (bas) : Low Peak 200 Hz-1 kHz, Dip 200 Hz-7 kHz, High Peak 1,5-5 kHz.
//  - Étage de gain à lampe (Drive) : saturation asymétrique (harmoniques paires), niveau compensé,
//    transformateur de sortie qui adoucit l'extrême aigu.
// Filtres en variables d'état trapézoïdales (Simper) : modulation sans clics, coefficients recalculés
// tous les 16 échantillons à partir de réglages lissés. Le tout tourne au rythme suréchantillonné.
class EqEngine
{
public:
    static constexpr float lowFreqs[] { 20, 30, 60, 100 };
    static constexpr float highFreqs[] { 3000, 4000, 5000, 8000, 10000, 12000, 16000 };
    static constexpr float attenFreqs[] { 5000, 10000, 20000 };
    static constexpr float lowMidFreqs[] { 200, 300, 500, 700, 1000 };
    static constexpr float dipFreqs[] { 200, 300, 500, 700, 1000, 1500, 2000, 3000, 4000, 5000, 7000 };
    static constexpr float highMidFreqs[] { 1500, 2000, 3000, 4000, 5000 };

    struct Settings
    {
        int lowFreq = 2, highFreq = 4, attenSel = 1, lowMidFreq = 2, dipFreq = 4, highMidFreq = 2;
        float lowBoost = 0, lowAtten = 0, highBoost = 0, bandwidth = 5, highAtten = 0;   // 0 à 10
        float lowMid = 0, dip = 0, highMid = 0, drive = 0;                               // 0 à 10
        float outputDb = 0;
    };

    // Lois des boutons (0 à 10 -> dB), aussi utilisées pour l'affichage des valeurs.
    static float lowBoostDb (float k)  { return 13.5f * std::pow (k * 0.1f, 0.9f); }
    static float lowAttenDb (float k)  { return -17.5f * std::pow (k * 0.1f, 1.5f); }
    static float highBoostDb (float k) { return 16.0f * std::pow (k * 0.1f, 0.95f); }
    static float highAttenDb (float k) { return -16.0f * std::pow (k * 0.1f, 1.3f); }
    static float midDb (float k)       { return 10.0f * k * 0.1f; }
    static float bandwidthQ (float k)  { return 2.2f * std::pow (0.45f / 2.2f, k * 0.1f); }   // 0 = étroit, 10 = large

    void prepare (double sampleRate, int channels)
    {
        fs = sampleRate;
        numChannels = juce::jlimit (1, 2, channels);
        for (auto* s : smoothers()) s->reset (fs / (double) blockStep, 0.05);
        for (auto* s : freqSmoothers()) s->reset (fs / (double) blockStep, 0.08);
        outGain.reset (fs, 0.02);
        dcCoef = 1.0f - (float) (juce::MathConstants<double>::twoPi * 5.0 / fs);
        const double xfmr = juce::jmin (38000.0, 0.45 * fs);   // transformateur de sortie
        lpCoef = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * xfmr / fs));
        firstBlock = true;
    }

    void reset()
    {
        for (auto& ch : state) ch = {};
        firstBlock = true;
    }

    void setSettings (const Settings& s) noexcept
    {
        target = s;
        sLowBoost.setTargetValue (s.lowBoost);   sLowAtten.setTargetValue (s.lowAtten);
        sHighBoost.setTargetValue (s.highBoost); sBandwidth.setTargetValue (s.bandwidth);
        sHighAtten.setTargetValue (s.highAtten); sLowMid.setTargetValue (s.lowMid);
        sDip.setTargetValue (s.dip);             sHighMid.setTargetValue (s.highMid);
        sDrive.setTargetValue (s.drive);
        fLow.setTargetValue (pick (lowFreqs, s.lowFreq));
        fHigh.setTargetValue (pick (highFreqs, s.highFreq));
        fAtten.setTargetValue (pick (attenFreqs, s.attenSel));
        fLowMid.setTargetValue (pick (lowMidFreqs, s.lowMidFreq));
        fDip.setTargetValue (pick (dipFreqs, s.dipFreq));
        fHighMid.setTargetValue (pick (highMidFreqs, s.highMidFreq));
        outGain.setTargetValue (juce::Decibels::decibelsToGain (s.outputDb));
        if (firstBlock)
        {
            for (auto* sm : smoothers()) sm->setCurrentAndTargetValue (sm->getTargetValue());
            for (auto* sm : freqSmoothers()) sm->setCurrentAndTargetValue (sm->getTargetValue());
            outGain.setCurrentAndTargetValue (outGain.getTargetValue());
            firstBlock = false;
        }
    }

    void process (juce::dsp::AudioBlock<float>& block) noexcept
    {
        const int n = (int) block.getNumSamples();
        const int chs = juce::jmin (numChannels, (int) block.getNumChannels());
        float* ch[2] { block.getChannelPointer (0), chs > 1 ? block.getChannelPointer (1) : nullptr };

        for (int start = 0; start < n; start += blockStep)
        {
            updateCoefficients();
            const int end = juce::jmin (n, start + blockStep);
            for (int i = start; i < end; ++i)
            {
                const float go = outGain.getNextValue();
                for (int c = 0; c < chs; ++c)
                {
                    auto& st = state[(size_t) c];
                    float x = ch[c][i];
                    x = lowBoost.process (x, st.f[0]);
                    // Atténuation du grave : plateau du premier ordre (passe-bas trapézoïdal mélangé).
                    {
                        const float v = (x - st.atten) * attenG1;
                        const float lp = v + st.atten;
                        st.atten = lp + v;
                        x += attenMix * lp;
                    }
                    x = highBoost.process (x, st.f[1]);
                    x = highAtten.process (x, st.f[2]);
                    x = lowMid.process (x, st.f[3]);
                    x = dip.process (x, st.f[4]);
                    x = highMid.process (x, st.f[5]);
                    x = tube (x);
                    st.lp += lpCoef * (x - st.lp);   // transformateur : léger arrondi de l'extrême aigu
                    const float y = st.lp * go;
                    const float out = y - st.dcX + dcCoef * st.dcY;   // blocage du continu (5 Hz)
                    st.dcX = y; st.dcY = out;
                    ch[c][i] = out;
                }
            }
        }
    }

private:
    // Variable d'état trapézoïdale (Andrew Simper, Cytomic) : cloche et plateaux.
    struct Svf
    {
        struct State { float ic1 = 0, ic2 = 0; };
        float a1 = 1, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0;

        void setBell (double rate, float fc, float db, float q) noexcept
        {
            const float A = std::pow (10.0f, db / 40.0f);
            set (warp (rate, fc), 1.0f / (q * A));
            m0 = 1; m1 = (1.0f / (q * A)) * (A * A - 1); m2 = 0;
        }
        void setLowShelf (double rate, float fc, float db, float q) noexcept
        {
            const float A = std::pow (10.0f, db / 40.0f), k = 1.0f / q;
            set (warp (rate, fc) / std::sqrt (A), k);
            m0 = 1; m1 = k * (A - 1); m2 = A * A - 1;
        }
        void setHighShelf (double rate, float fc, float db, float q) noexcept
        {
            const float A = std::pow (10.0f, db / 40.0f), k = 1.0f / q;
            set (warp (rate, fc) * std::sqrt (A), k);
            m0 = A * A; m1 = k * (1 - A) * A; m2 = 1 - A * A;
        }
        float process (float v0, State& s) const noexcept
        {
            const float v3 = v0 - s.ic2;
            const float v1 = a1 * s.ic1 + a2 * v3;
            const float v2 = s.ic2 + a2 * s.ic1 + a3 * v3;
            s.ic1 = 2 * v1 - s.ic1;
            s.ic2 = 2 * v2 - s.ic2;
            return m0 * v0 + m1 * v1 + m2 * v2;
        }
    private:
        static float warp (double rate, float fc) noexcept
        {
            return (float) std::tan (juce::MathConstants<double>::pi * juce::jmin ((double) fc, 0.49 * rate) / rate);
        }
        void set (float g, float k) noexcept
        {
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }
    };

    struct Channel
    {
        Svf::State f[6];
        float atten = 0, lp = 0, dcX = 0, dcY = 0;
    };

    template <size_t N>
    static float pick (const float (&values)[N], int index) noexcept { return values[(size_t) juce::jlimit (0, (int) N - 1, index)]; }

    void updateCoefficients() noexcept
    {
        auto next = [] (auto& s) { return s.getNextValue(); };
        const float fl = next (fLow), fh = next (fHigh), fa = next (fAtten), flm = next (fLowMid), fd = next (fDip), fhm = next (fHighMid);
        const float lb = next (sLowBoost), la = next (sLowAtten), hb = next (sHighBoost), bw = next (sBandwidth), ha = next (sHighAtten);
        const float lm = next (sLowMid), dp = next (sDip), hm = next (sHighMid), dr = next (sDrive);

        lowBoost.setLowShelf (fs, fl * 1.5f, lowBoostDb (lb), 0.9f);
        // Plateau du premier ordre à 2 x la fréquence choisie : H = (G + s) / (1 + s).
        {
            const float g = (float) std::tan (juce::MathConstants<double>::pi * juce::jmin ((double) fl * 2.0, 0.49 * fs) / fs);
            attenG1 = g / (1.0f + g);
            attenMix = juce::Decibels::decibelsToGain (lowAttenDb (la)) - 1.0f;
        }
        highBoost.setBell (fs, fh, highBoostDb (hb), bandwidthQ (bw));
        highAtten.setHighShelf (fs, fa, highAttenDb (ha), 0.6f);
        lowMid.setBell (fs, flm, midDb (lm), 0.9f);
        dip.setBell (fs, fd, -midDb (dp), 1.1f);
        highMid.setBell (fs, fhm, midDb (hm), 0.9f);

        // Lampe : jusqu à +12 dB dans l étage, sortie compensée.
        driveGain = juce::Decibels::decibelsToGain (dr * 1.2f);
        invDrive = 1.0f / driveGain;
        tubeMix = 0.35f + 0.065f * dr;   // part de saturation (un peu de couleur même à zéro)
    }

    float tube (float x) const noexcept
    {
        // Triode : courbe asymétrique à pente unité autour de zéro, niveau ramené après la saturation.
        constexpr float C = 1.4f, b = 0.25f;
        static const float t0 = std::tanh (b / C);
        static const float slope0 = 1.0f - t0 * t0;
        const float d = x * driveGain;
        const float sat = (C * std::tanh ((d + b) / C) - C * t0) / slope0;
        return x + tubeMix * (sat * invDrive - x);
    }

    std::array<juce::SmoothedValue<float>*, 9> smoothers() noexcept
    {
        return { &sLowBoost, &sLowAtten, &sHighBoost, &sBandwidth, &sHighAtten, &sLowMid, &sDip, &sHighMid, &sDrive };
    }
    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative>*, 6> freqSmoothers() noexcept
    {
        return { &fLow, &fHigh, &fAtten, &fLowMid, &fDip, &fHighMid };
    }

    static constexpr int blockStep = 16;
    double fs = 44100.0;
    int numChannels = 2;
    bool firstBlock = true;
    Settings target;
    Svf lowBoost, highBoost, highAtten, lowMid, dip, highMid;
    float attenG1 = 0, attenMix = 0;
    float driveGain = 1, invDrive = 1, tubeMix = 0.35f;
    float dcCoef = 0.999f, lpCoef = 1;
    std::array<Channel, 2> state {};
    juce::SmoothedValue<float> sLowBoost, sLowAtten, sHighBoost, sBandwidth { 5.0f }, sHighAtten, sLowMid, sDip, sHighMid, sDrive;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> fLow { 60 }, fHigh { 10000 }, fAtten { 10000 },
        fLowMid { 500 }, fDip { 1000 }, fHighMid { 3000 };
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> outGain { 1.0f };
};
} // namespace swell
