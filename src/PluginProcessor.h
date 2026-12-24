/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (UNFASSBAR M) */
/* UNFASSBAR M as a plugin (VST3; AU on the Mac; LV2 on Linux) and a standalone app: the engine (dsp/um.h), its
 * parameters for the host (automation, MIDI learn through the host, saved with the project), the factory sounds as
 * the host's programs, MIDI in (CC 74 moves the cutoff around the knob), the host's tempo, the user's own sounds,
 * COMPARE. */
#pragma once
#include <memory>
#include <juce_audio_utils/juce_audio_utils.h>
#include "../common/SwtdSlide.h"
#include <atomic>
#include "um.h"
#include "SwtdMidiLearn.h"
#include "presets.h"
#include "SwtdRemote.h"

class UmProcessor : public juce::AudioProcessor, public swtd::MidiLearnHost
{
public:
    std::shared_ptr<void> uiKeep;   /* (the editor's drawn parts, see createEditor) */
private:
public:
    swtd::MidiLearn midiLearn;                   /* the plugin's own MIDI learn (saved with the project) */
    swtd::MidiLearn &getMidiLearn() override { return midiLearn; }
    UmProcessor();
    ~UmProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "UNFASSBAR M"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    /* the host sees the factory patches only: its program list keeps its length when the user writes a patch
       (a longer list than the host knows made it pull the patch back to the last factory one) */
    int getNumPrograms() override { return UM_NPRESETS; }
    int getCurrentProgram() override { return program < UM_NPRESETS ? program : hostProgram; }
    void setCurrentProgram(int index) override;
    /* all patches, the user's too (the panel's list) */
    int numPatches() const { return UM_NPRESETS + (int)userPresets.size(); }
    int currentPatch() const { return program; }
    juce::String patchName(int index) { return getProgramName(index); }
    void loadPatch(int index);
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}

    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    /* the user's own sounds: files in Documents/UNFASSBAR M/Sounds, after the factory ones */
    struct UserPreset { juce::String name; std::vector<float> v; };
    std::vector<UserPreset> userPresets;
    std::vector<juce::String> userCategories;   /* the subfolder each one is in ("" = none) */
    static juce::File presetFolder();
    void loadUserPresets();
    void keepLegacyBank();
    int savePreset(const juce::String &name);
    void programValues(int index, std::vector<float> &v);
    juce::String programCategory(int index) const;
    /* COMPARE: the sound as it was stored, against the one being edited */
    bool comparing = false;
    void toggleCompare();
    bool edited() const;

    juce::AudioProcessorValueTreeState apvts;
    static juce::String paramId(int i) { return um_param_info(i)->id; }
    juce::RangedAudioParameter *param(int i) const { return params[(size_t)i]; }
    float value(int i) const { auto *p = params[(size_t)i]; return p->convertFrom0to1(p->getValue()); }
    void setValue(int i, float v);
    void setValueGesture(int i, float v);     /* (with the host told: a click, a step) */

    std::atomic<int> panicRequest{0};
    std::atomic<bool> mpeOn{false};            /* MPE: each note its own bend, pressure and slide (saved with the project) */
    swtd::MpeSlide mpeSlide;                     /* MPE slide: UP ONLY / AROUND KNOB / OFF, its depth (saved with the project) */
    int mpeHeld[17] = {}, mpeRpn[17][2] = {};   /* (MPE detection) */
    std::atomic<float> uiScale{0.5f};          /* the window's size, saved with the project and for the next one */
    std::atomic<int> uiPalette{0};             /* the fader page instead of the panel */
    static float lastScale();
    static int lastPalette();
    static void rememberUi(float s, int palette);

    /* the editor's own playing (the standalone's keys): queued, played in the next block */
    void uiNote(int note, float vel);          /* vel 0: off */

    /* for the panel (written each block) */
    std::atomic<float> meter{0.0f};
    std::atomic<int> voices{0}, arpStep{-1}, midiActivity{0};
    std::atomic<float> lfoShown[UM_NLFO], envShown[4], waveShown[2];
    double hostBpm = 0;

private:
    um_t *engine = nullptr;
    std::vector<juce::RangedAudioParameter *> params;
    std::vector<std::atomic<float> *> raw;
    float sent[UM_NPARAM];
    std::vector<float> scratch, stored, edits;
    int program = 1, hostProgram = 1;
    juce::CriticalSection stateLock;
    juce::SpinLock uiLock;
    struct UiEvent { int note; float vel; };
    std::vector<UiEvent> uiEvents;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleMidi(const juce::MidiMessage &m);
    void sendParams(bool all);
    void snapshotStored();

public:
    /* the phone remote (swtd-remote/): the main controls from a phone on the Wi-Fi */
    swtd::remote::Remote remote{"UNFASSBAR M", juce::Colour(0xffe8382f), this};

private:
    void setupRemote();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UmProcessor)
};
