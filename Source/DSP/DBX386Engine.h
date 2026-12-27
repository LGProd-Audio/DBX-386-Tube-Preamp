/*
 * DBX 386 Tube Preamp - Open Source Audio Plugin (v2.0.0 Laboratory Edition)
 * Copyright (C) 2026
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <random>
#include <array>

// Alimentation haute tension B+ (200V) partagee entre les deux canaux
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

    void update(double totalAnodeCurrentAmps) {
        double Vb_target = 200.0 - (totalAnodeCurrentAmps * R_psu);
        Vb_target = juce::jlimit(165.0, 200.0, Vb_target);
        Vb_dynamic += psuAlpha * (Vb_target - Vb_dynamic);
    }
};

// Equations physiques de Dempwolf & Zolzer (C-infini) calibrees pour la triode 12AU7A / ECC82
struct Dempwolf12AU7 {
    // Parametres physiques exacts 12AU7A (mu = 20.0, Ex = 1.35)
    static constexpr double G   = 1.18e-3;  // Perveance (A / V^1.35)
    static constexpr double mu  = 20.0;     // Facteur d'amplification
    static constexpr double Ex  = 1.35;     // Exposant de Child-Langmuir
    static constexpr double Cg  = 2.2;      // Courbure douce au cut-off (C-infini)
    static constexpr double Gg  = 5.5e-5;   // Conductance de grille
    static constexpr double Cgg = 14.0;     // Courbure douce conduction de grille
    static constexpr double Vg0 = 0.28;     // Potentiel de contact grille-cathode (V)

    static inline void evalAnode(double Vgk, double Vpk, double muScale,
                                 double& Ip, double& gm, double& gp) {
        double vpkSafe = std::max(0.0, Vpk);
        double u = Cg * (vpkSafe / (mu * muScale) + Vgk);
        double softU = (u > 30.0) ? u : (u < -30.0 ? std::exp(u) : std::log1p(std::exp(u)));
        double sigU  = 1.0 / (1.0 + std::exp(juce::jlimit(-40.0, 40.0, -u)));

        double base = softU / Cg;
        if (base > 1.0e-12) {
            double powTerm = std::pow(base, Ex - 1.0);
            Ip = G * powTerm * base;
            double dIp_dBase = G * Ex * powTerm * sigU;
            gm = dIp_dBase;
            gp = dIp_dBase / (mu * muScale);
        } else {
            Ip = 0.0;
            gm = 0.0;
            gp = 0.0;
        }
    }

    static inline void evalGrid(double Vgk, double& Ig, double& gg) {
        double u = Cgg * (Vgk - Vg0);
        double softU = (u > 30.0) ? u : (u < -30.0 ? std::exp(u) : std::log1p(std::exp(u)));
        double sigU  = 1.0 / (1.0 + std::exp(juce::jlimit(-40.0, 40.0, -u)));

        double base = softU / Cgg;
        if (base > 1.0e-12) {
            double powTerm = std::pow(base, 0.35);
            Ig = Gg * powTerm * base;
            gg = Gg * 1.35 * powTerm * sigU;
        } else {
            Ig = 0.0;
            gg = 0.0;
        }
    }
};

// Solveur Matriciel MNA / DK-Method de la double triode 12AU7 couplee (Stabilise)
// Noeuds : 0 = Vg1, 1 = Vk1, 2 = Vp1, 3 = Vg2, 4 = Vk2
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
        // 1. Calcul du point de repos DC exact (sans condensateurs)
        V = { 0.0, 2.38, 106.8, 96.0, 101.6 };
        VoutNode = 0.0;
        ICk1 = 0.0;
        ICc12 = 0.0;
        ICcout = 0.0;
        millerState = 0.0;
        dcX1 = 0.0;
        dcY1 = 0.0;
        lastTotalCurrent = 0.005;

        // 2. Stabilisation silencieuse rapide (sans capacites de liaison) pour trouver V[1..4] exacts
        double savedGCk1 = GCk1, savedGCc12 = GCc12, savedGCcout = GCcout;
        GCk1 = 0.0; GCc12 = 0.0; GCcout = 0.0;
        for (int i = 0; i < 16; ++i) {
            solveStep(0.0, 200.0, 1.0, 0.99, false);
        }
        GCk1 = savedGCk1; GCc12 = savedGCc12; GCcout = savedGCcout;

        // 3. Initialisation des courants compagnons a l equilibre exact (0V de transitoire !)
        VoutNode = 0.0;
        ICk1   = -GCk1 * V[1];
        ICc12  = -GCc12 * (V[2] - V[3]);
        ICcout = -GCcout * (V[4] - VoutNode);
        millerState = 0.0;
        dcX1 = 0.0;
        dcY1 = 0.0;
    }

    inline float processSample(float inputVolts, float driveNorm, double Vb) {
        thermalPhase += 0.95 * T;
        if (thermalPhase > 6.2831853) thermalPhase -= 6.2831853;
        double drift = 0.003 * std::sin(thermalPhase);
        double m1 = muTol1 * (1.0 + drift);
        double m2 = muTol2 * (1.0 - drift * 0.7);

        double curvedDrive = std::pow((double)driveNorm, 1.65);
        double Vin = (double)inputVolts * std::pow(10.0, (curvedDrive * 30.0) / 20.0);

        solveStep(Vin, Vb, m1, m2, true);

        // Filtre bloqueur de composante continue (DC Blocker 5 Hz)
        double acOut = 0.9997 * (dcY1 + VoutNode - dcX1);
        dcX1 = VoutNode;
        dcY1 = acOut;

        // Effet Miller dynamique (capacite parasite grille-plaque Cgp)
        double millerCoeff = 0.055 + 0.13 * curvedDrive;
        millerState += millerCoeff * (acOut - millerState);

        double normalized = (-millerState / 8.20) / (1.0 + curvedDrive * 1.42);

        if (!std::isfinite(normalized)) {
            reset();
            return 0.0f;
        }
        return (float)normalized;
    }

    void solveStep(double Vin, double Vb, double m1, double m2, bool updateCaps) {
        constexpr double Vbias2 = 96.0;

        double hCk1  = GCk1 * V[1] + ICk1;
        double hCc12 = GCc12 * (V[2] - V[3]) + ICc12;
        double hCout = GCcout * (V[4] - VoutNode) + ICcout;

        double Ip1 = 0.0, Ip2 = 0.0;

        for (int iter = 0; iter < 6; ++iter) {
            double Vgk1 = V[0] - V[1];
            double Vpk1 = V[2] - V[1];
            double Vgk2 = V[3] - V[4];
            double Vpk2 = Vb - V[4];

            double gm1, gp1, Ig1, gg1;
            Dempwolf12AU7::evalAnode(Vgk1, Vpk1, m1, Ip1, gm1, gp1);
            Dempwolf12AU7::evalGrid(Vgk1, Ig1, gg1);

            double gm2, gp2, Ig2, gg2;
            Dempwolf12AU7::evalAnode(Vgk2, Vpk2, m2, Ip2, gm2, gp2);
            Dempwolf12AU7::evalGrid(Vgk2, Ig2, gg2);

            double vCapOut = V[4] - VoutNode;
            double GCcoutEff = GCcout * (1.0 + 0.0012 * std::abs(vCapOut));
            double GoutSeries = (GCcoutEff + Gload > 1.0e-12) ? (GCcoutEff * Gload) / (GCcoutEff + Gload) : Gload;
            double hScale = (GCcoutEff + Gload > 1.0e-12) ? (Gload / (GCcoutEff + Gload)) : 0.0;

            double F[5];
            F[0] = Gg1 * (V[0] - Vin) + Ig1;
            F[1] = Gk1 * V[1] - Ip1 - Ig1 + (GCk1 * V[1] - hCk1);
            F[2] = Ga1 * (V[2] - Vb) + Ip1 + (GCc12 * (V[2] - V[3]) - hCc12);
            F[3] = Gg2 * (V[3] - Vbias2) + Ig2 - (GCc12 * (V[2] - V[3]) - hCc12);
            F[4] = Gk2 * V[4] - Ip2 - Ig2 + GoutSeries * V[4] - hScale * hCout;

            double J[5][5] = { {0} };
            J[0][0] = Gg1 + gg1;
            J[0][1] = -gg1;

            J[1][0] = -gm1 - gg1;
            J[1][1] = Gk1 + gm1 + gp1 + gg1 + GCk1;
            J[1][2] = -gp1;

            J[2][0] = gm1;
            J[2][1] = -gm1 - gp1;
            J[2][2] = Ga1 + gp1 + GCc12;
            J[2][3] = -GCc12;

            J[3][2] = -GCc12;
            J[3][3] = Gg2 + gg2 + GCc12;
            J[3][4] = -gg2;

            J[4][3] = -gm2 - gg2;
            J[4][4] = Gk2 + gm2 + gp2 + gg2 + GoutSeries;

            double dV[5];
            solveLinear5x5(J, F, dV);

            double maxStep = 0.0;
            for (int n = 0; n < 5; ++n) {
                double step = juce::jlimit(-20.0, 20.0, dV[n]);
                V[n] -= step;
                maxStep = std::max(maxStep, std::abs(step));
            }
            V[2] = juce::jlimit(1.0, Vb, V[2]);
            V[4] = juce::jlimit(1.0, Vb, V[4]);

            if (maxStep < 1.0e-6) break;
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

    double getAnodeCurrent() const { return lastTotalCurrent; }

private:
    double fs = 176400.0, T = 1.0 / 176400.0;
    double muTol1 = 1.0, muTol2 = 0.99, thermalPhase = 0.0;
    double Gg1 = 0, Gk1 = 0, Ga1 = 0, Gg2 = 0, Gk2 = 0, Gload = 0;
    double GCk1 = 0, GCc12 = 0, GCcout = 0;

    std::array<double, 5> V { 0.0, 2.38, 106.8, 96.0, 101.6 };
    double VoutNode = 0.0;
    double ICk1 = 0, ICc12 = 0, ICcout = 0;
    double millerState = 0.0, dcX1 = 0.0, dcY1 = 0.0;
    double lastTotalCurrent = 0.005;

    static inline void solveLinear5x5(double A[5][5], const double b[5], double x[5]) {
        double M[5][6];
        for (int i = 0; i < 5; ++i) {
            for (int j = 0; j < 5; ++j) M[i][j] = A[i][j];
            M[i][5] = b[i];
        }
        for (int i = 0; i < 5; ++i) {
            int maxRow = i;
            for (int k = i + 1; k < 5; ++k)
                if (std::abs(M[k][i]) > std::abs(M[maxRow][i])) maxRow = k;
            for (int k = i; k < 6; ++k) std::swap(M[i][k], M[maxRow][k]);

            double piv = (std::abs(M[i][i]) < 1.0e-12) ? 1.0e-12 : M[i][i];
            for (int k = i + 1; k < 5; ++k) {
                double f = M[k][i] / piv;
                for (int j = i; j < 6; ++j) M[k][j] -= f * M[i][j];
            }
        }
        for (int i = 4; i >= 0; --i) {
            double sum = M[i][5];
            for (int j = i + 1; j < 5; ++j) sum -= M[i][j] * x[j];
            double piv = (std::abs(M[i][i]) < 1.0e-12) ? 1.0e-12 : M[i][i];
            x[i] = sum / piv;
        }
    }
};

// Cellule VCA analogique dbx Blackmer (Loi d'Ebers-Moll + Detecteur RMS logarithmique)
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
        float rmsVal = std::sqrt(rmsSqState + 1.0e-12f);

        constexpr float threshRms = 0.56f;
        if (rmsVal > threshRms) {
            float overDb = 20.0f * std::log10(rmsVal / threshRms);
            float gainRedDb = overDb * 0.55f;
            x *= std::pow(10.0f, -gainRedDb / 20.0f);
        }

        constexpr float diodeKnee = 0.86f;
        float ax = std::abs(x);
        if (ax <= diodeKnee) return x;

        float sign = (x > 0.0f) ? 1.0f : -1.0f;
        float excess = ax - diodeKnee;
        float margin = 1.0f - diodeKnee;
        return sign * (diodeKnee + margin * std::tanh(excess / margin));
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
        float drive = driveSmoothed.getNextValue();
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
