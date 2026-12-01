#pragma once

#include <cassert>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "../include/error.h"
#include "../include/file.h"
#include "../include/token.h"

class Lexer {
  public:
    std::vector<Token> tokens;

    void set_file(std::string filename);
    void tokenize();

  private:
    std::string filename;
    std::string line;
    uint64_t    line_number = 0;

    uint64_t find_next_token_start_col(uint64_t column_number);
    uint64_t find_token_end_col(uint64_t column_number);
    uint64_t find_string_end_col(uint64_t column_number);
    void     tokenize_line();
};

// util
bool is_number(const std::string& n);
// parses a base-10 integer, nullopt if `str` isn't one or doesn't fit in an int64_t
std::optional<int64_t> parse_int(std::string_view str);
