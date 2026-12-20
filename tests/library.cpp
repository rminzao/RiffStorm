#include "partida.h"
#include <iostream>
#include <set>

int main(int argc, char **argv) {
    try {
        if (argc > 1)
            fs::current_path(fs::u8path(argv[1]));
        auto songs = library();
        check(!songs.empty(), "Biblioteca vazia");
        int count = 0;
        for (auto &track : songs) {
            auto audio = decode(track.audio.c_str());
            int duration = int(audio.size() / 88.2);
            auto stem = track.dir / "guitarra.flac";
            if (fs::exists(stem)) {
                auto isolated = decode(stem.c_str());
                check(isolated.size() == audio.size(), "Duração da guitarra");
                check(any_of(isolated.begin(), isolated.end(), [](float s) { return abs(s) > .03f; }),
                      "Guitarra vazia");
            }
            int previous = 0;
            cout << track.title << " ";
            for (int d = 0; d < levels; d++) {
                auto notes = track.load(d);
                check(notes.size() > previous, "Densidade");
                previous = int(notes.size());
                set<int> lanes;
                int group = 0, stamp = -100, maxChord = 0;
                array<int, 5> next{};
                for (const auto &note : notes) {
                    if (note.t != stamp) {
                        check(note.t - stamp >= 90, "Intervalo");
                        group = 0;
                        stamp = note.t;
                    }
                    maxChord = max(maxChord, ++group);
                    check(note.l < rules[d].lanes && note.t >= next[note.l], "Colisão ou coluna");
                    lanes.insert(note.l);
                    next[note.l] = note.t + note.d + 85;
                    check(note.t + note.d < duration, "Nota depois do áudio");
                    if (track.dir.filename() == "Sunshine" && note.t >= 117500 && note.t < 169500)
                        check(group == 1, "Acorde sobre o solo");
                }
                check(lanes.size() == rules[d].lanes && maxChord <= (d < 2 ? 1 : d == 2 ? 2 : 3), "Regras");
                game.reset(move(notes), d);
                size_t index = 0;
                array<int, 5> release{};
                for (int t = 0; t < duration; t += 10) {
                    while (index < game.notes.size() && game.notes[index].t <= t) {
                        auto n = game.notes[index++];
                        release[n.l] = n.t + max(50, n.d);
                    }
                    array<bool, 5> keys{};
                    for (int l = 0; l < 5; l++)
                        keys[l] = release[l] > t;
                    game.step(t, keys);
                }
                check(game.perfect == previous && game.best == previous && game.pct() == 100 && !game.broken,
                      "Simulação da partida");
                cout << previous << " ";
                count++;
            }
            cout << "OK" << endl;
        }
        cout << count << " mapas OK" << endl;
        return 0;
    } catch (const exception &e) {
        cerr << e.what() << endl;
        return 1;
    }
}
