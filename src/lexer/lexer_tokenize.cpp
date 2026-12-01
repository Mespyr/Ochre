#include <cerrno>
#include <cstring>

#include "lexer.h"

void Lexer::tokenize_line() {
    // get starting position of first token
    uint64_t column_number_start = find_next_token_start_col(0);
    uint64_t column_number_end;

    while (column_number_start < line.length()) {
        // if there is a comment, then ignore rest of line
        if (line.at(column_number_start) == '#') return;

        // if token is a string
        if (line.at(column_number_start) == '"') {
            // get end position of string
            column_number_end = find_string_end_col(column_number_start);

            // check if col_end is at end of line
            if (column_number_end >= line.length()) {
                print_error_at_loc(
                    Location(line_number, column_number_start, column_number_end, line, filename),
                    "unexpected EOL while tokenizing string");
                exit(1);
            }
            // inc col_end so it points to after '"'
            column_number_end++;

            tokens.emplace_back(
                line.substr(column_number_start, column_number_end - column_number_start),
                Token::Type::STRING,
                Location(line_number, column_number_start, column_number_end, line, filename));

        }
        // if token is a char
        else if (line.at(column_number_start) == '\'') {
            // if "'" is at the end of line
            if (column_number_start + 1 >= line.length()) {
                print_error_at_loc(Location(line_number, column_number_start,
                                            column_number_start + 1, line, filename),
                                   "unexpected EOL while tokenizing char");
                exit(1);
            }
            // if the character is an escape sequence
            if (line.at(column_number_start + 1) == '\\')
                column_number_end = column_number_start + 3;
            else
                column_number_end = column_number_start + 2;
            // if the end column is greater than the line length
            if (column_number_end >= line.length()) {
                print_error_at_loc(
                    Location(line_number, column_number_start, column_number_end, line, filename),
                    "unexpected EOL while tokenizing char");
                exit(1);
            }
            // if it isn't closed with a "'"
            if (line.at(column_number_end) != '\'') {
                print_error_at_loc(
                    Location(line_number, column_number_start, column_number_end, line, filename),
                    "unexpected character found while tokenizing char");
                exit(1);
            }
            // point the end after "'"
            column_number_end++;
            tokens.emplace_back(
                line.substr(column_number_start, column_number_end - column_number_start),
                Token::Type::CHAR,
                Location(line_number, column_number_start, column_number_end, line, filename));

        }
        // if token is any of these chars ()[]
        else if (line.at(column_number_start) == '(' || line.at(column_number_start) == ')' ||
                 line.at(column_number_start) == '[' || line.at(column_number_start) == ']') {
            tokens.emplace_back(line.substr(column_number_start, 1), Token::Type::WORD,
                                Location(line_number, column_number_start, column_number_start + 1,
                                         line, filename));
            // one after the char
            column_number_end = column_number_start + 1;
        } else {
            column_number_end = find_token_end_col(column_number_start);

            std::string token_str =
                line.substr(column_number_start, column_number_end - column_number_start);
            Token::Type token_type = Token::Type::WORD;
            if (is_number(token_str)) token_type = Token::Type::INT;

            tokens.emplace_back(
                token_str, token_type,
                Location(line_number, column_number_start, column_number_end, line, filename));
        }

        // get start position of next token
        column_number_start = find_next_token_start_col(column_number_end);
    }
}

void Lexer::tokenize() {
    File file(filename, File::Mode::READ);
    if (!file.exists()) {
        print_error("couldn't open file '" + filename + "': " + strerror(errno));
        exit(1);
    }

    line_number = 0;
    while (file) {
        line = file.readln();
        line_number++;
        tokenize_line();
    }
}
