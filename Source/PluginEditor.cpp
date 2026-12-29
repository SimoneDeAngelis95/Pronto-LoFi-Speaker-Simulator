#include "PluginEditor.h"
#include <BinaryData.h>

namespace
{
juce::Image loadImage(const juce::String& filename)
{
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const auto* name = BinaryData::namedResourceList[i];
        if (filename == BinaryData::getNamedResourceOriginalFilename(name))
        {
            int bytes = 0;
            const auto* data = BinaryData::getNamedResource(name, bytes);
            return juce::ImageCache::getFromMemory(data, bytes);
        }
    }
    jassertfalse;
    return {};
}
}

ProntoAudioProcessorEditor::ProntoAudioProcessorEditor(ProntoAudioProcessor& p)
    : AudioProcessorEditor(p), prontoProcessor(p)
{
    const std::array<juce::String, 3> names { "telephone", "walkie-talkie", "megaphone" };
    for (size_t i = 0; i < names.size(); ++i)
    {
        backgrounds[i] = loadImage(names[i] + ".png");
        selectors[i] = loadImage("mode-" + names[i] + ".png");
        auto& button = modeButtons[i];
        button.setName(names[i]);
        button.setTooltip(names[i]);
        button.setAlpha(0.0f); // Hit target; the selected artwork is painted by the editor.
        button.onClick = [this, i] { selectMode(static_cast<int>(i)); };
        addAndMakeVisible(button);
    }
    const auto large = loadImage("knob-256-128.png");
    const auto small = loadImage("knob-192-128.png");
    const std::array<const char*, 5> ids { "tone", "drive", "degrade", "mix", "output" };
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        knobs[i] = std::make_unique<FilmstripSlider>(i < 3 ? large : small, 128);
        auto& knob = *knobs[i];
        knob.setName(ids[i]);
        knob.setTextValueSuffix(i == 4 ? " dB" : " %");
        addAndMakeVisible(knob);
        attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            prontoProcessor.parameters, ids[i], knob);
        auto* parameter = prontoProcessor.parameters.getParameter(ids[i]);
        knob.setDoubleClickReturnValue(true, parameter->convertFrom0to1(parameter->getDefaultValue()));
    }
    auto configureButton = [this](juce::ImageButton& button, const char* name)
    {
        const auto inactive = loadImage(juce::String(name) + "-inactive.png");
        const auto active = loadImage(juce::String(name) + "-active.png");
        button.setImages(false, true, false, inactive, 1.0f, {}, inactive, 1.0f, {}, active, 1.0f, {});
        button.setName(juce::String("Squelch FX ") + name);
        addAndMakeVisible(button);
    };
    configureButton(squelchOn, "on");
    configureButton(squelchOff, "off");
    squelchOn.setClickingTogglesState(true);
    squelchAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        prontoProcessor.parameters, "squelch", squelchOn);
    squelchOn.onStateChange = [this]
    {
        squelchOff.setToggleState(!squelchOn.getToggleState(), juce::dontSendNotification);
        for (auto& button : sensitivityButtons)
            button.setEnabled(squelchOn.getToggleState());
        refreshSensitivity();
    };
    squelchOff.onClick = [this]
    {
        auto* parameter = prontoProcessor.parameters.getParameter("squelch");
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(0.0f);
        parameter->endChangeGesture();
    };
    squelchOff.setToggleState(!squelchOn.getToggleState(), juce::dontSendNotification);
    // Reuse the printed legend and bezel from the original 1536 x 1024 panel.
    const auto original = backgrounds[1];
    backgrounds[1] = original.createCopy();
    {
        juce::Graphics panel(backgrounds[1]);
        panel.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        // Feather a clean area of the same panel over the old control recess.
        juce::Image patch(juce::Image::ARGB, 300, 160, true);
        {
            juce::Graphics texture(patch);
            texture.drawImage(original, 0, 0, 300, 160, 516, 610, 168, 160);
        }
        for (int y = 0; y < patch.getHeight(); ++y)
            for (int x = 0; x < patch.getWidth(); ++x)
            {
                const int edge = std::min({ x, 299 - x, 159 - y });
                if (edge < 18)
                    patch.multiplyAlphaAt(x, y, static_cast<float>(edge) / 18.0f);
            }
        panel.drawImageAt(patch, 614, 790);

        panel.drawImage(original, 682, 790, 172, 28, 674, 897, 180, 32);
        panel.drawImage(original, 655, 821, 226, 70, 638, 790, 252, 104);
    }

    static constexpr const char* sensitivityTips[] { "low", "mid", "high", "Press to play" };
    auto& sensitivity = *prontoProcessor.parameters.getParameter("sensitivity");
    for (size_t i = 0; i < sensitivityButtons.size(); ++i)
    {
        auto& button = sensitivityButtons[i];
        button.setName(i == 3 ? juce::String("PTT") : sensitivity.getAllValueStrings()[static_cast<int>(i)]);
        button.setTooltip(juce::String("Squelch Sensitivity: ") + sensitivityTips[i]);
        button.setAlpha(0.0f);
        button.onClick = [this, i]
        {
            if (i < 3) sensitivityAttachment->setValueAsCompleteGesture(static_cast<float>(i));
            manualAttachment->setValueAsCompleteGesture(i == 3 ? 1.0f : 0.0f);
        };
        button.setEnabled(squelchOn.getToggleState());
        addAndMakeVisible(button);
    }
    sensitivityAttachment = std::make_unique<juce::ParameterAttachment>(sensitivity, [this](float value)
    {
        selectedSensitivity = juce::roundToInt(value);
        refreshSensitivity();
    });
    manualAttachment = std::make_unique<juce::ParameterAttachment>(
        *prontoProcessor.parameters.getParameter("manualPTT"), [this](float value)
        {
            manualPTT = value >= 0.5f;
            refreshSensitivity();
        });
    sensitivityAttachment->sendInitialUpdate();
    manualAttachment->sendInitialUpdate();
    pttAttachment = std::make_unique<juce::ParameterAttachment>(
        *prontoProcessor.parameters.getParameter("ptt"), [this](float value)
        {
            transmitting = value >= 0.5f;
            repaint();
        });
    pttAttachment->sendInitialUpdate();
    radioPad.setComponentID("radioPad");
    radioPad.setName("Push to talk");
    radioPad.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    radioPad.setTooltip("Hold to transmit");
    radioPad.onPress = [this](bool pressed)
    {
        if (pressed) pttAttachment->beginGesture();
        pttAttachment->setValueAsPartOfGesture(pressed ? 1.0f : 0.0f);
        if (!pressed) pttAttachment->endGesture();
    };
    addChildComponent(radioPad);

    widthSlider.setName("Width");
    widthSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    widthSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible(widthSlider);
    widthAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        prontoProcessor.parameters, "width", widthSlider);
    widthSlider.textFromValueFunction = [](double value) { return juce::String(juce::roundToInt(value)) + "%"; };
    widthSlider.setPopupDisplayEnabled(true, false, this);
    widthSlider.setDoubleClickReturnValue(true, 100.0);
    const char* labels[] { "Previous factory preset", "Choose preset", "Next factory preset" };
    for (size_t i = 0; i < presetButtons.size(); ++i)
    {
        auto& button = presetButtons[i];
        button.setName(labels[i]);
        button.setTooltip(labels[i]);
        button.setComponentID("preset" + juce::String(static_cast<int>(i)));
        button.setAlpha(0.0f);
        button.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        button.onClick = [this, i]
        {
            if (i == 1) return showPresetMenu();
            radioPad.release();
            prontoProcessor.presets.step(i == 0 ? -1 : 1);
            refreshMode();
            refreshPreset();
        };
        addAndMakeVisible(button);
    }
    refreshPreset();
    infoButton.setComponentID("info");
    infoPopup.setComponentID("about");
    addAndMakeVisible(infoButton);
    addChildComponent(infoPopup);
    infoButton.onClick = [this]
    {
        infoPopup.setVisible(true);
        infoPopup.toFront(true);
    };
    infoPopup.onClick = [this]
    {
        infoPopup.setVisible(false);
        if (isShowing()) infoButton.grabKeyboardFocus();
    };
    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio(1.5);
    setResizeLimits(768, 512, 1536, 1024);
    setSize(960, 640);
    refreshMode();
    startTimerHz(30);
}

