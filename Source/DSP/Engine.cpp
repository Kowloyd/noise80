#include "Engine.h"

namespace noise80::dsp
{
void Engine::prepare (double hostSampleRate, uint64_t instanceSeed)
{
    hostRate = hostSampleRate;
    ratio = 1;
    while (ratio < kMaxRatio && hostRate / ratio > 50000.0) ratio *= 2;
    coreRate = hostRate / ratio;
    smoothing = 1.0f - std::exp (-(float) kControlBlock / (0.012f * (float) coreRate));
    manager.prepare (coreRate, instanceSeed);
    splitRing.prepare (coreRate);
    splitRingEnv.prepare (coreRate);
    effects.prepare (coreRate);
    limiter.prepare (hostRate);
    reset();
}

void Engine::reset() noexcept
{
    manager.reset();
    splitRing.reset();
    splitRingEnv.reset();
    effects.reset();
    limiter.reset();
    for (auto& u : up) u.reset();
    resetControllers();
    shared = {};
    queueHead = queueSize = 0;
    hostTime = coreTime = 0;
    for (auto& c : fifo) std::fill (std::begin (c), std::end (c), 0.0f);
    fifoPos = 0;                    // the first block is silence: that is the latency
    snap = true;
}

void Engine::resetControllers() noexcept
{
    for (auto& c : channels) c = {};
    ribbonRaw = ribbonOrigin = ribbonValue = wheelValue = 0.0f;
    ribbonTouched = false;
    expressionValue = 1.0f;
}

void Engine::process (const EngineParams& target, const HostTransport& host, const MidiEvent* events, int numEvents,
                      float* left, float* right, int numSamples) noexcept
{
    const ScopedFlushDenormals noDenormals;
    for (int i = 0; i < numEvents; ++i)
    {
        const auto& e = events[i];
        const Queued q { (hostTime + (uint64_t) std::clamp (e.offset, 0, std::max (0, numSamples - 1))) / (uint64_t) ratio, e.status, e.data1, e.data2 };
        if (queueSize < kQueue) queue[(queueHead + queueSize++) % kQueue] = q;
        else                                    // never lose a note-off: make room by playing the oldest event early
        {
            handle (queue[queueHead]);
            queue[queueHead] = q;
            queueHead = (queueHead + 1) % kQueue;
        }
    }

    const int blockLength = kControlBlock * ratio;
    const double beatsPerSample = host.bpm / 60.0 / hostRate;
    for (int done = 0; done < numSamples;)
    {
        if (fifoPos == blockLength)
        {
            transport = host;
            transport.songPosition = host.songPosition + beatsPerSample * (done - blockLength);
            renderBlock (target);
            fifoPos = 0;
        }
        const int n = std::min (numSamples - done, blockLength - fifoPos);
        std::copy (fifo[0] + fifoPos, fifo[0] + fifoPos + n, left + done);
        std::copy (fifo[1] + fifoPos, fifo[1] + fifoPos + n, right + done);
        fifoPos += n;
        done += n;
    }
    hostTime += (uint64_t) std::max (0, numSamples);
}

void Engine::setRibbon (float v) noexcept
{
    // Relative: the first touch is the zero point, wherever it lands. Returning to centre lifts the finger.
    ribbonRaw = v;
    if (params.global.ribbonMode == RibbonMode::absolute) { ribbonValue = v; return; }
    if (v == 0.0f) { ribbonTouched = false; ribbonValue = 0.0f; return; }
    if (! ribbonTouched) { ribbonTouched = true; ribbonOrigin = v; }
    ribbonValue = std::clamp (v - ribbonOrigin, -1.0f, 1.0f);
}

void Engine::handle (const Queued& e) noexcept
{
    const int type = e.status & 0xF0, ch = e.status & 0x0F;
    const bool mpe = params.global.mpe, member = mpe && ch != 0;
    const float v1 = (float) (e.data1 & 127) / 127.0f, v2 = (float) (e.data2 & 127) / 127.0f;
    const int note = e.data1 & 127;
    switch (type)
    {
        case 0x90:
            if (e.data2 > 0)
            {
                // "First key after silence" restarts the ring envelope of Split mode, as on the CS-80.
                bool down = false;
                for (const auto& v : manager.voices) down = down || v.isDown();
                if (! down) splitRingEnv.noteOn();
                manager.noteOn (params, note, ch, v2, coreTime);
                break;
            }
            manager.noteOff (params, note, ch);
            break;
        case 0x80: manager.noteOff (params, note, ch); break;
        case 0xA0: manager.polyPressure (note, ch, v2, mpe); break;
        case 0xD0: channels[member ? ch : 0].pressure = v1; break;
        case 0xE0:
        {
            const int raw = ((e.data2 & 127) << 7 | (e.data1 & 127)) - 8192;
            const float b = raw >= 0 ? (float) raw / 8191.0f : (float) raw / 8192.0f;
            if (member) channels[ch].bend = b; else setRibbon (b);
            break;
        }
        case 0xB0:
            switch (e.data1)
            {
                case 1:   wheelValue = v2; break;
                case 11:  expressionValue = v2 * v2; break;
                case 64:  manager.setPedal (params, e.data2 >= 64); break;
                case 74:  if (mpe) channels[ch].timbre = std::clamp (((float) e.data2 - 64.0f) / 63.0f, -1.0f, 1.0f); break;
                case 120: manager.silenceAll(); break;
                case 121: resetControllers(); manager.setPedal (params, false); break;
                case 123: manager.releaseAll(); break;
                default: break;
            }
            break;
        default: break;
    }
}

void Engine::renderBlock (const EngineParams& target) noexcept
{
    if (snap) { params = target; masterGain = dbToGain (target.global.volumeDb); snap = false; lastMode = target.global.voiceMode; lastMpe = target.global.mpe; }
    else smoothParams (params, target, smoothing);

    // These switches change how notes are matched, so held notes are released instead of being left hanging.
    if (params.global.voiceMode != lastMode || params.global.mpe != lastMpe)
    {
        manager.releaseAll();
        if (params.global.mpe != lastMpe) resetControllers();
        lastMode = params.global.voiceMode;
        lastMpe = params.global.mpe;
    }
    manager.setMatchChannels (params.global.mpe);

    layerLevel[upper] = layerLevel[lower] = 0.0f;
    float l[kControlBlock], r[kControlBlock];
    const uint64_t start = coreTime, end = start + (uint64_t) kControlBlock;
    int pos = 0;
    while (pos < kControlBlock)
    {
        while (queueSize > 0 && queue[queueHead].time <= start + (uint64_t) pos)
        {
            coreTime = start + (uint64_t) pos;
            handle (queue[queueHead]);
            queueHead = (queueHead + 1) % kQueue;
            --queueSize;
        }
        int n = kControlBlock - pos;
        if (queueSize > 0 && queue[queueHead].time < end) n = (int) (queue[queueHead].time - start) - pos;
        renderSegment (l + pos, r + pos, n);
        pos += n;
    }
    coreTime = end;
    effects.process (params.global.effects, transport.bpm, l, r, kControlBlock);

    // Bring the finished bus to the host rate.
    float bufL[2][kControlBlock * kMaxRatio], bufR[2][kControlBlock * kMaxRatio];
    const float* sl = l; const float* sr = r;
    int length = kControlBlock, which = 0;
    for (int stage = 0; (1 << stage) < ratio; ++stage)
    {
        up[stage].up (sl, sr, bufL[which], bufR[which], length);
        sl = bufL[which]; sr = bufR[which];
        length *= 2;
        which ^= 1;
    }
    std::copy (sl, sl + length, fifo[0]);
    std::copy (sr, sr + length, fifo[1]);
    limiter.process (fifo[0], fifo[1], length);
}

void Engine::renderSegment (float* left, float* right, int n) noexcept
{
    const GlobalParams& g = params.global;
    const float k = 1.0f - std::exp (-(float) n / (0.005f * (float) coreRate));
    shared.ribbon += (ribbonValue - shared.ribbon) * k;
    shared.wheel += (wheelValue - shared.wheel) * k;
    shared.expression += (expressionValue - shared.expression) * k;
    const float ringMod = splitRingEnv.advance ({ g.ring.attack, g.ring.decay, 0.0f, 0.1f }, n);
    const float master = g.volumeDb <= -60.0f ? 0.0f : dbToGain (g.volumeDb), masterStep = (master - masterGain) / (float) n;

    if (! manager.anySounding() && ! splitRing.isNeeded (false))
    {
        std::fill (left, left + n, 0.0f);
        std::fill (right, right + n, 0.0f);
        masterGain = master;
        return;
    }

    LayerBuses bus;
    for (auto& l : bus.data) for (auto& c : l) std::fill (c, c + n, 0.0f);
    for (auto& v : manager.voices)
    {
        if (! v.isSounding()) continue;
        const Channel& own = channels[g.mpe ? v.channel : 0];
        const bool member = g.mpe && v.channel != 0;
        v.render (params, shared, transport, std::max (own.pressure, channels[0].pressure), member ? own.bend * g.mpeRange : 0.0f,
                  g.mpe ? own.timbre : 0.0f, bus, n);
    }

    for (int layer = 0; layer < kNumLayers; ++layer)
        for (const auto& c : bus.data[layer])
            for (int i = 0; i < n; ++i) layerLevel[layer] = std::max (layerLevel[layer], std::abs (c[i]));

    // In Split mode a key belongs to one layer only, so the two layer buses are multiplied instead.
    float ringL[kControlBlock], ringR[kControlBlock];
    const bool splitRingOn = g.ring.on && g.playMode == PlayMode::split;
    const bool useRing = splitRing.isNeeded (splitRingOn);
    if (useRing)
    {
        // The buses carry the voice headroom; undo it inside the product so AMOUNT feels the same in both modes.
        constexpr float in = 1.0f / LayerMixer::kVoiceHeadroom;
        for (auto& l : bus.data) for (auto& c : l) for (int i = 0; i < n; ++i) c[i] *= in;
        splitRing.process (bus.data[0][0], bus.data[0][1], bus.data[1][0], bus.data[1][1], ringL, ringR,
                           g.ring.amount + g.ring.envelope * ringMod, splitRingOn ? g.ring.mix : 0.0f, n);
        for (auto& l : bus.data) for (auto& c : l) for (int i = 0; i < n; ++i) c[i] *= LayerMixer::kVoiceHeadroom;
        for (int i = 0; i < n; ++i) { ringL[i] *= LayerMixer::kVoiceHeadroom; ringR[i] *= LayerMixer::kVoiceHeadroom; }
    }
    for (int i = 0; i < n; ++i)
    {
        masterGain += masterStep;
        left[i] = (bus.data[0][0][i] + bus.data[1][0][i] + (useRing ? ringL[i] : 0.0f)) * masterGain;
        right[i] = (bus.data[0][1][i] + bus.data[1][1][i] + (useRing ? ringR[i] : 0.0f)) * masterGain;
    }
    masterGain = master;
}
} // namespace noise80::dsp
