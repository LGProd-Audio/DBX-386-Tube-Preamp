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
#include "PluginProcessor.h"

class DBXLookAndFeel : public juce::LookAndFeel_V4 {
public:
    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider& slider) override;

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                          bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
};

class MultiStateButton : public juce::Button {
public:
    MultiStateButton(juce::RangedAudioParameter& param, std::vector<juce::Colour> stateColors)
        : juce::Button(param.getName(32)), colors(std::move(stateColors)),
          attachment(param, [this](float val) { currentIndex = (int)std::round(val); repaint(); }) {
        attachment.sendInitialUpdate();
        onClick = [this, &param]() {
            int numStates = (int)colors.size();
            int nextIndex = (currentIndex + 1) % numStates;
            float normVal = (numStates > 1) ? (float)nextIndex / (float)(numStates - 1) : 0.0f;
            param.beginChangeGesture();
            param.setValueNotifyingHost(normVal);
            param.endChangeGesture();
        };
    }

    void paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown) override {
        auto bounds = getLocalBounds().toFloat().reduced(0.5f);
        g.setColour(juce::Colour(0xff181b20));
        g.fillRoundedRectangle(bounds, 2.5f);
        g.setColour(juce::Colours::white.withAlpha(0.45f));
        g.drawLine(bounds.getX() + 1, bounds.getBottom(), bounds.getRight() - 1, bounds.getBottom(), 1.0f);

        auto inner = bounds.reduced(2.0f);
        if (isButtonDown) inner = inner.translated(0.0f, 0.8f);

        juce::Colour fill = colors[(size_t)juce::jlimit(0, (int)colors.size() - 1, currentIndex)];
        if (isMouseOver) fill = fill.brighter(0.15f);

        if (fill != juce::Colour(0xff3d424a)) {
            juce::ColourGradient glow(fill.brighter(0.45f), inner.getCentreX(), inner.getCentreY(),
                                      fill.darker(0.25f), inner.getX(), inner.getY(), true);
            g.setGradientFill(glow);
        } else {
            g.setColour(fill);
        }
        g.fillRoundedRectangle(inner, 1.5f);

        g.setColour(juce::Colours::white.withAlpha(0.45f));
        g.drawLine(inner.getX() + 1, inner.getY() + 0.5f, inner.getRight() - 1, inner.getY() + 0.5f, 1.0f);
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.drawLine(inner.getX() + 1, inner.getBottom() - 0.5f, inner.getRight() - 1, inner.getBottom() - 0.5f, 1.0f);
    }

private:
    std::vector<juce::Colour> colors;
    int currentIndex = 0;
    juce::ParameterAttachment attachment;
};

// Panneau interne contenant toute la facade (mis a l'echelle proprement sans decaler la fenetre)
class DBXMainPanel : public juce::Component, private juce::Timer {
public:
    DBXMainPanel(DBX386AudioProcessor& p, std::function<void(float)> onScaleRequest);
    ~DBXMainPanel() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

    static constexpr int baseWidth = 1180;
    static constexpr int topBarHeight = 24;
    static constexpr int rackHeight = 165;
    static constexpr int baseHeight = topBarHeight + rackHeight;

private:
    DBX386AudioProcessor& audioProcessor;
    DBXLookAndFeel dbxLookAndFeel;
    std::function<void(float)> scaleCallback;

    juce::TextButton stereoLinkBtn { "STEREO LINK" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> linkAtt;

    juce::TextButton zoom100Btn { "100%" }, zoom125Btn { "125%" }, zoom150Btn { "150%" };

    struct ChannelControls {
        juce::ToggleButton lineBtn, v48Btn, padBtn, phaseBtn, lowCutBtn, meterBtn;
        juce::Slider driveKnob, analogOutKnob, digitalOutKnob;

        using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
        using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
        std::unique_ptr<SliderAtt> driveAtt, analogAtt, digitalAtt;
        std::unique_ptr<ButtonAtt> lineAtt, v48Att, padAtt, phaseAtt, lowCutAtt, meterAtt;
    };

    ChannelControls ch1, ch2;
    std::unique_ptr<MultiStateButton> ditherBtn, shapeBtn, sampleRateBtn, wordLengthBtn, outFormatBtn;

    float smoothLevel1 = 0.0f;
    float smoothLevel2 = 0.0f;

    juce::String readoutText;
    juce::Point<int> readoutPos;
    int readoutTimeout = 0;

    void showKnobReadout(const juce::String& label, float dbVal, juce::Slider& knob);
    void setupChannel(ChannelControls& ch, const juce::String& prefix, const juce::String& chName);
    void paintChannelOverlay(juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& title,
                             float driveVal, float levelVal);
    void layoutChannel(ChannelControls& ch, juce::Rectangle<int> bounds);
};

class DBX386AudioProcessorEditor : public juce::AudioProcessorEditor {
public:
    explicit DBX386AudioProcessorEditor(DBX386AudioProcessor&);
    ~DBX386AudioProcessorEditor() override = default;

    void resized() override;

private:
    DBX386AudioProcessor& audioProcessor;
    DBXMainPanel mainPanel;
    float currentScale = 1.0f;

    void setScaleFactor(float newScale);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DBX386AudioProcessorEditor)
};
