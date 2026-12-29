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

#include "PluginEditor.h"

void DBXLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                      float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                      juce::Slider&) {
    auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(4.0f);
    auto radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) / 2.0f;
    auto centre = bounds.getCentre();
    auto angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.fillEllipse(bounds.translated(2.0f, 3.0f));
    g.setColour(juce::Colour(0xff585e68));
    g.fillEllipse(bounds.expanded(1.2f));

    juce::ColourGradient knobGrad(juce::Colour(0xffffffff), centre.x - radius * 0.7f, centre.y - radius * 0.7f,
                                  juce::Colour(0xffb4bac4), centre.x + radius * 0.9f, centre.y + radius * 0.9f, false);
    knobGrad.addColour(0.55, juce::Colour(0xffe6e9ef));
    g.setGradientFill(knobGrad);
    g.fillEllipse(bounds);

    g.setColour(juce::Colours::white.withAlpha(0.8f));
    g.drawEllipse(bounds.reduced(0.8f), 1.0f);

    auto capBounds = bounds.reduced(3.8f);
    juce::ColourGradient capGrad(juce::Colour(0xffdce0e6), centre.x - radius, centre.y - radius,
                                 juce::Colour(0xfff4f5f8), centre.x + radius, centre.y + radius, false);
    g.setGradientFill(capGrad);
    g.fillEllipse(capBounds);
    g.setColour(juce::Colour(0xff9aa0aa));
    g.drawEllipse(capBounds, 0.8f);

    juce::Path pointer;
    pointer.addRoundedRectangle(-1.4f, -radius + 1.5f, 2.8f, radius * 0.68f, 1.0f);
    pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
    g.setColour(juce::Colour(0xff14171c));
    g.fillPath(pointer);
}

void DBXLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& button,
                                      bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) {
    auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(juce::Colour(0xff181b20));
    g.fillRoundedRectangle(bounds, 2.5f);
    g.setColour(juce::Colours::white.withAlpha(0.45f));
    g.drawLine(bounds.getX() + 1, bounds.getBottom(), bounds.getRight() - 1, bounds.getBottom(), 1.0f);

    auto inner = bounds.reduced(2.0f);
    if (shouldDrawButtonAsDown) inner = inner.translated(0.0f, 0.8f);

    juce::Colour activeColor = button.findColour(juce::ToggleButton::tickColourId);
    juce::Colour offColor = button.findColour(juce::ToggleButton::tickDisabledColourId);
    juce::Colour fill = button.getToggleState() ? activeColor : offColor;
    if (shouldDrawButtonAsHighlighted) fill = fill.brighter(0.15f);

    juce::ColourGradient glow(fill.brighter(0.45f), inner.getCentreX(), inner.getCentreY(),
                              fill.darker(0.25f), inner.getX(), inner.getY(), true);
    g.setGradientFill(glow);
    g.fillRoundedRectangle(inner, 1.5f);

    g.setColour(juce::Colours::white.withAlpha(0.45f));
    g.drawLine(inner.getX() + 1, inner.getY() + 0.5f, inner.getRight() - 1, inner.getY() + 0.5f, 1.0f);
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.drawLine(inner.getX() + 1, inner.getBottom() - 0.5f, inner.getRight() - 1, inner.getBottom() - 0.5f, 1.0f);
}

// --- Editeur Conteneur (gere la taille exacte de la fenetre macOS) ---
DBX386AudioProcessorEditor::DBX386AudioProcessorEditor(DBX386AudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p),
      mainPanel(p, [this](float newScale) { setScaleFactor(newScale); }) {
    addAndMakeVisible(mainPanel);
    setResizable(false, false);
    setScaleFactor(p.savedUiScale.load());
}

void DBX386AudioProcessorEditor::setScaleFactor(float newScale) {
    currentScale = newScale;
    audioProcessor.savedUiScale.store(newScale);
    int targetW = juce::roundToInt(DBXMainPanel::baseWidth * currentScale);
    int targetH = juce::roundToInt(DBXMainPanel::baseHeight * currentScale);
    setSize(targetW, targetH);
    resized();
}

