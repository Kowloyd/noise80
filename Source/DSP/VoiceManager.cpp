#include "VoiceManager.h"

namespace noise80::dsp
{
namespace { constexpr float kStealFade = 0.003f, kChordCutFade = 0.03f; }

void VoiceManager::NoteStack::push (HeldNote n) noexcept
{
    if (size == capacity) { for (int i = 1; i < size; ++i) notes[i - 1] = notes[i]; --size; }
    notes[size++] = n;
}

void VoiceManager::NoteStack::remove (int note, int channel, bool match) noexcept
{
    int w = 0;
    for (int i = 0; i < size; ++i)
        if (notes[i].note != note || (match && notes[i].channel != channel)) notes[w++] = notes[i];
    size = w;
}

void VoiceManager::prepare (double sampleRate, uint64_t instanceSeed) noexcept
{
    fs = sampleRate;
    seed = instanceSeed;
    for (auto& v : voices) v.prepare (fs);
    reset();
}

void VoiceManager::reset() noexcept
{
    for (auto& v : voices) v.reset();
    for (auto& s : stacks) s.size = 0;
    mono[0] = mono[1] = nullptr;
    counter = 0;
    pedal = false;
    for (auto& g : glide) g = {};
}

unsigned VoiceManager::layersFor (const EngineParams& p, int note, int& zone) const noexcept
{
    const unsigned enabled = (p.layer[upper].on ? 1u : 0u) | (p.layer[lower].on ? 2u : 0u);
    zone = 0;
    if (p.global.playMode == PlayMode::layer) return enabled;
    zone = note >= p.global.splitNote ? 0 : 1;
    return enabled & (zone == 0 ? 1u : 2u);
}

Voice* VoiceManager::freeSlot() noexcept
{
    for (auto& v : voices) if (! v.isSounding()) return &v;
    // Only reachable with more than 16 note-ons inside 3 ms: reuse the tail that is closest to silence.
    Voice* best = nullptr;
    for (auto& v : voices)
        if (v.state == Voice::State::fading && (best == nullptr || v.getLevel() < best->getLevel())) best = &v;
    if (best != nullptr) best->reset();
    return best;
}

Voice& VoiceManager::chooseVictim() noexcept
{
    Voice* best = nullptr;
    for (auto& v : voices)                                  // 1. the quietest released note
        if (v.state == Voice::State::released && (best == nullptr || v.getLevel() < best->getLevel())) best = &v;
    if (best != nullptr) return *best;

    int low = 128, high = -1;                               // 2. the oldest held note, but keep bass and top
    for (auto& v : voices) if (v.isDown()) { low = std::min (low, v.note); high = std::max (high, v.note); }
    for (int pass = 0; pass < 2 && best == nullptr; ++pass)
        for (auto& v : voices)
            if (v.isDown() && (pass == 1 || (v.note != low && v.note != high)) && (best == nullptr || v.order < best->order)) best = &v;
    return *best;
}

float VoiceManager::glideStart (int zone, int note, uint64_t time) noexcept
{
    // Notes within 50 ms form a chord. The n-th note of a chord glides from the n-th note of the previous one.
    GlideMemory& g = glide[zone];
    if (g.currentSize == 0 || (double) (time - g.lastTime) > 0.05 * fs || g.currentSize == kMaxNotes)
    {
        g.previousSize = g.currentSize;
        std::copy (g.current, g.current + g.currentSize, g.previous);
        g.currentSize = 0;
    }
    g.lastTime = time;
    const float from = g.previousSize > 0 ? g.previous[std::min (g.currentSize, g.previousSize - 1)] : (float) note;
    g.current[g.currentSize++] = (float) note;
    return from;
}

void VoiceManager::noteOn (const EngineParams& p, int note, int channel, float velocity, uint64_t time) noexcept
{
    int zone = 0;
    const unsigned mask = layersFor (p, note, zone);
    if (mask == 0) return;

    if (p.global.sustainMode == SustainMode::lastChord)
        for (auto& v : voices) if (v.state == Voice::State::released) v.fadeOut (kChordCutFade);

    if (p.global.voiceMode != VoiceMode::poly) { monoOn (p, note, channel, velocity, mask, zone, time); return; }

    const float from = glideStart (zone, note, time);
    ++counter;
    for (auto& v : voices)
        if (v.countsAsNote() && v.note == note && v.layers == mask && (! matchChannels || v.channel == channel))
        {
            v.channel = channel;
            v.retrigger (p, velocity, counter);
            return;
        }

    if (countNotes() >= kMaxNotes) chooseVictim().fadeOut (kStealFade);
    if (Voice* v = freeSlot())
        v->start (p, note, channel, velocity, mask, from, mixSeed (seed) + counter, counter);
}

void VoiceManager::monoOn (const EngineParams& p, int note, int channel, float velocity, unsigned mask, int zone, uint64_t time) noexcept
{
    const float from = glideStart (zone, note, time);
    stacks[zone].push ({ note, channel, velocity });
    ++counter;
    Voice* v = mono[zone];
    if (v != nullptr && v->countsAsNote() && v->layers == mask)
    {
        const bool overlapping = v->state == Voice::State::held && stacks[zone].size > 1;
        const bool retrigger = p.global.voiceMode == VoiceMode::mono || ! overlapping;
        v->moveTo (note, channel, velocity, retrigger);
        if (retrigger) v->retrigger (p, velocity, counter);
        return;
    }
    if (countNotes() >= kMaxNotes) chooseVictim().fadeOut (kStealFade);
    v = freeSlot();
    mono[zone] = v;
    if (v != nullptr) v->start (p, note, channel, velocity, mask, from, mixSeed (seed) + counter, counter);
}

void VoiceManager::noteOff (const EngineParams& p, int note, int channel) noexcept
{
    for (auto& s : stacks) s.remove (note, channel, matchChannels);
    for (auto& v : voices)
    {
        if (v.state != Voice::State::held || v.note != note || (matchChannels && v.channel != channel)) continue;
        if (p.global.voiceMode != VoiceMode::poly)
            for (int z = 0; z < 2; ++z)
                if (mono[z] == &v && stacks[z].size > 0)
                {
                    const auto& back = stacks[z].notes[stacks[z].size - 1];     // return to the last note still held
                    v.moveTo (back.note, back.channel, back.velocity, false);
                    return;
                }
        if (pedal) v.holdWithPedal(); else v.release();
    }
}

void VoiceManager::setPedal (const EngineParams&, bool down) noexcept
{
    pedal = down;
    if (! down) for (auto& v : voices) if (v.state == Voice::State::pedal) v.release();
}

void VoiceManager::polyPressure (int note, int channel, float value, bool match) noexcept
{
    for (auto& v : voices) if (v.isDown() && v.note == note && (! match || v.channel == channel)) v.polyPressure = value;
}

void VoiceManager::releaseAll() noexcept
{
    pedal = false;
    for (auto& s : stacks) s.size = 0;
    for (auto& v : voices) v.release();
}

void VoiceManager::silenceAll() noexcept
{
    pedal = false;
    for (auto& s : stacks) s.size = 0;
    for (auto& v : voices) v.fadeOut (0.005f);
}

int VoiceManager::countNotes() const noexcept { int n = 0; for (const auto& v : voices) n += v.countsAsNote(); return n; }
bool VoiceManager::anySounding() const noexcept { for (const auto& v : voices) if (v.isSounding()) return true; return false; }
} // namespace noise80::dsp
