/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ULIS-DMNA) */
#include "PluginProcessor.h"
#include "SwtdPresets.h"
#include "PluginEditor.h"
#include "SwtdWelcome.h"
#include <cmath>
#include "SwtdFolder.h"
#include "../common/SwtdReachXml.h"
#include "../dsp/EnvReach.h"

/* the ENV AMOUNT knobs: a project or a preset from before their longer reach is converted when it is read */
static bool isEnvAmount(const juce::String &id) { return id == UdProcessor::paramId(P1(MP_F_ENV)) || id == UdProcessor::paramId(P2(MP_F_ENV)); }

/* ------------------------------------------------------------------------------- parameters --- */
juce::String udValueText(int i, float v)
{
    char t[40];
    ud_value_text(i, v, t, (int)sizeof t);
    return juce::String(t);
}

juce::String UdProcessor::valueText(int i, float v) const
{
    if (i == P_VLIMIT) return v > (float)UD_VOICES - 0.5f ? juce::String("OFF") : juce::String((int)std::lround(v));
    char t[40];
    if (raw.empty()) { ud_value_text(i, v, t, (int)sizeof t); return juce::String(t); }
    std::vector<float> all(raw.size());
    for (size_t k = 0; k < raw.size(); k++) all[k] = raw[k]->load();
    ud_value_text_ex(i, v, all.data(), t, (int)sizeof t);
    return juce::String(t);
}

juce::AudioProcessorValueTreeState::ParameterLayout UdProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    std::vector<float> def((size_t)UD_NPARAM);
    ud_preset_values(0, def.data());
    for (int i = 0; i < UD_NPARAM; i++) {
        const ud_param_t *d = ud_param_info(i);
        juce::ParameterID id{ paramId(i), 1 };
        if (d->kind == PK_CHOICE) {
            juce::StringArray ch;
            for (int k = 0; k < d->count; k++) ch.add(d->choice[k]);
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, d->name, ch, (int)def[(size_t)i]));
        } else if (d->kind == PK_SWITCH) {
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, d->name, juce::StringArray{ "OFF", "ON" }, def[(size_t)i] > 0.5f ? 1 : 0));
        } else {
            layout.add(std::make_unique<juce::AudioParameterFloat>(
                id, d->name, juce::NormalisableRange<float>(0.0f, 1.0f), def[(size_t)i],
                juce::AudioParameterFloatAttributes().withStringFromValueFunction([this, i](float v, int) { return valueText(i, v); })));
        }
    }
    /* VOICE LIMIT (not part of a sound: kept with the project; at the end of the list, so older projects and automation stay) */
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{ "voice_limit", 1 }, "Voice Limit", 1, UD_VOICES, UD_VOICES,
                                                         juce::AudioParameterIntAttributes().withStringFromValueFunction(
                                                             [](int v, int) { return v >= UD_VOICES ? juce::String("Off") : juce::String(v); })));
    return layout;
}

UdProcessor::UdProcessor()
    : AudioProcessor(BusesProperties()
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)
                         .withInput("EXT In", juce::AudioChannelSet::stereo(), false)),
      apvts(*this, nullptr, "ULISDMNA", createLayout())
{
    for (int i = 0; i < UD_NPARAM; i++) {
        params.push_back(apvts.getParameter(paramId(i)));
        raw.push_back(apvts.getRawParameterValue(paramId(i)));
        sent[i] = -1.0f;
    }
    params.push_back(apvts.getParameter("voice_limit"));   /* (P_VLIMIT) */
    for (int m = 0; m < 2; m++) {
        for (int k = 0; k < 4; k++) voiceNote[m][k].store(-1);
        env1[m].store(0); env2[m].store(0); lfo1[m].store(0); lfo2[m].store(0); meter[m].store(0);
    }
    engine = ud_new(44100.0f);
    ui = std::make_shared<juce::SharedResourcePointer<ud_ui::UiResources>>();   /* (the hide drawn now, in the background) */
    moveFromFormerName();
    uiScale.store(lastScale());
    keepLegacyBank();
    loadUserPresets();
    setupRemote();
}

/* the phone remote: part 1's filter, envelopes and voice, the delay and reverb, the arpeggiator, ALL OFF and the
 * presets (< >) */
