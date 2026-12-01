#include "PresetManager.h"
#include "PluginProcessor.h"
#include "Presets.h"

namespace cb
{
namespace
{
// session / monitoring switches that a preset, A/B or undo must not touch
bool isSessionParam (const juce::String& id)
{
    return id == "bypass" || id == "trackMode" || id == "lowCpu" || id == "echoThrow";
}
}

PresetManager::PresetManager (VocalEraProcessor& p) : proc (p)
{
    proc.addListener (this);
    rescan();
}

PresetManager::~PresetManager() { proc.removeListener (this); }

juce::File PresetManager::userFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("Cuzzi Box").getChildFile ("Vocal Era Presets");
}

void PresetManager::rescan()
{
    const auto keepName = currentName();
    const bool keepFactory = current >= 0 && current < (int) list.size() && list[(size_t) current].factory;
    list.clear();
    for (int i = 0; i < getNumStarterPresets(); ++i)
    {
        const auto& sp = getStarterPreset (i);
        list.push_back ({ sp.name, sp.category, true, i, {} });
    }
    const auto dir = userFolder();
    if (dir.isDirectory())
    {
        auto files = dir.findChildFiles (juce::File::findFiles, true, juce::String ("*") + kExtension);
        files.sort();
        for (auto& f : files)
        {
            auto cat = f.getParentDirectory() == dir ? juce::String ("User") : f.getParentDirectory().getFileName();
            list.push_back ({ f.getFileNameWithoutExtension(), cat, false, -1, f });
        }
    }
    current = -1;
    for (int i = 0; i < (int) list.size(); ++i)
        if (list[(size_t) i].name == keepName && list[(size_t) i].factory == keepFactory) current = i;
    if (current < 0 && proc.getCurrentPreset() >= 0) current = proc.getCurrentPreset();
}

juce::StringArray PresetManager::categories() const
{
    juce::StringArray c;
    for (auto& e : list) c.addIfNotAlreadyThere (e.category);
    return c;
}

juce::String PresetManager::currentName() const
{
    if (current >= 0 && current < (int) list.size()) return list[(size_t) current].name;
    return {};
}

juce::String PresetManager::currentCategory() const
{
    if (current >= 0 && current < (int) list.size()) return list[(size_t) current].category;
    return {};
}

bool PresetManager::isModified() const
{
    return current >= 0 && ! loadedValues.empty() && ! same (loadedValues, values());
}

void PresetManager::load (int idx)
{
    if (idx < 0 || idx >= (int) list.size()) return;
    const auto before = capture();
    const auto& e = list[(size_t) idx];
    restoring = true;
    if (e.factory)
        proc.loadStarterPreset (e.factoryIndex);
    else if (auto xml = juce::XmlDocument::parse (e.file))
    {
        if (auto* st = xml->getChildByName (proc.apvts.state.getType()))
            restore (juce::ValueTree::fromXml (*st));
        proc.apvts.state.setProperty ("preset", -1, nullptr);
    }
    restoring = false;
    current = idx;
    proc.apvts.state.setProperty ("presetName", e.name, nullptr);
    proc.apvts.state.setProperty ("presetUser", ! e.factory, nullptr);
    loadedValues = values();
    if (! same (values(), baselineValues)) pushUndo (before);
    baseline = capture(); baselineValues = values();
    pending = false;
}

void PresetManager::step (int delta)
{
    if (list.empty()) return;
    const int n = (int) list.size();
    const int from = current < 0 ? (delta > 0 ? -1 : 0) : current;
    load (((from + delta) % n + n) % n);
}

juce::Result PresetManager::saveUser (const juce::String& rawName, const juce::String& rawCategory)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    auto category = juce::File::createLegalFileName (rawCategory.trim());
    if (name.isEmpty()) return juce::Result::fail ("Give the preset a name");
    if (category.isEmpty()) category = "User";
    auto dir = userFolder().getChildFile (category);
    if (! dir.createDirectory()) return juce::Result::fail ("Can't create " + dir.getFullPathName());
    juce::XmlElement root ("CuzziPreset");
    root.setAttribute ("name", name);
    root.setAttribute ("category", category);
    root.setAttribute ("version", CUZZI_VERSION_STRING);
    root.setAttribute ("product", "Cuzzi Box Vocal Era");
    if (auto st = capture().createXml()) root.addChildElement (st.release());
    const auto f = dir.getChildFile (name + kExtension);
    if (! root.writeTo (f)) return juce::Result::fail ("Can't write " + f.getFullPathName());
    rescan();
    for (int i = 0; i < (int) list.size(); ++i)
        if (! list[(size_t) i].factory && list[(size_t) i].file == f) current = i;
    proc.apvts.state.setProperty ("presetName", name, nullptr);
    proc.apvts.state.setProperty ("presetUser", true, nullptr);
    loadedValues = values();
    return juce::Result::ok();
}

