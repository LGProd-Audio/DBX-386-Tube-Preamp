/*
 * DBX 386 Tube Preamp - Open Source Audio Plugin (v1.3.0)
 * Copyright (C) 2026
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://gnu.org>.
 */

#include "PluginProcessor.h"
#include "PluginEditor.h"

DBX386AudioProcessor::DBX386AudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout()) {

    const juce::StringArray suffixes = { "LINE", "DRIVE", "48V", "PAD", "PHASE", "LOWCUT", "ANALOG_OUT", "METER", "DIGITAL_OUT" };
    for (const auto& s : suffixes) {
        apvts.addParameterListener("CH1_" + s, this);
        apvts.addParameterListener("CH2_" + s, this);
    }
    apvts.addParameterListener("STEREO_LINK", this);
}

DBX386AudioProcessor::~DBX386AudioProcessor() {
    const juce::StringArray suffixes = { "LINE", "DRIVE", "48V", "PAD", "PHASE", "LOWCUT", "ANALOG_OUT", "METER", "DIGITAL_OUT" };
    for (const auto& s : suffixes) {
        apvts.removeParameterListener("CH1_" + s, this);
        apvts.removeParameterListener("CH2_" + s, this);
    }
    apvts.removeParameterListener("STEREO_LINK", this);
}

void DBX386AudioProcessor::parameterChanged(const juce::String& parameterID, float newValue) {
    if (isSyncing.exchange(true)) return;

    const juce::StringArray suffixes = { "LINE", "DRIVE", "48V", "PAD", "PHASE", "LOWCUT", "ANALOG_OUT", "METER", "DIGITAL_OUT" };

    if (parameterID == "STEREO_LINK" && newValue > 0.5f) {
        for (const auto& s : suffixes) {
            if (auto* p1 = apvts.getParameter("CH1_" + s)) {
                if (auto* p2 = apvts.getParameter("CH2_" + s)) {
                    p2->setValueNotifyingHost(p1->getValue());
                }
            }
        }
    } else if (*apvts.getRawParameterValue("STEREO_LINK") > 0.5f) {
        if (parameterID.startsWith("CH1_")) {
            juce::String targetID = "CH2_" + parameterID.substring(4);
            if (auto* pSrc = apvts.getParameter(parameterID))
                if (auto* pDst = apvts.getParameter(targetID))
                    pDst->setValueNotifyingHost(pSrc->getValue());
        } else if (parameterID.startsWith("CH2_")) {
            juce::String targetID = "CH1_" + parameterID.substring(4);
            if (auto* pSrc = apvts.getParameter(parameterID))
                if (auto* pDst = apvts.getParameter(targetID))
                    pDst->setValueNotifyingHost(pSrc->getValue());
        }
    }

    isSyncing.store(false);
}

juce::AudioProcessorValueTreeState::ParameterLayout DBX386AudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto metaBool  = juce::AudioParameterBoolAttributes().withMeta(true);
    auto metaFloat = juce::AudioParameterFloatAttributes().withMeta(true);

    params.push_back(std::make_unique<juce::AudioParameterBool>("STEREO_LINK", "Stereo Link", false, metaBool));

    for (int ch = 1; ch <= 2; ++ch) {
        juce::String p = "CH" + juce::String(ch) + "_";
        params.push_back(std::make_unique<juce::AudioParameterBool>(p + "LINE", "Line", false, metaBool));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(p + "DRIVE", "Drive", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.30f, metaFloat));
        params.push_back(std::make_unique<juce::AudioParameterBool>(p + "48V", "+48V", true, metaBool));
        params.push_back(std::make_unique<juce::AudioParameterBool>(p + "PAD", "20dB Pad", false, metaBool));
        params.push_back(std::make_unique<juce::AudioParameterBool>(p + "PHASE", "Phase", false, metaBool));
        params.push_back(std::make_unique<juce::AudioParameterBool>(p + "LOWCUT", "Low Cut", false, metaBool));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(p + "ANALOG_OUT", "Analog Out", juce::NormalisableRange<float>(-15.0f, 15.0f, 0.1f), 0.0f, metaFloat));
        params.push_back(std::make_unique<juce::AudioParameterBool>(p + "METER", "Meter Mode", true, metaBool));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(p + "DIGITAL_OUT", "Digital Out", juce::NormalisableRange<float>(-15.0f, 15.0f, 0.1f), 0.0f, metaFloat));
    }

    params.push_back(std::make_unique<juce::AudioParameterChoice>("DITHER", "Dither", juce::StringArray{"None", "TPDF", "SNR 2"}, 2));
    params.push_back(std::make_unique<juce::AudioParameterChoice>("SHAPE", "Shape", juce::StringArray{"None", "Shape 1", "Shape 2"}, 1));
    params.push_back(std::make_unique<juce::AudioParameterChoice>("SAMPLERATE", "Sample Rate", juce::StringArray{"44.1 kHz", "48 kHz", "88.2 kHz", "96 kHz"}, 1));
    params.push_back(std::make_unique<juce::AudioParameterChoice>("WORDLENGTH", "Word Length", juce::StringArray{"16", "20", "24"}, 2));
    params.push_back(std::make_unique<juce::AudioParameterChoice>("OUTFORMAT", "Output Format", juce::StringArray{"AES/EBU", "S/PDIF"}, 1));

    return { params.begin(), params.end() };
}
void DBX386AudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32>(juce::jmax(1, samplesPerBlock));
    spec.numChannels = 1;

    sharedPSU.prepare(sampleRate * 4.0);
    engineCh1.prepare(spec, 0, &sharedPSU);
    engineCh2.prepare(spec, 1, &sharedPSU);
}

void DBX386AudioProcessor::releaseResources() {
    engineCh1.reset();
    engineCh2.reset();
}

