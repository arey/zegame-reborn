// SPDX-License-Identifier: GPL-3.0-or-later
//
// Reads the game's binary files (.zgp, .dec, .spi, .mdl, .LiL, .niv, .bmp) field by field.
// All of them are little-endian and were written by 32-bit compilers: never read a whole
// structure, whose padding, pointers and bool depend on the compiler.
#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <istream>
#include <type_traits>

namespace zg {

// Size of a value in the files. "long" is refused: 4 or 8 bytes depending on the system.
template <class T>
concept FileValue =
    std::is_arithmetic_v<T> && !std::is_same_v<T, long> && !std::is_same_v<T, unsigned long> &&
    !std::is_same_v<T, wchar_t> && sizeof(T) <= 8;

static_assert(sizeof(bool) == 1 && sizeof(short) == 2 && sizeof(int) == 4 && sizeof(float) == 4 &&
              sizeof(double) == 8);

template <FileValue T> T decodeLE(const unsigned char* bytes) {
    if constexpr (std::is_same_v<T, bool>) {
        return bytes[0] != 0;
    } else {
        std::uint64_t bits = 0;
        for (std::size_t i = 0; i < sizeof(T); ++i) {
            bits |= static_cast<std::uint64_t>(bytes[i]) << (8 * i);
        }
        if constexpr (sizeof(T) == 1) {
            return std::bit_cast<T>(static_cast<std::uint8_t>(bits));
        } else if constexpr (sizeof(T) == 2) {
            return std::bit_cast<T>(static_cast<std::uint16_t>(bits));
        } else if constexpr (sizeof(T) == 4) {
            return std::bit_cast<T>(static_cast<std::uint32_t>(bits));
        } else {
            return std::bit_cast<T>(bits);
        }
    }
}

// Reads exactly size bytes, or returns false. engine/FileVirtual.h adds the TFileVirtual version.
inline bool readBytes(std::FILE& file, void* buffer, std::size_t size) {
    return std::fread(buffer, 1, size, &file) == size;
}
inline bool readBytes(std::istream& file, void* buffer, std::size_t size) {
    file.read(static_cast<char*>(buffer), static_cast<std::streamsize>(size));
    return file.gcount() == static_cast<std::streamsize>(size);
}

// Reads one value. At the end of the file, value becomes zero and the result is false.
template <class Source, FileValue T> bool readLE(Source& file, T& value) {
    unsigned char bytes[sizeof(T)];
    const bool complete = readBytes(file, bytes, sizeof(bytes));
    value = complete ? decodeLE<T>(bytes) : T{};
    return complete;
}

// Reads an array of values.
template <class Source, FileValue T, std::size_t N> bool readLE(Source& file, T (&values)[N]) {
    bool complete = true;
    for (T& value : values) {
        complete = readLE(file, value) && complete;
    }
    return complete;
}

// Reads a fixed-size text field. The last byte is always the terminator.
template <class Source, std::size_t N> bool readText(Source& file, char (&text)[N]) {
    const bool complete = readLE(file, text);
    text[N - 1] = '\0';
    return complete;
}

// Ignores the padding bytes left by the original compilers.
template <class Source> void skipBytes(Source& file, std::size_t count) {
    unsigned char ignored = 0;
    while (count-- > 0 && readBytes(file, &ignored, 1)) {
    }
}

} // namespace zg
