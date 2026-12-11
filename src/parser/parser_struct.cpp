#include "parser.h"

void Parser::parse_struct(const Op& current_op) {
    i++;
    // check if struct name is in the tokens stream
    if (i >= tokens.size()) {
        print_error_at_loc(current_op.loc, "unexpected EOF found while parsing struct definition");
        exit(1);
    }

    // check struct name
    Token       name_token = tokens.at(i);
    std::string struct_name = name_token.value;

    if (!is_legal_name(name_token)) {
        print_error_at_loc(name_token.loc, "illegal name for struct");
        exit(1);
    }
    check_name_is_free(name_token);
    i++;

    // check if eof before parsing members of struct
    if (i >= tokens.size()) {
        print_error_at_loc(current_op.loc, "unexpected EOF found while parsing struct definition");
        exit(1);
    }

    std::map<std::string, std::pair<LangType, int>> members;
    int                                             offset = 0;
    while (i < tokens.size()) {
        // get type of next member
        Token                       type_tok = tokens.at(i);
        std::pair<std::string, int> type_info = parse_type_str(type_tok.value);
        std::string                 base_type = type_info.first;
        int                         pointer_count = type_info.second;

        // if type is an existing type (primitive or struct)
        // or if the type is a pointer to the currently defined type
        if (!is_prim_type(base_type) && !program.structs.contains(base_type)) {
            if (base_type == struct_name && pointer_count > 0)
                ;
            else {
                print_error_at_loc(type_tok.loc, "unknown type '" + type_tok.value +
                                                     "' found while parsing struct definition");
                exit(1);
            }
        }
        // get member name
        i++;
        if (i > tokens.size() - 1) {
            print_error_at_loc(type_tok.loc,
                               "unexpected EOF found while parsing struct member definition");
            exit(1);
        }
        Token member_name_tok = tokens.at(i);
        if (!is_legal_name(member_name_tok)) {
            print_error_at_loc(member_name_tok.loc, "illegal name for struct member");
            exit(1);
        }

        // set member type and relative offset
        const LangType member_type(member_name_tok.loc, type_tok.value);
        if (!members.insert({member_name_tok.value, {member_type, offset}}).second) {
            print_error_at_loc(member_name_tok.loc,
                               "struct member '" + member_name_tok.value + "' already exists");
            exit(1);
        }

        // increase offset by size of type (a pointer to this struct has no entry in structs yet)
        offset += pointer_count > 0 ? 8 : sizeof_type(member_type, program.structs);

        i++;
        if (i >= tokens.size()) break;  // struct ends the file
        if (tokens.at(i).value == Op::symbols_map.at(Op::Type::FUN) ||
            tokens.at(i).value == Op::symbols_map.at(Op::Type::STRUCT) ||
            tokens.at(i).value == Op::symbols_map.at(Op::Type::CONST) ||
            tokens.at(i).value == Op::symbols_map.at(Op::Type::IMPORT)) {
            i--;
            break;
        }
    }
    // align the offset into sections of 8
    program.structs.insert({struct_name, Struct(current_op.loc, members, (offset + 7) / 8 * 8)});
}
