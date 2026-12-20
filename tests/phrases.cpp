#include "base.h"
#include "../src/rhythm/session.h"
#include <iostream>

// Exercise the production chart loader and two independent interpretations
// of the same notes. The comparison covers each position change in the riff.
int main(int argc, char **argv) {
    if (argc != 2)
        return 1;
    Song song;
    song.dir = fs::u8path(argv[1]);
    using enum rhythm::Technique;
    for (int level = 0; level < rhythm::levels; ++level) {
        auto notes = song.load(level);
        int expected[] = {0, 24, 56, 56, 120};
        int count = 0;
        rhythm::Session picks, legato;
        picks.reset(notes, level);
        legato.reset(notes, level);
        rhythm::Keys grip{};
        for (int i = 0; i < int(notes.size()) && notes[i].t < 29600; ++i) {
            auto n = notes[i];
            rhythm::Keys key{};
            key[n.l] = true;
            picks.step(n.t - 40, {});
            picks.step(n.t, key);
            if (n.technique == Pick) {
                legato.step(n.t - 40, {});
                grip = key;
            } else {
                ++count;
                if (n.technique == Hammer)
                    grip[n.l] = true;
                else
                    grip[notes[i - 1].l] = false;
            }
            legato.step(n.t, grip);
            if (legato.perfect != i + 1 || picks.perfect != i + 1 || legato.mistakes || picks.mistakes ||
                legato.score != picks.score || legato.combo != picks.combo) {
                std::cerr << "Divergence at " << n.t << " ms (level " << level << ")\n";
                return 2;
            }
        }
        std::cout << diffName[level] << "  " << count << " linked  " << legato.perfect << " hits  "
                  << legato.score << " points\n";
        if (count != expected[level])
            return 3;
    }
}
