#include "PresetManager.h"

namespace pronto
{
namespace
{
constexpr const char* ids[] { "mode", "tone", "drive", "degrade", "width", "squelch", "sensitivity", "manualPTT" };
}

const PresetManager::Preset PresetManager::factory[] {
    // Mode, tone, drive, degrade, width, squelch, sensitivity, manual PTT
    { "Init",                { 1, 50,  0,  0, 100, 0, 1, 0 } },
    { "Old Rotary",          { 0, 32, 24, 16,   0, 0, 1, 0 } },
    { "Bad Connection",      { 0, 60, 38, 84,  10, 0, 1, 0 } },
    { "Vintage Hotline",     { 0, 43, 62,  7,  24, 0, 1, 0 } },
    { "Long Distance",       { 0, 76, 15, 44,   0, 0, 1, 0 } },
    { "Police Radio",        { 1, 65, 40, 21,   0, 1, 1, 0 } },
    { "Lost Transmission",   { 1, 36, 53, 86,  12, 1, 0, 0 } },
    { "Mission Control",     { 1, 56, 14,  4,  44, 0, 1, 0 } },
    { "Over and Out",        { 1, 48, 36, 12,   0, 1, 1, 1 } },
    { "Street Protest",      { 2, 50, 35,  0,   0, 0, 1, 0 } },
    { "Angry Policeman",     { 2, 68, 87, 30,   0, 0, 1, 0 } },
    { "Broken Speaker",      { 2, 42, 63, 94,  10, 0, 1, 0 } },
    { "Stadium Announcement",{ 2, 35, 16, 10,  65, 0, 1, 0 } }
};

PresetManager::PresetManager(juce::AudioProcessorValueTreeState& parameters) : state(parameters)
{
    for (size_t i = 0; i < controls.size(); ++i)
        controls[i] = state.getParameter(ids[i]);
}

int PresetManager::count() { return static_cast<int>(std::size(factory)); }
juce::String PresetManager::name(int index) { return factory[juce::jlimit(0, count() - 1, index)].title; }
int PresetManager::mode(int index) { return factory[juce::jlimit(0, count() - 1, index)].values[0]; }

int PresetManager::current() const
{
    return selected.load();
}

void PresetManager::restoreIndex(int index) noexcept
{
    selected.store(juce::isPositiveAndBelow(index, count()) ? index : -1);
}

void PresetManager::notifyHost()
{
    state.processor.updateHostDisplay(juce::AudioProcessorListener::ChangeDetails{}
        .withProgramChanged(true).withNonParameterStateChanged(true));
}

PresetManager::Values PresetManager::read() const
{
    Values values {};
    for (size_t i = 0; i < values.size(); ++i)
        values[i] = juce::roundToInt(state.getRawParameterValue(ids[i])->load());
    return values;
}

juce::String PresetManager::displayName() const
{
    const int index = current();
    const auto values = read();
    if (index >= 0)
        return name(index) + (values == factory[index].values ? "" : " *");
    const auto title = state.state.getProperty("presetName").toString();
    if (title.isEmpty()) return "Custom";
    for (size_t i = 0; i < values.size(); ++i)
        if (values[i] != static_cast<int>(state.state.getProperty(juce::String("saved_") + ids[i], -1)))
            return title + " *";
    return title;
}

void PresetManager::apply(const Values& values, bool userGesture)
{
    // Apply the mode last. Mix, Output and the momentary PTT gesture stay independent.
    for (size_t i = values.size(); i-- > 0;)
    {
        auto* p = controls[i];
        const float target = p->convertTo0to1(static_cast<float>(values[i]));
        if (juce::approximatelyEqual(p->getValue(), target)) continue;
        if (userGesture) p->beginChangeGesture();
        p->setValueNotifyingHost(target);
        if (userGesture) p->endChangeGesture();
    }
}

void PresetManager::load(int index)
{
    if (!juce::isPositiveAndBelow(index, count())) return;
    selected.store(index);
    apply(factory[index].values, true);
    notifyHost();
}

void PresetManager::loadFromHost(int index)
{
    // The host may call this on the audio thread. Avoid ValueTree edits and UI gestures.
    if (!juce::isPositiveAndBelow(index, count())) return;
    selected.store(index);
    apply(factory[index].values, false);
}

void PresetManager::step(int direction)
{
    const int index = current();
    load(((index < 0 && direction < 0 ? 0 : index) + direction + count()) % count());
}

juce::File PresetManager::folder()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Pronto").getChildFile("Presets");
}

void PresetManager::remember(const juce::String& title, const Values& values)
{
    selected.store(-1);
    state.state.setProperty("presetName", title, nullptr);
    for (size_t i = 0; i < values.size(); ++i)
        state.state.setProperty(juce::String("saved_") + ids[i], values[i], nullptr);
    notifyHost();
}

bool PresetManager::saveFile(const juce::File& file)
{
    const auto values = read();
    juce::XmlElement xml("ProntoPreset");
    xml.setAttribute("version", 1);
    for (size_t i = 0; i < values.size(); ++i) xml.setAttribute(ids[i], values[i]);
    if (!xml.writeTo(file)) return false;
    remember(file.getFileNameWithoutExtension(), values);
    return true;
}

bool PresetManager::loadFile(const juce::File& file)
{
    if (file.getSize() > 16384) return false;
    const auto xml = juce::XmlDocument::parse(file);
    if (!xml || !xml->hasTagName("ProntoPreset") || xml->getStringAttribute("version") != "1") return false;
    Values values {};
    for (size_t i = 0; i < values.size(); ++i)
    {
        const auto text = xml->getStringAttribute(ids[i]);
        if (text.isEmpty() || text.length() > 3 || !text.containsOnly("0123456789")) return false;
        values[i] = text.getIntValue();
        if (static_cast<float>(values[i]) > state.getParameter(ids[i])->getNormalisableRange().end) return false;
    }
    apply(values, true);
    remember(file.getFileNameWithoutExtension(), values);
    return true;
}
}
