#include "base.h"
#include "../src/battle/rehearsal_chart.h"
#include <iostream>
#include <limits>

namespace {
using battle::checkRehearsalChart;
using rhythm::Technique;

void reject(const Chart &notes, int level, int stamp, const std::string &reason) {
    try {
        checkRehearsalChart(notes, level);
    } catch (const std::invalid_argument &error) {
        const std::string why = error.what();
        check(why.find(reason) != std::string::npos && why.ends_with(" em " + std::to_string(stamp) + " ms."),
              "Diagnóstico inesperado para " + std::to_string(stamp) + " ms. " + why);
        return;
    }
    throw std::runtime_error("Mapa inválido aceito em " + std::to_string(stamp) + " ms.");
}

Note &at(Chart &notes, int stamp) {
    auto it = std::find_if(notes.rbegin(), notes.rend(), [&](auto &n) { return n.t == stamp; });
    check(it != notes.rend(), "Ataque de teste ausente");
    return *it;
}

void add(Chart &notes, Note n) {
    notes.insert(std::lower_bound(notes.begin(), notes.end(), n), n);
}

void anchors(const Chart &notes, int level) {
    for (int start : {16000, 48000}) {
        auto missing = [&](int offset, const char *reason) {
            Chart edit = notes;
            std::erase_if(edit, [&](auto &n) { return n.t == start + offset; });
            reject(edit, level, start + offset, reason);
        };
        // Exercise every charge position, including the last offbeat of Insano.
        for (std::size_t i = 0; i < notes.size(); ++i) {
            const auto t = notes[i].t;
            if (t >= start && t < start + 8000 && (!i || notes[i - 1].t != t))
                missing(t - start, "carga");
        }
        for (int t : {level ? 12000 : 11500, 12500, 13500})
            missing(t, "defesa");
        for (int t : {18000, level ? 18500 : 19500, 20000, 21500}) {
            missing(t, "chamada");
            missing(t + 4000, "resposta");
        }

        // A legal colour change and a hold ending one ms before the seal.
        for (int offset : {7500, 13500, 25500}) {
            Chart edit = notes;
            auto &note = at(edit, start + offset);
            if (offset != 7500) {
                // Leave the following downbeat free on all chart difficulties.
                note.l = 0;
                while (std::any_of(edit.begin(), edit.end(), [&](const auto &n) {
                    return n.t == start + offset + 500 && n.l == note.l;
                }))
                    ++note.l;
            }
            note.d = 499;
            checkRehearsalChart(edit, level);
            note.d = 500;
            reject(edit, level, note.t, "prazo");
        }
    }
}

void inversion(const Chart &notes, int level) {
    const int width = rules[level].lanes;
    for (int start : {34000, 66000}) {
        const int end = start + 4000;
        Chart edit = notes;
        auto &first = at(edit, start);
        first.l = (first.l + 1) % width;
        checkRehearsalChart(edit, level);
        first.d = 1;
        reject(edit, level, start, "Sustentação");

        // Choose a different logical colour colliding with the first physical
        // key only after inversion, right on the 85 ms release boundary.
        edit = notes;
        const int held = width - 1 - at(edit, start).l;
        add(edit, {start - 150, held, 65});
        checkRehearsalChart(edit, level);
        at(edit, start - 150).d = 66;
        reject(edit, level, start, "soltar");
        at(edit, start - 150).d = 151;
        reject(edit, level, start - 150, "atravessa");

        edit = notes;
        at(edit, start).l = 0;
        add(edit, {start + 100, 1, 0, Technique::Hammer});
        reject(edit, level, start + 100, "Ligado");

        edit = notes;
        at(edit, end - 500).l = 0;
        at(edit, end).l = 1;
        at(edit, end).technique = Technique::Hammer;
        reject(edit, level, end, "Ligado");
        at(edit, end).technique = Technique::Pick;
        // The head is inside the window. Its late judgement may cross the end.
        add(edit, {end - 100, 0, 0});
        checkRehearsalChart(edit, level);
    }
}

void structure(const Chart &notes, int level) {
    Chart edit = notes;
    auto &hold = at(edit, 24000);
    hold.l = 1;
    hold.d = 1415;
    checkRehearsalChart(edit, level);
    hold.d = 1416;
    reject(edit, level, 25500, "soltar");
    hold.d = -1;
    reject(edit, level, 24000, "Duração");
    hold.d = std::numeric_limits<int>::max();
    reject(edit, level, 24000, "Duração");

    edit = notes;
    at(edit, 24000).l = rules[level].lanes;
    reject(edit, level, 24000, "Botão");
    edit = notes;
    add(edit, {24000, 0, 0});
    reject(edit, level, 24000, "repetido");
    edit = notes;
    const int maxFingers = level < 2 ? 1 : level == 2 ? 2 : 3;
    for (int lane = 0; lane <= maxFingers; ++lane)
        add(edit, {1000, lane, 0});
    reject(edit, level, 1000, "Acorde");

    edit = notes;
    add(edit, {24090, 1, 0});
    checkRehearsalChart(edit, level);
    at(edit, 24090).t = 24089;
    reject(edit, level, 24089, "próximos");
    edit.front().t = -1;
    reject(edit, level, -1, "fora do ensaio");
    edit = notes;
    edit.back().t = 80000;
    reject(edit, level, 80000, "fora do ensaio");
    edit.back().t = 79500;
    edit.back().d = 500;
    reject(edit, level, 79500, "Duração");
    edit = notes;
    at(edit, 24000).technique = static_cast<Technique>(3);
    reject(edit, level, 24000, "Técnica");

    const int last = 80000 - rhythm::hitWindow(level, true) - 2;
    for (int fingers = 1; fingers <= std::min(2, maxFingers); ++fingers) {
        const int t = last - (fingers == 2 ? rhythm::chordGraceMs : 0);
        edit = notes;
        add(edit, {t, 0, 0});
        if (fingers == 2)
            add(edit, {t, 2, 0});
        checkRehearsalChart(edit, level);
        for (auto &note : edit)
            if (note.t == t)
                ++note.t;
        reject(edit, level, t + 1, "julgamento");
    }
}
} // namespace

int main() {
    try {
        Song song;
        song.dir = fs::current_path();
        Song incomplete;
        incomplete.dir = song.dir / "incomplete";
        check(incomplete.load(0).front().technique == rhythm::Technique::Pick && !incomplete.load(4).empty(),
              "O ensaio alterou o carregamento normal");
        for (int level : {0, 1, 4}) {
            bool refused = false;
            try {
                incomplete.load(level, true);
            } catch (const std::exception &) {
                refused = true;
            }
            check(refused, "O duelo aceitou ligado, tempo inválido ou mapa ausente");
        }
        reject({}, -1, 0, "Nível");
        reject({}, rhythm::levels, 0, "Nível");
        reject({}, 0, 0, "vazio");
        for (int level = 0; level < rhythm::levels; ++level) {
            const Chart notes = song.load(level, true);
            checkRehearsalChart(notes, level);
            anchors(notes, level);
            inversion(notes, level);
            structure(notes, level);
            std::cout << diffName[level] << " " << notes.size() << " OK\n";
        }
    } catch (const std::exception &error) {
        std::cerr << error.what() << "\n";
        return 1;
    }
}
