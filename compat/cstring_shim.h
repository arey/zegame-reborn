// SPDX-License-Identifier: GPL-3.0-or-later
//
// Small replacement for the MFC CString, limited to what engine/ uses.
// Temporary: call sites are meant to move to std::string progressively.
#pragma once

#include <string>
#include <utility>

class CString {
  public:
    CString() = default;
    CString(const char* text) : value_(text != nullptr ? text : "") {}
    CString(std::string text) : value_(std::move(text)) {}

    operator const char*() const { return value_.c_str(); }

    int GetLength() const { return static_cast<int>(value_.size()); }
    bool IsEmpty() const { return value_.empty(); }
    char GetAt(int index) const { return value_.at(static_cast<std::size_t>(index)); }
    const std::string& str() const { return value_; }

    CString& operator+=(const CString& other) {
        value_ += other.value_;
        return *this;
    }

    CString& operator+=(const char* text) {
        value_ += text;
        return *this;
    }
    CString& operator+=(char c) {
        value_ += c;
        return *this;
    }

    // ASCII only, like the file and identifier names it is used on.
    void MakeLower() {
        for (char& c : value_) {
            if (c >= 'A' && c <= 'Z') {
                c = static_cast<char>(c - 'A' + 'a');
            }
        }
    }

    friend CString operator+(const CString& a, const CString& b) {
        return CString(a.value_ + b.value_);
    }
    friend CString operator+(const CString& a, const char* b) { return a + CString(b); }
    friend CString operator+(const char* a, const CString& b) { return CString(a) + b; }

    friend bool operator==(const CString& a, const CString& b) { return a.value_ == b.value_; }
    friend bool operator==(const CString& a, const char* b) { return a.value_ == b; }
    friend bool operator<(const CString& a, const CString& b) { return a.value_ < b.value_; }

  private:
    std::string value_;
};
