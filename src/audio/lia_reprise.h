#pragma once
#include <vector>

// Six seconds of the original Betim take, interleaved stereo at 44,100 Hz.
// No output device required. Empty means that the passage is unavailable.
[[nodiscard]] std::vector<float> decodeLiaReprise(const wchar_t *bass, const wchar_t *mix) noexcept;
