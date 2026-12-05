#include <cstdint>
#include <cstdlib>

#include "parser.h"

bool Parser::is_legal_name(Token token_name, bool is_function_name) {
    // if token is an integer or string
    if (token_name.type == Token::Type::INT || token_name.type == Token::Type::STRING) return false;
    // any illegal characters in names
    if (token_name.value.find('"') != std::string::npos) return false;
    if (token_name.value.find(':') != std::string::npos) return false;
    if (token_name.value.find('^') != std::string::npos) return false;
    if (token_name.value.find('@') != std::string::npos) return false;
    if (token_name.value.find('&') != std::string::npos) return false;
    // functions are allowed extra names cuz they don't infringe on other syntax
    if (!is_function_name)
        if (token_name.value.find('.') != std::string::npos) return false;
    if (token_name.value.front() == '<' || token_name.value.back() == '>') return false;
    // if token is builtin word or type name
    if (is_builtin_word(token_name.value)) return false;
    if (is_prim_type(token_name.value)) return false;

    return true;
}

std::string Parser::parse_single_escape_sequence(const std::string& esc) {
    if (esc == "\\a")
        return "\a";
    else if (esc == "\\b")
        return "\b";
    else if (esc == "\\f")
        return "\f";
    else if (esc == "\\n")
        return "\n";
    else if (esc == "\\r")
        return "\r";
    else if (esc == "\\t")
        return "\t";
    else if (esc == "\\v")
        return "\v";
    else if (esc == "\\\\")
        return "\\";
    else if (esc == "\\'")
        return "\'";
    else if (esc == "\\\"")
        return "\"";
    else if (esc == "\\0")
        return "\0";
    return "";
}
std::string Parser::add_escapes_to_string(std::string str) {
    std::string buf;
    std::string ret;
    uint64_t    i = 0;

    // can't get 2 chars if string is 1 or 0 chars
    if (str.length() < 2) return str;

    while (i < str.length()) {
        buf = str.substr(i, 2);
        std::string parsed_esc_sequence = parse_single_escape_sequence(buf);
        if (!parsed_esc_sequence.empty()) {
            ret.push_back(parsed_esc_sequence.at(0));
            i += 2;
        } else {
            ret.push_back(buf.at(0));
            i++;
        }
    }
    return ret;
}

int64_t Parser::eval_const_expression(const Location& definition_loc) {
    std::vector<int64_t> stack;
    bool                 inside_const_def = true;

    while (inside_const_def) {
        Op op = convert_token_to_op(tokens.at(i));

        switch (op.type) {
        case Op::Type::PUSH_INT: stack.push_back(op.int_operand); break;

        case Op::Type::PLUS: {
            if (stack.size() < 2) {
                print_not_enough_arguments_error(op.loc, 2, stack.size(),
                                                 Op::symbols_map.at(Op::Type::PLUS), "addition");
                exit(1);
            }
            int64_t a = stack.back();
            stack.pop_back();
            int64_t b = stack.back();
            stack.pop_back();
            stack.push_back(a + b);
        } break;

        case Op::Type::MINUS: {
            if (stack.size() < 2) {
                print_not_enough_arguments_error(
                    op.loc, 2, stack.size(), Op::symbols_map.at(Op::Type::MINUS), "subtraction");
                exit(1);
            }
            // b, a = b - a
            int64_t a = stack.back();
            stack.pop_back();
            int64_t b = stack.back();
            stack.pop_back();
            stack.push_back(b - a);
        } break;

        case Op::Type::MUL: {
            if (stack.size() < 2) {
                print_not_enough_arguments_error(
                    op.loc, 2, stack.size(), Op::symbols_map.at(Op::Type::MUL), "multiplication");
                exit(1);
            }
            int64_t a = stack.back();
            stack.pop_back();
            int64_t b = stack.back();
            stack.pop_back();
            stack.push_back(a * b);
        } break;

        case Op::Type::DIV: {
            if (stack.size() < 2) {
                print_not_enough_arguments_error(op.loc, 2, stack.size(),
                                                 Op::symbols_map.at(Op::Type::DIV), "division");
                exit(1);
            }
            // b, a = b/a, b%a
            int64_t a = stack.back();
            stack.pop_back();
            int64_t b = stack.back();
            stack.pop_back();
            stack.push_back(b / a);
            stack.push_back(b % a);
        } break;

        case Op::Type::POP: {
            if (stack.size() < 1) {
                print_not_enough_arguments_error(op.loc, 1, stack.size(),
                                                 Op::symbols_map.at(Op::Type::POP));
                exit(1);
            }
            stack.pop_back();
        } break;

        case Op::Type::SWP: {
            if (stack.size() < 2) {
                print_not_enough_arguments_error(op.loc, 2, stack.size(),
                                                 Op::symbols_map.at(Op::Type::SWP));
                exit(1);
            }
            // b, a = a, b
            int64_t a = stack.back();
            stack.pop_back();
            int64_t b = stack.back();
            stack.pop_back();
            stack.push_back(a);
            stack.push_back(b);
        } break;

        case Op::Type::FUN:
        case Op::Type::CONST:
        case Op::Type::IMPORT:
        case Op::Type::STRUCT:
            i--;
            inside_const_def = false;
            break;

        default:
            print_error_at_loc(op.loc,
                               "unsuppored keyword in compile-time evaluation of expression");
            exit(1);
        }
        if (!inside_const_def)
            break;
        else
            i++;
        if (i >= tokens.size()) inside_const_def = false;
    }

    if (stack.size() > 1) {
        print_error_at_loc(definition_loc,
                           "too many values on stack for definition (expected 1, got " +
                               std::to_string(stack.size()));
        exit(1);
    } else if (stack.size() < 1) {
        print_error_at_loc(definition_loc,
                           "not enough values on stack for definition (expected 1, got 0)");
        exit(1);
    }
    return stack.back();
}

