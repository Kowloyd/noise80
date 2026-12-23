// NOISE-80 phase 4: the JUCE processor without a host.
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include <set>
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

    {   // Presets, in a temporary folder
        using noise80::PresetManager;
        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("noise80_test", "");
        auto p = make();
        PresetManager m (p->getState(), folder);
        within ("factory presets listed", (double) m.list (PresetManager::Bank::factory).size(), 100, 1000);
        within ("search by name and category", (double) m.list (PresetManager::Bank::factory, {}, "metallic BELL").size(), 1, 20);
        within ("category filter", (double) m.list (PresetManager::Bank::factory, "Drones").size(), 10, 100);
        m.step (1);
        within ("next from Init loads the first preset", m.getCurrentEntry().index, 0, 0);
        m.step (-1);
        within ("previous wraps to the last one", m.getCurrentEntry().index, (double) noise80::factoryPresets().size() - 1, (double) noise80::factoryPresets().size() - 1);

        int wrong = 0, dirty = 0;
        for (const auto& e : m.list (PresetManager::Bank::factory))
        {
            m.load (e);
            dirty += m.isModified();
            const auto& want = m.get (e)->values;
            for (size_t i = 0; i < want.size(); ++i)
            {
                auto& q = p->getState().getParameter ((int) i);
                if (noise80::isPresetParameter ((int) i)) wrong += std::abs (q.convertFrom0to1 (q.getValue()) - want[i]) > 1.0e-4f + 1.0e-4f * std::abs (want[i]);
            }
        }
        within ("loading every preset: wrong values", wrong, 0, 0);
        within ("loading every preset: marked as changed", dirty, 0, 0);

        {   // Undo brings back the sound from before the preset
            auto& cutoff = p->getState().getParameter (noise80::findParameter ("u_lp_cut"));
            m.load ({ PresetManager::Bank::factory, 5 });
            p->getState().getTree().copyState();            // hands pending changes to the undo history
            const float first = cutoff.getValue();
            m.load ({ PresetManager::Bank::factory, 6 });
            p->getState().getTree().copyState();
            const float second = cutoff.getValue();
            p->getState().getUndoManager().undo();
            within ("undo after loading a preset", std::abs (cutoff.getValue() - first) < 1.0e-5f && std::abs (first - second) > 0.01f ? 1 : 0, 1, 1);
            p->getState().getUndoManager().redo();
            within ("redo", std::abs (cutoff.getValue() - second), 0, 1.0e-5);
        }

        auto& tune = p->getState().getParameter (noise80::findParameter ("tune"));
        tune.setValueNotifyingHost (0.9f);
        m.load ({ PresetManager::Bank::factory, 3 });
        within ("presets leave the master tuning alone", tune.getValue(), 0.899, 0.901);
        auto& reso = p->getState().getParameter (noise80::findParameter ("u_reso"));
        reso.setValueNotifyingHost (0.123f);
        within ("an edit marks the sound as changed", m.isModified() ? 1 : 0, 1, 1);

        within ("save", m.saveAs ("My / Sound?", "Mine", false).wasOk() ? 1 : 0, 1, 1);
        within ("same name is refused", m.saveAs ("my / sound?", "Mine", false).wasOk() ? 1 : 0, 0, 0);
        within ("empty name is refused", m.saveAs ("  ", "", false).wasOk() ? 1 : 0, 0, 0);
        m.load ({ PresetManager::Bank::factory, 0 });
        PresetManager again (p->getState(), folder);
        within ("found again after a restart", again.getUser().find ("My / Sound?"), 0, 0);
        again.load ({ PresetManager::Bank::user, 0 });
        within ("saved value comes back", reso.getValue(), 0.1229, 0.1231);
        within ("rename", again.renameUser (0, "Better Name").wasOk() && again.getCurrentName() == "Better Name" ? 1 : 0, 1, 1);
        within ("one file after renaming", folder.getNumberOfChildFiles (juce::File::findFiles), 1, 1);
        within ("change category", again.setUserCategory (0, "Pads").wasOk() && again.categories (PresetManager::Bank::user)[0] == "Pads" ? 1 : 0, 1, 1);

        const auto outside = folder.getSiblingFile (folder.getFileName() + "_export");
        within ("export a preset", again.exportCurrent (outside.getChildFile ("one.n80preset")).wasOk() ? 1 : 0, 1, 1);
        within ("export the bank", again.getUser().exportBank (outside.getChildFile ("all.n80bank")).wasOk() ? 1 : 0, 1, 1);
        int added = 0;
        within ("import a preset with a name that exists", again.importFile (outside.getChildFile ("one.n80preset"), added).wasOk() ? added : -1, 1, 1);
        within ("  it gets a number", again.getUser().find ("Better Name 2"), 0, 1);
        within ("import a bank", again.importFile (outside.getChildFile ("all.n80bank"), added).wasOk() ? added : -1, 1, 1);
        outside.getChildFile ("bad.n80preset").replaceWithText ("{ \"format\": \"something else\" }");
        within ("a foreign file is refused", again.importFile (outside.getChildFile ("bad.n80preset"), added).failed() && added == 0 ? 1 : 0, 1, 1);
        outside.getChildFile ("new.n80preset").replaceWithText ("{ \"format\": \"NOISE-80 preset\", \"version\": 999, \"name\": \"x\", \"parameters\": {} }");
        within ("a file from a newer version is refused", again.importFile (outside.getChildFile ("new.n80preset"), added).failed() ? 1 : 0, 1, 1);

        // Lock and names travel with the project
        p->getPresets().load ({ PresetManager::Bank::factory, 42 });
        p->getPresets().setLocked (noise80::findParameter ("l_lp_cut"), true);
        p->getPresets().randomOptions.amount = 0.35f;
        juce::MemoryBlock project;
        p->getStateInformation (project);
        auto q = make();
        q->setStateInformation (project.getData(), (int) project.getSize());
        within ("project remembers the preset", q->getPresets().getCurrentEntry().index, 42, 42);
        within ("project remembers locks and Random amount", q->getPresets().isLocked (noise80::findParameter ("l_lp_cut")) && std::abs (q->getPresets().randomOptions.amount - 0.35f) < 1.0e-4f ? 1 : 0, 1, 1);
        within ("reopened preset is not marked as changed", q->getPresets().isModified() ? 1 : 0, 0, 0);
        const float before = q->getState().getParameter (noise80::findParameter ("l_lp_cut")).getValue();
        q->getPresets().randomiseNow();
        within ("Random keeps the locked control", std::abs (q->getState().getParameter (noise80::findParameter ("l_lp_cut")).getValue() - before), 0, 1.0e-6);
        within ("Random gives the sound its own name", q->getPresets().getCurrentName().startsWith ("Random ") ? 1 : 0, 1, 1);
        folder.deleteRecursively();                 // both were created by this test
        outside.deleteRecursively();
    }

    {   // Interface
        auto p = make();
        p->prepareToPlay (48000, 512);
        std::unique_ptr<juce::AudioProcessorEditor> editor (p->createEditor());
        auto& panel = static_cast<noise80::PluginEditor*> (editor.get())->getInterface();
        const auto shown = panel.collectParameters();
        within ("controls on the panel", (double) shown.size(), 248, 248);
        within ("different parameters on the panel", (double) std::set<int> (shown.begin(), shown.end()).size(), 248, 248);

        // Every control must follow its parameter and move it. Found through the component tree, as a user would reach them.
        int followed = 0, moved = 0, clipped = 0, total = 0;
        std::function<void (juce::Component&)> visit = [&] (juce::Component& c)
        {
            if (auto* const control = dynamic_cast<noise80::ParameterControl*> (&c))
            {
                ++total;
                auto& q = p->getState().getParameter (control->getParameterIndex());
                const auto& d = noise80::parameterDefinitions()[(size_t) control->getParameterIndex()];
                clipped += control->getWidth() < 20 || control->getHeight() < 20 || ! control->getParentComponent()->getLocalBounds().contains (control->getBounds());
                const auto real = [&] { return q.convertFrom0to1 (q.getValue()); };
                const auto near = [&] (double a, double b) { return std::abs (a - b) < 1.0e-3 * (d.maximum - d.minimum); };
                for (auto* child : control->getChildren())
                {
                    q.setValueNotifyingHost (q.convertTo0to1 (d.maximum));
                    if (auto* s = dynamic_cast<juce::Slider*> (child)) { followed += near (s->getValue(), d.maximum); s->setValue (d.minimum, juce::sendNotificationSync); moved += near (real(), d.minimum); }
                    else if (auto* b = dynamic_cast<juce::ComboBox*> (child)) { followed += b->getSelectedItemIndex() == (int) d.maximum; b->setSelectedItemIndex (0, juce::sendNotificationSync); moved += near (real(), 0); }
                    else if (auto* t = dynamic_cast<juce::Button*> (child)) { followed += t->getToggleState(); t->setToggleState (false, juce::sendNotificationSync); moved += near (real(), 0); }
                    q.setValueNotifyingHost (q.getDefaultValue());
                }
            }
            for (auto* child : c.getChildren()) visit (*child);
        };
        visit (panel);
        within ("controls that follow their parameter", followed, total, total);
        within ("controls that move their parameter", moved, total, total);
        within ("controls found", total, 248, 248);
        within ("controls that are too small or cut off", clipped, 0, 0);

        panel.getBrowser().setSearch ("bell");
        within ("preset browser search", panel.getBrowser().getNumShown(), 1, 20);
        panel.getBrowser().setSearch ("");
        within ("preset browser without a search", panel.getBrowser().getNumShown(), 100, 1000);

        // Keys clicked on the screen reach the engine
        p->playFromInterface (60, 0.8f);
        juce::AudioBuffer<float> buffer (2, 512);
        for (int k = 0; k < 40; ++k) { juce::MidiBuffer none; p->processBlock (buffer, none); }
        within ("note from the on-screen keyboard: level", buffer.getMagnitude (0, 512), 0.001, 1);
        within ("  and the display sees it", p->getVisualFeed().notes.load(), 1, 1);
        for (int k = 0; k < 30; ++k) panel.getHorizon().update();
        const auto lit = panel.getHorizon().createComponentSnapshot (panel.getHorizon().getLocalBounds());
        if (const char* const folder = std::getenv ("NOISE80_SCREENSHOTS"))
        {
            const auto shoot = [&] (const juce::String& file)
            {
                const auto image = editor->createComponentSnapshot (editor->getLocalBounds());
                auto out = juce::File (juce::String::fromUTF8 (folder)).getChildFile (file + ".png");
                out.deleteFile();
                juce::FileOutputStream stream (out);
                juce::PNGImageFormat().writeImageToStream (image, stream);
            };
            const char* const names[] = { "keys", "modulation", "touch", "performance", "effects", "random" };
            for (int t = 0; t < noise80::MainInterface::numTabs; ++t) { panel.showTab ((noise80::MainInterface::Tab) t); shoot (names[t]); }
            panel.showBrowser (true);
            shoot ("browser");
        }

        p->playFromInterface (60, 0.0f);
        for (int k = 0; k < 4; ++k) { juce::MidiBuffer none; p->processBlock (buffer, none); }
        for (int k = 0; k < 900; ++k) { juce::MidiBuffer none; p->processBlock (buffer, none); }
        for (int k = 0; k < 120; ++k) panel.getHorizon().update();
        const auto unlit = panel.getHorizon().createComponentSnapshot (panel.getHorizon().getLocalBounds());
        const auto brightness = [] (const juce::Image& i) { double sum = 0; for (int x = 0; x < i.getWidth(); x += 4) for (int y = 0; y < i.getHeight(); y += 4) sum += i.getPixelAt (x, y).getBrightness(); return sum * 16 / (i.getWidth() * i.getHeight()); };
        within ("horizon is brighter while a note sounds, ratio", brightness (lit) / brightness (unlit), 1.2, 20);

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