void DBX386AudioProcessorEditor::resized() {
    mainPanel.setBounds(0, 0, DBXMainPanel::baseWidth, DBXMainPanel::baseHeight);
    mainPanel.setTransform(juce::AffineTransform::scale(currentScale));
}

// --- Panneau Principal ---
DBXMainPanel::DBXMainPanel(DBX386AudioProcessor& p, std::function<void(float)> onScaleRequest)
    : audioProcessor(p), scaleCallback(std::move(onScaleRequest)) {
    setLookAndFeel(&dbxLookAndFeel);

    stereoLinkBtn.setClickingTogglesState(true);
    stereoLinkBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2f37));
    stereoLinkBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffd97724));
    stereoLinkBtn.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
    stereoLinkBtn.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    addAndMakeVisible(stereoLinkBtn);
    linkAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(audioProcessor.apvts, "STEREO_LINK", stereoLinkBtn);

    auto setupZoomBtn = [this](juce::TextButton& btn, float scale) {
        btn.setRadioGroupId(1001);
        btn.setClickingTogglesState(true);
        btn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2f37));
        btn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff3b82f6));
        btn.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
        btn.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
        btn.onClick = [this, scale]() { if (scaleCallback) scaleCallback(scale); };
        addAndMakeVisible(btn);
    };

    setupZoomBtn(zoom100Btn, 1.0f);
    setupZoomBtn(zoom125Btn, 1.25f);
    setupZoomBtn(zoom150Btn, 1.50f);
    float initScale = p.savedUiScale.load();
    zoom100Btn.setToggleState(std::abs(initScale - 1.0f) < 0.05f, juce::dontSendNotification);
    zoom125Btn.setToggleState(std::abs(initScale - 1.25f) < 0.05f, juce::dontSendNotification);
    zoom150Btn.setToggleState(std::abs(initScale - 1.50f) < 0.05f, juce::dontSendNotification);

    setupChannel(ch1, "CH1_", "CH1");
    setupChannel(ch2, "CH2_", "CH2");

    const juce::Colour colOff(0xff3d424a), colGreen(0xff52c43b), colRed(0xffe6392e), colYellow(0xfff5c724);

    ditherBtn     = std::make_unique<MultiStateButton>(*p.apvts.getParameter("DITHER"),     std::vector<juce::Colour>{ colOff, colGreen, colRed });
    shapeBtn      = std::make_unique<MultiStateButton>(*p.apvts.getParameter("SHAPE"),      std::vector<juce::Colour>{ colOff, colGreen, colRed });
    sampleRateBtn = std::make_unique<MultiStateButton>(*p.apvts.getParameter("SAMPLERATE"), std::vector<juce::Colour>{ colOff, colGreen, colRed, colYellow });
    wordLengthBtn = std::make_unique<MultiStateButton>(*p.apvts.getParameter("WORDLENGTH"), std::vector<juce::Colour>{ colOff, colGreen, colRed });
    outFormatBtn  = std::make_unique<MultiStateButton>(*p.apvts.getParameter("OUTFORMAT"),  std::vector<juce::Colour>{ colGreen, colRed });

    addAndMakeVisible(*ditherBtn);
    addAndMakeVisible(*shapeBtn);
    addAndMakeVisible(*sampleRateBtn);
    addAndMakeVisible(*wordLengthBtn);
    addAndMakeVisible(*outFormatBtn);

    startTimerHz(30);
}

DBXMainPanel::~DBXMainPanel() {
    setLookAndFeel(nullptr);
}
void DBXMainPanel::showKnobReadout(const juce::String& label, float dbVal, juce::Slider& knob) {
    juce::String sign = (dbVal > 0.05f) ? "+" : "";
    readoutText = label + ": " + sign + juce::String(dbVal, 1) + " dB";
    readoutPos = { knob.getBounds().getCentreX(), knob.getY() - 18 };
    readoutTimeout = 45;
}

