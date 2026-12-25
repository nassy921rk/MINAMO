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
            if (key == "key")         { names.add ("Original"); for (const auto* n : mnm::kKeyNames) names.add (n); }
            else if (key == "keySound")    for (const auto* n : mnm::kInstrumentNames) names.add (n);
            else if (key == "progression") for (const auto& p : mnm::kProgressions) names.add (p.name);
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

mnm::Params MinamoProcessor::currentParams() const
{
    mnm::Params p;
    for (int i = 0; i < mnm::kNumParams; ++i) p.*(mnm::kParams[i].field) = value (i);
    return p;
}

void MinamoProcessor::updateParams() { engine.setParams (currentParams()); }

void MinamoProcessor::syncPresets()
{
    const int r = juce::roundToInt (value (mnm::p_rhythm));
    const int p = juce::roundToInt (value (mnm::p_progression));
    const int k = juce::roundToInt (value (mnm::p_key));
    if (k != song.keyChoice)   { song.setKey (k);          ++songVersion; }
    if (r != song.rhythm)      { song.loadRhythm (r);      ++songVersion; }
    if (p != song.progression) { song.loadProgression (p); ++songVersion; }
}

mnm::Song MinamoProcessor::getSong()
{
    const juce::ScopedLock lock (songLock);
    syncPresets();
    return song;
}

void MinamoProcessor::setSong (const mnm::Song& s)
{
    const juce::ScopedLock lock (songLock);
    song = s;
    ++songVersion;
    // 「元に戻す」などで一覧の番号が変わるときは、つまみの側も合わせる
    if (juce::roundToInt (value (mnm::p_key)) != s.keyChoice)          setValue (mnm::p_key, (float) s.keyChoice);
    if (juce::roundToInt (value (mnm::p_rhythm)) != s.rhythm)           setValue (mnm::p_rhythm, (float) s.rhythm);
    if (juce::roundToInt (value (mnm::p_progression)) != s.progression) setValue (mnm::p_progression, (float) s.progression);
}

void MinamoProcessor::prepareToPlay (double sampleRate, int)
{
    updateParams();
    engine.prepare (sampleRate);
    engineVersion = 0;
    keyboardState.reset();
}

void MinamoProcessor::handleMidi (const juce::MidiMessage& m)
{
    const int target = learnTarget.load();

    if (m.isNoteOn())
    {
        if (target >= kLearnAction) { learnTarget = -1; midiMap->assignNote (m.getNoteNumber(), target - kLearnAction); }
        const int action = midiMap->actionFor (m.getNoteNumber());
        if (chordOfAction (action) >= 0) engine.playChord (chordOfAction (action));
        else if (action == 4)          { playToggles.fetch_add (1); triggerAsyncUpdate(); }
        else                           engine.noteOn (m.getNoteNumber(), m.getFloatVelocity(), 0, -1, engine.keySound());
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
    {
        const juce::ScopedTryLock lock (songLock);   // 画面が編集中なら、次の回で受け取る
        if (lock.isLocked())
        {
            syncPresets();
            if (engineVersion != songVersion.load()) { engine.setSong (song); engineVersion = songVersion.load(); }
        }
    }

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
    const unsigned chords = uiChords.exchange (0);
    for (int i = 0; i < 32; ++i) if ((chords >> i) & 1u) engine.playChord (i);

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
}

void MinamoProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    auto tree = state.copyState();
    tree.setProperty ("song", juce::String (getSong().toText()), nullptr);
    if (auto xml = tree.createXml()) copyXmlToBinary (*xml, destination);
}

void MinamoProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
        {
            const auto tree = juce::ValueTree::fromXml (*xml);
            const juce::ScopedLock lock (songLock);
            state.replaceState (tree);
            mnm::Song loaded;
            if (mnm::Song::fromText (tree.getProperty ("song", {}).toString().toStdString(), loaded)) { song = loaded; ++songVersion; }
            else { song.progression = -1; song.rhythm = -1; syncPresets(); }   // 前の版の保存データ
        }
}

juce::File MinamoProcessor::exportMidi (const juce::File& folder)
{
    const auto s = getSong();
    const auto p = currentParams();
    constexpr int ticks = 120;   // 16分音符 = 120(4分音符 = 480)

    juce::MidiMessageSequence parts[mnm::kNumInstruments + 1];
    static constexpr int channels[] = { 1, 2, 3, 4, 5, 10 };
    static constexpr int drumNotes[] = { 37, 70, 36 };
    for (int step = 0; step < s.totalSteps(); ++step)
        mnm::eventsAt (s, p, step, [&] (const mnm::Event& e)
        {
            const bool drum = e.inst >= mnm::kDrum;
            const int part = drum ? (int) mnm::kNumInstruments : e.inst;
            const int note = drum ? drumNotes[e.inst - mnm::kDrum] : e.note;
            const double start = ((double) step + ((step & 1) ? p.swing / 3.0 : 0.0) + (double) e.delay) * ticks;
            const double end = juce::jmin (start + (double) e.length * ticks, (double) s.totalSteps() * ticks);
            const auto velocity = (juce::uint8) juce::jlimit (1, 127, juce::roundToInt (e.vel * 127.0f));
            parts[part].addEvent (juce::MidiMessage::noteOn (channels[part], note, velocity), start);
            parts[part].addEvent (juce::MidiMessage::noteOff (channels[part], note), juce::jmax (start + 1.0, end - 1.0));
        });

    juce::MidiFile file;
    file.setTicksPerQuarterNote (480);
    juce::MidiMessageSequence meta;
    meta.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / juce::jmax (30.0, (double) p.tempo))), 0.0);
    static constexpr int numerators[] = { 4, 3, 6, 5 }, denominators[] = { 4, 4, 8, 4 };
    meta.addEvent (juce::MidiMessage::timeSignatureMetaEvent (numerators[s.timeSig], denominators[s.timeSig]), 0.0);
    meta.addEvent (juce::MidiMessage::endOfTrack(), s.totalSteps() * ticks);
    file.addTrack (meta);

    static const char* names[] = { "E.PIANO", "VIBES", "MARIMBA", "NYLON GTR", "BASS", "DRUMS" };
    for (int i = 0; i <= mnm::kNumInstruments; ++i)
    {
        if (parts[i].getNumEvents() == 0) continue;
        parts[i].addEvent (juce::MidiMessage::textMetaEvent (3, names[i]), 0.0);
        parts[i].sort();
        parts[i].updateMatchedPairs();
        parts[i].addEvent (juce::MidiMessage::endOfTrack(), s.totalSteps() * ticks);
        file.addTrack (parts[i]);
    }

    folder.createDirectory();
    const auto target = folder.getChildFile (juce::File::createLegalFileName (juce::String ("MINAMO ") + mnm::kProgressions[s.progression].name) + ".mid");
    target.deleteFile();
    if (auto stream = target.createOutputStream()) { file.writeTo (*stream); return target; }
    return {};
}

juce::AudioProcessorEditor* MinamoProcessor::createEditor() { return new MinamoEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MinamoProcessor(); }
