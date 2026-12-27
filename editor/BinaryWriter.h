// SPDX-License-Identifier: GPL-3.0-or-later
//
// Writes the files of the maps, value by value: the counterpart of compat/binary_reader.h.
#pragma once

#include "binary_reader.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace zg::editor {

// A text field of fixed size. The bytes after the terminator are kept as they were read, so that
// a map which was not changed is written back identical.
template <std::size_t N> struct FixedText {
    std::array<char, N> bytes{};

    std::string str() const {
        return {bytes.begin(), std::find(bytes.begin(), bytes.end() - 1, '\0')};
    }
    // The text is cut when it is too long: there is always a terminator.
    void set(std::string_view text) {
        bytes.fill('\0');
        std::copy_n(text.begin(), std::min(text.size(), N - 1), bytes.begin());
    }
    bool operator==(const FixedText&) const = default;
};

class BinaryWriter {
  public:
    template <FileValue T> void value(T value) {
        static_assert(!std::is_same_v<T, bool>);
        using Bits = std::conditional_t<
            sizeof(T) == 8, std::uint64_t,
            std::conditional_t<sizeof(T) == 4, std::uint32_t,
                               std::conditional_t<sizeof(T) == 2, std::uint16_t, std::uint8_t>>>;
        const auto bits = static_cast<std::uint64_t>(std::bit_cast<Bits>(value));
        for (std::size_t i = 0; i < sizeof(T); ++i) {
            data_ += static_cast<char>(static_cast<unsigned char>(bits >> (8 * i)));
        }
    }
    template <std::size_t N> void text(const FixedText<N>& text) {
        data_.append(text.bytes.data(), N);
    }
    const std::string& data() const { return data_; }

  private:
    std::string data_;
};

// Writes the file aside, then puts it in place: a full disk must not leave half a map.
bool writeFile(const std::filesystem::path& path, std::string_view data);

} // namespace zg::editor
