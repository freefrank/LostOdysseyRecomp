// Picture and voice of a real-time cutscene (patches/cutscene_sync.h, #772).
#include <patches/cutscene_sync.h>
#include <cmath>
#include <cstdio>

int failures = 0;
void Expect(bool condition, const char* what, double value)
{
    if (!condition) { ++failures; std::printf("FAIL: %s (%f)\n", what, value); }
}

// Plays a scene of `length` seconds at 60 fps, with the sound (in whole 256
// sample frames) stopped or the scene paused in between; returns how far the
// scene is ahead of the place that matches the voice.
double Play(double length, double stallAt, double stall, double pauseAt, double pause)
{
    cutscene_sync::Clock clock;
    double position = 0, lost = 0, paused = 0;
    for (int i = 0; i < length * 60; ++i)
    {
        const double t = 100 + i / 60.0;
        if (stall && t - 100 >= stallAt && t - 100 < stallAt + stall) lost += 1 / 60.0;
        if (pause && t - 100 >= pauseAt && t - 100 < pauseAt + pause) { paused += 1 / 60.0; continue; }
        const double sound = std::floor((t - lost) * 187.5) / 187.5;
        position += clock.Rate(t, sound, position) / 60;
    }
    return position - (length - lost - paused) / 1.001;
}

int main()
{
    const double steady = Play(278, 0, 0, 0, 0);
    Expect(std::abs(steady) < 0.005, "an undisturbed scene keeps the voice's rate", steady);
    const double stalled = Play(278, 110, 0.37, 0, 0);
    Expect(std::abs(stalled) < 0.04, "the picture waits for sound lost to a stall", stalled);
    const double paused = Play(278, 0, 0, 60, 3);
    Expect(std::abs(paused) < 0.03, "a pause is not a stall", paused);
    cutscene_sync::Clock clock;
    clock.Rate(0, 0, 1);
    clock.Rate(1, 0, 2);
    Expect(clock.Late() > 0.9, "a long stall counts in full", clock.Late());
    clock.Rate(5, 0, 6);
    Expect(clock.Late() <= cutscene_sync::MaxLate, "the lag to make up is bounded", clock.Late());
    clock.Rate(6, 1, 0);
    Expect(clock.Late() == 0, "a new scene starts in time", clock.Late());
    if (!failures) std::puts("cutscene sync: ok");
    return failures != 0;
}
