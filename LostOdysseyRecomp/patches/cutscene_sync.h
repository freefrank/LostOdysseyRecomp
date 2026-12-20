#pragma once

#include <algorithm>

// Issue #772: keep a real-time cutscene's picture with its voice track.
// Decision only; the hook lives in cutscene_sync.cpp.
namespace cutscene_sync
{
// Stepped in real time, the picture gains on the voice. The subtitle keys of 103
// scenes run 0.10 % ahead of the English voice (Japanese, Italian and German:
// 0.11-0.15 %), the ratio of 30 to 29.97 fps. A 278 s scene ends 0.28 s ahead. A console's
// own clock differs again: its kernel reports 50 MHz for a 49.875 MHz time
// base, so games there run 0.25 % slow. This follows the voice, not that clock.
constexpr double PictureRate = 1 / 1.001;

// Sound lost to a stall is played late, not skipped, so the rest of the scene
// stays behind the picture. Let the picture run this much slower until the
// sound has caught up.
constexpr double CatchUpRate = 0.9;
constexpr double LateSeconds = 0.05;   // more than the audio driver's jitter
constexpr double InTimeSeconds = 0.025;
constexpr double NewSceneGap = 5.0;
// Longest lag to make up, 20 s at the slower rate. Fast-forward on a slow CPU
// can leave the sound much further behind.
constexpr double MaxLate = 2.0;

class Clock
{
public:
    // Factor for a step of the scene taken at `time`, with `sound` seconds of
    // audio produced by then and the scene at `position` seconds.
    double Rate(double time, double sound, double position)
    {
        const double passed = time - time_, played = sound - sound_;
        time_ = time;
        sound_ = sound;
        if (position < 0.1 || passed < 0 || passed > NewSceneGap)
        {
            late_ = 0;
            waiting_ = false;
            return PictureRate;
        }
        late_ = std::clamp(late_ + passed - played - (waiting_ ? passed * (1 - CatchUpRate) : 0), 0.0, MaxLate);
        waiting_ = late_ > (waiting_ ? InTimeSeconds : LateSeconds);
        return waiting_ ? PictureRate * CatchUpRate : PictureRate;
    }
    double Late() const { return late_; }

private:
    double time_ = 0, sound_ = 0;
    double late_ = 0; // how far the sound is behind the picture
    bool waiting_ = false;
};
}
