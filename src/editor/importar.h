#pragma once
#include "ui.h"
// Spectral flux approximation using four one-pole crossover filters.
// Windows of 10 ms. Select local peaks before applying difficulty spacing.
array<Chart, levels> suggest(const vector<float> &samples) {
    struct Peak {
        float strength;
        int lane;
    };
    vector<Peak> peaks;
    float lp[4]{}, prev[5]{};
    const float coeff[] = {.019f, .051f, .14f, .37f};
    for (size_t i = 0; i + 882 <= samples.size(); i += 882) {
        float energy[5]{};
        for (int j = 0; j < 882; j += 2) {
            float x = .5f * (samples[i + j] + samples[i + j + 1]), last = 0;
            for (int k = 0; k < 4; k++) {
                lp[k] += coeff[k] * (x - lp[k]);
                float d = lp[k] - last;
                energy[k] += d * d;
                last = lp[k];
            }
            energy[4] += (x - last) * (x - last);
        }
        float flux = 0, best = -1;
        int lane = 0;
        for (int k = 0; k < 5; k++) {
            float e = sqrt(energy[k]) * (1 + .35f * k);
            float change = max(0.f, e - prev[k]);
            prev[k] = e;
            flux += change;
            if (change > best) {
                best = change;
                lane = k;
            }
        }
        peaks.push_back({flux, lane});
    }
    array<Chart, levels> all;
    int space[levels] = {55, 36, 24, 16, 11};
    int count[levels]{};
    for (int i = 3; i + 3 < int(peaks.size()); i++) {
        auto p = peaks[i];
        if (p.strength < .075f)
            continue;
        float mean = 0, top = 0;
        for (int k = max(0, i - 20); k < min(i + 21, int(peaks.size())); k++) {
            mean += peaks[k].strength;
            if (abs(i - k) <= 3)
                top = max(top, peaks[k].strength);
        }
        if (p.strength < top || p.strength < mean / 41 * 1.55f)
            continue;
        for (int d = 0; d < levels; d++) {
            auto &v = all[d];
            if (!v.empty() && i * 10 - v.back().t < space[d] * 10)
                continue;
            int lane = (p.lane * (rules[d].lanes - 1) + 2) / 4;
            int n = ++count[d];
            int size = 1;
            if (d >= 2 && n % (d == 2 ? 9 : d == 3 ? 5 : 3) == 0)
                size = 2;
            if (d >= 3 && n % (d == 3 ? 24 : 12) == 0)
                size = 3;
            chord(v, i * 10, lane, size);
        }
    }
    for (auto &v : all) {
        sort(v.begin(), v.end());
        for (size_t n = 0; n + 1 < v.size(); n++) {
            int gap = v[n + 1].t - v[n].t;
            if (gap >= 520 && (n == 0 || v[n - 1].t != v[n].t))
                v[n].d = min(gap - 170, 650);
        }
    }
    return all;
}
fs::path chooseFile() {
    wchar_t file[4096]{};
    OPENFILENAMEW f{};
    f.lStructSize = sizeof(f);
    f.lpstrFile = file;
    f.nMaxFile = 4096;
    f.lpstrFilter = L"Áudio (MP3, WAV, FLAC)\0*.mp3;*.wav;*.flac\0\0";
    f.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    return GetOpenFileNameW(&f) ? fs::path(file) : fs::path{};
}
fs::path importFile(fs::path path) {
    auto audio = decode(path.c_str());
    auto maps = suggest(audio);
    auto title = utf(path.stem().wstring());
    string artist = "Minha coleção";
    size_t p = title.find(" - ");
    if (p != string::npos) {
        artist = title.substr(0, p);
        title = title.substr(p + 3);
    }
    fs::path dir = fs::path("Musicas") / path.stem();
    int i = 1;
    while (fs::exists(dir))
        dir = fs::path("Musicas") / (path.stem().wstring() + L" (" + to_wstring(++i) + L")");
    fs::create_directories(dir);
    Song s{dir, dir / (L"musica" + path.extension().wstring()), title, artist};
    fs::copy_file(path, s.audio);
    for (int d = 0; d < levels; d++)
        s.save(d, maps[d]);
    saveJson(dir / "faixa.json",
             J{{"titulo", title}, {"artista", artist}, {"audio", utf(s.audio.filename().wstring())}});
    return dir;
}
