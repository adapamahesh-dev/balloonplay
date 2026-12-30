#include "Audio.h"

#include <cmath>

namespace {
constexpr float kTwoPi = 6.2831853f;
const float kMelody[] = {523.25f, 659.25f, 783.99f, 659.25f, 587.33f, 698.46f, 880.0f, 698.46f,
                         659.25f, 783.99f, 1046.5f, 783.99f, 587.33f, 783.99f, 987.77f, 783.99f};
const float kFrenzyMelody[] = {783.99f, 987.77f, 1174.66f, 987.77f, 880.0f, 1046.50f, 1318.51f, 1046.50f,
                              987.77f, 1174.66f, 1567.98f, 1174.66f, 880.0f, 1174.66f, 1480.0f, 1174.66f};
}

void Audio::start() {
    if (stream_ != nullptr) return;
    AAudioStreamBuilder *builder = nullptr;
    if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK) return;
    AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
    AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_I16);
    AAudioStreamBuilder_setChannelCount(builder, 1);
    AAudioStreamBuilder_setDataCallback(builder, onData, this);
    if (AAudioStreamBuilder_openStream(builder, &stream_) == AAUDIO_OK) {
        sampleRate_ = AAudioStream_getSampleRate(stream_);
        AAudioStream_requestStart(stream_);
    } else {
        stream_ = nullptr;
    }
    AAudioStreamBuilder_delete(builder);
}

void Audio::stop() {
    if (stream_ == nullptr) return;
    AAudioStream_requestStop(stream_);
    AAudioStream_close(stream_);
    stream_ = nullptr;
}

aaudio_data_callback_result_t Audio::onData(AAudioStream *, void *user, void *data, int32_t frames) {
    static_cast<Audio *>(user)->mix(static_cast<int16_t *>(data), frames);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

void Audio::trigger(Sfx sfx) {
    struct Def { float freq, slide, dur, vol; int wave; };
    static const Def defs[SfxCount] = {
            {420, 500, .12f, .30f, 0}, {900, -1400, .15f, .25f, 2}, {500, 1500, .35f, .30f, 1},
            {660, 900, .50f, .30f, 1}, {300, 0, .60f, .22f, 2}, {400, -300, .70f, .30f, 1},
            {1200, 1000, .18f, .25f, 1}, {200, -100, .25f, .25f, 2}
    };
    const Def &d = defs[sfx];
    for (auto &v : voices_) {
        if (!v.active) {
            v = {d.freq, d.slide, 0, 0, d.dur, d.vol, d.wave, true};
            return;
        }
    }
}

void Audio::mix(int16_t *out, int frames) {
    const uint32_t pending = pending_.exchange(0);
    const bool on = enabled_;
    const bool frenzy = frenzy_;
    const float beat = frenzy ? .14f : .22f;
    if (on) {
        for (int i = 0; i < SfxCount; ++i) if (pending & (1u << i)) trigger(static_cast<Sfx>(i));
    }
    const float dt = 1.0f / sampleRate_;
    for (int n = 0; n < frames; ++n) {
        float sample = 0;
        if (on) {
            musicTime_ += dt;
            if (musicTime_ >= beat) { musicTime_ -= beat; musicStep_ = (musicStep_ + 1) % 16; }
            musicPhase_ += (frenzy ? kFrenzyMelody[musicStep_] : kMelody[musicStep_]) * dt;
            if (musicPhase_ > 1) musicPhase_ -= 1;
            const float envelope = 1.0f - musicTime_ / beat;
            sample += (musicPhase_ < .5f ? .05f : -.05f) * envelope;
            for (auto &v : voices_) {
                if (!v.active) continue;
                v.time += dt;
                if (v.time >= v.duration) { v.active = false; continue; }
                const float progress = v.time / v.duration;
                const float f = v.frequency + v.slide * progress;
                v.phase += f * dt;
                if (v.phase > 1) v.phase -= 1;
                float wave;
                if (v.wave == 0) wave = std::sin(v.phase * kTwoPi);
                else if (v.wave == 1) wave = v.phase < .5f ? 1.0f : -1.0f;
                else {
                    noise_ = noise_ * 1664525u + 1013904223u;
                    wave = static_cast<float>(noise_ >> 16) / 32768.0f - 1.0f;
                }
                sample += wave * v.volume * (1.0f - progress);
            }
        }
        sample = std::fmax(-1.0f, std::fmin(1.0f, sample));
        out[n] = static_cast<int16_t>(sample * 28000.0f);
    }
}
