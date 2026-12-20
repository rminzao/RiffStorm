#include "base.h"
#include <array>
#include <iostream>

namespace {
constexpr int frames = 264600;
constexpr int ramp = 256;

std::vector<float> signal(int n = frames) {
    std::vector<float> pcm(2 * n);
    for (int i = 0; i < n; ++i) {
        pcm[2 * i] = .5f;
        pcm[2 * i + 1] = -.25f;
    }
    return pcm;
}

std::vector<float> readFrames(Sound &player, int count) {
    std::vector<float> result(count * 2, -5.f);
    player.render(result.data(), count);
    return result;
}

void expect(const std::vector<float> &out, float gain, int left = -1, int length = ramp) {
    for (int i = 0; i < int(out.size() / 2); ++i) {
        const float level = left < 0 ? 1.f : float(max(0, left - i - 1)) / float(max(1, length - 1));
        check(out[i * 2] == .5f * gain * level && out[i * 2 + 1] == -.25f * gain * level,
              "Envelope ou canal inesperado");
    }
}

void manual(int volume) {
    Sound player;
    player.gain(volume);
    const float gain = volume / 100.f;
    const auto pcm = signal();
    player.playLia(pcm);
    expect(readFrames(player, 256), gain);
    check(player.active() && player.stopLia(), "O primeiro pedido foi perdido");
    expect(readFrames(player, ramp), gain, ramp);
    check(!player.active() && player.pos == 512 && !player.stopLia(), "A saída não terminou em um bloco");
    expect(readFrames(player, ramp), 0);
    check(player.data == pcm && player.volume == gain, "Fonte ou volume alterados");

    player.playLia(pcm);
    expect(readFrames(player, 100), gain);
    check(player.stopLia(), "A repetição não iniciou a saída");
    expect(readFrames(player, 37), gain, ramp);
    check(player.active() && player.stopLia(), "Segundo pedido descartado");
    expect(readFrames(player, 128), gain, ramp - 37);
    expect(readFrames(player, 512), gain, ramp - 37 - 128);
    check(!player.active() && player.pos == 100 + ramp, "Rearmou a saída ou avançou pela sobra");
}

void focusAndReplacement() {
    Sound player;
    player.gain(100);
    for (bool pending : {false, true}) {
        player.playLia(signal());
        expect(readFrames(player, 256), 1);
        if (pending) {
            player.stopLia();
            expect(readFrames(player, 32), 1, ramp);
        }
        const auto position = player.pos;
        check(player.stopLia(true) && !player.active(), "Perda de foco sem parada imediata");
        player.run(true);
        expect(readFrames(player, 256), 0);
        check(player.pos == position && !player.active(), "A passagem reiniciou com o foco");
    }

    player.playLia(signal());
    readFrames(player, 256);
    player.stopLia();
    readFrames(player, 70);
    player.playLia(signal());
    expect(readFrames(player, 256), 1);
    check(player.pos == 256 && player.stopLia(), "A repetição herdou a rampa");
    readFrames(player, 37);
    // Use the same number of frames: length alone cannot imply ownership.
    player.set(signal());
    player.run(true);
    check(!player.stopLia() && !player.stopLia(true), "Pedido antigo atingiu outra música");
    expect(readFrames(player, 256), 1);
    player.run(false);
    expect(readFrames(player, 256), 0);
    check(!player.active() && player.pos == 256, "A pausa comum avançou");
    player.run(true);
    expect(readFrames(player, 256), 1);
    check(player.pos == 512, "A retomada comum perdeu o relógio");
}

void endOfTrack() {
    Sound player;
    player.gain(75);
    for (int left : {257, 256, 73, 2, 1, 0}) {
        player.playLia(signal());
        expect(readFrames(player, frames - left), .75f);
        check(player.stopLia() == (left > 0), "Estado incorreto no fim exato");
        const int length = min(ramp, left);
        expect(readFrames(player, 512), .75f, length, length);
        check(!player.active() && player.pos == frames - left + length, "Passou do fim ou reiniciou");
    }
}
} // namespace

int main() {
    try {
        for (int volume : {0, 75, 100})
            manual(volume);
        focusAndReplacement();
        endOfTrack();
        std::cout << "Lia fade OK\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
