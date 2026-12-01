#include "parser.h"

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
            File file(file_path, File::Mode::READ);
            if (!file.exists()) {
                print_error_at_loc(import_file_token.loc,
                                   "No such file or directory, '" + file_path + "'");
                exit(1);
            }

            if (std::find(import_paths.begin(), import_paths.end(), file_path) ==
                import_paths.end()) {
                lexer.set_file(file_path);
                lexer.tokenize();
                tokens.insert(tokens.begin() + i + 1, lexer.tokens.begin(), lexer.tokens.end());
                import_paths.push_back(file_path);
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
                print_error_at_loc(name_token.loc, "illegal name for function");
                exit(1);
            } else if (program.functions.contains(const_name)) {
                print_error_at_loc(name_token.loc, "function '" + const_name + "' already exists");
                exit(1);
            } else if (program.structs.contains(const_name)) {
                print_error_at_loc(name_token.loc, "struct '" + const_name + "' already exists");
                exit(1);
            }
            i++;

            // check if eof before parsing expression
            if (i >= tokens.size()) {
                print_error_at_loc(current_op.loc,
                                   "unexpected EOF found while parsing function definition");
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
