#include <functional>
#include "SwtdGesture.h"
/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (UNFASSBAR M) */
#include "PluginProcessor.h"
#include "SwtdPresets.h"
#include "PluginEditor.h"
#include "SwtdWelcome.h"
#include <cmath>
#include "SwtdFolder.h"
#include "../common/SwtdReachXml.h"
#include "../dsp/EnvReach.h"

/* the ENV AMOUNT knobs: a project or a preset from before their longer reach is converted when it is read */
static bool isEnvAmount(const juce::String &id) { return id == "vcf_envamt"; }

/* ------------------------------------------------------------------------------- parameters --- */
juce::String umValueText(int i, float v)
{
    char t[48];
    um_value_text(i, v, t, (int)sizeof t);
    return juce::String(t);
}

/* (settings of the instrument, not of the sound: a new program keeps them) */
static bool instrumentParam(int i) { return i >= P_INSTRUMENT; }

juce::AudioProcessorValueTreeState::ParameterLayout UmProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    std::vector<float> def((size_t)UM_NPARAM);
    um_preset_values(0, def.data());          /* (a new instance opens with the INIT PATCH) */
    for (int i = 0; i < UM_NPARAM; i++) {
        const um_param_t *d = um_param_info(i);
        juce::ParameterID id{ d->id, 1 };
        int dv = (int)std::lround(instrumentParam(i) ? (float)d->def : def[(size_t)i]);
        if (d->kind == PK_CHOICE) {
            juce::StringArray ch;
            for (int k = 0; k <= d->max; k++) ch.add(d->choice[k]);
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, d->name, ch, dv));
        } else {
            layout.add(std::make_unique<juce::AudioParameterInt>(id, d->name, d->min, d->max, dv,
                juce::AudioParameterIntAttributes().withStringFromValueFunction([i](int v, int) { return umValueText(i, (float)v); })));
        }
    }
    return layout;
}

UmProcessor::UmProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "UNFASSBARM", createLayout())
{
    for (int i = 0; i < UM_NPARAM; i++) {
        params.push_back(apvts.getParameter(paramId(i)));
        raw.push_back(apvts.getRawParameterValue(paramId(i)));
        sent[i] = -1000.0f;
    }
    for (auto &l : lfoShown) l.store(0);
    for (auto &e : envShown) e.store(0);
    for (auto &w : waveShown) w.store(0);
    engine = um_new(44100.0f);
    program = 0;
    uiScale.store(lastScale());
    uiPalette.store(lastPalette());
    keepLegacyBank();
    loadUserPresets();
    snapshotStored();
    setupRemote();
}

/* the phone remote: the wavetables' start positions and envelope amounts, the filter, both envelopes, the mix,
 * the arpeggiator, glide, ALL OFF and the programs (< >) */
void UmProcessor::setupRemote()
{
    using K = swtd::remote::Kind;
    for (auto [id, label] : {std::pair{"wave1_start", "Wave 1 Start"}, {"wave1_envamt", "Wave 1 Env"}, {"wave1_wm_amt", "Wave 1 Mod"},
                             {"wave2_start", "Wave 2 Start"}, {"wave2_envamt", "Wave 2 Env"}, {"wave2_wm_amt", "Wave 2 Mod"}})
        remote.addParam(id, label, "WAVES");
    for (auto [id, label] : {std::pair{"vcf_cutoff", "Cutoff"}, {"vcf_res", "Resonance"}, {"vcf_envamt", "Env Amount"}, {"vcf_key", "Keytrack"},
                             {"dfilter_cutoff", "D-Filter"}, {"dfilter_res", "D-Filter Res"}})
        remote.addParam(id, label, "FILTER");
    remote.addParam("vcm", "VCM", "FILTER");
    for (auto [id, label] : {std::pair{"vcfenv_a", "F Attack"}, {"vcfenv_d", "F Decay"}, {"vcfenv_s", "F Sustain"}, {"vcfenv_r", "F Release"},
                             {"vcaenv_a", "A Attack"}, {"vcaenv_d", "A Decay"}, {"vcaenv_s", "A Sustain"}, {"vcaenv_r", "A Release"}})
        remote.addParam(id, label, "ENVELOPES");
    for (auto [id, label] : {std::pair{"mix_osc1", "Osc 1"}, {"mix_osc2", "Osc 2"}, {"mix_noise", "Noise"}, {"mix_ring", "Ring"}, {"volume", "Volume"}})
        remote.addParam(id, label, "MIX", K::fader);
    remote.addParam("arp_mode", "Arp", "PERFORM", K::choice);
    remote.addParam("arp_bpm", "Arp Tempo", "PERFORM");
    remote.addParam("glide_rate", "Glide", "PERFORM");
    remote.addParam("unison_detune", "Detune", "PERFORM");
    remote.addParam("lfo1_rate", "LFO 1 Rate", "PERFORM");
    remote.addAction("alloff", "All Off", "PERFORM", [this] { panicRequest = 1; }, K::pad);
    remote.setPresetHooks([this](int d) {
                              const int n = numPatches();
                              if (n > 0)
                                  loadPatch((juce::jlimit(0, n - 1, program) + d + n) % n);
                          },
                          [this] { return getProgramName(program); });
    remote.start();
}


