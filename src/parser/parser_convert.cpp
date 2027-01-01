#include "parser.h"

Op Parser::convert_token_to_op(const Token& tok, const std::map<std::string, int64_t>& names) {
    static_assert(std::to_underlying(Op::Type::COUNT) == 55,
                  "unhandled op types in Parser::convert_token_to_op()");

    if (tok.type == Token::Type::WORD) {
        if (Op::symbols_map.contains(tok.value)) return Op(tok.loc, Op::symbols_map.at(tok.value));
        // Op::Type::FUNCTION_CALL
        else if (program.functions.contains(tok.value))
            return Op(tok.loc, Op::Type::FUNCTION_CALL, tok.value);
        else if (program.consts.contains(tok.value))
            return Op(tok.loc, Op::Type::PUSH_INT, program.consts.at(tok.value).value);
        // Op::Type::LABEL
        else if (tok.value.back() == ':') {
            Token label = tok;
            label.value.pop_back();
            if (label.value.empty()) {
                print_error_at_loc(tok.loc, "unexpected ':' char found while parsing");
                exit(1);
            }
            if (!is_legal_name(label)) {
                print_error_at_loc(tok.loc, "illegal name for label");
                exit(1);
            }
            return Op(tok.loc, Op::Type::LABEL, label.value);
        }
        // Op::Type::SET and Op::Type::READ
        else if (tok.value.front() == '@' || tok.value.front() == '&') {
            if (tok.value.size() == 1) {
                print_error_at_loc(tok.loc,
                                   "unexpected '" + tok.value + "' char found while parsing");
                exit(1);
            }
            return Op(tok.loc, tok.value.front() == '@' ? Op::Type::SET : Op::Type::READ,
                      tok.value.substr(1));
        }
        // Op::Type::PUSH_NAME
        else if (names.contains(tok.value))
            return Op(tok.loc, Op::Type::PUSH_NAME, tok.value);

        const std::string base_type = parse_type_str(tok.value).first;
        if (is_prim_type(base_type) || program.structs.contains(base_type)) {
            print_error_at_loc(tok.loc, "unexpected type '" + tok.value +
                                            "', memory is made with " + "'new(" + tok.value +
                                            ")' or 'new(local " + tok.value + ")'");
            exit(1);
        }
        if (tok.value == "[" || tok.value == "]" || tok.value == "(" || tok.value == ")") {
            print_error_at_loc(tok.loc, "unexpected '" + tok.value + "' char found while parsing");
            exit(1);
        }
    } else if (tok.type == Token::Type::INT) {
        std::optional<int64_t> value = parse_int(tok.value);
        if (!value) {
            print_error_at_loc(tok.loc, "integer '" + tok.value + "' doesn't fit in 64 bits");
            exit(1);
        }
        return Op(tok.loc, Op::Type::PUSH_INT, *value);
    } else if (tok.type == Token::Type::CHAR) {
        // the lexer only makes 'c' and '\c' tokens
        const std::string   body = tok.value.substr(1, tok.value.length() - 2);
        std::optional<char> value = body.size() == 1 ? body.front() : parse_escape_sequence(body);
        if (!value) {
            print_error_at_loc(tok.loc, "unexpected '" + tok.value + "' char found while parsing");
            exit(1);
        }
        // a char is a u8
        return Op(tok.loc, Op::Type::PUSH_CHAR,
                  static_cast<int64_t>(static_cast<unsigned char>(*value)));
    } else if (tok.type == Token::Type::STRING)
        return Op(tok.loc, Op::Type::PUSH_STR,
                  add_escapes_to_string(tok.value.substr(1, tok.value.length() - 2)));

    print_error_at_loc(tok.loc, "unknown word '" + tok.value + "'");
    exit(1);
}
