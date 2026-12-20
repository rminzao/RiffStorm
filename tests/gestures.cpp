#include "../src/input/dualsense.h"
#include <cstdlib>

int main() {
    ds::Motion motion;
    auto tilt = [&](float angle, int frames) {
        int count = 0;
        for (int i = 0; i < frames; ++i)
            count += motion.read(-9.81f * std::sin(angle), 9.81f * std::cos(angle), 0, 0, 0, 10);
        return count;
    };
    if (tilt(0, 45) || tilt(1, 7) || tilt(0, 35) || tilt(-1, 50))
        return 1;
    if (tilt(0, 40) || tilt(1, 90) != 1 || tilt(1, 100) != 0 || tilt(0, 45) || tilt(1, 90) != 1)
        return 2;
    ds::Show show;
    if (!show.update(1200, 10, true, 0, false, 0, 1120, 500, false))
        return 3;
    if (show.update(1250, 10, true, 0, false, 0, 1120, 500, false) || show.points != 250)
        return 4;
    if (ds::heartbeat(0, 55) > 0 || !ds::heartbeat(0, 14) || ds::heartbeat(220, 14))
        return 5;
    auto out = ds::effects(1, 5);
    if (out[0] != 12 || out[1] != 16 || out[10] != 5 || out[21] != 1 || out[43] != 63)
        return 6;
    auto off = ds::effects(0, -1);
    if (off[10] != 5 || off[21] != 5 || off[1])
        return 7;
}