Op::Mode Parser::member_mode(const LangType& member_type) const {
    // if it is a pointer, whether to a primitive or a struct
    if (member_type.ptr_to_trace > 0) return Op::Mode::BIT_64;
    if (program.structs.contains(member_type.base_type)) return Op::Mode::STRUCT;
    // 8bit values
    if (sizeof_type(member_type, program.structs) == 1) return Op::Mode::BIT_8;
    // 64bit values
    return Op::Mode::BIT_64;
}

void Parser::error_access_by_name(const Op& op, const Function& func) const {
    const bool                     setting = op.type == Op::Type::SET;
    const std::string              verb = setting ? "set" : "read";
    const std::string              sigil = setting ? "@" : "&";
    const std::vector<std::string> path = split_by_dot(op.str_operand);
    const std::string&             var_name = path.front();
    const LangType&                type = func.var_offsets.at(var_name).first;

    // 'x' on its own
    if (path.size() == 1) {
        // a struct can't be read onto the stack, with or without a pointer
        if (!setting && !is_prim_type(type) && !is_pointer(type)) {
            print_error_at_loc(op.loc, "Can't read whole variable for a non-primitive type (type " +
                                           human_readable_type(type) + ")");
            exit(1);
        }
        print_error_at_loc(op.loc, "cannot " + verb + " variable '" + var_name +
                                       "' by name, push it onto the stack and " + verb +
                                       " it through its type instead: '" + var_name + " " + sigil +
                                       human_readable_type(type) + "'");
        exit(1);
    }

    // 'x.member'
    if (!program.structs.contains(type.base_type)) {
        print_error_at_loc(op.loc, "variable '" + var_name + "' (type " +
                                       human_readable_type(type) + ") doesn't have any members");
        exit(1);
    }
    const std::string members = op.str_operand.substr(var_name.size());  // '.a.b'
    std::string       message = "cannot " + verb + " a member of variable '" + var_name +
                          "' by name, push it onto the stack and " + verb +
                          " it through the struct's type instead";
    if (type.ptr_to_trace == 0)
        message += ": '" + var_name + " " + sigil + type.base_type + members + "'";
    else if (type.ptr_to_trace == 1)  // the variable holds a pointer to the struct
        message += ": '" + var_name + " &" + human_readable_type(type) + " " + sigil +
                   type.base_type + members + "'";
    print_error_at_loc(op.loc, message);
    exit(1);
}
