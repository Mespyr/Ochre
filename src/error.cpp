#include "include/error.h"

#include <iostream>

void print_error(const std::string& message) { std::cerr << "ERROR: " << message << '\n'; }

namespace {

// prints the source line with the location underlined, then "<label><message>"
void print_at_loc(const Location& loc, const std::string& label, const std::string& message) {
    std::cerr << "┌[" << loc.file_location << ":" << loc.line_number << ":"
              << loc.column_number_start << "]\n";
    std::cerr << "│ " << loc.line << "\n└ ";

    // a location can extend past the end of its line (ex: an unterminated char at EOL)
    auto is_tab = [&](uint64_t column) {
        return column < loc.line.size() && loc.line[column] == '\t';
    };

    // tabs are copied as they are so the underline lines up with the source line
    for (uint64_t i = 0; i < loc.column_number_start; i++) std::cerr << (is_tab(i) ? '\t' : ' ');
    for (uint64_t i = loc.column_number_start; i < loc.column_number_end; i++)
        std::cerr << (is_tab(i) ? '\t' : '^');

    std::cerr << ' ' << label << message << '\n';
}

}  // namespace

void print_error_at_loc(const Location& loc, const std::string& message) {
    print_at_loc(loc, "", message);
}

void print_note_at_loc(const Location& loc, const std::string& message) {
    print_at_loc(loc, "NOTE: ", message);
}

void print_not_enough_arguments_error(const Location& loc, std::size_t expected, std::size_t actual,
                                      const std::string& name, const std::string& fullname,
                                      bool is_func) {
    if (is_func)
        // not enough items on stack for function 'name' (expected 'expected',
        // got 'actual')
        print_error_at_loc(loc, "not enough items on stack for function '" + name + "' (expected " +
                                    std::to_string(expected) + ", got " + std::to_string(actual) +
                                    ")");
    else if (fullname == "")
        // not enough items on stack for operation 'name' (expected 'expected',
        // got 'actual')
        print_error_at_loc(loc, "not enough items on stack for operation '" + name +
                                    "' (expected " + std::to_string(expected) + ", got " +
                                    std::to_string(actual) + ")");
    else
        // not enough items on stack for operation 'name' (fullname) (expected
        // 'expected', got 'actual')
        print_error_at_loc(loc, "not enough items on stack for operation '" + name + "' (" +
                                    fullname + ") (expected " + std::to_string(expected) +
                                    ", got " + std::to_string(actual) + ")");
}

void print_invalid_combination_of_types_error(const Location&              loc,
                                              const std::vector<LangType>& types,
                                              const std::string& name, const std::string& fullname,
                                              bool is_func) {
    // ex: 'int, int, ptr, int'
    std::string types_str;
    for (std::size_t i = 0; i < types.size(); i++) {
        if (i > 0) types_str.append(", ");
        types_str.append(human_readable_type(types[i]));
    }

    if (is_func)
        // invalid types for function 'name' (fullname) (types_str)
        print_error_at_loc(loc, "invalid types for function '" + name + "' (" + types_str + ")");
    else if (fullname == "")
        // invalid types for operation 'name' (types_str)
        print_error_at_loc(loc, "invalid types for operation '" + name + "' (" + types_str + ")");
    else
        // invalid types for operation 'name' (fullname) (types_str)
        print_error_at_loc(loc, "invalid types for operation '" + name + "' (" + fullname + ") (" +
                                    types_str + ")");
}

void print_invalid_type_error(const Location& loc, const std::string& expected,
                              const std::string& actual, const std::string& name,
                              const std::string& fullname, bool is_func) {
    if (is_func)
        // invalid argument type for function 'name' (expected 'expected', got
        // 'actual')
        print_error_at_loc(loc, "invalid type for function '" + name + "' (expected " + expected +
                                    ", got " + actual + ")");
    else if (fullname == "")
        // invalid argument type for operation 'name' (expected 'expected', got
        // 'actual')
        print_error_at_loc(loc, "invalid type for operation '" + name + "' (expected " + expected +
                                    ", got " + actual + ")");
    else
        // invalid argument type for operation 'name' (fullname) (expected
        // 'expected', got 'actual')
        print_error_at_loc(loc, "invalid type for operation '" + name + "' (" + fullname +
                                    ") (expected " + expected + ", got " + actual + ")");
}
