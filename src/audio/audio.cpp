#define MA_NO_RESOURCE_MANAGER
#define MA_NO_ENGINE
#define MA_NO_NODE_GRAPH
#define MA_NO_DEVICE_IO
#define MA_NO_ENCODING
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
#include <vector>
#include <stdexcept>
std::vector<float> decode(const wchar_t *path) {
    ma_decoder_config c = ma_decoder_config_init(ma_format_f32, 2, 44100);
    ma_decoder d;
    if (ma_decoder_init_file_w(path, &c, &d) != MA_SUCCESS)
        throw std::runtime_error("Áudio inválido. Use MP3, WAV ou FLAC.");
    std::vector<float> out;
    float buf[8192];
    ma_uint64 n;
    do {
        n = 0;
        ma_decoder_read_pcm_frames(&d, buf, 4096, &n);
        out.insert(out.end(), buf, buf + 2 * n);
    } while (n && out.size() <= 44100 * 2 * 60 * 15);
    ma_decoder_uninit(&d);
    if (out.size() < 88200 || out.size() > 44100 * 2 * 60 * 15)
        throw std::runtime_error("Escolha uma faixa de 1 segundo a 15 minutos.");
    return out;
}

#include "lia_reprise.h"
#include <windows.h>
#include <bcrypt.h>
#include <array>
#include <cstdio>
#include <cstring>
#include <memory>
#include <share.h>
#include <span>

#pragma comment(lib, "bcrypt.lib")

namespace {
constexpr ma_uint32 rate = 44'100;
constexpr ma_uint64 beginFrame = 76 * rate, bandFrame = 79 * rate + rate / 2, endFrame = 82 * rate;
constexpr std::size_t channels = 2;
struct Segment {
    ma_uint64 first;
    std::array<unsigned char, 16> streamId;
    std::array<unsigned char, 32> digest;
};

// STREAMINFO identifies the original recording. SHA-256 covers exactly the
// decoded window as little-endian float32 L/R, not its FLAC tags or filename.
constexpr Segment bassPart{
    beginFrame,
    {0xee, 0x80, 0xdf, 0x41, 0x87, 0xec, 0x80, 0x48, 0xbb, 0x49, 0x08, 0xbc, 0x62, 0x24, 0x4d, 0x49},
    {0x40, 0x24, 0x96, 0x43, 0x17, 0x5a, 0xcb, 0x1a, 0xbf, 0x91, 0x1f, 0xba, 0xe0, 0xe6, 0x4f, 0x61,
     0x8a, 0x21, 0x5f, 0xaf, 0xdf, 0x2d, 0xe0, 0x31, 0x66, 0x71, 0x6c, 0x41, 0x2b, 0xb7, 0x50, 0x26}};
constexpr Segment bandPart{
    bandFrame,
    {0xcd, 0xe2, 0xea, 0x41, 0x35, 0x93, 0x6d, 0xe1, 0xe9, 0x0f, 0x0c, 0x7d, 0x89, 0xdf, 0xfb, 0xcd},
    {0x90, 0x16, 0x8f, 0x9d, 0xba, 0xc5, 0x83, 0x53, 0x08, 0xd6, 0xe0, 0x3f, 0xe3, 0x0e, 0xe1, 0x97,
     0xe8, 0x5c, 0xfd, 0x75, 0xcb, 0xa9, 0xdd, 0xff, 0xf4, 0xe2, 0x95, 0x06, 0xbc, 0xda, 0xfc, 0xba}};

// Supply the same file handle to the header check and miniaudio. The decoder
// owns its codec state but not the stream supplied through these callbacks.
ma_result readFile(ma_decoder *decoder, void *out, size_t size, size_t *read) {
    auto *file = static_cast<std::FILE *>(decoder->pUserData);
    const auto n = std::fread(out, 1, size, file);
    if (read)
        *read = n;
    if (std::ferror(file))
        return MA_IO_ERROR;
    return n || !size ? MA_SUCCESS : MA_AT_END;
}

ma_result seekFile(ma_decoder *decoder, ma_int64 offset, ma_seek_origin origin) {
    const int from = origin == ma_seek_origin_start     ? SEEK_SET
                     : origin == ma_seek_origin_current ? SEEK_CUR
                                                        : SEEK_END;
    return _fseeki64(static_cast<std::FILE *>(decoder->pUserData), offset, from) == 0 ? MA_SUCCESS
                                                                                      : MA_IO_ERROR;
}

bool readSegment(const wchar_t *path, const Segment &part, std::span<float> pcm) {
    std::unique_ptr<std::FILE, decltype(&std::fclose)> file(_wfsopen(path, L"rb", _SH_DENYWR), &std::fclose);
    if (!file)
        return false;
    std::array<unsigned char, 42> h{};
    if (std::fread(h.data(), 1, h.size(), file.get()) != h.size() || std::memcmp(h.data(), "fLaC", 4) ||
        (h[4] & 0x7f) || h[5] || h[6] || h[7] != 34)
        return false;
    const int bits = 1 + ((h[20] & 1) << 4) + (h[21] >> 4);
    if (bits != 24 || std::memcmp(h.data() + 26, part.streamId.data(), part.streamId.size()) ||
        std::fseek(file.get(), 0, SEEK_SET) != 0)
        return false;

    auto config = ma_decoder_config_init(ma_format_f32, 0, 0);
    config.encodingFormat = ma_encoding_format_flac;
    ma_decoder decoder{};
    if (ma_decoder_init(readFile, seekFile, file.get(), &config, &decoder) != MA_SUCCESS)
        return false;
    const std::unique_ptr<ma_decoder, decltype(&ma_decoder_uninit)> cleanup(&decoder, &ma_decoder_uninit);
    ma_format format{};
    ma_uint32 count{}, sampleRate{};
    ma_uint64 length{}, read{};
    const auto frames = pcm.size() / channels;
    if (ma_decoder_get_data_format(&decoder, &format, &count, &sampleRate, nullptr, 0) != MA_SUCCESS ||
        format != ma_format_f32 || count != channels || sampleRate != rate ||
        ma_decoder_get_length_in_pcm_frames(&decoder, &length) != MA_SUCCESS || length != endFrame ||
        ma_decoder_seek_to_pcm_frame(&decoder, part.first) != MA_SUCCESS ||
        ma_decoder_read_pcm_frames(&decoder, pcm.data(), frames, &read) != MA_SUCCESS || read != frames ||
        std::ferror(file.get()))
        return false;

    std::array<unsigned char, 32> hash{};
    return BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, reinterpret_cast<PUCHAR>(pcm.data()),
                      static_cast<ULONG>(pcm.size_bytes()), hash.data(),
                      static_cast<ULONG>(hash.size())) == 0 &&
           hash == part.digest;
}
} // namespace

std::vector<float> decodeLiaReprise(const wchar_t *bass, const wchar_t *mix) noexcept try {
    if (!bass || !*bass || !mix || !*mix)
        return {};
    std::vector<float> out(channels * (endFrame - beginFrame));
    constexpr auto split = channels * (bandFrame - beginFrame);
    if (!readSegment(bass, bassPart, std::span(out).first(split)) ||
        !readSegment(mix, bandPart, std::span(out).subspan(split)))
        return {};
    return out;
} catch (const std::bad_alloc &) {
    return {};
}
