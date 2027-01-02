/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ULIS-DMNA) */
/* HERRIN (formerly ULIS-DMNA) as a plugin (VST3, AU on the Mac, LV2 and VST3 on Linux) and a standalone app: the engine (dsp/ulis.h),
 * its parameters for the host (automation, MIDI learn through the host, saved with the project), the factory sounds
 * as the host's programs, MIDI in, an audio input for the EXT knob (a side chain), the user's own presets. */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../common/SwtdSlide.h"
#include <atomic>
#include <memory>
#include "../common/SwtdGlide.h"
#include "ulis.h"
#include "SwtdMidiLearn.h"
#include "presets.h"
#include "SwtdRemote.h"

class UdProcessor : public juce::AudioProcessor, public swtd::MidiLearnHost
{
public:
    swtd::MidiLearn midiLearn;                   /* the plugin's own MIDI learn (saved with the project) */
    swtd::MidiLearn &getMidiLearn() override { return midiLearn; }
    UdProcessor();
    ~UdProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "HERRIN"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    /* the host sees the factory patches only: its program list keeps its length when the user writes a patch
       (a longer list than the host knows made it pull the patch back to the last factory one) */
    int getNumPrograms() override { return UD_NPRESETS; }
    int getCurrentProgram() override { return program < UD_NPRESETS ? program : hostProgram; }
    void setCurrentProgram(int index) override;
    /* all patches, the user's too (the panel's list) */
    int numPatches() const { return UD_NPRESETS + (int)userPresets.size(); }
    int currentPatch() const { return program; }
    juce::String patchName(int index) { return getProgramName(index); }
    void loadPatch(int index);
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}

    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    /* the user's own sounds (SAVE): files in Documents/HERRIN/Presets, after the factory ones */
    struct UserPreset { juce::String name; std::vector<float> v; };
    std::vector<UserPreset> userPresets;
    std::vector<juce::String> userCategories;   /* the subfolder each one is in ("" = none) */
    static juce::File presetFolder();
    void loadUserPresets();
    void keepLegacyBank();
    int savePreset(const juce::String &name);
    /* SHIFT + the module buttons: copy the edited module to the other one, or swap the two */
    void copyModule(int from);
    void swapModules();

    juce::AudioProcessorValueTreeState apvts;
    static juce::String paramId(int i) { return "p" + juce::String(i); }
    static constexpr int P_VLIMIT = UD_NPARAM;   /* VOICE LIMIT, behind the patch's own parameters: the instrument's, kept with the project */
    juce::RangedAudioParameter *param(int i) const { return params[(size_t)i]; }
    juce::String valueText(int i, float v) const;   /* as the panel shows it, with the switches it hangs on */
    float value(int i) const { auto *p = params[(size_t)i]; return p->convertFrom0to1(p->getValue()); }
    void setValue(int i, float v);

    std::atomic<int> panicRequest{0};
    std::atomic<bool> mpeOn{false};           /* MPE: each note its own bend, pressure and slide (saved with the project) */
    swtd::MpeSlide mpeSlide;                     /* MPE slide: UP ONLY / AROUND KNOB / OFF, its depth (saved with the project) */
    int mpeHeld[17] = {}, mpeRpn[17][2] = {};   /* (MPE detection) */
    std::atomic<float> uiScale{0.62f};        /* the window's size (the panel's scale), saved with the project */
    static float lastScale();
    static void rememberScale(float s);
    static void moveFromFormerName();
    juce::MidiKeyboardState keyboardState;

    /* for the panel (written each block) */
    std::atomic<int> voiceNote[2][4];
    std::atomic<float> env1[2], env2[2], lfo1[2], lfo2[2], meter[2];
    std::atomic<float> tempo{120.0f};
    std::atomic<int> midiActivity{0};

private:
    ud_t *engine = nullptr;
    std::vector<juce::RangedAudioParameter *> params;
    std::vector<std::atomic<float> *> raw;
    float sent[UD_NPARAM];
    std::vector<float> inL, inR, tmp;   /* processBlock's own room (made in prepareToPlay, not in every block) */
    swtd::Glide glide;                       /* knobs on their way: no steps, no clicks */
    int program = 0, hostProgram = 0;
    juce::CriticalSection stateLock;
    std::shared_ptr<void> ui;   /* (the panel's art, held while the plugin is loaded: see UiResources) */
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleMidi(const juce::MidiMessage &m);
    void sendParams(bool all);

public:
    /* the phone remote (swtd-remote/): the main controls from a phone on the Wi-Fi */
    swtd::remote::Remote remote{"HERRIN", juce::Colour(0xffd9b26a), this};

private:
    void setupRemote();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UdProcessor)
};
