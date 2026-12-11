#include "parser.h"

// the types after the '(' or '[' at 'i', up to and past 'closer'
std::vector<LangType> Parser::parse_type_list(const std::string& closer, const std::string& kind) {
    std::vector<LangType> types;

    for (i++; i < tokens.size() && tokens.at(i).value != closer; i++) {
        const Token&      tok = tokens.at(i);
        const std::string base_type = parse_type_str(tok.value).first;
        // if not a primitive type or a struct
        if (!is_prim_type(base_type) && !program.structs.contains(base_type)) {
            print_error_at_loc(tok.loc, "unknown " + kind + " type '" + tok.value + "'");
            exit(1);
        }
        types.emplace_back(tok.loc, tok.value);
    }

    if (i >= tokens.size()) {
        print_error_at_loc(tokens.back().loc, "unexpected EOF, expected '" + closer + "'");
        exit(1);
    }
    i++;
    return types;
}

FunctionSignature Parser::parse_func_signature() {
    if (tokens.at(i).value != "(") {
        print_error_at_loc(tokens.at(i).loc, "unexpected '" + tokens.at(i).value +
                                                 "' found while parsing function definition");
        exit(1);
    }

    FunctionSignature signature;
    signature.argument_stack = parse_type_list(")", "argument");
    if (i < tokens.size() && tokens.at(i).value == "[")
        signature.return_stack = parse_type_list("]", "return");

    return signature;
}