void UdProcessor::setupRemote()
{
    using K = swtd::remote::Kind;
    auto p1 = [](int mp) { return paramId(P_PART1 + mp); };
    for (auto [p, label] : {std::pair{(int)MP_CUTOFF, "Cutoff"}, {(int)MP_RES, "Resonance"}, {(int)MP_F_ENV, "Env Amount"}, {(int)MP_F_LFO, "LFO Amount"},
                            {(int)MP_KTRK, "Keytrack"}, {(int)MP_F_OSC2, "Osc 2 > Filter"}})
        remote.addParam(p1(p), label, "FILTER");
    for (auto [p, label] : {std::pair{(int)MP_E1_A, "F Attack"}, {(int)MP_E1_D, "F Decay"}, {(int)MP_E1_S, "F Sustain"}, {(int)MP_E1_R, "F Release"},
                            {(int)MP_E2_A, "A Attack"}, {(int)MP_E2_D, "A Decay"}, {(int)MP_E2_S, "A Sustain"}, {(int)MP_E2_R, "A Release"}})
        remote.addParam(p1(p), label, "ENVELOPES");
    for (auto [p, label] : {std::pair{(int)MP_MX_O1, "Osc 1"}, {(int)MP_MX_O2, "Osc 2"}, {(int)MP_DETUNE, "Detune"}, {(int)MP_WAVEPWM, "Wave / PWM"},
                            {(int)MP_L1_RATE, "LFO 1 Rate"}, {(int)MP_PORTA, "Portamento"}})
        remote.addParam(p1(p), label, "VOICE");
    for (auto [p, label] : {std::pair{(int)P_FX_BAL, "FX Balance"}, {(int)P_DL_FB, "Delay Fb"}, {(int)P_RV_SIZE, "Reverb Size"}, {(int)P_RV_DAMP, "Rev Damp"},
                            {(int)P_TEMPO, "Tempo"}, {(int)P_VOLUME, "Volume"}})
        remote.addParam(paramId(p), label, "PERFORM");
    remote.addParam(p1(MP_A_ON), "Arp", "PERFORM", K::toggle);
    remote.addParam(p1(MP_A_HOLD), "Arp Hold", "PERFORM", K::toggle);
    remote.addAction("alloff", "All Off", "PERFORM", [this] { panicRequest = 1; }, K::pad);
    remote.setPresetHooks([this](int d) {
                              const int n = numPatches();
                              if (n > 0)
                                  loadPatch((juce::jlimit(0, n - 1, program) + d + n) % n);
                          },
                          [this] { return getProgramName(program); });
    remote.start();
}


/* (the plugin was called ULIS-DMNA: its folder in the documents, the user's presets and settings, moved over once) */
void UdProcessor::moveFromFormerName()
{
    auto oldDir = swtd::folder::of("ULIS-DMNA"), newDir = swtd::folder::of("HERRIN");
    if (oldDir.isDirectory() && !newDir.exists()) oldDir.copyDirectoryTo(newDir);
}

static juce::File settingsFile()
{
    return swtd::folder::of("HERRIN").getChildFile("settings.xml");
}
float UdProcessor::lastScale()
{
    if (auto xml = juce::XmlDocument::parse(settingsFile()))
        return (float)juce::jlimit(0.4, 1.5, xml->getDoubleAttribute("uiScale", 0.62));
    return 0.62f;
}
void UdProcessor::rememberScale(float s)
{
    juce::XmlElement xml("ULISSETTINGS");
    if (auto old = juce::XmlDocument::parse(settingsFile())) xml = *old;
    xml.setAttribute("uiScale", (double)juce::jlimit(0.4f, 1.5f, s));
    settingsFile().getParentDirectory().createDirectory();
    xml.writeTo(settingsFile());
}

UdProcessor::~UdProcessor() { ud_free(engine); }

bool UdProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    auto in = layouts.getMainInputChannelSet();
    return in.isDisabled() || in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void UdProcessor::prepareToPlay(double sampleRate, int blockSize)
{
    const juce::ScopedLock sl(stateLock);
    for (auto *v : {&inL, &inR, &tmp}) v->reserve((size_t)juce::jmax(blockSize, 8192));
    glide.prepare(sampleRate, params);
    ud_set_rate(engine, (float)sampleRate);
    for (int i = 0; i < UD_NPARAM; i++) sent[i] = -1.0f;
    sendParams(true);
    keyboardState.reset();
    std::fill(std::begin(mpeHeld), std::end(mpeHeld), 0);   /* (a lost note-off must not switch MPE on later) */
}

