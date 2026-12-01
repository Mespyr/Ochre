#pragma once

#include <string>
#include <utility>

#include "location.h"

class Token {
  public:
    enum class Type { WORD, INT, CHAR, STRING, COUNT };

    Token(std::string value, Type type, Location loc)
        : value(std::move(value)), type(type), loc(std::move(loc)) {}

    std::string value;
    Type        type;
    Location    loc;
};