static juce::File settingsFile()
{
    return swtd::folder::of("UNFASSBAR M").getChildFile("settings.xml");
}
float UmProcessor::lastScale()
{
    if (auto xml = juce::XmlDocument::parse(settingsFile())) return (float)juce::jlimit(0.25, 1.2, xml->getDoubleAttribute("uiScale", 0.50));
    return 0.50f;
}
int UmProcessor::lastPalette()
{
    if (auto xml = juce::XmlDocument::parse(settingsFile())) return juce::jlimit(0, 1, xml->getIntAttribute("uiPalette", 0));
    return 0;
}
void UmProcessor::rememberUi(float s, int palette)
{
    juce::XmlElement xml("UNFASSBARMSETTINGS");
    if (auto old = juce::XmlDocument::parse(settingsFile())) xml = *old;
    xml.setAttribute("uiScale", (double)juce::jlimit(0.25f, 1.2f, s));
    xml.setAttribute("uiPalette", palette);
    settingsFile().getParentDirectory().createDirectory();
    xml.writeTo(settingsFile());
}

UmProcessor::~UmProcessor() { um_free(engine); }

bool UmProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void UmProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    const juce::ScopedLock sl(stateLock);
    scratch.assign((size_t)juce::jmax(samplesPerBlock, 4096), 0.0f);
    um_set_rate(engine, (float)sampleRate);
    for (int i = 0; i < UM_NPARAM; i++) sent[i] = -1000.0f;
    sendParams(true);
    std::fill(std::begin(mpeHeld), std::end(mpeHeld), 0);   /* (a lost note-off must not switch MPE on later) */
}

void UmProcessor::sendParams(bool all)
{
    for (int i = 0; i < UM_NPARAM; i++) {
        float v = raw[(size_t)i]->load();
        if (all || v != sent[i]) { um_param(engine, i, v); sent[i] = v; }
    }
}

void UmProcessor::setValue(int i, float v)
{
    auto *p = params[(size_t)i];
    p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(um_param_min(i), um_param_max(i), std::round(v))));
}
void UmProcessor::setValueGesture(int i, float v)
{
    auto *p = params[(size_t)i];
    swtd::gestureBegin(p);
    setValue(i, v);
    swtd::gestureEnd(p);
}

void UmProcessor::uiNote(int note, float vel)
{
    const juce::SpinLock::ScopedLockType sl(uiLock);
    if (uiEvents.size() < 128) uiEvents.push_back({ note, vel });
}

