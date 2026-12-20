#include "../src/audio/lia_reprise.h"
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_ENGINE
#define MA_NO_NODE_GRAPH
#define MA_NO_DEVICE_IO
#define MA_NO_ENCODING
#include "miniaudio.h"
#include <windows.h>
#include <fstream>
#include <memory>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

// The game's existing full-track decoder is a test oracle only.
std::vector<float> decode(const wchar_t *path);

namespace {
constexpr std::size_t channels = 2;
constexpr std::size_t start = 3'351'600, split = 3'505'950, end = 3'616'200;
constexpr std::size_t join = split - start;

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void match(const wchar_t *source, std::size_t first, std::size_t last, const std::vector<float> &actual) {
    const auto all = decode(source);
    check(all.size() == end * channels &&
              std::equal(all.begin() + channels * first, all.begin() + channels * last,
                         actual.begin() + channels * (first - start)),
          "Bounded seek did not match the original samples");
}

// The public API accepts paths only. At the decoder boundary, restrict
// miniaudio's view of the *same* bytes instead of writing a damaged FLAC.
// The STREAMINFO block still promises the entire song in both cases.
void truncatedMix(const wchar_t *mix, const std::vector<float> &reference) {
    std::ifstream input(mix, std::ios::binary | std::ios::ate);
    const std::streamoff size = input.tellg();
    constexpr std::size_t missing = 4'096;
    check(input && size > std::streamoff(missing) && size <= 64 * 1024 * 1024,
          "Unexpected FLAC fixture size");
    std::vector<unsigned char> file(static_cast<std::size_t>(size));
    check(bool(input.seekg(0).read(reinterpret_cast<char *>(file.data()), size)),
          "Could not read FLAC fixture");

    constexpr ma_uint64 wanted = end - split;
    const auto tail = [&](std::size_t limit) {
        auto config = ma_decoder_config_init(ma_format_f32, 0, 0);
        config.encodingFormat = ma_encoding_format_flac;
        ma_decoder decoder{};
        check(ma_decoder_init_memory(file.data(), limit, &config, &decoder) == MA_SUCCESS,
              "Truncation test lost the original FLAC header");
        const std::unique_ptr<ma_decoder, decltype(&ma_decoder_uninit)> release(&decoder, &ma_decoder_uninit);
        ma_uint64 declared{}, count{};
        check(ma_decoder_get_length_in_pcm_frames(&decoder, &declared) == MA_SUCCESS && declared == end &&
                  ma_decoder_seek_to_pcm_frame(&decoder, split) == MA_SUCCESS,
              "Cannot reach the original splice");
        std::vector<float> pcm(channels * wanted);
        const auto status = ma_decoder_read_pcm_frames(&decoder, pcm.data(), wanted, &count);
        check(
            count > 0 && count <= wanted &&
                std::equal(pcm.begin(), pcm.begin() + channels * count, reference.begin() + channels * join),
            "Decoded prefix does not belong to the original mix");
        if (limit == file.size())
            check(status == MA_SUCCESS && count == wanted, "The intact mix did not decode fully");
        else {
            check(count < wanted, "The shortened stream unexpectedly supplied an entire window");
            std::cout << "Limited FLAC: status " << int(status) << ", " << count << " of " << wanted
                      << " frames despite a declared " << declared << ".\n";
        }
    };
    tail(file.size());
    tail(file.size() - missing);
}

void production(const wchar_t *bass, const wchar_t *mix) {
    const auto audio = decodeLiaReprise(bass, mix);
    check(audio.size() == 264'600 * channels, "Production excerpt missing or wrong length");
    match(bass, start, split, audio);
    match(mix, split, end, audio);
    truncatedMix(mix, audio);
    check(std::ranges::all_of(audio, [](float n) { return std::isfinite(n); }), "Non-finite sample");

    // Independent PCM24 landmarks from the original soundfile render.
    const auto at = [&](std::size_t frame, int left, int right) {
        return audio[2 * frame] * 8'388'608 == float(left) &&
               audio[2 * frame + 1] * 8'388'608 == float(right);
    };
    check(at(0, 0, 0) && at(89, 40, 40) && at(130'712, -1, -1) && at(join - 1, 0, 0) && at(join, 36, 22) &&
              at(join + 1, -232, -70) && at(join + 22'050, 864'097, -1'478'542) &&
              at(join + 110'240, 0, -1) && at(end - start - 1, 0, 0),
          "Shifted boundary or channel order");
    for (std::size_t beat : {44'100, 132'300})
        check(std::all_of(audio.begin() + channels * beat, audio.begin() + channels * (beat + 22'050),
                          [](float n) { return n == 0; }),
              "The third beat must stay silent");

    check(decodeLiaReprise(mix, bass).empty() && decodeLiaReprise(bass, bass).empty() &&
              decodeLiaReprise(mix, mix).empty(),
          "Wrong role accepted");
    check(decodeLiaReprise(bass, L".").empty() && decodeLiaReprise(bass, L"").empty(),
          "Leaked a partial bass track");
    DWORD before{}, after{};
    check(GetProcessHandleCount(GetCurrentProcess(), &before) != 0, "Cannot count handles");
    for (int n = 0; n < 8; ++n)
        check(decodeLiaReprise(bass, mix) == audio && decodeLiaReprise(bass, bass).empty(),
              "Repeated read changed the passage or leaked a partial result");
    check(GetProcessHandleCount(GetCurrentProcess(), &after) && after <= before,
          "A successful read or failed second stream leaked a file handle");
    std::cout << "Original Betim: 154350 bass + 110250 mix frames, all 529200 samples matched, handles "
              << before << " -> " << after << ".\n";
}
} // namespace

int wmain(int argc, wchar_t **argv) try {
    check(argc >= 1 && argc <= 4, "Usage: lia_reprise_audio [bass.flac mix.flac] [unrelated.flac]");
    check(decodeLiaReprise(nullptr, nullptr).empty() && decodeLiaReprise(nullptr, argv[0]).empty() &&
              decodeLiaReprise(argv[0], nullptr).empty() && decodeLiaReprise(L"", argv[0]).empty() &&
              decodeLiaReprise(argv[0], argv[0]).empty() &&
              decodeLiaReprise(L".\\missing-clip\\missing.flac", argv[0]).empty(),
          "Invalid or missing input returned audio");

    // The default test has no dependency on any production material.
    if (argc == 2 || argc == 4) {
        const auto *other = argv[argc - 1];
        check(!decode(other).empty() && decodeLiaReprise(other, other).empty(),
              "Expected a valid but unrelated recording");
        if (argc == 4)
            check(decodeLiaReprise(argv[1], other).empty(), "Unrelated mix was accepted");
    }
    if (argc >= 3)
        production(argv[1], argv[2]);
    else
        std::cout << "Failure cases only. Production tracks were not supplied.\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
