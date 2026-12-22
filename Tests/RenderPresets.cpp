// Plays every factory preset for a few seconds into one WAV file and prints where each one starts.
#include "Engine.h"
#include "Presets/FactoryPresets.h"
#include <cstdio>
#include <memory>
#include <vector>

using namespace noise80;
using namespace noise80::dsp;

int main (int argc, char** argv)
{
    const char* path = argc > 1 ? argv[1] : "noise80_presets.wav";
    std::FILE* f = std::fopen (path, "wb");
    if (f == nullptr) { std::fprintf (stderr, "Cannot write %s\n", path); return 1; }
    constexpr int rate = 48000, block = 480;
    std::vector<int16_t> out;
    for (const auto& p : factoryPresets())
    {
        std::printf ("%02d:%02d  %-26s %s\n", (int) (out.size() / 2 / rate / 60), (int) (out.size() / 2 / rate % 60), p.name.c_str(), p.category.c_str());
        EngineParams e;
        for (size_t i = 0; i < p.values.size(); ++i) parameterDefinitions()[i].apply (e, p.values[i]);
        auto engine = std::make_unique<Engine>();
        engine->prepare (rate);
        const bool perc = p.category == "Percussive";
        float l[block], r[block];
        for (int k = 0; k < 700; ++k)
        {
            MidiEvent ev[4]; int n = 0;
            if (perc) { if (k % 50 == 0 && k < 400) ev[n++] = { 0, 0x90, (uint8_t) (48 + 7 * (k / 100)), (uint8_t) (k % 100 ? 80 : 115) }; if (k % 50 == 30) ev[n++] = { 0, 0xB0, 123, 0 }; }
            else if (k == 0) for (int note : { 45, 52, 60, 67 }) ev[n++] = { 0, 0x90, (uint8_t) note, 95 };
            else if (k == 500) for (int note : { 45, 52, 60, 67 }) ev[n++] = { 0, 0x80, (uint8_t) note, 0 };
            engine->process (e, {}, ev, n, l, r, block);
            const float fade = k < 600 ? 1.0f : 1.0f - (float) (k - 600) / 100.0f;
            for (int i = 0; i < block; ++i) { out.push_back ((int16_t) (l[i] * fade * 32000.0f)); out.push_back ((int16_t) (r[i] * fade * 32000.0f)); }
        }
    }
    const auto number = [f] (uint32_t v, int bytes) { for (int i = 0; i < bytes; ++i) std::fputc ((int) (v >> (8 * i)) & 255, f); };
    const uint32_t bytes = (uint32_t) out.size() * 2;
    std::fputs ("RIFF", f); number (36 + bytes, 4); std::fputs ("WAVEfmt ", f); number (16, 4); number (1, 2); number (2, 2);
    number (rate, 4); number (rate * 4, 4); number (4, 2); number (16, 2); std::fputs ("data", f); number (bytes, 4);
    for (int16_t v : out) number ((uint32_t) (uint16_t) v, 2);
    return std::fclose (f) == 0 ? 0 : 1;
}
