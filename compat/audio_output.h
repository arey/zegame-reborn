// SPDX-License-Identifier: GPL-3.0-or-later
//
// Where the sound goes. The game plays on the default device; tests mix it themselves.
#pragma once

namespace zg::audio {

inline constexpr int kChannels = 2;
inline constexpr int kSampleRate = 44100;

enum class Output {
    Device, // default sound card, or a silent one when the computer has none
    Silent, // no sound, but the files still play at their real speed (scripts wait for them)
    Manual  // nothing moves until render() is called
};

// Used by the next TDirectSound::InitDSound().
void setOutput(Output output);

// With Output::Manual: mixes the next frames into 'samples' (kChannels floats per frame).
void render(float* samples, int frames);

} // namespace zg::audio
