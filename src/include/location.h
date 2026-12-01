#pragma once

#include <cstdint>
#include <string>
#include <utility>

class Location {
  public:
    Location(uint64_t line_number, uint64_t column_number_start, uint64_t column_number_end,
             std::string line, std::string file_location)
        : line_number(line_number),
          column_number_start(column_number_start),
          column_number_end(column_number_end),
          line(std::move(line)),
          file_location(std::move(file_location)) {}

    uint64_t    line_number, column_number_start, column_number_end;
    std::string line, file_location;
};