bool DBX386AudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    if (mainIn != juce::AudioChannelSet::mono() && mainIn != juce::AudioChannelSet::stereo())
        return false;

    return true;
}

void DBX386AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;

    const int numChannels = buffer.getNumChannels();
    const int numSamples  = buffer.getNumSamples();
    if (numChannels <= 0 || numSamples <= 0) return;

    const int totalInChannels  = getTotalNumInputChannels();
    const int totalOutChannels = getTotalNumOutputChannels();

    for (int ch = totalInChannels; ch < totalOutChannels; ++ch) {
        if (ch < numChannels)
            buffer.clear(ch, 0, numSamples);
    }

    int shapeMode   = (int)*apvts.getRawParameterValue("SHAPE");
    int ditherMode  = (int)*apvts.getRawParameterValue("DITHER");
    int wordLen     = (int)*apvts.getRawParameterValue("WORDLENGTH");
    int sampleRMode = (int)*apvts.getRawParameterValue("SAMPLERATE");
    int outFmtMode  = (int)*apvts.getRawParameterValue("OUTFORMAT");
    bool stereoLink = *apvts.getRawParameterValue("STEREO_LINK") > 0.5f;

    if (numChannels >= 2 && stereoLink) {
        const float* ptr0 = buffer.getReadPointer(0);
        const float* ptr1 = buffer.getReadPointer(1);
        if (ptr0 != nullptr && ptr1 != nullptr) {
            float magL = buffer.getMagnitude(0, 0, numSamples);
            float magR = buffer.getMagnitude(1, 0, numSamples);
            if (magL > 1.0e-5f && magR <= 1.0e-5f) {
                buffer.copyFrom(1, 0, buffer, 0, 0, numSamples);
            } else if (magR > 1.0e-5f && magL <= 1.0e-5f) {
                buffer.copyFrom(0, 0, buffer, 1, 0, numSamples);
            }
        }
    }

    auto processChannel = [&](int chIdx, DBX386Engine& engine,
                              std::atomic<float>& analogMeter, std::atomic<float>& digitalMeter) {
        if (chIdx >= numChannels) {
            analogMeter.store(0.0f);
            digitalMeter.store(0.0f);
            return;
        }

        float* channelPtr = buffer.getWritePointer(chIdx);
        if (channelPtr == nullptr) return;

        juce::String p = "CH" + juce::String(chIdx + 1) + "_";

        bool line       = *apvts.getRawParameterValue(p + "LINE") > 0.5f;
        bool p48        = *apvts.getRawParameterValue(p + "48V") > 0.5f;
        float drive     = *apvts.getRawParameterValue(p + "DRIVE");
        bool pad        = *apvts.getRawParameterValue(p + "PAD") > 0.5f;
        bool phase      = *apvts.getRawParameterValue(p + "PHASE") > 0.5f;
        bool lowCut     = *apvts.getRawParameterValue(p + "LOWCUT") > 0.5f;
        float analogOut = *apvts.getRawParameterValue(p + "ANALOG_OUT");
        float digOut    = *apvts.getRawParameterValue(p + "DIGITAL_OUT");

        float baseGain = line ? -20.0f : 0.0f;
        engine.setParameters(pad, baseGain, lowCut, drive, shapeMode, ditherMode, wordLen, sampleRMode, outFmtMode, analogOut, digOut, line, p48);

        juce::AudioBuffer<float> singleChannel(&channelPtr, 1, numSamples);
        engine.process(singleChannel);

        if (phase) singleChannel.applyGain(-1.0f);

        analogMeter.store(engine.getAnalogPeakLevel());
        digitalMeter.store(engine.getDigitalPeakLevel());
    };

    processChannel(0, engineCh1, analogLevelCh1, digitalLevelCh1);
    if (numChannels >= 2) {
        processChannel(1, engineCh2, analogLevelCh2, digitalLevelCh2);
    } else {
        analogLevelCh2.store(stereoLink ? analogLevelCh1.load() : 0.0f);
        digitalLevelCh2.store(stereoLink ? digitalLevelCh1.load() : 0.0f);
    }

    if (numChannels >= 2) {
        float* ptrL = buffer.getWritePointer(0);
        float* ptrR = buffer.getWritePointer(1);
        const float xtalkGain = 0.000125f;
        const float hpCoeff = 0.72f;
        for (int i = 0; i < numSamples; ++i) {
            float inL = ptrL[i];
            float inR = ptrR[i];
            xtalkStateL = hpCoeff * (xtalkStateL + inL) * 0.5f;
            xtalkStateR = hpCoeff * (xtalkStateR + inR) * 0.5f;
            float hpL = inL - xtalkStateL;
            float hpR = inR - xtalkStateR;
            ptrL[i] = inL + xtalkGain * hpR;
            ptrR[i] = inR + xtalkGain * hpL;
        }
    }

    double totalCurrent = engineCh1.getLastAnodeCurrent() + ((numChannels >= 2) ? engineCh2.getLastAnodeCurrent() : 0.0);
    for (int i = 0; i < numSamples * 4; ++i) {
        sharedPSU.update(totalCurrent);
    }
}

juce::AudioProcessorEditor* DBX386AudioProcessor::createEditor() {
    return new DBX386AudioProcessorEditor(*this);
}

void DBX386AudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty("UI_SCALE", savedUiScale.load(), nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void DBX386AudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState && xmlState->hasTagName(apvts.state.getType())) {
        auto tree = juce::ValueTree::fromXml(*xmlState);
        if (tree.hasProperty("UI_SCALE")) {
            float sc = (float)tree.getProperty("UI_SCALE");
            if (sc >= 1.0f && sc <= 1.5f)
                savedUiScale.store(sc);
        }
        apvts.replaceState(tree);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new DBX386AudioProcessor();
}
