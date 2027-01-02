/*
 * DBX 386 Tube Preamp - Open Source Audio Plugin (v2.0.1 CPU Optimized)
 * Copyright (C) 2026 - GNU General Public License v3.0 (GPLv3)
 */

#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <random>
#include <array>

struct SharedPowerSupply {
    double Vb_dynamic = 200.0;
    double psuAlpha = 0.001;
    static constexpr double R_psu = 4700.0;
    static constexpr double C_psu = 47.0e-6;

    void prepare(double oversampledRate) {
        double T = 1.0 / oversampledRate;
        psuAlpha = T / (R_psu * C_psu + T);
        Vb_dynamic = 200.0;
    }

    inline void update(double totalAnodeCurrentAmps) {
        double Vb_target = juce::jlimit(165.0, 200.0, 200.0 - (totalAnodeCurrentAmps * R_psu));
        Vb_dynamic += psuAlpha * (Vb_target - Vb_dynamic);
    }
};

struct Dempwolf12AU7 {
    static constexpr double G   = 1.18e-3;
    static constexpr double mu  = 20.0;
    static constexpr double Ex  = 1.35;
    static constexpr double Cg  = 2.2;
    static constexpr double invCg = 1.0 / 2.2;
    static constexpr double Gg  = 1.8e-4;
    static constexpr double Cgg = 14.0;
    static constexpr double invCgg = 1.0 / 14.0;
    static constexpr double Vg0 = -0.35;

    static inline void evalAnode(double Vgk, double Vpk, double invMuEff,
                                 double& Ip, double& gm, double& gp) {
        double vpkSafe = (Vpk > 0.0) ? Vpk : 0.0;
        double u = Cg * (vpkSafe * invMuEff + Vgk);

        double softU, sigU;
        if (u > 25.0) {
            softU = u;
            sigU  = 1.0;
        } else if (u < -25.0) {
            double e = (u < -40.0) ? 0.0 : std::exp(u);
            softU = e;
            sigU  = e;
        } else {
            double e = std::exp(u);
            softU = std::log1p(e);
            sigU  = e / (1.0 + e);
        }

        double base = softU * invCg;
        if (base > 1.0e-11) {
            double powTerm = std::pow(base, 0.35);
            Ip = G * powTerm * base;
            double dIp_dBase = (G * Ex) * powTerm * sigU;
            gm = dIp_dBase;
            gp = dIp_dBase * invMuEff;
        } else {
            Ip = 0.0; gm = 0.0; gp = 0.0;
        }
    }

    static inline void evalGrid(double Vgk, double& Ig, double& gg) {
        double u = Cgg * (Vgk - Vg0);
        if (u < -20.0) {
            Ig = 0.0; gg = 0.0;
            return;
        }
        double softU, sigU;
        if (u > 25.0) {
            softU = u;
            sigU  = 1.0;
        } else {
            double e = std::exp(u);
            softU = std::log1p(e);
            sigU  = e / (1.0 + e);
        }

        double base = softU * invCgg;
        if (base > 1.0e-11) {
            double powTerm = std::pow(base, 0.35);
            Ig = Gg * powTerm * base;
            gg = (Gg * 1.35) * powTerm * sigU;
        } else {
            Ig = 0.0; gg = 0.0;
        }
    }
};


class CoupledDualTriodeMNA {
public:
    void prepare(double oversampledRate, int channelIndex) {
        fs = oversampledRate;
        T = 1.0 / fs;

        double tol = (channelIndex == 0) ? 0.985 : 1.015;
        thermalPhase = (channelIndex == 0) ? 0.0 : 2.1;
        muTol1 = 1.0 * tol;
        muTol2 = 0.99 / tol;

        Gg1   = 1.0 / 47000.0;
        Gk1   = 1.0 / (1200.0 / tol);
        Ga1   = 1.0 / (47000.0 * tol);
        Gg2   = 1.0 / 220000.0;
        Gk2   = 1.0 / (33000.0 * tol);
        Gload = 1.0 / 22000.0;

        double Ck1   = 10.0e-6 * tol;
        double Cc12  = 47.0e-9;
        double Ccout = 2.2e-6;

        GCk1   = (2.0 * Ck1) / T;
        GCc12  = (2.0 * Cc12) / T;
        GCcout = (2.0 * Ccout) / T;

        reset();
    }