void UdProcessor::sendParams(bool all)
{
    for (int i = 0; i < UD_NPARAM; i++) {
        float v = raw[(size_t)i]->load();
        if (all || v != sent[i]) { if (!glide.to(i, v, all)) ud_param(engine, i, v); sent[i] = v; }
    }
    glide.settle([&](int i, float v) { ud_param(engine, i, v); });
}

void UdProcessor::setValue(int i, float v)
{
    auto *p = params[(size_t)i];
    if (i == P_VLIMIT) { p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(1.0f, (float)UD_VOICES, v))); return; }
    p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(0.0f, ud_param_max(i), v)));
}

/* ------------------------------------------------------------------------------------ MIDI --- */
void UdProcessor::handleMidi(const juce::MidiMessage &m)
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
    ud_mpe(engine, mpeOn.load() ? 1 : 0);
    ud_voice_limit(engine, (int)std::lround(apvts.getRawParameterValue("voice_limit")->load()));
    if (m.isNoteOn()) { ud_note_on_ch(engine, m.getNoteNumber(), m.getFloatVelocity(), ch); midiActivity.store(1); }
    else if (m.isNoteOff()) ud_note_off(engine, m.getNoteNumber());
    else if (m.isPitchWheel()) ud_bend_ch(engine, (float)(m.getPitchWheelValue() - 8192) / 8192.0f, ch);
    else if (m.isChannelPressure()) ud_pressure_ch(engine, (float)m.getChannelPressureValue() / 127.0f, ch);
    else if (m.isAftertouch()) ud_pressure(engine, (float)m.getAfterTouchValue() / 127.0f);
    else if (m.isController()) {
        int cc = m.getControllerNumber(), v = m.getControllerValue();
        if (cc == 1) ud_modwheel(engine, (float)v / 127.0f);
        else if (cc == 11) ud_expression(engine, (float)v / 127.0f);
        else if (cc == 64 || cc == 121) ud_sustain(engine, cc == 64 && v >= 64);   /* (121: all controllers back - the pedal is up) */
        else if (cc == 74 && mpeOn.load() && ch >= 2) ud_slide(engine, ch, mpeSlide.map((float)v / 127.0f));   /* (MPE slide: that note's) */
        else if (cc == 74) ud_brightness(engine, (float)v / 127.0f);   /* (around the CUTOFF knob: never holds it) */
        else if (cc == 120 || cc == 123) ud_all_off(engine);
    } else if (m.isAllNotesOff()) ud_all_off(engine);
}

void UdProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    const juce::ScopedTryLock sl(stateLock);
    int n = buffer.getNumSamples();
    if (!sl.isLocked()) { buffer.clear(); return; }
    sendParams(false);
    ud_offline(engine, isNonRealtime() ? 1 : 0);
    {
        float bpm = 0.0f; double ppq = 0.0; bool playing = false;
        if (auto *ph = getPlayHead())
            if (auto pos = ph->getPosition()) {
                if (auto b = pos->getBpm()) bpm = (float)*b;
                if (auto q = pos->getPpqPosition()) ppq = *q;
                playing = pos->getIsPlaying();
            }
        ud_transport(engine, bpm, ppq, playing ? 1 : 0);
        tempo.store(bpm > 0.0f ? bpm : 40.0f + 200.0f * value(P_TEMPO));
    }
    if (panicRequest.exchange(0)) ud_all_off(engine);

    /* the audio input (EXT): copied first, since the output may share its buffer */
    int nin = getTotalNumInputChannels();
    const float *il = nullptr, *ir = nullptr;
    if (nin > 0) {
        inL.assign(buffer.getReadPointer(0), buffer.getReadPointer(0) + n);
        inR.assign(buffer.getReadPointer(nin > 1 ? 1 : 0), buffer.getReadPointer(nin > 1 ? 1 : 0) + n);
        il = inL.data(); ir = inR.data();
    }
    float *l = buffer.getWritePointer(0);
    float *r = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    if (!r) { tmp.resize((size_t)n); r = tmp.data(); }
    int pos = 0;
    auto render = [&](int from, int len) {
        glide.render(len, [&](int i, float v) { ud_param(engine, i, v); },
                     [&](int at, int k) { ud_render(engine, il ? il + from + at : nullptr, ir ? ir + from + at : nullptr, l + from + at, r + from + at, k); });
    };
    for (const auto meta : midi) {
        int at = juce::jlimit(0, n, meta.samplePosition);
        if (at > pos) { render(pos, at - pos); pos = at; }
        handleMidi(meta.getMessage());
    }
    if (pos < n) render(pos, n - pos);
    if (buffer.getNumChannels() == 1) for (int i = 0; i < n; i++) l[i] = 0.5f * (l[i] + r[i]);
    for (int c = 2; c < buffer.getNumChannels(); c++) buffer.clear(c, 0, n);
    for (int m = 0; m < 2; m++) {
        int notes[4] = { -1, -1, -1, -1 };
        int nv = ud_voices(engine, m, notes);
        for (int k = 0; k < 4; k++) voiceNote[m][k].store(k < nv ? notes[k] : -2);
        env1[m].store(ud_env(engine, m, 0)); env2[m].store(ud_env(engine, m, 1));
        lfo1[m].store(ud_lfo(engine, m, 0)); lfo2[m].store(ud_lfo(engine, m, 1));
        meter[m].store(ud_level(engine, m));
    }
}

