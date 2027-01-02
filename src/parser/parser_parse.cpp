#include "parser.h"

// An import is looked for in the directory of the file that has it, then in each include directory.
// The directory the compiler is run from doesn't matter.
std::optional<std::filesystem::path> Parser::find_import(const std::string& import,
                                                         const std::string& importing_file) const {
    std::vector<std::filesystem::path> dirs = {std::filesystem::path(importing_file).parent_path()};
    dirs.insert(dirs.end(), include_dirs.begin(), include_dirs.end());

    for (const std::filesystem::path& dir : dirs) {
        const std::filesystem::path path = (dir / import).lexically_normal();
        std::error_code             error;
        if (std::filesystem::is_regular_file(path, error)) return path;
    }
    return std::nullopt;
}

void Parser::parse() {
    while (i < tokens.size()) {
        Op current_op = convert_token_to_op(tokens.at(i));

        switch (current_op.type) {
        case Op::Type::FUN: parse_function(current_op); break;

        case Op::Type::STRUCT: parse_struct(current_op); break;

        case Op::Type::IMPORT: {
            if (++i >= tokens.size()) {
                print_error_at_loc(current_op.loc, "Unexpected '" +
                                                       Op::symbols_map.at(Op::Type::IMPORT) +
                                                       "' found while parsing");
                exit(1);
            }

            Token import_file_token = tokens.at(i);
            if (import_file_token.type != Token::Type::STRING) {
                print_error_at_loc(import_file_token.loc,
                                   "Was expecting token of type string after '" +
                                       Op::symbols_map.at(Op::Type::IMPORT) + "' statement");
                exit(1);
            }

            std::string file_path =
                import_file_token.value.substr(1, import_file_token.value.length() - 2);
            const auto found = find_import(file_path, import_file_token.loc.file_location);
            if (!found || !File(found->string(), File::Mode::READ)) {
                print_error_at_loc(import_file_token.loc,
                                   "No such file or directory, '" + file_path + "'");
                exit(1);
            }

            const auto canonical = std::filesystem::weakly_canonical(*found);
            if (std::find(imported.begin(), imported.end(), canonical) == imported.end()) {
                lexer.set_file(found->string());
                lexer.tokenize();
                tokens.insert(tokens.begin() + i + 1, lexer.tokens.begin(), lexer.tokens.end());
                imported.push_back(canonical);
            }
        } break;

        case Op::Type::CONST: {
            i++;
            // check if const name is in the token stream (no EOF)
            if (i >= tokens.size()) {
                print_error_at_loc(current_op.loc,
                                   "unexpected EOF found while parsing const value definition");
                exit(1);
            }

            // check const value name
            Token       name_token = tokens.at(i);
            std::string const_name = name_token.value;

            if (!is_legal_name(name_token)) {
                print_error_at_loc(name_token.loc, "illegal name for const");
                exit(1);
            }
            check_name_is_free(name_token);
            i++;

            // check if eof before parsing expression
            if (i >= tokens.size()) {
                print_error_at_loc(current_op.loc,
                                   "unexpected EOF found while parsing const value definition");
                exit(1);
            }

            int64_t eval = eval_const_expression(name_token.loc);
            program.consts.insert({const_name, Const(name_token.loc, eval)});
        } break;

        default:
            print_error_at_loc(current_op.loc, "Unexpected token found while parsing");
            exit(1);
            break;
        }

        i++;
    }
}
