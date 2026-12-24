#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout MinamoProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& info : mnm::kParams)
    {
        const juce::ParameterID id { juce::String (info.id), 1 };
        const juce::String name (info.label);
        const juce::String key (info.id);

        if (info.kind == 1)
            layout.add (std::make_unique<juce::AudioParameterBool> (id, name, info.def > 0.5f));
        else if (info.kind == 2)
        {
            juce::StringArray names;
            if (key == "progression") for (const auto& p : mnm::kProgressions) names.add (p.name);
            else                      for (const auto& r : mnm::kRhythms) names.add (r.name);
            layout.add (std::make_unique<juce::AudioParameterChoice> (id, name, names, (int) info.def));
        }
        else
        {
            const bool bpm = info.kind == 3;
            const auto attributes = juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction ([bpm] (float v, int) { return bpm ? juce::String (juce::roundToInt (v)) + " bpm"
                                                                                : juce::String (juce::roundToInt (v * 100.0f)) + " %"; })
                .withValueFromStringFunction ([bpm] (const juce::String& t) { return bpm ? t.getFloatValue() : t.getFloatValue() / 100.0f; });
            layout.add (std::make_unique<juce::AudioParameterFloat> (id, name, juce::NormalisableRange<float> (info.min, info.max), info.def, attributes));
        }
    }
    return layout;
}

MinamoProcessor::MinamoProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "MINAMO", createLayout())
{
    for (int i = 0; i < mnm::kNumParams; ++i)
    {
        raw[(size_t) i] = state.getRawParameterValue (mnm::kParams[i].id);
        parameters[(size_t) i] = state.getParameter (mnm::kParams[i].id);
    }
}

void MinamoProcessor::setValue (int param, float v)
{
    auto* p = parameters[(size_t) param];
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (v));
    p->endChangeGesture();
}

void MinamoProcessor::updateParams()
{
    mnm::Params p;
    for (int i = 0; i < mnm::kNumParams; ++i) p.*(mnm::kParams[i].field) = value (i);
    engine.setParams (p);
}

void MinamoProcessor::prepareToPlay (double sampleRate, int)
{
    updateParams();
    engine.prepare (sampleRate);
    keyboardState.reset();
}

void MinamoProcessor::handleMidi (const juce::MidiMessage& m)
{
    const int target = learnTarget.load();

    if (m.isNoteOn())
    {
        if (target >= kLearnAction) { learnTarget = -1; midiMap->assignNote (m.getNoteNumber(), target - kLearnAction); }
        const int action = midiMap->actionFor (m.getNoteNumber());
        if (action >= 0 && action < 4) engine.playChord (action);
        else if (action == 4)          { playToggles.fetch_add (1); triggerAsyncUpdate(); }
        else                           engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    }
    else if (m.isNoteOff())
    {
        if (midiMap->actionFor (m.getNoteNumber()) < 0) engine.noteOff (m.getNoteNumber());
    }
    else if (m.isAllSoundOff() || m.isAllNotesOff()) engine.allSoundOff();
    else if (m.isController())
    {
        const int cc = m.getControllerNumber();
        if (cc == 64) { engine.setPedal (m.getControllerValue() >= 64); return; }
        if (! MidiMap::canAssign (cc)) return;
        if (target >= 0 && target < kLearnAction) { learnTarget = -1; midiMap->assign (cc, target); }
        if (const int p = midiMap->paramFor (cc); p >= 0)
        {
            parameters[(size_t) p]->setValueNotifyingHost ((float) m.getControllerValue() / 127.0f);
            updateParams();
        }
    }
}

// パッドに割り当てた PLAY は、音の処理の外で切り替える
void MinamoProcessor::handleAsyncUpdate()
{
    if (playToggles.exchange (0) % 2 != 0)
        setValue (mnm::p_play, value (mnm::p_play) > 0.5f ? 0.0f : 1.0f);
}

void MinamoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2) { buffer.clear(); return; }

    updateParams();

    double bpm = 0.0, ppq = 0.0;
    bool playing = false;
    if (auto* head = getPlayHead())
        if (const auto info = head->getPosition())
        {
            if (const auto b = info->getBpm()) bpm = *b;
            if (const auto q = info->getPpqPosition()) { ppq = *q; playing = info->getIsPlaying(); }
        }
    hostTempo = bpm;
    hostPlaying = playing;
    engine.setTransport (bpm, playing, ppq);

    keyboardState.processNextMidiBuffer (midi, 0, total, true);
    const int chords = uiChords.exchange (0);
    for (int i = 0; i < 4; ++i) if ((chords >> i) & 1) engine.playChord (i);

    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);
    int done = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (done, total, meta.samplePosition);
        if (at > done) { engine.render (left + done, right + done, at - done); done = at; }
        handleMidi (meta.getMessage());
    }
    if (total > done) engine.render (left + done, right + done, total - done);

    for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, total);
    midi.clear();
    shownStep = engine.getStep();
    shownBar = engine.getBar();
}

void MinamoProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    if (auto xml = state.copyState().createXml()) copyXmlToBinary (*xml, destination);
}

void MinamoProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* MinamoProcessor::createEditor() { return new MinamoEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MinamoProcessor(); }