/* ------------------------------------------------------------------------------------ MIDI --- */
void UmProcessor::handleMidi(const juce::MidiMessage &m)
{
    /* a learned CC comes first (the fixed CCs below skip it); an MPE note's own CCs stay the note's */
    if (midiLearn.handle(m, *this, mpeOn && m.getChannel() >= 2))
        return;
    const int ch = m.getChannel();
    /* MPE switches itself on: the controller's MPE message (RPN 6 on channel 1), or notes held on two member
       channels (2..16) at once */
    if (ch >= 1 && ch <= 16) {
        if (m.isController()) {
            const int c = m.getControllerNumber(), v = m.getControllerValue();
            if (c == 101) mpeRpn[ch][0] = v;
            else if (c == 100) mpeRpn[ch][1] = v;
            else if (c == 6 && ch == 1 && mpeRpn[1][0] == 0 && mpeRpn[1][1] == 6) mpeOn = v > 0;
        } else if (ch >= 2 && m.isNoteOn()) {
            for (int c = 2; c <= 16; c++) if (c != ch && mpeHeld[c] > 0) mpeOn = true;
            mpeHeld[ch]++;
        } else if (ch >= 2 && m.isNoteOff() && mpeHeld[ch] > 0) mpeHeld[ch]--;
    }
    um_mpe(engine, mpeOn.load() ? 1 : 0);
    if (m.isNoteOn()) { um_note_on_ch(engine, m.getNoteNumber(), m.getFloatVelocity(), ch); midiActivity.store(1); }
    else if (m.isNoteOff()) um_note_off(engine, m.getNoteNumber());
    else if (m.isPitchWheel()) um_bend_ch(engine, (float)(m.getPitchWheelValue() - 8192) / 8192.0f, ch);
    else if (m.isChannelPressure()) um_pressure_ch(engine, (float)m.getChannelPressureValue() / 127.0f, ch);
    else if (m.isAftertouch()) um_pressure(engine, (float)m.getAfterTouchValue() / 127.0f);
    else if (m.isController()) {
        int cc = m.getControllerNumber(), v = m.getControllerValue();
        if (cc == 1) um_modwheel(engine, (float)v / 127.0f);
        else if (cc == 2) um_breath(engine, (float)v / 127.0f);
        else if (cc == 64) um_sustain(engine, v >= 64);
        else if (cc == 74 && mpeOn.load() && ch >= 2) um_slide(engine, ch, mpeSlide.map((float)v / 127.0f));   /* (MPE slide: that note's) */
        else if (cc == 74) um_brightness(engine, (float)v / 127.0f);   /* (around the cutoff knob: never holds it) */
        else if (cc == 121) { um_bend(engine, 0); um_modwheel(engine, 0); um_pressure(engine, 0); um_brightness(engine, 0.5f); um_sustain(engine, 0); }
        else if (cc == 120 || cc == 123) um_all_off(engine);
    } else if (m.isAllNotesOff()) um_all_off(engine);
}

void UmProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const juce::ScopedTryLock sl(stateLock);
    int n = buffer.getNumSamples();
    if (!sl.isLocked()) { buffer.clear(); return; }
    sendParams(false);
    um_offline(engine, isNonRealtime() ? 1 : 0);
    if (panicRequest.exchange(0)) um_all_off(engine);
    double bpm = 0, ppq = 0; bool playing = false;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
            playing = pos->getIsPlaying();
        }
    hostBpm = bpm;
    um_transport(engine, bpm, ppq, playing ? 1 : 0);
    {
        const juce::SpinLock::ScopedTryLockType ul(uiLock);
        if (ul.isLocked()) {
            for (auto &e : uiEvents) { if (e.vel > 0) um_note_on(engine, e.note, e.vel); else um_note_off(engine, e.note); }
            uiEvents.clear();
        }
    }
    float *l = buffer.getWritePointer(0);
    float *r = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    if (!r) { if (scratch.size() < (size_t)n) scratch.resize((size_t)n); r = scratch.data(); }
    int pos = 0;
    for (const auto meta : midi) {
        int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > pos) { um_render(engine, l + pos, r + pos, at - pos); pos = at; }
        handleMidi(meta.getMessage());
    }
    if (pos < n) um_render(engine, l + pos, r + pos, n - pos);
    if (buffer.getNumChannels() == 1) for (int i = 0; i < n; i++) l[i] = 0.5f * (l[i] + r[i]);
    for (int c = 2; c < buffer.getNumChannels(); c++) buffer.clear(c, 0, n);
    meter.store(um_level(engine));
    voices.store(um_active(engine));
    arpStep.store(um_arp_step(engine));
    for (int k = 0; k < UM_NLFO; k++) lfoShown[k].store(um_lfo_now(engine, k));
    for (int k = 0; k < 4; k++) envShown[k].store(um_env_now(engine, k));
    for (int k = 0; k < 2; k++) waveShown[k].store(um_wave_now(engine, k));
}