ProntoAudioProcessorEditor::~ProntoAudioProcessorEditor()
{
    radioPad.release();
}

void ProntoAudioProcessorEditor::RadioPad::mouseDown(const juce::MouseEvent& event)
{
    if (!held && event.mods.isLeftButtonDown())
    {
        held = true;
        onPress(true);
    }
}

void ProntoAudioProcessorEditor::RadioPad::mouseUp(const juce::MouseEvent&)
{
    release();
}

void ProntoAudioProcessorEditor::RadioPad::visibilityChanged()
{
    if (!isShowing()) release();
}

void ProntoAudioProcessorEditor::RadioPad::release()
{
    if (!held) return;
    held = false;
    onPress(false);
}

void ProntoAudioProcessorEditor::refreshSensitivity()
{
    const int selected = manualPTT ? 3 : selectedSensitivity;
    for (size_t i = 0; i < sensitivityButtons.size(); ++i)
        sensitivityButtons[i].setToggleState(static_cast<int>(i) == selected, juce::dontSendNotification);
    radioPad.setVisible(mode == 1 && manualPTT && squelchOn.getToggleState());
    repaint();
}

void ProntoAudioProcessorEditor::selectMode(int index)
{
    auto* parameter = prontoProcessor.parameters.getParameter("mode");
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost(parameter->convertTo0to1(static_cast<float>(index)));
    parameter->endChangeGesture();
    refreshMode();
}