    void reset() {
        V = { 0.0, 2.38, 106.8, 96.0, 101.6 };
        VoutNode = 0.0;
        ICk1 = ICc12 = ICcout = 0.0;
        millerState = dcX1 = dcY1 = 0.0;
        lastTotalCurrent = 0.005;
        lastDriveNorm = -1.0f;

        double s1 = GCk1, s2 = GCc12, s3 = GCcout;
        GCk1 = GCc12 = GCcout = 0.0;
        for (int i = 0; i < 12; ++i)
            solveStep(0.0, 200.0, 1.0 / 20.0, 1.0 / 19.8, false);
        GCk1 = s1; GCc12 = s2; GCcout = s3;

        VoutNode = 0.0;
        ICk1   = -GCk1 * V[1];
        ICc12  = -GCc12 * (V[2] - V[3]);
        ICcout = -GCcout * (V[4] - VoutNode);
    }

    inline float processSample(float inputVolts, float driveNorm, double Vb) {
        if ((++sampleCounter & 15) == 0) {
            thermalPhase += 0.95 * T * 16.0;
            if (thermalPhase > 6.2831853) thermalPhase -= 6.2831853;
            double drift = 0.003 * std::sin(thermalPhase);
            cachedInvMu1 = 1.0 / (Dempwolf12AU7::mu * muTol1 * (1.0 + drift));
            cachedInvMu2 = 1.0 / (Dempwolf12AU7::mu * muTol2 * (1.0 - drift * 0.7));
        }

        if (driveNorm != lastDriveNorm) {
            lastDriveNorm = driveNorm;
            // Course musicale : -6 dB a 0%, 0 dB a 25%, jusqu a +24 dB de gain et saturation lampe a 100%
            cachedCurvedDrive = std::pow((double)driveNorm, 1.35);
            double gainDb     = -6.0 + (cachedCurvedDrive * 30.0);
            cachedDriveGain   = std::pow(10.0, gainDb / 20.0);
            cachedMillerCoeff = 0.045 + 0.16 * cachedCurvedDrive;
            cachedNormFactor  = -1.0 / 13.2;
        }

        double Vin = (double)inputVolts * cachedDriveGain;
        solveStep(Vin, Vb, cachedInvMu1, cachedInvMu2, true);

        double acOut = 0.9997 * (dcY1 + VoutNode - dcX1);
        dcX1 = VoutNode;
        dcY1 = acOut;

        millerState += cachedMillerCoeff * (acOut - millerState);
        double normalized = millerState * cachedNormFactor;

        if (!std::isfinite(normalized)) {
            reset();
            return 0.0f;
        }
        return (float)normalized;
    }

    double getAnodeCurrent() const { return lastTotalCurrent; }
private:
    double fs = 176400.0, T = 1.0 / 176400.0;
    double muTol1 = 1.0, muTol2 = 0.99, thermalPhase = 0.0;
    double cachedInvMu1 = 0.05, cachedInvMu2 = 0.0505;
    float lastDriveNorm = -1.0f;
    double cachedCurvedDrive = 0.0, cachedDriveGain = 1.0, cachedMillerCoeff = 0.055, cachedNormFactor = -1.0 / 8.20;
    uint32_t sampleCounter = 0;

    double Gg1 = 0, Gk1 = 0, Ga1 = 0, Gg2 = 0, Gk2 = 0, Gload = 0;
    double GCk1 = 0, GCc12 = 0, GCcout = 0;

    std::array<double, 5> V { 0.0, 2.38, 106.8, 96.0, 101.6 };
    double VoutNode = 0.0;
    double ICk1 = 0, ICc12 = 0, ICcout = 0;
    double millerState = 0.0, dcX1 = 0.0, dcY1 = 0.0;
    double lastTotalCurrent = 0.005;