bool PresetManager::deleteUser (int idx)
{
    if (idx < 0 || idx >= (int) list.size() || list[(size_t) idx].factory) return false;
    const bool ok = list[(size_t) idx].file.moveToTrash() || list[(size_t) idx].file.deleteFile();
    if (idx == current) current = -1;
    rescan();
    return ok;
}

//==============================================================================
void PresetManager::selectSlot (int which)
{
    which = juce::jlimit (0, 1, which);
    if (which == slot) return;
    slots[slot] = capture();
    if (! slots[which].isValid()) slots[which] = slots[slot].createCopy();
    pushUndo (slots[slot].createCopy());
    restore (slots[which]);
    slot = which;
    baseline = capture(); baselineValues = values();
    pending = false;
}

void PresetManager::copyToOtherSlot()
{
    slots[1 - slot] = capture();
}

//==============================================================================
void PresetManager::pushUndo (juce::ValueTree t)
{
    undoStack.push_back (std::move (t));
    if (undoStack.size() > kMaxUndo) undoStack.erase (undoStack.begin());
    redoStack.clear();
}

void PresetManager::undo()
{
    tick();
    if (undoStack.empty()) return;
    redoStack.push_back (capture());
    auto t = undoStack.back();
    undoStack.pop_back();
    restore (t);
    baseline = capture(); baselineValues = values();
    pending = false;
}

void PresetManager::redo()
{
    if (redoStack.empty()) return;
    undoStack.push_back (capture());
    auto t = redoStack.back();
    redoStack.pop_back();
    restore (t);
    baseline = capture(); baselineValues = values();
    pending = false;
}

void PresetManager::audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int)
{
    if (restoring) return;
    ++gestures;
    pending = true;
}

void PresetManager::audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int)
{
    if (restoring) return;
    gestures = std::max (0, gestures - 1);
    lastGestureEnd = juce::Time::getMillisecondCounterHiRes();
    pending = true;
}

void PresetManager::tick()
{
    if (! baseline.isValid()) { baseline = capture(); baselineValues = values(); return; }
    const auto now = values();
    if (same (now, baselineValues)) { if (gestures == 0) pending = false; return; }
    if (pending)
    {
        if (gestures > 0 || juce::Time::getMillisecondCounterHiRes() - lastGestureEnd < 250.0) return;
        pushUndo (baseline);
        pending = false;
    }
    baseline = capture();           // automation or a committed edit: new baseline
    baselineValues = now;
}

void PresetManager::noteStateRestored()
{
    baseline = capture(); baselineValues = values();
    undoStack.clear(); redoStack.clear();
    pending = false; gestures = 0;
    slots[0] = slots[1] = {};
    slot = 0;
    const auto name = proc.apvts.state.getProperty ("presetName").toString();
    const bool user = (bool) proc.apvts.state.getProperty ("presetUser", false);
    current = -1;
    for (int i = 0; i < (int) list.size(); ++i)
        if (list[(size_t) i].name == name && list[(size_t) i].factory == ! user) current = i;
    loadedValues = current >= 0 ? values() : std::vector<float> {};
}

//==============================================================================
juce::ValueTree PresetManager::capture() const
{
    auto t = proc.apvts.copyState();
    t.setProperty ("era", proc.getCurrentEra(), nullptr);
    return t;
}

void PresetManager::restore (const juce::ValueTree& t)
{
    const bool was = restoring;
    restoring = true;
    for (auto* p : proc.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            if (isSessionParam (rp->getParameterID())) continue;
            auto child = t.getChildWithProperty ("id", rp->getParameterID());
            if (! child.isValid()) continue;
            const float v = rp->convertTo0to1 ((float) child.getProperty ("value"));
            if (std::abs (v - rp->getValue()) < 1.0e-7f) continue;
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (v);
            rp->endChangeGesture();
        }
    proc.restoreExtraState (t);
    restoring = was;
}

std::vector<float> PresetManager::values() const
{
    std::vector<float> v;
    for (auto* p : proc.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p); rp != nullptr && ! isSessionParam (rp->getParameterID()))
            v.push_back (p->getValue());
    v.push_back ((float) proc.getTuneNoteMask());
    return v;
}

bool PresetManager::same (const std::vector<float>& a, const std::vector<float>& b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::abs (a[i] - b[i]) > 1.0e-6f) return false;
    return true;
}
} // namespace cb