void ProntoAudioProcessorEditor::timerCallback()
{
    refreshMode();
    refreshPreset();
}

void ProntoAudioProcessorEditor::refreshPreset()
{
    const auto title = prontoProcessor.presets.displayName();
    if (title == presetTitle) return;
    presetTitle = title;
    presetButtons[1].setTooltip(title + " - Choose preset");
    repaint(scaled(140, 984, 390, 40));
}

void ProntoAudioProcessorEditor::showPresetMenu()
{
    using Manager = pronto::PresetManager;
    juce::PopupMenu menu;
    const int selected = prontoProcessor.presets.current();
    menu.addItem(1, "Init", true, selected == 0);
    menu.addSeparator();
    const char* groups[] { "Telephone", "Walkie-Talkie", "Megaphone" };
    for (int group = 0; group < 3; ++group)
    {
        juce::PopupMenu items;
        for (int i = 1; i < Manager::count(); ++i)
            if (Manager::mode(i) == group)
                items.addItem(i + 1, Manager::name(i), true, i == selected);
        menu.addSubMenu(groups[group], items);
    }
    menu.addSeparator();
    menu.addItem(100, "Save Preset...");
    menu.addItem(101, "Load Preset...");
    auto files = Manager::folder().findChildFiles(juce::File::findFiles, false, "*.pronto");
    files.sort();
    juce::PopupMenu users;
    for (int i = 0; i < files.size(); ++i)
        users.addItem(200 + i, files[i].getFileNameWithoutExtension());
    menu.addSubMenu("User Presets", users, !files.isEmpty());
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&presetButtons[1])
        .withParentComponent(this).withDeletionCheck(*this),
        [safe = juce::Component::SafePointer<ProntoAudioProcessorEditor>(this), files](int result)
    {
        if (!safe || result == 0) return;
        if (result == 100 || result == 101) return safe->choosePresetFile(result == 100);
        if (result >= 200) return safe->openPreset(files[result - 200]);
        safe->radioPad.release();
        safe->prontoProcessor.presets.load(result - 1);
        safe->refreshMode();
        safe->refreshPreset();
    });
}

void ProntoAudioProcessorEditor::openPreset(const juce::File& file)
{
    radioPad.release();
    if (!prontoProcessor.presets.loadFile(file))
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
            "Pronto", "Could not read this Pronto preset.", "OK", this);
    refreshMode();
    refreshPreset();
}

