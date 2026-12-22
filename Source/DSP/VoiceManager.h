#pragma once
#include "Voice.h"

namespace noise80::dsp
{
/** Allocation for 8 notes. Eight extra slots only play the 3 ms fade of notes that were taken over. */
class VoiceManager
{
public:
    static constexpr int kMaxNotes = 8, kSlots = 16;

    void prepare (double sampleRate, uint64_t instanceSeed) noexcept;
    void reset() noexcept;
    void noteOn (const EngineParams&, int note, int channel, float velocity, uint64_t time) noexcept;
    void noteOff (const EngineParams&, int note, int channel) noexcept;
    void setPedal (const EngineParams&, bool down) noexcept;
    void polyPressure (int note, int channel, float value, bool matchChannel) noexcept;
    void releaseAll() noexcept;
    void silenceAll() noexcept;             // short fade, for All Sound Off
    void setMatchChannels (bool b) noexcept { matchChannels = b; }

    int countNotes() const noexcept;
    bool anySounding() const noexcept;
    Voice voices[kSlots];

private:
    struct HeldNote { int note, channel; float velocity; };
    struct NoteStack
    {
        static constexpr int capacity = 32;
        HeldNote notes[capacity]; int size = 0;
        void push (HeldNote) noexcept;
        void remove (int note, int channel, bool matchChannel) noexcept;
    };
    unsigned layersFor (const EngineParams&, int note, int& zone) const noexcept;
    Voice* freeSlot() noexcept;
    Voice& chooseVictim() noexcept;
    float glideStart (int zone, int note, uint64_t time) noexcept;
    void monoOn (const EngineParams&, int note, int channel, float velocity, unsigned mask, int zone, uint64_t time) noexcept;

    double fs = 48000.0;
    uint64_t seed = 1, counter = 0;
    bool pedal = false, matchChannels = false;
    NoteStack stacks[2];
    Voice* mono[2] {};
    struct GlideMemory { float previous[kMaxNotes] {}, current[kMaxNotes] {}; int previousSize = 0, currentSize = 0; uint64_t lastTime = 0; };
    GlideMemory glide[2];           // one per keyboard zone
};
} // namespace noise80::dsp