/* -------------------------------------------------------------------------------- programs --- */
void UmProcessor::programValues(int index, std::vector<float> &v)
{
    v.resize((size_t)UM_NPARAM);
    if (index < UM_NPRESETS) um_preset_values(index, v.data());
    else if (index - UM_NPRESETS < (int)userPresets.size()) v = userPresets[(size_t)(index - UM_NPRESETS)].v;
    else um_preset_values(0, v.data());
}

juce::String UmProcessor::programCategory(int index) const
{
    if (index >= 0 && index < UM_NPRESETS) return UM_PRESETS[index].category;
    return "User";
}

void UmProcessor::setCurrentProgram(int index)
{
    /* from the host: the program it already shows is no change (it echoes its own value back, after a state too) */
    if (index < 0 || index >= UM_NPRESETS || index == getCurrentProgram()) return;
    loadPatch(index);
}

void UmProcessor::loadPatch(int index)
{
    if (index < 0 || index >= numPatches()) return;
    program = index;
    if (index < UM_NPRESETS) hostProgram = index;
    comparing = false;
    std::vector<float> v;
    programValues(index, v);
    for (int i = 0; i < UM_NPARAM; i++) {
        if (instrumentParam(i)) continue;
        auto *p = params[(size_t)i];
        p->setValueNotifyingHost(p->convertTo0to1(v[(size_t)i]));
    }
    snapshotStored();
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

void UmProcessor::snapshotStored()
{
    stored.resize((size_t)UM_NPARAM);
    for (int i = 0; i < UM_NPARAM; i++) stored[(size_t)i] = value(i);
}

bool UmProcessor::edited() const
{
    if (stored.size() != (size_t)UM_NPARAM) return false;
    for (int i = 0; i < P_INSTRUMENT; i++) if (std::abs(value(i) - stored[(size_t)i]) > 0.25f) return true;
    return false;
}

void UmProcessor::toggleCompare()
{
    auto put = [this](int i, float v) { if (std::abs(value(i) - v) > 0.25f) setValueGesture(i, v); };   /* (only what differs, each told to the host as one move) */
    if (!comparing) {
        edits.resize((size_t)UM_NPARAM);
        for (int i = 0; i < UM_NPARAM; i++) edits[(size_t)i] = value(i);
        for (int i = 0; i < P_INSTRUMENT; i++) put(i, stored[(size_t)i]);
        comparing = true;
    } else {
        for (int i = 0; i < P_INSTRUMENT; i++) put(i, edits[(size_t)i]);
        comparing = false;
    }
}

const juce::String UmProcessor::getProgramName(int index)
{
    if (index >= 0 && index < UM_NPRESETS) return UM_PRESETS[index].name;
    if (index >= UM_NPRESETS && index < numPatches()) return userPresets[(size_t)(index - UM_NPRESETS)].name;
    return {};
}

juce::File UmProcessor::presetFolder()
{
    return swtd::folder::of("UNFASSBAR M").getChildFile("Sounds");
}

/* sounds saved by 0.1.x: the cutoff's scale moved (50 is now C6, as on the hardware), PLAY got MONO RETRIG and MONO
   LEGATO, the LFO lost SAW (a triangle at full symmetry is one) */
static constexpr int SOUND_VERSION = 2;
static void upgradeSound(int from, const std::function<bool(int, float &)> &get, const std::function<void(int, float)> &set)
{
    if (from >= 2) return;
    float x;
    if (get(P_CUTOFF, x)) set(P_CUTOFF, juce::jmax(0.0f, x - 22.0f));
    if (get(P_PLAYMODE, x)) set(P_PLAYMODE, x >= 1.5f ? (float)PM_UNISON : x >= 0.5f ? (float)PM_LEGATO : (float)PM_POLY);
    for (int l = 0; l < UM_NLFO; l++)
        if (get(P_LFO(l, 1), x)) {
            int sh = (int)std::lround(x);
            if (sh == 3) { set(P_LFO(l, 1), (float)LS_TRI); set(P_LFO(l, 4), -64.0f); }
            else if (sh >= 4) set(P_LFO(l, 1), (float)(sh - 1));
        }
}

/* the factory is now the INIT PATCH and three SIGNATURE sounds; a player who had the plugin before keeps the old bank,
 * written once as their own into the Legacy folder (new players start without it). Their own are never touched. */
void UmProcessor::keepLegacyBank()
{
    bool usedBefore = settingsFile().existsAsFile() || presetFolder().getParentDirectory().isDirectory();
    if (!welcome::firstRun("UNFASSBAR M", usedBefore))
        return;
    auto folder = presetFolder().getChildFile("Legacy");
    if (!folder.createDirectory())
        return;
    std::vector<float> v((size_t)UM_NPARAM);
    for (int k = 0; k < UM_NLEGACY; k++) {
        um_legacy_values(k, v.data());
        juce::XmlElement xml("UNFASSBARMSOUND");
        xml.setAttribute("name", juce::String(UM_LEGACY[k].name));
        xml.setAttribute("version", 1);
        swtd::reach::mark(xml);
        for (int i = 0; i < P_INSTRUMENT; i++) xml.setAttribute(um_param_info(i)->id, (double)v[(size_t)i]);
        auto f = folder.getChildFile(juce::String(k + 1).paddedLeft('0', 3) + " " + juce::File::createLegalFileName(UM_LEGACY[k].name) + ".unfassbar");
        if (!f.existsAsFile())
            xml.writeTo(f);
    }
}

void UmProcessor::loadUserPresets()
{
    userPresets.clear();
    userCategories.clear();
    /* every subfolder is a category (Bass, Pads ...); loose files first, the old bank (Legacy) last */
    auto files = swtd::presets::files(presetFolder(), "*.unfassbar");
    std::vector<float> def((size_t)UM_NPARAM);
    um_preset_values(0, def.data());
    for (auto &f : files)
        if (auto xml = swtd::reach::upgraded(juce::XmlDocument::parse(f), ENV_REACH, isEnvAmount)) {
            if (!xml->hasTagName("UNFASSBARMSOUND")) continue;
            UserPreset u;
            u.name = xml->getStringAttribute("name", f.getFileNameWithoutExtension());
            u.v.resize((size_t)UM_NPARAM);
            /* (by the parameters' ids: a later version's new parameters take INIT's values) */
            for (int i = 0; i < UM_NPARAM; i++)
                u.v[(size_t)i] = juce::jlimit(um_param_min(i), um_param_max(i), (float)xml->getDoubleAttribute(um_param_info(i)->id, def[(size_t)i]));
            upgradeSound(xml->getIntAttribute("version", 1),
                         [&](int p, float &v) { if (!xml->hasAttribute(um_param_info(p)->id)) return false; v = u.v[(size_t)p]; return true; },
                         [&](int p, float v) { u.v[(size_t)p] = juce::jlimit(um_param_min(p), um_param_max(p), v); });
            userPresets.push_back(std::move(u));
            userCategories.push_back(swtd::presets::categoryOf(f, presetFolder()));
        }
}

int UmProcessor::savePreset(const juce::String &name)
{
    auto clean = name.trim().toUpperCase().substring(0, 16);
    if (clean.isEmpty()) return -1;
    juce::XmlElement xml("UNFASSBARMSOUND");
    xml.setAttribute("name", clean);
    xml.setAttribute("version", SOUND_VERSION);
    swtd::reach::mark(xml);
    for (int i = 0; i < P_INSTRUMENT; i++) xml.setAttribute(um_param_info(i)->id, (double)value(i));
    auto folder = presetFolder();
    folder.createDirectory();
    if (!xml.writeTo(folder.getChildFile(juce::File::createLegalFileName(clean) + ".unfassbar"))) return -1;
    loadUserPresets();
    for (size_t i = 0; i < userPresets.size(); i++)
        if (userPresets[i].name == clean) {
            program = UM_NPRESETS + (int)i;
            comparing = false;
            snapshotStored();
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
            return program;
        }
    return -1;
}

/* ----------------------------------------------------------------------------------- state --- */
void UmProcessor::getStateInformation(juce::MemoryBlock &dest)
{
    auto state = apvts.copyState();
    mpeSlide.save(state);
    midiLearn.save(state, *this);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    xml->setAttribute("program", program);
    xml->setAttribute("hostProgram", hostProgram);
    xml->setAttribute("patchName", patchName(program));
    xml->setAttribute("uiScale", (double)uiScale.load());
    xml->setAttribute("mpe", mpeOn.load());
    xml->setAttribute("uiPalette", uiPalette.load());
    xml->setAttribute("soundVersion", SOUND_VERSION);
    swtd::reach::mark(*xml);
    copyXmlToBinary(*xml, dest);
}

void UmProcessor::setStateInformation(const void *data, int size)
{
    std::unique_ptr<juce::XmlElement> xml(swtd::reach::upgraded(getXmlFromBinary(data, size), ENV_REACH, isEnvAmount));
    if (!xml || !xml->hasTagName(apvts.state.getType())) return;
    program = juce::jlimit(0, numPatches() - 1, xml->getIntAttribute("program", 1));
    mpeOn.store(xml->getBoolAttribute("mpe", false));
    hostProgram = juce::jlimit(0, UM_NPRESETS - 1, xml->getIntAttribute("hostProgram", program < UM_NPRESETS ? program : 0));
    if (program < UM_NPRESETS) hostProgram = program;
    /* a user patch: found by its name (the folder may have changed since) */
    auto savedName = xml->getStringAttribute("patchName");
    if (savedName.isNotEmpty() && program >= UM_NPRESETS && patchName(program) != savedName)
        for (int i = UM_NPRESETS; i < numPatches(); i++)
            if (patchName(i) == savedName) { program = i; break; }
    uiScale.store((float)juce::jlimit(0.25, 1.2, xml->getDoubleAttribute("uiScale", (double)lastScale())));
    uiPalette.store(juce::jlimit(0, 1, xml->getIntAttribute("uiPalette", lastPalette())));
    {
        auto param = [&](int p) -> juce::XmlElement * {
            for (auto *e : xml->getChildWithTagNameIterator("PARAM")) if (e->getStringAttribute("id") == um_param_info(p)->id) return e;
            return nullptr;
        };
        upgradeSound(xml->getIntAttribute("soundVersion", 1),
                     [&](int p, float &v) { auto *e = param(p); if (!e) return false; v = (float)e->getDoubleAttribute("value"); return true; },
                     [&](int p, float v) { if (auto *e = param(p)) e->setAttribute("value", (double)v); });
    }
    auto mlState = juce::ValueTree::fromXml(*xml);
    mpeSlide.load(mlState);
    midiLearn.load(mlState, *this);
    apvts.replaceState(mlState);
    comparing = false;
    std::vector<float> v;
    programValues(program, v);
    stored = v;
}

namespace { struct UiKeep {
    juce::SharedResourcePointer<um_ui::UiResources> r0;
};

} // namespace

juce::AudioProcessorEditor *UmProcessor::createEditor() {
    /* the drawn panel (knobs, keys, textures) kept while the plugin is loaded, not only while a window is open:
       closing and opening the editor draws nothing again (freed with this instance, on the message thread) */
    if (!uiKeep) uiKeep = std::make_shared<UiKeep>(); return new UmEditor(*this); }

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new UmProcessor(); }