void ProntoAudioProcessorEditor::choosePresetFile(bool save)
{
    const auto folder = pronto::PresetManager::folder();
    if (save && folder.createDirectory().failed())
    {
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
            "Pronto", "Could not create the preset folder.", "OK", this);
        return;
    }
    presetChooser = std::make_unique<juce::FileChooser>(save ? "Save Preset" : "Load Preset",
        save ? folder.getNonexistentChildFile("My Preset", ".pronto") : folder, "*.pronto", true, false, this);
    using Browser = juce::FileBrowserComponent;
    const int flags = Browser::canSelectFiles | (save ? Browser::saveMode | Browser::warnAboutOverwriting
                                                     : Browser::openMode);
    presetChooser->launchAsync(flags, [safe = juce::Component::SafePointer<ProntoAudioProcessorEditor>(this), save]
        (const juce::FileChooser& chooser)
    {
        if (!safe) return;
        auto file = chooser.getResult();
        if (file == juce::File()) return;
        if (!save) return safe->openPreset(file);
        if (!file.hasFileExtension("pronto"))
            file = file.getSiblingFile(file.getFileName() + ".pronto").getNonexistentSibling();
        if (!safe->prontoProcessor.presets.saveFile(file))
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                "Pronto", "Could not save this preset.", "OK", safe.getComponent());
        safe->refreshPreset();
    });
}

void ProntoAudioProcessorEditor::refreshMode()
{
    const int next = juce::jlimit(0, 2, juce::roundToInt(prontoProcessor.parameters.getRawParameterValue("mode")->load()));
    if (next == mode) return;
    mode = next;
    refreshSensitivity();
    squelchOn.setVisible(mode == 1);
    squelchOff.setVisible(mode == 1);
    for (auto& button : sensitivityButtons)
        button.setVisible(mode == 1);
    for (size_t i = 0; i < modeButtons.size(); ++i)
        modeButtons[i].setToggleState(static_cast<int>(i) == mode, juce::dontSendNotification);
    repaint();
}

juce::Rectangle<int> ProntoAudioProcessorEditor::scaled(int x, int y, int w, int h) const
{
    const float scale = static_cast<float>(getWidth()) / 1536.0f;
    return juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                  static_cast<float>(w), static_cast<float>(h)) .transformedBy(juce::AffineTransform::scale(scale)).toNearestInt();
}

void ProntoAudioProcessorEditor::WidthSlider::paint(juce::Graphics& g)
{
    const float scale = static_cast<float>(getHeight()) / 40.0f;
    const float y = static_cast<float>(getHeight()) * 0.5f;
    const float left = getPositionOfValue(0);
    const float right = getPositionOfValue(100);
    const float x = getPositionOfValue(getValue());
    const juce::Rectangle<float> slot(left, y - 4 * scale, right - left, 8 * scale);
    g.setColour(juce::Colour(0xff100f0e));
    g.fillRoundedRectangle(slot, 4 * scale);
    g.setColour(juce::Colour(0xffaa9e88));
    g.drawRoundedRectangle(slot, 4 * scale, 1.2f * scale);
    for (int i = 0; i <= 10; ++i)
    {
        const float tick = getPositionOfValue(i * 10);
        g.drawLine(tick, y - (i % 5 == 0 ? 14 : 11) * scale, tick, y - 7 * scale, scale);
    }
    const float w = juce::jmin(13 * scale, left - 0.5f);
    const juce::Rectangle<float> cap(x - w, y - 12 * scale, 2 * w, 24 * scale);
    juce::ColourGradient metal(juce::Colour(0xfff6ebd4), x, cap.getY(),
                               juce::Colour(0xff928879), x, cap.getBottom(), false);
    metal.addColour(0.42, juce::Colour(0xffd5cbb7));
    g.setGradientFill(metal);
    g.fillRoundedRectangle(cap, 4 * scale);
    g.setColour(juce::Colour(0xff191715));
    g.drawRoundedRectangle(cap, 4 * scale, 1.4f * scale);
    g.setColour(juce::Colour(0xffbf6816));
    g.drawLine(x, cap.getY() + 2 * scale, x, cap.getBottom() - 2 * scale, 3 * scale);
}

void ProntoAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff252525));
    if (mode < 0) return;
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImage(backgrounds[static_cast<size_t>(mode)], getLocalBounds().toFloat());
    g.drawImage(selectors[static_cast<size_t>(mode)], scaled(235, 166, 1065, 76).toFloat());

    g.addTransform(juce::AffineTransform::scale(static_cast<float>(getWidth()) / 1536.0f));
    if (mode == 1) paintSensitivity(g);
    if (radioPad.isVisible()) paintRadio(g);
    g.setColour(juce::Colour(0xffc2b9a8));
    g.setFont(juce::FontOptions(19.0f));
    g.drawText("v" JucePlugin_VersionString, 32, 984, 150, 40, juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xffefe3ca));
    g.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    g.drawFittedText(presetTitle, 190, 984, 282, 40, juce::Justification::centred, 1, 0.85f);
    for (int direction : { -1, 1 })
    {
        const float x = 331.0f + 158.0f * static_cast<float>(direction);
        const float dx = 3.5f * static_cast<float>(direction);
        g.drawLine(x - dx, 998, x + dx, 1004, 3);
        g.drawLine(x + dx, 1004, x - dx, 1010, 3);
    }
    g.drawText("WIDTH", 560, 984, 90, 40, juce::Justification::centredRight);
    g.drawEllipse(669, 995, 18, 18, 2);
    g.drawEllipse(936, 995, 18, 18, 2);
    g.drawEllipse(948, 995, 18, 18, 2);
}

void ProntoAudioProcessorEditor::paintRadio(juce::Graphics& g)
{
    juce::Graphics::ScopedSaveState save(g);
    if (transmitting)
    {
        juce::ColourGradient glow(juce::Colour(0xffff3020), 748, 687,
                                  juce::Colour(0x00ff3020), 768, 687, true);
        g.setGradientFill(glow);
        g.fillEllipse(728, 667, 40, 40);
        g.setColour(juce::Colour(0xffff2914));
        g.fillEllipse(741, 680, 14, 14);
        g.setColour(juce::Colour(0xffffd6a5));
        g.fillEllipse(744, 682, 5, 5);
        return;
    }

    g.addTransform(juce::AffineTransform::rotation(-0.18f, 910, 650));
    juce::Path bubble;
    bubble.startNewSubPath(843, 683);
    bubble.cubicTo(800, 663, 815, 610, 881, 610);
    bubble.lineTo(951, 610);
    bubble.cubicTo(1025, 610, 1024, 688, 946, 688);
    bubble.lineTo(864, 688);
    bubble.quadraticTo(844, 700, 806, 702);
    bubble.quadraticTo(832, 694, 843, 683);
    bubble.closeSubPath();
    g.setColour(juce::Colour(0x45281709));
    g.fillPath(bubble, juce::AffineTransform::translation(6, 8));
    g.setColour(juce::Colour(0xfff6e8cd));
    g.fillPath(bubble);
    g.setColour(juce::Colour(0xff291b12));
    g.strokePath(bubble, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved));
    g.setFont(juce::FontOptions(36.0f, juce::Font::bold | juce::Font::italic));
    g.drawText("PUSH ME!", 828, 615, 168, 68, juce::Justification::centred);
}

void ProntoAudioProcessorEditor::paintSensitivity(juce::Graphics& g)
{
    const float alpha = squelchOn.getToggleState() ? 1.0f : 0.42f;
    const auto ink = juce::Colour(0xff29251f).withAlpha(alpha);
    g.setColour(ink);
    g.setFont(juce::FontOptions(23.0f));
    g.drawText("SENSITIVITY", 658, 891, 220, 30, juce::Justification::centred);
    g.setColour(juce::Colour(0xff998464).withAlpha(alpha));
    g.drawRoundedRectangle(620, 925, 296, 36, 18, 2);
    for (float x : { 694.0f, 768.0f, 842.0f })
        g.drawLine(x, 932, x, 954, 1.5f);

    g.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    for (size_t i = 0; i < sensitivityButtons.size(); ++i)
    {
        const int x = 620 + 74 * static_cast<int>(i);
        g.setColour(ink);
        g.drawText(sensitivityButtons[i].getName(), x, 924, 74, 36, juce::Justification::centred);
        if (sensitivityButtons[i].getToggleState())
        {
            g.setColour(juce::Colour(0xffe58b14).withAlpha(alpha));
            g.fillRect(x + 15, 957, 44, 5);
        }
    }
}