void DBXMainPanel::setupChannel(ChannelControls& ch, const juce::String& prefix, const juce::String& chName) {
    auto initKnob = [this](juce::Slider& s) {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible(s);
    };

    initKnob(ch.driveKnob);
    initKnob(ch.analogOutKnob);
    initKnob(ch.digitalOutKnob);

    ch.driveKnob.onValueChange = [this, &ch, chName]() {
        float db = 30.0f + (float)ch.driveKnob.getValue() * 30.0f;
        showKnobReadout(chName + " DRIVE", db, ch.driveKnob);
    };
    ch.analogOutKnob.onValueChange = [this, &ch, chName]() {
        showKnobReadout(chName + " ANALOG", (float)ch.analogOutKnob.getValue(), ch.analogOutKnob);
    };
    ch.digitalOutKnob.onValueChange = [this, &ch, chName]() {
        showKnobReadout(chName + " DIGITAL", (float)ch.digitalOutKnob.getValue(), ch.digitalOutKnob);
    };

    auto initBtn = [this](juce::ToggleButton& b, juce::Colour onCol, juce::Colour offCol) {
        b.setColour(juce::ToggleButton::tickColourId, onCol);
        b.setColour(juce::ToggleButton::tickDisabledColourId, offCol);
        addAndMakeVisible(b);
    };

    initBtn(ch.lineBtn, juce::Colour(0xff52c43b), juce::Colour(0xff2c4529));
    initBtn(ch.v48Btn, juce::Colour(0xffe6392e), juce::Colour(0xff542422));
    initBtn(ch.padBtn, juce::Colour(0xff72d636), juce::Colour(0xff2e4724));
    initBtn(ch.phaseBtn, juce::Colour(0xfff09624), juce::Colour(0xff543a1d));
    initBtn(ch.lowCutBtn, juce::Colour(0xff72d636), juce::Colour(0xff2e4724));
    initBtn(ch.meterBtn, juce::Colour(0xffe6392e), juce::Colour(0xff52c43b));

    using SA = ChannelControls::SliderAtt;
    using BA = ChannelControls::ButtonAtt;
    ch.driveAtt = std::make_unique<SA>(audioProcessor.apvts, prefix + "DRIVE", ch.driveKnob);
    ch.analogAtt = std::make_unique<SA>(audioProcessor.apvts, prefix + "ANALOG_OUT", ch.analogOutKnob);
    ch.digitalAtt = std::make_unique<SA>(audioProcessor.apvts, prefix + "DIGITAL_OUT", ch.digitalOutKnob);

    ch.lineAtt = std::make_unique<BA>(audioProcessor.apvts, prefix + "LINE", ch.lineBtn);
    ch.v48Att = std::make_unique<BA>(audioProcessor.apvts, prefix + "48V", ch.v48Btn);
    ch.padAtt = std::make_unique<BA>(audioProcessor.apvts, prefix + "PAD", ch.padBtn);
    ch.phaseAtt = std::make_unique<BA>(audioProcessor.apvts, prefix + "PHASE", ch.phaseBtn);
    ch.lowCutAtt = std::make_unique<BA>(audioProcessor.apvts, prefix + "LOWCUT", ch.lowCutBtn);
    ch.meterAtt = std::make_unique<BA>(audioProcessor.apvts, prefix + "METER", ch.meterBtn);
}

void DBXMainPanel::timerCallback() {
    float target1 = ch1.meterBtn.getToggleState() ? audioProcessor.analogLevelCh1.load()
                                                  : audioProcessor.digitalLevelCh1.load();
    float target2 = ch2.meterBtn.getToggleState() ? audioProcessor.analogLevelCh2.load()
                                                  : audioProcessor.digitalLevelCh2.load();

    smoothLevel1 = (target1 > smoothLevel1) ? target1 : smoothLevel1 * 0.915f;
    smoothLevel2 = (target2 > smoothLevel2) ? target2 : smoothLevel2 * 0.915f;

    if (readoutTimeout > 0) --readoutTimeout;
    repaint();
}

