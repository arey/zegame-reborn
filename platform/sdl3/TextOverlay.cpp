// SPDX-License-Identifier: GPL-3.0-or-later
#include "TextOverlay.h"

#include <utility>

namespace zg::text {
namespace {

std::vector<Item> pending;
std::vector<Item> visible;

} // namespace

void add(Item item) {
    pending.push_back(std::move(item));
}

void endFrame() {
    visible.swap(pending);
    pending.clear();
}

const std::vector<Item>& shown() {
    return visible;
}

void clear() {
    pending.clear();
    visible.clear();
}

} // namespace zg::text
