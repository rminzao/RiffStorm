#include "../src/game/contract_arrangement.h"
#include "../src/rhythm/session.h"
#include "../third_party/json.hpp"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace {
namespace fs = std::filesystem;
namespace edit = tour::arrangement;
using enum career::booking::Route;
using career::booking::Route;
using rhythm::Chart;
using Json = nlohmann::json;

constexpr std::array files{"facil.json", "medio.json", "dificil.json", "especialista.json", "insano.json"};
constexpr std::array asfalto{85, 153, 212, 279, 353};
constexpr std::array betim{102, 123, 144, 165, 228};
constexpr std::array bhAsfalto{42, 76, 106, 142, 190};
constexpr std::array bhBetim{45, 56, 67, 78, 111};
constexpr std::array opener{61, 105, 146, 187, 235};

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

// Read the authored JSON directly, without SDL, fallback charts, decoding,
// generating music or writing to the installed catalog.
Json read(const fs::path &path) {
    std::ifstream file(path, std::ios::binary);
    if (!file)
        throw std::runtime_error("Missing map fixture: " + path.filename().string());
    return Json::parse(file);
}

Chart load(const fs::path &path, int level, int count) {
    const auto input = read(path);
    check(input.is_array() && input.size() == std::size_t(count), "Unexpected source chart size");
    Chart notes;
    for (const auto &row : input) {
        check(row.is_array() && (row.size() == 3 || row.size() == 4), "Malformed note");
        for (const auto &item : row)
            check(item.is_number_integer() && item >= 0 && item <= 900000, "Invalid note value");
        const int technique = row.size() == 4 ? row[3].get<int>() : 0;
        const int lane = row[1].get<int>();
        check(technique <= 2 && lane < rhythm::rules[level].lanes, "Invalid marker or color");
        notes.push_back({row[0].get<int>(), lane, row[2].get<int>(), rhythm::Technique(technique)});
    }
    std::ranges::sort(notes);
    check(rhythm::normalizeTechniques(notes) == 0, "A source marker needed repair");
    return notes;
}

void judge(const Chart &notes, int level, int duration) {
    rhythm::Session game;
    game.reset(notes, level);
    std::array<int, rhythm::laneCount> end{};
    for (std::size_t i = 0; i < notes.size();) {
        const int time = notes[i].t;
        rhythm::Keys state{};
        for (int lane = 0; lane < rhythm::laneCount; ++lane)
            state[lane] = end[lane] > time;
        game.step(time - 1, state);
        while (i < notes.size() && notes[i].t == time) {
            const auto &note = notes[i++];
            state[note.l] = true;
            end[note.l] = note.t + note.d;
        }
        const auto result = game.step(time, state);
        check(result.last == rhythm::Judgement::Perfect && game.hits == int(i), "Unplayable attack or chord");
    }
    game.step(duration, {});
    check(game.pct() == 100 && !game.failed && !game.mistakes && !game.broken, "Release lost a sustain");
}

int verify(Route city, std::size_t index, const Chart &source, int level, int count) {
    const auto cut = edit::bounds(city, index);
    const auto notes = edit::trim(city, index, source);
    check(notes.size() == std::size_t(count), "Wrong number of retained notes");
    std::size_t position = 0;
    for (const auto &original : source) {
        const int end = original.t + original.d;
        check((original.t >= cut.beginMs || end <= cut.beginMs) &&
                  (original.t >= cut.endMs || end <= cut.endMs),
              "A held note crosses the clip boundary");
        if (original.t < cut.beginMs || original.t >= cut.endMs)
            continue;
        const auto &kept = notes.at(position++);
        check(kept.l == original.l && kept.d == original.d && kept.technique == original.technique &&
                  kept.t == original.t - cut.beginMs + cut.prerollMs,
              "Changed a lane, tail, technique or relative onset");
        // Compare each note to the actual PCM displacement in thousandths
        // of a frame. A rounded chart timestamp can differ by at most 0.5 ms.
        const auto chartShift = std::int64_t{kept.t - original.t} * edit::rate;
        const auto audioShift = std::int64_t{cut.prerollFrames - cut.beginFrame} * 1000;
        const auto drift = chartShift - audioShift;
        check(drift >= -edit::rate / 2 && drift <= edit::rate / 2, "Audio/chart displacement above 0.5 ms");
        check(std::int64_t{kept.t + kept.d} * edit::rate <=
                  std::int64_t{cut.musicFrames() - cut.fadeFrames} * 1000,
              "A retained attack or tail overlaps the fade");
    }
    check(position == notes.size(), "Phantom note added by clip");
    if (city == Divinopolis)
        check(notes.front().t == 2000 && cut.prerollFrames == 88'200 && cut.outputFrames() == 2'293'200,
              "Festival opener missed its silent preroll");
    if (city == SeteLagoas)
        check(notes == source, "Long version changed");
    judge(notes, level, edit::milliseconds(cut.outputFrames()));
    return int(notes.size());
}

void run(const fs::path &root) {
    const auto header = read(root / "Betim" / "faixa.json");
    const auto &solos = header.at("solos");
    check(solos.is_array() && !solos.empty(), "Missing Betim solo markers");
    for (const auto &solo : solos)
        check(solo.is_array() && solo.size() == 2 && solo[0] >= edit::bounds(BeloHorizonte, 1).endMs,
              "BH now crosses a marked Betim solo");
    check(header.at("duracao_ms") == edit::milliseconds(edit::bounds(BeloHorizonte, 1).sourceFrames),
          "Betim source length changed");
    int total = 0;
    for (int level = 0; level < rhythm::levels; ++level) {
        const auto a = load(root / "Asfalto" / files[level], level, asfalto[level]);
        const auto b = load(root / "Betim" / files[level], level, betim[level]);
        const int shortA = verify(BeloHorizonte, 0, a, level, bhAsfalto[level]);
        const int shortB = verify(BeloHorizonte, 1, b, level, bhBetim[level]);
        const int festival = verify(Divinopolis, 0, a, level, opener[level]);
        // Inspect the chart only. No admission figures or activation of the date.
        const int full = verify(SeteLagoas, 0, a, level, asfalto[level]);
        total += shortA + shortB + festival + full;
        std::cout << files[level] << " BH " << shortA << "+" << shortB << ", festival " << festival
                  << ", full " << full << '\n';
    }
    std::cout << "Contract maps OK: 10 inputs, 20 cuts, " << total << " retained notes, 100% headless\n";
}
} // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t *argv[]) {
#else
int main(int argc, char *argv[]) {
#endif
    try {
        check(argc == 2, "Usage: contract_arrangement_maps <Musicas>");
        run(fs::path(argv[1]));
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
