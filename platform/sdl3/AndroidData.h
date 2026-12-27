// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace zg {

// Copies the game data out of the APK at the first start of each version.
bool installAndroidData(const char* version);

} // namespace zg
