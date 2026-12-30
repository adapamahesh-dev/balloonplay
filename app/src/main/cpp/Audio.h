#ifndef BALLOONPLAY_AUDIO_H
#define BALLOONPLAY_AUDIO_H

#include <aaudio/AAudio.h>
#include <atomic>
#include <cstdint>

class Audio {
public:
    enum Sfx { Bounce, Pop, PowerUp, LevelUp, Cheer, GameOver, Coin, Zap, SfxCount };

    ~Audio() { stop(); }
    void start();
    void stop();
    void play(Sfx sfx) { pending_.fetch_or(1u << sfx); }
    void setEnabled(bool enabled) { enabled_ = enabled; }
    void setFrenzy(bool active) { frenzy_ = active; }
    bool enabled() const { return enabled_; }

private:
    struct Voice {
        float frequency = 0, slide = 0, phase = 0, time = 0, duration = 0, volume = 0;
        int wave = 0;
        bool active = false;
    };

    static aaudio_data_callback_result_t onData(AAudioStream *, void *user, void *data, int32_t frames);
    void mix(int16_t *out, int frames);
    void trigger(Sfx sfx);

    AAudioStream *stream_ = nullptr;
    std::atomic<uint32_t> pending_{0};
    std::atomic<bool> enabled_{true};
    std::atomic<bool> frenzy_{false};
    Voice voices_[12];
    float musicTime_ = 0;
    int musicStep_ = 0;
    float musicPhase_ = 0;
    uint32_t noise_ = 12345;
    int sampleRate_ = 44100;
};

#endif
