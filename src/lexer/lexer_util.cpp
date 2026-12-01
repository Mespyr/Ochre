#include <algorithm>
#include <cctype>
#include <charconv>
#include <string_view>
#include <system_error>
#include <utility>

#include "lexer.h"

void Lexer::set_file(std::string filename) {
    this->filename = std::move(filename);
    line_number = 0;
    tokens.clear();
}

bool is_number(const std::string& n) {
    std::string_view digits = n;
    if (digits.starts_with('-')) digits.remove_prefix(1);

    // std::isdigit() is only defined for values representable as unsigned char
    return !digits.empty() && std::ranges::all_of(digits, [](char c) {
        return std::isdigit(static_cast<unsigned char>(c)) != 0;
    });
}

std::optional<int64_t> parse_int(std::string_view str) {
    int64_t value = 0;
    auto [end, error] = std::from_chars(str.data(), str.data() + str.size(), value);
    if (error != std::errc() || end != str.data() + str.size()) return std::nullopt;
    return value;
}
