#pragma once
#include "contract_set.h"
#include "../rhythm/legato.h"
#include <algorithm>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace tour::arrangement {
using career::booking::Route;
inline constexpr int rate = 44'100;
inline constexpr int stereo = 2;

// Source intervals are half-open. Frames are authoritative for PCM. Round
// once into chart time, never convert those rounded times back into frames.
constexpr int milliseconds(int frames) {
    return int((std::int64_t{frames} * 1000 + rate / 2) / rate);
}

struct Bounds {
    std::string_view id;
    int sourceFrames, beginFrame, endFrame, prerollFrames;
    int beginMs = milliseconds(beginFrame);
    int endMs = milliseconds(endFrame);
    int prerollMs = milliseconds(prerollFrames);
    int fadeFrames = endFrame < sourceFrames ? rate / 20 : 0;
    // At +300 ms calibration the last Betim pick can still be pending
    // when the short edit ends. Keep its clock alive through the late
    // judgement window without advancing the chart or extending the fade.
    constexpr int musicFrames() const { return prerollFrames + endFrame - beginFrame; }
    constexpr int outputFrames() const { return musicFrames() + (endFrame < sourceFrames ? rate / 5 : 0); }
};

[[nodiscard]] constexpr Bounds bounds(Route route, std::size_t index) {
    constexpr int asfalto = 3'234'000, betim = 3'616'200;
    if (route == Route::BeloHorizonte && index == 0)
        return {"Asfalto", asfalto, 0, 1'617'000, 0};
    if (route == Route::BeloHorizonte && index == 1)
        return {"Betim", betim, 0, 1'499'400, 0};
    if (route == Route::Divinopolis && index == 0)
        return {"Asfalto", asfalto, 1'029'000, asfalto, 2 * rate};
    if (route == Route::SeteLagoas && index == 0)
        return {"Asfalto", asfalto, 0, asfalto, 0};
    throw std::invalid_argument("A faixa não pertence a este contrato.");
}

// A non-null gate is the host's explicit attestation, including an audited
// empty house. A preview, a guessed crowd or an absent source cannot start it.
[[nodiscard]] inline setlist::Program program(Route route, const career::sete::Gate *gate = nullptr) {
    using setlist::Amplifier;
    using setlist::Cut;
    if ((route == Route::SeteLagoas) != (gate != nullptr))
        throw std::invalid_argument("A conferência de portaria é exclusiva e obrigatória em Sete Lagoas.");
    const auto id = [&](std::size_t index) { return std::string(bounds(route, index).id); };
    switch (route) {
    case Route::BeloHorizonte:
        return {route, Amplifier::House, {{id(0), Cut::ShortNoLongSolo}, {id(1), Cut::ShortNoLongSolo}}};
    case Route::Divinopolis:
        return {route, Amplifier::Band, {{id(0), Cut::Other, true}}};
    case Route::SeteLagoas:
        return {route, Amplifier::Band, {{id(0), Cut::LongFullSolo}}};
    default:
        throw std::invalid_argument("Sem repertório para essa data.");
    }
}

[[nodiscard]] inline rhythm::Chart trim(Route route, std::size_t index, std::span<const rhythm::Note> notes) {
    const auto cut = bounds(route, index);
    const auto length = milliseconds(cut.sourceFrames);
    rhythm::Chart result;
    result.reserve(notes.size());
    int previous = -1;
    for (auto note : notes) {
        if (note.t < 0 || note.t < previous || note.t >= length || note.d < 0 || note.d > length - note.t ||
            note.l < 0 || note.l >= rhythm::laneCount)
            throw std::invalid_argument("Mapa incompatível com o arranjo.");
        const int tail = note.t + note.d;
        if ((note.t < cut.beginMs && tail > cut.beginMs) || (note.t < cut.endMs && tail > cut.endMs))
            throw std::invalid_argument("Uma sustentação atravessa o corte.");
        if (previous >= cut.beginMs && previous < cut.endMs && note.t >= cut.endMs &&
            note.technique != rhythm::Technique::Pick)
            throw std::invalid_argument("Uma sequência ligada cruza o final do corte.");
        previous = note.t;
        if (note.t < cut.beginMs || note.t >= cut.endMs)
            continue;
        note.t += cut.prerollMs - cut.beginMs;
        result.push_back(note);
    }
    if (result.empty() || rhythm::normalizeTechniques(result) != 0)
        throw std::invalid_argument("Faltam notas ou há ligados incompletos no arranjo.");
    return result;
}

struct Clip {
    rhythm::Chart notes;
    std::vector<float> mix, guitar;
};

// Call before handing buffers to the audio device. Both channels of the mix
// and the optional aligned guitar use the same frame offsets and fade.
[[nodiscard]] inline Clip prepare(const setlist::Play &play, std::span<const rhythm::Note> notes,
                                  std::span<const float> mix, std::span<const float> guitar = {},
                                  int sampleRate = rate, int channels = stereo) {
    const auto cut = bounds(play.route, play.index);
    if (play.id != cut.id || sampleRate != rate || channels != stereo ||
        mix.size() != std::size_t(cut.sourceFrames) * stereo ||
        (!guitar.empty() && guitar.size() != mix.size()))
        throw std::invalid_argument("Faixa, duração ou canais incompatíveis com o arranjo.");
    Clip clip{trim(play.route, play.index, notes), {}, {}};
    const auto slice = [&](std::span<const float> input, std::vector<float> &output) {
        output.resize(std::size_t(cut.outputFrames()) * stereo);
        std::copy_n(input.begin() + cut.beginFrame * stereo, (cut.endFrame - cut.beginFrame) * stereo,
                    output.begin() + cut.prerollFrames * stereo);
        for (int i = 0; i < cut.fadeFrames; ++i) {
            const float gain = float(i) / float(cut.fadeFrames - 1);
            const auto left = std::size_t(cut.musicFrames() - 1 - i) * stereo;
            output[left] *= gain;
            output[left + 1] *= gain;
        }
    };
    slice(mix, clip.mix);
    if (!guitar.empty())
        slice(guitar, clip.guitar);
    return clip;
}
} // namespace tour::arrangement