void DBXMainPanel::paint(juce::Graphics& g) {
    g.setColour(juce::Colour(0xff181c22));
    g.fillRect(0, 0, baseWidth, topBarHeight);
    g.setColour(juce::Colour(0xff343a44));
    g.drawHorizontalLine(topBarHeight - 1, 0.0f, (float)baseWidth);

    g.setColour(juce::Colours::grey);
    g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    g.drawText("dbx 386  |  v2.0.1 LAB", 12, 0, 140, topBarHeight, juce::Justification::centredLeft);
    g.drawText("UI SCALE:", baseWidth - 215, 0, 65, topBarHeight, juce::Justification::centredRight);

    const int yOff = topBarHeight;

    juce::ColourGradient metal(juce::Colour(0xffcfd4dc), 0, (float)yOff,
                               juce::Colour(0xffadb4be), 0, (float)(yOff + rackHeight), false);
    metal.addColour(0.25, juce::Colour(0xffe4e8ee));
    metal.addColour(0.75, juce::Colour(0xffc2c8d1));
    g.setGradientFill(metal);
    g.fillRect(0, yOff, baseWidth, rackHeight);

    for (int y = yOff + 1; y < yOff + rackHeight; y += 2) {
        g.setColour((y % 4 == 0) ? juce::Colours::white.withAlpha(0.14f) : juce::Colours::black.withAlpha(0.03f));
        g.drawHorizontalLine(y, 0.0f, (float)baseWidth);
    }

    g.setColour(juce::Colours::white.withAlpha(0.75f));
    g.drawHorizontalLine(yOff + 1, 0.0f, (float)baseWidth);
    g.setColour(juce::Colour(0xff424750));
    g.drawRect(0, yOff, baseWidth, rackHeight, 2);

    auto drawRackEar = [&](int x) {
        g.setColour(juce::Colour(0xff8e959e).withAlpha(0.35f));
        g.fillRect(x, yOff + 2, 28, rackHeight - 4);
        g.setColour(juce::Colour(0xff23272d));
        g.fillRoundedRectangle((float)x + 6, (float)yOff + 18.0f, 16.0f, 10.0f, 4.5f);
        g.fillRoundedRectangle((float)x + 6, (float)(yOff + rackHeight) - 28.0f, 16.0f, 10.0f, 4.5f);
        g.setColour(juce::Colours::white.withAlpha(0.5f));
        g.drawRoundedRectangle((float)x + 6, (float)yOff + 18.0f, 16.0f, 10.0f, 4.5f, 0.8f);
        g.drawRoundedRectangle((float)x + 6, (float)(yOff + rackHeight) - 28.0f, 16.0f, 10.0f, 4.5f, 0.8f);
        g.setColour(juce::Colour(0xff5a606a));
        g.fillEllipse((float)x + 9.5f, (float)yOff + 76.0f, 9.0f, 9.0f);
        g.setColour(juce::Colour(0xffd0d5dd));
        g.drawEllipse((float)x + 9.5f, (float)yOff + 76.0f, 9.0f, 9.0f, 0.8f);
    };
    drawRackEar(0);
    drawRackEar(baseWidth - 28);

    g.setFont(juce::FontOptions(30.0f, juce::Font::bold));
    g.setColour(juce::Colours::white.withAlpha(0.6f));
    g.drawText("dbx", 31, yOff + 52, 62, 32, juce::Justification::centred);
    g.setColour(juce::Colour(0xffc92a24));
    g.drawText("dbx", 30, yOff + 51, 62, 32, juce::Justification::centred);

    g.setColour(juce::Colour(0xff1e2228));
    g.setFont(juce::FontOptions(4.3f, juce::Font::bold));
    g.drawText("PROFESSIONAL PRODUCTS", 29, yOff + 83, 64, 10, juce::Justification::centred);

    g.setColour(juce::Colour(0xff1a1e24));
    g.setFont(juce::FontOptions(24.0f, juce::Font::bold));
    g.drawText("386", baseWidth - 96, yOff + 36, 62, 26, juce::Justification::centredRight);
    g.setFont(juce::FontOptions(8.8f, juce::Font::bold));
    g.drawFittedText("Dual Vacuum\nTube Preamp\nw/ Digital Out", baseWidth - 98, yOff + 65, 65, 45, juce::Justification::centredRight, 3);

    juce::Rectangle<int> ch1Rect(98, yOff + 12, 405, 140);
    juce::Rectangle<int> centerRect(507, yOff + 12, 166, 140);
    juce::Rectangle<int> ch2Rect(677, yOff + 12, 405, 140);

    paintChannelOverlay(g, ch1Rect, "CHANNEL ONE", (float)ch1.driveKnob.getValue(), smoothLevel1);
    paintChannelOverlay(g, ch2Rect, "CHANNEL TWO", (float)ch2.driveKnob.getValue(), smoothLevel2);

    g.setColour(juce::Colours::white.withAlpha(0.55f));
    g.drawRoundedRectangle(centerRect.toFloat().translated(0.8f, 0.8f), 6.0f, 1.2f);
    g.setColour(juce::Colour(0xff4a5058));
    g.drawRoundedRectangle(centerRect.toFloat(), 6.0f, 1.2f);

    g.setColour(juce::Colour(0xffc92a24));
    g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
    g.drawText("dbx TYPE IV", centerRect.getX(), centerRect.getY() + 8, centerRect.getWidth(), 12, juce::Justification::centred);
    g.setColour(juce::Colour(0xff1e2228));
    g.setFont(juce::FontOptions(6.8f, juce::Font::bold));
    g.drawText("CONVERSION SYSTEM", centerRect.getX(), centerRect.getY() + 19, centerRect.getWidth(), 10, juce::Justification::centred);

    const char* colCodes[] = {
        "R: SNR 2\nG: TPDF\nOff: None",
        "R: Shape 2\nG: Shape 1\nOff: None",
        "Y: 96 kHz\nR: 88.2 kHz\nG: 48 kHz\nOff: 44.1 kHz",
        "R: 24\nG: 20\nOff: 16",
        "R: S/PDIF\nG: AES/EBU"
    };
    const char* centerLabels[] = { "DITHER", "SHAPE", "SAMPLE\nRATE", "WORD\nLENGTH", "OUTPUT\nFORMAT" };

    int colW = 32;
    int startX = centerRect.getX() + 3;
    for (int i = 0; i < 5; ++i) {
        int cx = startX + i * colW;
        g.setColour(juce::Colour(0xff1e2228));
        g.setFont(juce::FontOptions(4.6f, juce::Font::bold));
        g.drawFittedText(colCodes[i], cx, centerRect.getY() + 33, colW, 38, juce::Justification::centredBottom, 4);

        g.setFont(juce::FontOptions(5.3f, juce::Font::bold));
        g.drawFittedText(centerLabels[i], cx, centerRect.getY() + 74, colW, 18, juce::Justification::centred, 2);
    }

    if (readoutTimeout > 0) {
        juce::Rectangle<float> box((float)readoutPos.x - 46.0f, (float)readoutPos.y, 92.0f, 16.0f);
        box.setX(juce::jlimit(10.0f, (float)baseWidth - 102.0f, box.getX()));
        box.setY(juce::jlimit((float)yOff + 4.0f, (float)(yOff + rackHeight) - 20.0f, box.getY()));

        g.setColour(juce::Colour(0xff181c22).withAlpha(0.92f));
        g.fillRoundedRectangle(box, 3.5f);
        g.setColour(juce::Colour(0xffff9a2e));
        g.drawRoundedRectangle(box, 3.5f, 0.8f);

        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
        g.drawText(readoutText, box.toNearestInt(), juce::Justification::centred);
    }
}
void DBXMainPanel::paintChannelOverlay(juce::Graphics& g, juce::Rectangle<int> b,
                                         const juce::String& title, float driveVal,
                                         float levelVal) {
    g.setColour(juce::Colours::white.withAlpha(0.55f));
    g.drawRoundedRectangle(b.toFloat().translated(0.8f, 0.8f), 8.0f, 1.4f);
    g.setColour(juce::Colour(0xff464c54));
    g.drawRoundedRectangle(b.toFloat(), 8.0f, 1.4f);

    g.setColour(juce::Colour(0xff1a1e24));
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText(title, b.getX() + 14, b.getY() + 6, 120, 14, juce::Justification::centredLeft);

    auto drawKnobScale = [&](float cx, float cy, float radius, const juce::String& minTxt, const juce::String& midTxt, const juce::String& maxTxt) {
        const float startAngle = juce::MathConstants<float>::pi * 1.25f;
        const float endAngle   = juce::MathConstants<float>::pi * 2.75f;
        const int numTicks = 11;

        for (int i = 0; i < numTicks; ++i) {
            float norm = (float)i / (float)(numTicks - 1);
            float a = startAngle + norm * (endAngle - startAngle);
            bool isMajor = (i == 0 || i == 5 || i == 10);
            float rInner = radius + 1.5f;
            float rOuter = radius + (isMajor ? 5.0f : 3.2f);

            float x1 = cx + std::sin(a) * rInner;
            float y1 = cy - std::cos(a) * rInner;
            float x2 = cx + std::sin(a) * rOuter;
            float y2 = cy - std::cos(a) * rOuter;

            g.setColour(juce::Colour(0xff1e2228));
            g.drawLine(x1, y1, x2, y2, isMajor ? 1.3f : 0.9f);
        }

        g.setColour(juce::Colour(0xff1e2228));
        g.setFont(juce::FontOptions(6.0f, juce::Font::bold));
        g.drawText(minTxt, (int)(cx - 28), (int)(cy + 14), 18, 9, juce::Justification::centredRight);
        g.drawText(midTxt, (int)(cx - 12), (int)(cy - radius - 14), 24, 9, juce::Justification::centred);
        g.drawText(maxTxt, (int)(cx + 10), (int)(cy + 14), 18, 9, juce::Justification::centredLeft);
    };

    int jackX = b.getX() + 24;
    int jackY = b.getY() + 94;
    g.setColour(juce::Colours::white.withAlpha(0.6f));
    g.fillEllipse((float)jackX - 13.5f, (float)jackY - 13.5f, 27.0f, 27.0f);
    g.setColour(juce::Colour(0xff424750));
    g.fillEllipse((float)jackX - 13, (float)jackY - 13, 26.0f, 26.0f);
    g.setColour(juce::Colour(0xff121417));
    g.fillEllipse((float)jackX - 7.5f, (float)jackY - 7.5f, 15.0f, 15.0f);

    g.setColour(juce::Colour(0xff1a1e24));
    g.setFont(juce::FontOptions(6.0f, juce::Font::bold));
    g.drawFittedText("INSTRUMENT\nIN", b.getX() + 3, b.getY() + 62, 42, 16, juce::Justification::centred, 2);
    g.drawText("LINE", b.getX() + 47, b.getY() + 76, 26, 10, juce::Justification::centred);

    int driveCenterX = b.getX() + 98;
    int driveCenterY = b.getY() + 87;
    drawKnobScale((float)driveCenterX, (float)driveCenterY, 21.0f, "+30", "+45", "+60");

    float db = juce::Decibels::gainToDecibels(levelVal, -60.0f);
    bool isClipping = (db >= -0.5f);
    g.setColour(isClipping ? juce::Colours::red : juce::Colour(0xff4e1c1a));
    g.fillEllipse((float)driveCenterX - 3.5f, (float)b.getY() + 43, 7.0f, 7.0f);
    g.setColour(juce::Colours::white.withAlpha(0.5f));
    g.drawEllipse((float)driveCenterX - 3.5f, (float)b.getY() + 43, 7.0f, 7.0f, 0.7f);

    g.setColour(juce::Colour(0xff1a1e24));
    g.drawText("PEAK", driveCenterX - 16, b.getY() + 32, 32, 10, juce::Justification::centred);
    g.drawText("DRIVE", driveCenterX - 20, b.getY() + 118, 40, 10, juce::Justification::centred);

    int tubeX = b.getX() + 132;
    int tubeY = b.getY() + 24;
    for (int s = 0; s < 7; ++s) {
        juce::Rectangle<float> slot((float)tubeX + s * 14.0f, (float)tubeY, 8.5f, 44.0f);
        g.setColour(juce::Colours::white.withAlpha(0.55f));
        g.drawRoundedRectangle(slot.translated(0.6f, 0.6f), 3.0f, 1.0f);
        g.setColour(juce::Colour(0xff1a1512));
        g.fillRoundedRectangle(slot, 3.0f);

        float glowAlpha = 0.35f + 0.55f * driveVal;
        g.setColour(juce::Colour(0xffff8c1a).withAlpha(glowAlpha));
        g.fillRoundedRectangle(slot.reduced(1.5f, 4.0f), 2.0f);
    }

    const char* btnNames[] = { "+48V", "20dB PAD", "PHASE", "LOW CUT" };
    for (int i = 0; i < 4; ++i) {
        g.setColour(juce::Colour(0xff1a1e24));
        g.setFont(juce::FontOptions(5.8f, juce::Font::bold));
        g.drawText(btnNames[i], tubeX - 4 + i * 26, b.getY() + 76, 30, 10, juce::Justification::centred);
    }

    int meterX = b.getX() + 265;
    int meterY = b.getY() + 14;
    const float ledStep = 10.0f;
    const float ledW = 7.4f;
    const float ledThresholdsDb[12] = { -42.0f, -36.0f, -30.0f, -24.0f, -18.0f, -15.0f, -12.0f, -9.0f, -6.0f, -3.0f, -1.0f, -0.1f };

    for (int l = 0; l < 12; ++l) {
        juce::Rectangle<float> ledRect((float)meterX + l * ledStep, (float)meterY, ledW, 5.5f);
        g.setColour(juce::Colour(0xff20242a));
        g.fillRoundedRectangle(ledRect.expanded(0.5f), 1.4f);

        bool isLit = (db >= ledThresholdsDb[l]);
        juce::Colour ledCol = (l < 8) ? juce::Colour(0xff4cd938)
                            : (l < 10) ? juce::Colour(0xfff5d130)
                                       : juce::Colour(0xffe8352b);
        if (!isLit) ledCol = ledCol.darker(0.80f);

        g.setColour(ledCol);
        g.fillRoundedRectangle(ledRect, 1.1f);
    }

    g.setColour(juce::Colour(0xff1a1e24));
    g.setFont(juce::FontOptions(4.4f, juce::Font::bold));
    g.drawText("ANALOG LEVEL", meterX - 40, meterY + 7, 38, 8, juce::Justification::centredRight);
    g.drawText("DIGITAL LEVEL", meterX - 40, meterY + 14, 38, 8, juce::Justification::centredRight);

    const char* analogVals[]  = { "-24", "-18", "-12", "-6", "-3", "0", "+3", "+6", "+10", "+14", "+18", "+22" };
    const char* digitalVals[] = { "-42", "-36", "-30", "-24", "-18", "-15", "-12", "-9", "-6", "-3", "-1", "0" };

    for (int l = 0; l < 12; ++l) {
        int ledCenterX = (int)(meterX + l * ledStep + ledW * 0.5f);
        g.drawText(analogVals[l],  ledCenterX - 6, meterY + 7,  12, 8, juce::Justification::centred);
        g.drawText(digitalVals[l], ledCenterX - 6, meterY + 14, 12, 8, juce::Justification::centred);
    }

    int endMeterX = (int)(meterX + 12 * ledStep);
    g.drawText("dBu",  endMeterX, meterY + 7,  14, 8, juce::Justification::centredLeft);
    g.drawText("dBFS", endMeterX, meterY + 14, 16, 8, juce::Justification::centredLeft);

    int analogCenterX = b.getX() + 268;
    int digitalCenterX = b.getX() + 374;
    int outCenterY = b.getY() + 87;

    drawKnobScale((float)analogCenterX, (float)outCenterY, 21.0f, "-15", "0", "+15");
    drawKnobScale((float)digitalCenterX, (float)outCenterY, 21.0f, "-15", "0", "+15");

    g.setFont(juce::FontOptions(6.0f, juce::Font::bold));
    g.drawFittedText("ANALOG\nOUTPUT LEVEL", analogCenterX - 28, b.getY() + 116, 56, 16, juce::Justification::centred, 2);
    g.drawFittedText("Red: ANALOG\nGreen: DIGITAL", b.getX() + 297, b.getY() + 60, 48, 16, juce::Justification::centred, 2);
    g.drawText("METER", b.getX() + 305, b.getY() + 77, 32, 10, juce::Justification::centred);
    g.drawFittedText("DIGITAL\nOUTPUT LEVEL", digitalCenterX - 28, b.getY() + 116, 56, 16, juce::Justification::centred, 2);
}

