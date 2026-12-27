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

#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/DBX386Engine.h"
#include <atomic>

class DBX386AudioProcessor : public juce::AudioProcessor,
                             private juce::AudioProcessorValueTreeState::Listener {
public:
    DBX386AudioProcessor();
    ~DBX386AudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    void parameterChanged(const juce::String& parameterID, float newValue) override;

    juce::AudioProcessorValueTreeState apvts;

    std::atomic<float> analogLevelCh1 { 0.0f }, digitalLevelCh1 { 0.0f };
    std::atomic<float> analogLevelCh2 { 0.0f }, digitalLevelCh2 { 0.0f };
    std::atomic<float> savedUiScale { 1.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    SharedPowerSupply sharedPSU;
    DBX386Engine engineCh1;
    DBX386Engine engineCh2;
    std::atomic<bool> isSyncing { false };
    float xtalkStateL = 0.0f, xtalkStateR = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DBX386AudioProcessor)
};