/* -------------------------------------------------------------------------------- programs --- */
static bool keptOnProgramChange(int i) { return i == P_QUALITY || i == P_VOLUME; }   /* (settings, not sound) */

void UdProcessor::setCurrentProgram(int index)
{
    /* from the host: the program it already shows is no change (it echoes its own value back, after a state too) */
    if (index < 0 || index >= UD_NPRESETS || index == getCurrentProgram()) return;
    loadPatch(index);
}

void UdProcessor::loadPatch(int index)
{
    if (index < 0 || index >= numPatches()) return;
    program = index;
    if (index < UD_NPRESETS) hostProgram = index;
    std::vector<float> v((size_t)UD_NPARAM);
    if (index < UD_NPRESETS) ud_preset_values(index, v.data());
    else v = userPresets[(size_t)(index - UD_NPRESETS)].v;
    for (int i = 0; i < UD_NPARAM; i++) {
        if (keptOnProgramChange(i)) continue;
        auto *p = params[(size_t)i];
        p->setValueNotifyingHost(p->convertTo0to1(v[(size_t)i]));
    }
    updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

const juce::String UdProcessor::getProgramName(int index)
{
    if (index >= 0 && index < UD_NPRESETS) return UD_PRESETS[index].name;
    if (index >= UD_NPRESETS && index < numPatches()) return userPresets[(size_t)(index - UD_NPRESETS)].name;
    return {};
}

juce::File UdProcessor::presetFolder()
{
    return swtd::folder::of("HERRIN").getChildFile("Presets");
}

/* the factory is now the INIT PATCH and three SIGNATURE sounds; a player who had the plugin before keeps the old bank,
 * written once as their own into the Legacy folder (new players start without it). Their own are never touched. */
void UdProcessor::keepLegacyBank()
{
    bool usedBefore = settingsFile().existsAsFile() || presetFolder().getParentDirectory().isDirectory();
    if (!welcome::firstRun("HERRIN", usedBefore))
        return;
    auto folder = presetFolder().getChildFile("Legacy");
    if (!folder.createDirectory())
        return;
    std::vector<float> v((size_t)UD_NPARAM);
    for (int k = 0; k < UD_NLEGACY; k++) {
        ud_legacy_values(k, v.data());
        juce::XmlElement xml("ULISPRESET");
        xml.setAttribute("name", juce::String(UD_LEGACY[k].name));
        xml.setAttribute("version", 1);
        swtd::reach::mark(xml);
        for (int i = 0; i < UD_NPARAM; i++) xml.setAttribute("p" + juce::String(i), (double)v[(size_t)i]);
        auto f = folder.getChildFile(juce::String(k + 1).paddedLeft('0', 3) + " " + juce::File::createLegalFileName(UD_LEGACY[k].name) + ".ulis");
        if (!f.existsAsFile())
            xml.writeTo(f);
    }
}

void UdProcessor::loadUserPresets()
{
    userPresets.clear();
    userCategories.clear();
    /* every subfolder is a category (Bass, Pads ...); loose files first, the old bank (Legacy) last */
    auto files = swtd::presets::files(presetFolder(), "*.ulis", {"ULIS-DMNA"});
    std::vector<float> def((size_t)UD_NPARAM);
    ud_preset_values(0, def.data());
    for (auto &f : files)
        if (auto xml = swtd::reach::upgraded(juce::XmlDocument::parse(f), ENV_REACH, isEnvAmount)) {
            if (!xml->hasTagName("ULISPRESET")) continue;
            UserPreset u;
            u.name = xml->getStringAttribute("name", f.getFileNameWithoutExtension());
            u.v.resize((size_t)UD_NPARAM);
            for (int i = 0; i < UD_NPARAM; i++)
                u.v[(size_t)i] = juce::jlimit(0.0f, ud_param_max(i), (float)xml->getDoubleAttribute("p" + juce::String(i), def[(size_t)i]));
            userPresets.push_back(std::move(u));
            userCategories.push_back(swtd::presets::categoryOf(f, presetFolder()));
        }
}

int UdProcessor::savePreset(const juce::String &name)
{
    auto clean = name.trim().toUpperCase().substring(0, 20);
    if (clean.isEmpty()) return -1;
    juce::XmlElement xml("ULISPRESET");
    xml.setAttribute("name", clean);
    xml.setAttribute("version", 1);
    swtd::reach::mark(xml);
    for (int i = 0; i < UD_NPARAM; i++) xml.setAttribute("p" + juce::String(i), (double)value(i));
    auto folder = presetFolder();
    folder.createDirectory();
    if (!xml.writeTo(folder.getChildFile(juce::File::createLegalFileName(clean) + ".ulis"))) return -1;
    loadUserPresets();
    for (size_t i = 0; i < userPresets.size(); i++)
        if (userPresets[i].name == clean) {
            program = UD_NPRESETS + (int)i;
            updateHostDisplay(ChangeDetails().withProgramChanged(true));
            return program;
        }
    return -1;
}

void UdProcessor::copyModule(int from)
{
    for (int i = 0; i < MP_COUNT; i++) setValue(PP(!from, i), value(PP(from, i)));
}
void UdProcessor::swapModules()
{
    for (int i = 0; i < MP_COUNT; i++) {
        float a = value(P1(i)), b = value(P2(i));
        setValue(P1(i), b); setValue(P2(i), a);
    }
}

/* ----------------------------------------------------------------------------------- state --- */
void UdProcessor::getStateInformation(juce::MemoryBlock &dest)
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
    swtd::reach::mark(*xml);
    copyXmlToBinary(*xml, dest);
}