    inline void solveStep(double Vin, double Vb, double invMu1, double invMu2, bool updateCaps) {
        constexpr double Vbias2 = 96.0;

        double hCk1  = GCk1 * V[1] + ICk1;
        double hCc12 = GCc12 * (V[2] - V[3]) + ICc12;
        double hCout = GCcout * (V[4] - VoutNode) + ICcout;

        double Ip1 = 0.0, Ip2 = 0.0;

        for (int iter = 0; iter < 5; ++iter) {
            double Vgk1 = V[0] - V[1];
            double Vpk1 = V[2] - V[1];
            double Vgk2 = V[3] - V[4];
            double Vpk2 = Vb - V[4];

            double gm1, gp1, Ig1, gg1;
            Dempwolf12AU7::evalAnode(Vgk1, Vpk1, invMu1, Ip1, gm1, gp1);
            Dempwolf12AU7::evalGrid(Vgk1, Ig1, gg1);

            double gm2, gp2, Ig2, gg2;
            Dempwolf12AU7::evalAnode(Vgk2, Vpk2, invMu2, Ip2, gm2, gp2);
            Dempwolf12AU7::evalGrid(Vgk2, Ig2, gg2);

            double vCapOut = V[4] - VoutNode;
            double GCcoutEff = GCcout * (1.0 + 0.0012 * std::abs(vCapOut));
            double denomOut = GCcoutEff + Gload;
            double GoutSeries = (denomOut > 1.0e-12) ? (GCcoutEff * Gload) / denomOut : Gload;
            double hScale     = (denomOut > 1.0e-12) ? (Gload / denomOut) : 0.0;

            double iCc12 = GCc12 * (V[2] - V[3]) - hCc12;

            double f0 = Gg1 * (V[0] - Vin) + Ig1;
            double f1 = Gk1 * V[1] - Ip1 - Ig1 + (GCk1 * V[1] - hCk1);
            double f2 = Ga1 * (V[2] - Vb) + Ip1 + iCc12;
            double f3 = Gg2 * (V[3] - Vbias2) + Ig2 - iCc12;
            double f4 = Gk2 * V[4] - Ip2 - Ig2 + GoutSeries * V[4] - hScale * hCout;

            double j00 = Gg1 + gg1;
            double j01 = -gg1;

            double j10 = -gm1 - gg1;
            double j11 = Gk1 + gm1 + gp1 + gg1 + GCk1;
            double j12 = -gp1;

            double j20 = gm1;
            double j21 = -gm1 - gp1;
            double j22 = Ga1 + gp1 + GCc12;
            double j23 = -GCc12;

            double j32 = -GCc12;
            double j33 = Gg2 + gg2 + GCc12;
            double j34 = -gg2;

            double j43 = -gm2 - gg2;
            double j44 = Gk2 + gm2 + gp2 + gg2 + GoutSeries;

            double m10 = j10 / j00;
            j11 -= m10 * j01;
            f1  -= m10 * f0;

            double m20 = j20 / j00;
            double j21_e = j21 - m20 * j01;
            f2  -= m20 * f0;

            double m21 = j21_e / j11;
            j22 -= m21 * j12;
            f2  -= m21 * f1;

            double m32 = j32 / j22;
            j33 -= m32 * j23;
            f3  -= m32 * f2;

            double m43 = j43 / j33;
            j44 -= m43 * j34;
            f4  -= m43 * f3;

            double d4 = f4 / j44;
            double d3 = (f3 - j34 * d4) / j33;
            double d2 = (f2 - j23 * d3) / j22;
            double d1 = (f1 - j12 * d2) / j11;
            double d0 = (f0 - j01 * d1) / j00;

            V[0] -= juce::jlimit(-20.0, 20.0, d0);
            V[1] -= juce::jlimit(-20.0, 20.0, d1);
            V[2]  = juce::jlimit(1.0, Vb, V[2] - juce::jlimit(-20.0, 20.0, d2));
            V[3] -= juce::jlimit(-20.0, 20.0, d3);
            V[4]  = juce::jlimit(1.0, Vb, V[4] - juce::jlimit(-20.0, 20.0, d4));

            if (std::abs(d0) + std::abs(d1) + std::abs(d2) + std::abs(d3) + std::abs(d4) < 1.0e-5)
                break;
        }

        if (updateCaps) {
            double vCapOut = V[4] - VoutNode;
            double GCcoutEff = GCcout * (1.0 + 0.0012 * std::abs(vCapOut));
            VoutNode = (GCcoutEff * V[4] - hCout) / (GCcoutEff + Gload);

            ICk1   = GCk1 * V[1] - hCk1;
            ICc12  = GCc12 * (V[2] - V[3]) - hCc12;
            ICcout = GCcoutEff * (V[4] - VoutNode) - hCout;
        }

        lastTotalCurrent = Ip1 + Ip2;
    }
};

