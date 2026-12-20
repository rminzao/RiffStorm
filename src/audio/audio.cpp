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