void ProntoAudioProcessorEditor::resized()
{
    radioPad.setBounds(scaled(699, 600, 118, 190));
    presetButtons[0].setBounds(scaled(151, 984, 44, 40));
    presetButtons[1].setBounds(scaled(195, 984, 272, 40));
    presetButtons[2].setBounds(scaled(467, 984, 44, 40));
    infoButton.setBounds(scaled(1448, 984, 52, 40));
    infoPopup.setBounds(getLocalBounds());
    widthSlider.setBounds(scaled(700, 984, 224, 40));
    knobs[0]->setBounds(scaled(197, 305, 244, 244));
    knobs[1]->setBounds(scaled(646, 305, 244, 244));
    knobs[2]->setBounds(scaled(1090, 305, 244, 244));
    knobs[3]->setBounds(scaled(303, 688, 184, 184));
    knobs[4]->setBounds(scaled(1044, 688, 184, 184));
    for (size_t i = 0; i < modeButtons.size(); ++i)
        modeButtons[i].setBounds(scaled(235 + static_cast<int>(i) * 355, 166, 355, 76));
    squelchOn.setBounds(scaled(665, 827, 101, 58));
    squelchOff.setBounds(scaled(770, 827, 101, 58));
    for (size_t i = 0; i < sensitivityButtons.size(); ++i)
        sensitivityButtons[i].setBounds(scaled(620 + static_cast<int>(i) * 74, 920, 74, 48));
}

ProntoAudioProcessorEditor::InfoButton::InfoButton() : Button("About Pronto")
{
    setTooltip("About Pronto");
}

void ProntoAudioProcessorEditor::InfoButton::paintButton(juce::Graphics& g, bool hover, bool down)
{
    g.addTransform(juce::AffineTransform::scale(static_cast<float>(getHeight()) / 40.0f));
    g.setColour(juce::Colour(hover || down || hasKeyboardFocus(false) ? 0xffffb54d : 0xffe6d9c0));
    g.drawEllipse(14, 8, 24, 24, 2);
    g.fillEllipse(24.4f, 12.5f, 3.2f, 3.2f);
    g.fillRoundedRectangle(24.6f, 18, 2.8f, 9, 1);
}

ProntoAudioProcessorEditor::InfoPopup::InfoPopup() : Button("Close Pronto information")
{
    setWantsKeyboardFocus(true);
    setDescription("Pronto, a lo-fi speaker simulator by Simone De Angelis. Click or press Escape to close.");
}

bool ProntoAudioProcessorEditor::InfoPopup::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        onClick();
        return true;
    }
    return Button::keyPressed(key);
}

void ProntoAudioProcessorEditor::InfoPopup::paintButton(juce::Graphics& g, bool, bool)
{
    g.fillAll(juce::Colours::black.withAlpha(0.42f));
    g.addTransform(juce::AffineTransform::scale(static_cast<float>(getWidth()) / 960.0f));
    g.setColour(juce::Colour(0x55000000));
    g.fillRoundedRectangle(269, 205, 422, 240, 14);
    g.setColour(juce::Colour(0xff24241f));
    g.fillRoundedRectangle(270, 200, 420, 238, 12);
    g.setColour(juce::Colour(0xffa49274));
    g.drawRoundedRectangle(275, 205, 410, 228, 9, 1);
    g.drawLine(302, 383, 658, 383, 0.8f);
    g.setColour(juce::Colour(0xfff1e7d4));
    g.drawLine(654, 220, 665, 231, 1.6f);
    g.drawLine(665, 220, 654, 231, 1.6f);
    g.setFont(juce::FontOptions(32.0f, juce::Font::bold));
    g.drawText("PRONTO", 300, 219, 360, 38, juce::Justification::centred);
    g.setColour(juce::Colour(0xffffb54d));
    g.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    g.drawText("LO-FI SPEAKER SIMULATOR", 300, 257, 360, 20, juce::Justification::centred);
    g.setColour(juce::Colour(0xfff1e7d4));
    g.setFont(juce::FontOptions(17.0f));
    g.drawFittedText("Give any sound the character of a vintage telephone, a walkie-talkie or a megaphone.",
                     307, 287, 346, 49, juce::Justification::centred, 2);
    g.setFont(juce::FontOptions(17.0f, juce::Font::bold));
    g.drawText("Created by Simone De Angelis", 300, 345, 360, 26, juce::Justification::centred);
    g.setColour(juce::Colour(0xffd5c7b1));
    g.setFont(juce::FontOptions(14.0f));
    g.drawText("v" JucePlugin_VersionString "    |    GPLv3", 300, 394, 360, 24, juce::Justification::centred);
}