class BlackmerVCAPeakStop {
public:
    void prepare(double sampleRate) {
        rmsAttack  = std::exp(-1.0f / (float)(sampleRate * 0.0015));
        rmsRelease = std::exp(-1.0f / (float)(sampleRate * 0.045));
        rmsSqState = 0.0f;
    }

    void reset() { rmsSqState = 0.0f; }

    inline float processSample(float x) {
        float xSq = x * x;
        float coeff = (xSq > rmsSqState) ? rmsAttack : rmsRelease;
        rmsSqState = coeff * rmsSqState + (1.0f - coeff) * xSq;

        constexpr float threshSq = 0.84f * 0.84f;
        if (rmsSqState > threshSq) {
            float ratioSq = threshSq / rmsSqState;
            x *= std::pow(ratioSq, 0.275f);
        }

        constexpr float diodeKnee = 0.92f;
        float ax = std::abs(x);
        if (ax <= diodeKnee) return x;

        float sign = (x > 0.0f) ? 1.0f : -1.0f;
        float excess = ax - diodeKnee;
        constexpr float margin = 1.0f - diodeKnee;
        constexpr float invMargin = 1.0f / margin;
        return sign * (diodeKnee + margin * std::tanh(excess * invMargin));
    }

private:
    float rmsAttack = 0.99f, rmsRelease = 0.999f, rmsSqState = 0.0f;
};

class DBX386Engine {
public:
    DBX386Engine() : oversampling(1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR) {}

    void prepare(const juce::dsp::ProcessSpec& spec, int channelIndex, SharedPowerSupply* sharedPsuPtr) {
        sampleRate = spec.sampleRate;
        sharedPSU = sharedPsuPtr;
        oversampling.initProcessing(spec.maximumBlockSize);
        mnaDualTriode.prepare(sampleRate * 4.0, channelIndex);
        blackmerVCA.prepare(sampleRate);

        highPassFilter.prepare(spec);
        *highPassFilter.state = *juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 75.0f, 0.7071f);

