#pragma once

#include <algorithm>

// Issue #772: keep a real-time cutscene's picture with its voice track.
// Decision only; the hook lives in cutscene_sync.cpp.
namespace cutscene_sync
{
// The scenes are timed in 29.97 fps video frames, but the game steps them as
// 30 fps frames in real time: the picture gains 0.1 % on the voice, 0.28 s by
// the end of a 278 s scene.
constexpr double PictureRate = 1 / 1.001;

// Sound lost to a stall is played late, not skipped, so the rest of the scene
// stays behind the picture. Let the picture run this much slower until the
// sound has caught up.
constexpr double CatchUpRate = 0.9;
constexpr double LateSeconds = 0.05;   // more than the audio driver's jitter
constexpr double InTimeSeconds = 0.025;
constexpr double NewSceneGap = 5.0;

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
        late_ = std::max(0.0, late_ + passed - played - (waiting_ ? passed * (1 - CatchUpRate) : 0));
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
