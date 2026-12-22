// NOISE-80 phase 4: the JUCE processor without a host.
#include "PluginProcessor.h"
#include "TestTools.h"

using namespace tools;

namespace
{
struct Rendered { V l, r; };

Rendered render (noise80::PluginProcessor& p, const juce::MidiMessageSequence& song, double fs, double seconds, int block)
{
    Rendered out;
    const int total = (int) (seconds * fs);
    juce::AudioBuffer<float> buffer (2, block);
    int next = 0;
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = std::min (block, total - pos);
        juce::MidiBuffer midi;
        for (; next < song.getNumEvents(); ++next)
        {
            const auto& m = song.getEventPointer (next)->message;
            const int at = (int) (m.getTimeStamp() * fs);
            if (at >= pos + n) break;
            midi.addEvent (m, at - pos);
        }
        juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), 2, n);
        p.processBlock (view, midi);
        out.l.insert (out.l.end(), view.getReadPointer (0), view.getReadPointer (0) + n);
        out.r.insert (out.r.end(), view.getReadPointer (1), view.getReadPointer (1) + n);
    }
    return out;
}

juce::MidiMessageSequence chord()
{
    juce::MidiMessageSequence s;
    for (int n : { 48, 55, 64 })
    {
        s.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0.1);
        s.addEvent (juce::MidiMessage::noteOff (1, n), 1.2);
    }
    s.sort();
    return s;
}
} // namespace

int main()
{
    const juce::ScopedJuceInitialiser_GUI juceRuntime;
    std::puts ("Plugin processor");
    const auto make = [] { return std::make_unique<noise80::PluginProcessor>(); };
    const auto song = chord();
    juce::Random random (42);

    {
        auto p = make();
        within ("host parameters", p->getParameters().size(), 248, 248);
        int wrong = 0;
        for (size_t i = 0; i < noise80::parameterDefinitions().size(); ++i)
        {
            const auto& d = noise80::parameterDefinitions()[i];
            auto& q = p->getState().getParameter ((int) i);
            wrong += q.getParameterID() != juce::String (d.id) || std::abs (q.convertFrom0to1 (q.getDefaultValue()) - d.defaultValue) > 1.0e-3f * std::max (1.0f, std::abs (d.defaultValue));
        }
        within ("IDs and defaults match the list (errors)", wrong, 0, 0);
        within ("stereo out is accepted", p->getTotalNumOutputChannels(), 2, 2);
        within ("no audio input", p->getTotalNumInputChannels(), 0, 0);
    }

    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int block : { 16, 512, 2048 })
        {
            auto p = make();
            p->prepareToPlay (fs, block);
            const auto a = render (*p, song, fs, 2.0, block);
            char name[80];
            std::snprintf (name, sizeof (name), "sound at %.1f kHz, buffer %d: RMS dB", fs / 1000, block);
            within (name, finite (a.l) ? db (rms (a.l)) : -999.0, -40, -6);
            within ("  reported latency, ms", p->getLatencySamples() / fs * 1000, 0.6, 0.8);
        }

    {   // Saved project: random settings must come back exactly and sound the same
        int wrong = 0;
        double difference = 0;
        for (int k = 0; k < 10; ++k)
        {
            auto a = make();
            for (auto* q : a->getParameters()) q->setValueNotifyingHost (random.nextFloat());
            a->getState().getParameter (noise80::findParameter ("vol")).setValueNotifyingHost (0.7f);
            juce::MemoryBlock data;
            a->getStateInformation (data);
            auto b = make();
            b->setStateInformation (data.getData(), (int) data.getSize());
            // Compared in real units: a switch at "0.8 of the way" and one at "on" are the same setting.
            for (size_t i = 0; i < noise80::parameterDefinitions().size(); ++i)
            {
                auto& qa = a->getState().getParameter ((int) i);
                auto& qb = b->getState().getParameter ((int) i);
                const float va = qa.convertFrom0to1 (qa.getValue()), vb = qb.convertFrom0to1 (qb.getValue());
                if (std::abs (va - vb) > 1.0e-6f + 2.0e-6f * std::abs (va)) { ++wrong; std::printf ("        %s: %.9g -> %.9g\n", qa.getParameterID().toRawUTF8(), va, vb); }
            }
            a->prepareToPlay (48000, 256);
            b->prepareToPlay (48000, 256);
            const auto x = render (*a, song, 48000, 1.0, 256), y = render (*b, song, 48000, 1.0, 256);
            for (size_t i = 0; i < x.l.size(); ++i) difference = std::max (difference, (double) std::abs (x.l[i] - y.l[i]));
        }
        within ("saved and reopened: parameters that differ", wrong, 0, 0);
        within ("saved and reopened: largest sample difference", difference, 0, 0.02);

        auto p = make();
        const char garbage[] = "this is not a NOISE-80 project";
        p->getState().getParameter (0).setValueNotifyingHost (0.0f);
        p->setStateInformation (garbage, (int) sizeof (garbage));
        within ("damaged state is ignored", p->getState().getParameter (0).getValue(), 0, 0);
        juce::XmlElement old (noise80::ParameterState::rootTag());
        old.createNewChildElement ("PARAMETERS")->setAttribute ("u_lp_cut", "500");
        within ("incomplete state loads", p->getState().fromXml (old) ? 1 : 0, 1, 1);
        auto& cutoff = p->getState().getParameter (noise80::findParameter ("u_lp_cut"));
        within ("  its value is used", cutoff.convertFrom0to1 (cutoff.getValue()), 499.9, 500.1);
        within ("  everything else returns to default", p->getState().getParameter (0).getValue(), 1, 1);
    }

    {   // Automation while playing, more MIDI than one internal batch, odd messages
        auto p = make();
        p->prepareToPlay (48000, 512);
        juce::AudioBuffer<float> buffer (2, 512);
        bool ok = true;
        double top = 0;
        for (int k = 0; k < 400; ++k)
        {
            for (int j = 0; j < 8; ++j) p->getParameters()[random.nextInt (p->getParameters().size())]->setValueNotifyingHost (random.nextFloat());
            juce::MidiBuffer midi;
            const int count = k == 10 ? 3000 : 6;
            for (int j = 0; j < count; ++j)
                midi.addEvent (random.nextBool() ? juce::MidiMessage::noteOn (1 + random.nextInt (16), random.nextInt (128), 0.7f)
                                                 : juce::MidiMessage::noteOff (1 + random.nextInt (16), random.nextInt (128)), random.nextInt (512));
            const juce::uint8 sysex[] = { 1, 2, 3, 4, 5 };
            midi.addEvent (juce::MidiMessage::createSysExMessage (sysex, 5), 100);
            p->processBlock (buffer, midi);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) { const float v = buffer.getSample (c, i); ok = ok && std::isfinite (v); top = std::max (top, (double) std::abs (v)); }
        }
        within ("400 buffers of random automation: finite", ok ? 1 : 0, 1, 1);
        within ("400 buffers of random automation: peak", top, 0, 0.981);
        juce::MidiBuffer none;
        p->processBlockBypassed (buffer, none);
        within ("bypass is silent", buffer.getMagnitude (0, 512), 0, 0);
    }

    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