void UdProcessor::setStateInformation(const void *data, int size)
{
    std::unique_ptr<juce::XmlElement> xml(swtd::reach::upgraded(getXmlFromBinary(data, size), ENV_REACH, isEnvAmount));
    if (!xml || !xml->hasTagName(apvts.state.getType())) return;
    program = juce::jlimit(0, numPatches() - 1, xml->getIntAttribute("program", 0));
    mpeOn.store(xml->getBoolAttribute("mpe", false));
    hostProgram = juce::jlimit(0, UD_NPRESETS - 1, xml->getIntAttribute("hostProgram", program < UD_NPRESETS ? program : 0));
    if (program < UD_NPRESETS) hostProgram = program;
    /* a user patch: found by its name (the folder may have changed since) */
    auto savedName = xml->getStringAttribute("patchName");
    if (savedName.isNotEmpty() && program >= UD_NPRESETS && patchName(program) != savedName)
        for (int i = UD_NPRESETS; i < numPatches(); i++)
            if (patchName(i) == savedName) { program = i; break; }
    uiScale.store((float)juce::jlimit(0.4, 1.5, xml->getDoubleAttribute("uiScale", (double)lastScale())));
    auto mlState = juce::ValueTree::fromXml(*xml);
    mpeSlide.load(mlState);
    midiLearn.load(mlState, *this);
    apvts.replaceState(mlState);
}

juce::AudioProcessorEditor *UdProcessor::createEditor() { return new UdEditor(*this); }

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new UdProcessor(); }
