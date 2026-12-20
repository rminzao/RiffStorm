#include "../src/game/contract_arrangement.h"
#include <algorithm>
#include <array>
#include <iostream>

namespace {
namespace edit = tour::arrangement;
using enum career::booking::Route;
using career::booking::Route;
using rhythm::Chart;
using rhythm::Technique;
using tour::setlist::Amplifier;
using tour::setlist::Cut;
using tour::setlist::Play;

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}
void reject(auto work) {
    try {
        work();
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("Accepted an invalid cut, missing gate or incompatible buffer");
}

void contract() {
    const auto bh = edit::program(BeloHorizonte);
    check(bh.route == BeloHorizonte && bh.amplifier == Amplifier::House && bh.tracks.size() == 2 &&
              bh.tracks[0].id == "Asfalto" && bh.tracks[1].id == "Betim" &&
              bh.tracks[0].cut == Cut::ShortNoLongSolo && bh.tracks[1].cut == Cut::ShortNoLongSolo,
          "Wrong short program");
    const auto festival = edit::program(Divinopolis);
    check(festival.route == Divinopolis && festival.amplifier == Amplifier::Band &&
              festival.tracks.size() == 1 && festival.tracks[0].id == "Asfalto" &&
              festival.tracks[0].opensWithGarageChorus,
          "Wrong festival opener");
    // No source and a source explicitly reporting zero guests and zero
    // payers mean different things. An absent gate cannot launch the set.
    reject([] { (void)edit::program(SeteLagoas); });
    const career::sete::Gate auditedEmpty;
    const auto full = edit::program(SeteLagoas, &auditedEmpty);
    check(full.route == SeteLagoas && full.amplifier == Amplifier::Band && full.tracks.size() == 1 &&
              full.tracks[0].id == "Asfalto" && full.tracks[0].cut == Cut::LongFullSolo &&
              auditedEmpty.stubs().empty(),
          "Invented tickets or removed the long solo");
    reject([&] { (void)edit::program(BeloHorizonte, &auditedEmpty); });
    reject([] { (void)edit::program(Decline); });
    reject([] { (void)edit::bounds(Divinopolis, 1); });
    reject([] { (void)edit::bounds(BeloHorizonte, 2); });
}

void chartEdges() {
    const Chart bh{{0, 0, 0}, {200, 1, 0, Technique::Hammer}, {35000, 2, 1667}, {36667, 4, 0}, {51000, 1, 0}};
    const auto kept = edit::trim(BeloHorizonte, 0, bh);
    check(std::ranges::equal(kept, std::span(bh).first(3)) && bh.size() == 5,
          "Changed a legal tail, linked note or half-open boundary");
    auto invalid = bh;
    ++invalid[2].d;
    reject([&] { (void)edit::trim(BeloHorizonte, 0, invalid); });
    const Chart festival{
        {20000, 4, 3333}, {23333, 0, 525}, {24500, 2, 0}, {24600, 3, 0, Technique::Hammer}, {70000, 4, 1975}};
    const Chart shifted{{2000, 0, 525}, {3167, 2, 0}, {3267, 3, 0, Technique::Hammer}, {48667, 4, 1975}};
    check(edit::trim(Divinopolis, 0, festival) == shifted && edit::trim(SeteLagoas, 0, festival) == festival,
          "Chart drift or lost notes");
    auto early = festival;
    ++early[0].d;
    reject([&] { (void)edit::trim(Divinopolis, 0, early); });
    const Chart cutPhrase{{23233, 0, 0}, {23333, 1, 0, Technique::Hammer}};
    reject([&] { (void)edit::trim(Divinopolis, 0, cutPhrase); });
    const Chart cutEnd{{33900, 0, 0}, {34000, 2, 0, Technique::Hammer}};
    reject([&] { (void)edit::trim(BeloHorizonte, 1, cutEnd); });
    for (const auto &bad : {Chart{}, Chart{{-1, 0, 0}}, Chart{{0, 0, -1}}, Chart{{1000, 1, 0}, {10, 0, 0}},
                            Chart{{0, 0, 0}, {73000, 0, 500}}, Chart{{50000, 2, 0}}})
        reject([&] { (void)edit::trim(BeloHorizonte, 0, bad); });
}

// These in-memory arrays carry sparse index markers only. No media is
// decoded, played or written. Left/right and mix/guitar values differ.
void buffers(Route route, std::size_t index, int total, int first, int end, int lead, int fade) {
    const career::sete::Gate auditedEmpty;
    const auto set = edit::program(route, route == SeteLagoas ? &auditedEmpty : nullptr);
    const Play play{set.route, index, set.tracks.at(index).id};
    const auto limits = edit::bounds(play.route, play.index);
    const auto musicFrames = lead + end - first;
    const int postroll = route == BeloHorizonte ? 8'820 : 0;
    const auto outputFrames = musicFrames + postroll;
    check(limits.id == play.id && limits.sourceFrames == total && limits.beginFrame == first &&
              limits.endFrame == end && limits.prerollFrames == lead && limits.fadeFrames == fade &&
              limits.musicFrames() == musicFrames && limits.outputFrames() == outputFrames,
          "Incorrect exact frame cut");
    const Chart notes{{limits.beginMs, 0, 10}, {limits.beginMs + 200, 1, 0}, {limits.endMs - 200, 4, 20}};
    const auto length = std::size_t(total) * 2;
    std::vector<float> mix(length);
    const bool withGuitar = route != SeteLagoas;
    std::vector<float> stem(withGuitar ? length : 0);
    const auto mark = [&](int frame) {
        const auto pos = std::size_t(frame) * 2;
        mix[pos] = .75f;
        mix[pos + 1] = -.5f;
        if (withGuitar) {
            stem[pos] = -.25f;
            stem[pos + 1] = .125f;
        }
    };
    mark(first);
    mark(first + 7);
    mark(end - 1);
    if (fade > 0) {
        mark(end - fade - 1);
        mark(end - fade);
        mark(end - 1 - (fade - 1) / 2);
    }
    if (first > 0)
        mark(first - 1);
    if (end < total)
        mark(end);
    const auto clip = edit::prepare(play, notes, mix, stem);
    const auto expectedSize = std::size_t(outputFrames) * 2;
    check(clip.notes.size() == 3 && clip.notes.front().t == limits.prerollMs &&
              clip.notes.back().t == notes.back().t - limits.beginMs + limits.prerollMs &&
              clip.mix.size() == expectedSize && clip.guitar.size() == (withGuitar ? expectedSize : 0),
          "Clip sizes, chart offsets or optional stem differ");
    const auto verify = [&](const std::vector<float> &original, const std::vector<float> &cut) {
        const auto silence = std::size_t(lead) * 2;
        check(std::all_of(cut.begin(), cut.begin() + silence, [](float value) { return value == 0.f; }),
              "Preroll leaked a source frame");
        check(std::equal(cut.begin() + silence, cut.end() - 2 * (postroll + fade), original.begin() + first * 2),
              "Moved or modified a stereo sample outside the fade");
        if (fade > 0) {
            const auto musicSize = std::size_t(musicFrames) * 2;
            check(std::all_of(cut.begin() + musicSize, cut.end(), [](float value) { return value == 0.f; }),
                  "Judgement postroll leaked audio");
            const auto left = musicSize - 2;
            const auto middle = left - (fade - 1);
            for (int channel : {0, 1}) {
                const auto frame = original[std::size_t(end - 1) * 2 + channel];
                check(frame != 0.f && cut[left + channel] == 0.f && cut[middle + channel] == frame * .5f &&
                          cut[musicSize - 2 * fade + channel] == frame,
                      "Incorrect fade endpoints, stereo mismatch or input mutation");
            }
        }
    };
    verify(mix, clip.mix);
    if (withGuitar)
        verify(stem, clip.guitar);
    reject([&] { (void)edit::prepare(play, notes, std::span(mix).first(length - 1)); });
    reject([&] { (void)edit::prepare(play, notes, std::span(mix).first(length - 2)); });
    reject([&] { (void)edit::prepare(play, notes, mix, std::span(mix).first(length - 2)); });
    reject([&] { (void)edit::prepare(play, notes, mix, {}, 48000, 2); });
    reject([&] { (void)edit::prepare(play, notes, mix, {}, 44100, 1); });
    reject([&] { (void)edit::prepare({route, index, "other"}, notes, mix); });
}
} // namespace

int main() {
    try {
        contract();
        chartEdges();
        buffers(BeloHorizonte, 0, 3'234'000, 0, 1'617'000, 0, 2205);
        buffers(BeloHorizonte, 1, 3'616'200, 0, 1'499'400, 0, 2205);
        buffers(Divinopolis, 0, 3'234'000, 1'029'000, 3'234'000, 88'200, 0);
        buffers(SeteLagoas, 0, 3'234'000, 0, 3'234'000, 0, 0);
        std::cout
            << "Arrangements OK: 4 cuts, stereo offsets, 2s preroll, 50ms fades, 200ms postroll, gate and edge guards\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