void DBXMainPanel::resized() {
    stereoLinkBtn.setBounds(baseWidth / 2 - 48, 3, 96, 18);
    zoom100Btn.setBounds(baseWidth - 144, 3, 42, 18);
    zoom125Btn.setBounds(baseWidth - 98, 3, 42, 18);
    zoom150Btn.setBounds(baseWidth - 52, 3, 42, 18);

    const int yOff = topBarHeight;
    layoutChannel(ch1, juce::Rectangle<int>(98, yOff + 12, 405, 140));
    layoutChannel(ch2, juce::Rectangle<int>(677, yOff + 12, 405, 140));

    juce::Rectangle<int> centerRect(507, yOff + 12, 166, 140);
    int colW = 32;
    int startX = centerRect.getX() + 3;
    int btnY = centerRect.getY() + 96;
    ditherBtn->setBounds(startX + 0 * colW + 5, btnY, 22, 15);
    shapeBtn->setBounds(startX + 1 * colW + 5, btnY, 22, 15);
    sampleRateBtn->setBounds(startX + 2 * colW + 5, btnY, 22, 15);
    wordLengthBtn->setBounds(startX + 3 * colW + 5, btnY, 22, 15);
    outFormatBtn->setBounds(startX + 4 * colW + 5, btnY, 22, 15);
}

void DBXMainPanel::layoutChannel(ChannelControls& ch, juce::Rectangle<int> b) {
    ch.lineBtn.setBounds(b.getX() + 48, b.getY() + 88, 24, 15);
    ch.driveKnob.setBounds(b.getX() + 75, b.getY() + 64, 46, 46);

    int tubeX = b.getX() + 132;
    ch.v48Btn.setBounds(tubeX, b.getY() + 88, 22, 15);
    ch.padBtn.setBounds(tubeX + 26, b.getY() + 88, 22, 15);
    ch.phaseBtn.setBounds(tubeX + 52, b.getY() + 88, 22, 15);
    ch.lowCutBtn.setBounds(tubeX + 78, b.getY() + 88, 22, 15);

    ch.analogOutKnob.setBounds(b.getX() + 245, b.getY() + 64, 46, 46);
    ch.meterBtn.setBounds(b.getX() + 308, b.getY() + 88, 26, 15);
    ch.digitalOutKnob.setBounds(b.getX() + 351, b.getY() + 64, 46, 46);
}