        hiZPresenceFilter.prepare(spec);
        *hiZPresenceFilter.state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, 3500.0f, 0.8f, 1.15f);

        typeIVPreEmphasis.prepare(spec);
        typeIVDeEmphasis.prepare(spec);
        *typeIVPreEmphasis.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf(sampleRate, 4200.0f, 0.707f, 1.65f);
        *typeIVDeEmphasis.state  = *juce::dsp::IIR::Coefficients<float>::makeHighShelf(sampleRate, 4200.0f, 0.707f, 1.0f / 1.65f);

        srAntiAliasFilter.prepare(spec);
        lastSampleRateMode = -1;
        updateSampleRateFilter(1);

        reset();

        inputGainSmoothed.reset(sampleRate, 0.015);
        driveSmoothed.reset(sampleRate, 0.015);
        analogOutSmoothed.reset(sampleRate, 0.015);
        digitalOutSmoothed.reset(sampleRate, 0.015);
    }

    void reset() {
        oversampling.reset();
        mnaDualTriode.reset();
        blackmerVCA.reset();
        highPassFilter.reset();
        hiZPresenceFilter.reset();
        typeIVPreEmphasis.reset();
        typeIVDeEmphasis.reset();
        srAntiAliasFilter.reset();
        magFluxState = 0.0f;
        nsZ1 = nsZ2 = nsZ3 = 0.0f;
        jitterPrevSample = 0.0f;
        jitterEnv = 0.0f;
    }

    void setParameters(bool pad20dB, float inputGainDb, bool lowCut75Hz,
                       float driveAmount, int shapeMode, int ditherMode, int wordLengthMode,
                       int sampleRateMode, int outFormatMode, float analogOutDb, float digitalOutDb,
                       bool isLineMode, bool isPhantom48V) {
        float padFactor = pad20dB ? -20.0f : 0.0f;
        inputGainSmoothed.setTargetValue(juce::Decibels::decibelsToGain(inputGainDb + padFactor));
        isLowCutActive = lowCut75Hz;
        isLine = isLineMode;
        phantom48V = isPhantom48V;
        driveSmoothed.setTargetValue(driveAmount);
        currentShapeMode = shapeMode;
        currentDitherMode = ditherMode;
        currentWordLength = wordLengthMode;
        currentOutFormat = outFormatMode;
        updateSampleRateFilter(sampleRateMode);
        analogOutSmoothed.setTargetValue(juce::Decibels::decibelsToGain(analogOutDb));
        digitalOutSmoothed.setTargetValue(juce::Decibels::decibelsToGain(digitalOutDb));
    }

    float getAnalogPeakLevel() const { return lastAnalogPeak; }
    float getDigitalPeakLevel() const { return lastDigitalPeak; }
    double getLastAnodeCurrent() const { return mnaDualTriode.getAnodeCurrent(); }
    void process(juce::AudioBuffer<float>& buffer) {
        juce::dsp::AudioBlock<float> block(buffer);
        const size_t numSamples = block.getNumSamples();
        auto* data = block.getChannelPointer(0);

        const float noiseFloor = phantom48V ? 6.3e-7f : 2.5e-7f;
        for (size_t i = 0; i < numSamples; ++i) {
            float x = (data[i] + dist(rng) * noiseFloor) * inputGainSmoothed.getNextValue();
            if (!isLine) x = processMicInputHysteresis(x);
            data[i] = x;
        }

        if (!isLine) {
            juce::dsp::ProcessContextReplacing<float> context(block);
            hiZPresenceFilter.process(context);
        }

        if (isLowCutActive) {
            juce::dsp::ProcessContextReplacing<float> context(block);
            highPassFilter.process(context);
        }

        juce::dsp::AudioBlock<float> osBlock = oversampling.processSamplesUp(block);
        auto* osSamples = osBlock.getChannelPointer(0);
        const size_t osSamplesCount = osBlock.getNumSamples();
        driveSmoothed.skip((int)numSamples);
        float drive = driveSmoothed.getCurrentValue();
        double vb = (sharedPSU != nullptr) ? sharedPSU->Vb_dynamic : 200.0;

        for (size_t i = 0; i < osSamplesCount; ++i) {
            osSamples[i] = mnaDualTriode.processSample(osSamples[i], drive, vb);
        }

        oversampling.processSamplesDown(block);

        float analogPeak = 0.0f;
        for (size_t i = 0; i < numSamples; ++i) {
            data[i] *= analogOutSmoothed.getNextValue();
            float absVal = std::abs(data[i]);
            if (absVal > analogPeak) analogPeak = absVal;
        }
        lastAnalogPeak = analogPeak;

        {
            juce::dsp::ProcessContextReplacing<float> context(block);
            srAntiAliasFilter.process(context);
        }

        if (currentShapeMode > 0) {
            juce::dsp::ProcessContextReplacing<float> context(block);
            typeIVPreEmphasis.process(context);
        }

        for (size_t i = 0; i < numSamples; ++i) {
            float x = data[i];
            if (currentShapeMode == 1)      x = processTypeIVShape1(x);
            else if (currentShapeMode == 2) x = processTypeIVShape2(x);
            data[i] = x;
        }

        if (currentShapeMode > 0) {
            juce::dsp::ProcessContextReplacing<float> context(block);
            typeIVDeEmphasis.process(context);
        }

        float digitalPeak = 0.0f;
        for (size_t i = 0; i < numSamples; ++i) {
            float x = blackmerVCA.processSample(data[i]);
            x *= digitalOutSmoothed.getNextValue();

            if (currentOutFormat == 1) x = processSpdifJitter(x);
            jitterPrevSample = x;

            if (currentDitherMode > 0)
                x = applyDitherAndShape(x, currentDitherMode, currentWordLength);

            x = juce::jlimit(-1.0f, 1.0f, x);
            data[i] = x;

            float absVal = std::abs(x);
            if (absVal > digitalPeak) digitalPeak = absVal;
        }
        lastDigitalPeak = digitalPeak;
    }

