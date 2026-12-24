// SPDX-License-Identifier: GPL-3.0-or-later
//
// Fixed time step: how many logic frames to play, whatever the refresh rate of the display.
#pragma once

#include <cstdint>

namespace zg {

class FixedStep {
  public:
    // Frames that are never caught up after a freeze longer than that.
    static constexpr int kMaxFrames = 5;

    // 'now' in nanoseconds. The first call, and the first one after reset(), plays one frame.
    int advance(uint64_t now, int framesPerSecond) {
        const uint64_t period = 1'000'000'000ULL / static_cast<uint64_t>(framesPerSecond);
        late += started ? now - last : period;
        started = true;
        last = now;
        uint64_t frames = late / period;
        if (frames > kMaxFrames) {
            late = 0;
            return kMaxFrames;
        }
        late -= frames * period;
        return static_cast<int>(frames);
    }

    void reset() {
        started = false;
        late = 0;
    }

  private:
    uint64_t last = 0;
    uint64_t late = 0;
    bool started = false;
};

} // namespace zg
