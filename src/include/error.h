#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "location.h"
#include "program.h"
#include "token.h"

void print_error(const std::string& message);
void print_error_at_loc(const Location& loc, const std::string& message);
void print_note_at_loc(const Location& loc, const std::string& message);
void print_not_enough_arguments_error(const Location& loc, std::size_t expected, std::size_t actual,
                                      const std::string& name, const std::string& fullname = "",
                                      bool is_func = false);
void print_invalid_combination_of_types_error(const Location&              loc,
                                              const std::vector<LangType>& types,
                                              const std::string&           name,
                                              const std::string&           fullname = "",
                                              bool                         is_func = false);
void print_invalid_type_error(const Location& loc, const std::string& expected,
                              const std::string& actual, const std::string& name,
                              const std::string& fullname = "", bool is_func = false);