private:
    double sampleRate = 44100.0;
    SharedPowerSupply* sharedPSU = nullptr;
    juce::dsp::Oversampling<float> oversampling;
    CoupledDualTriodeMNA mnaDualTriode;
    BlackmerVCAPeakStop blackmerVCA;

    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> highPassFilter;
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> hiZPresenceFilter;
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> typeIVPreEmphasis;
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> typeIVDeEmphasis;
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> srAntiAliasFilter;

    juce::SmoothedValue<float> inputGainSmoothed, driveSmoothed, analogOutSmoothed, digitalOutSmoothed;

    bool isLowCutActive = false, isLine = false, phantom48V = true;
    int currentShapeMode = 1, currentDitherMode = 2, currentWordLength = 2, currentOutFormat = 1;
    int lastSampleRateMode = -1;

    float magFluxState = 0.0f;
    float nsZ1 = 0.0f, nsZ2 = 0.0f, nsZ3 = 0.0f;
    float jitterPrevSample = 0.0f, jitterEnv = 0.0f;
    float lastAnalogPeak = 0.0f, lastDigitalPeak = 0.0f;

    std::minstd_rand rng { 12345 };
    std::uniform_real_distribution<float> dist { -1.0f, 1.0f };

    inline float processMicInputHysteresis(float x) {
        magFluxState = 0.985f * magFluxState + 0.015f * x;
        float coreSat = std::tanh(magFluxState * 1.4f) - (magFluxState * 1.4f);
        return x + 0.08f * coreSat;
    }

    inline float processSpdifJitter(float x) {
        float absX = std::abs(x);
        jitterEnv = 0.99f * jitterEnv + 0.01f * absX;
        float slew = x - jitterPrevSample;
        float dt = (0.00018f * jitterEnv) + (0.00006f * dist(rng));
        return x - dt * slew;
    }

    void updateSampleRateFilter(int mode) {
        if (mode == lastSampleRateMode) return;
        lastSampleRateMode = mode;

        float targetCutoff = (mode == 0) ? 19500.0f : (mode == 1) ? 21200.0f : (mode == 2) ? 36000.0f : 40000.0f;
        float cutoff = std::min(targetCutoff, (float)(sampleRate * 0.48));
        *srAntiAliasFilter.state = *juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, cutoff, 0.78f);
    }

    inline float processTypeIVShape1(float x) { return std::atan(x * 1.22f) / 1.22f; }
    inline float processTypeIVShape2(float x) { float y = x * 1.50f; return (y / std::sqrt(1.0f + y * y)) * 0.94f; }

    inline float applyDitherAndShape(float x, int ditherMode, int wordLengthMode) {
        float bits = (wordLengthMode == 0) ? 16.0f : (wordLengthMode == 1) ? 20.0f : 24.0f;
        float lsb = std::pow(2.0f, -(bits - 1.0f));
        float tpdf = (dist(rng) + dist(rng)) * 0.5f * lsb;
        if (ditherMode == 1) return x + tpdf;

        float feedback = 2.033f * nsZ1 - 1.465f * nsZ2 + 0.388f * nsZ3;
        float target = x + tpdf - feedback;
        float quantized = std::round(target / lsb) * lsb;
        float err = quantized - target;
        nsZ3 = nsZ2; nsZ2 = nsZ1; nsZ1 = err;
        return quantized;
    }
};
