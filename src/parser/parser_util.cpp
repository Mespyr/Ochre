#include <cstdint>
#include <cstdlib>
#include <limits>

#include "parser.h"

bool Parser::is_legal_name(const Token& name, bool is_function_name) {
    // integers, chars and strings aren't names
    if (name.type != Token::Type::WORD) return false;
    const std::string& value = name.value;
    // any illegal characters in names
    if (value.find_first_of("\":^@&()[]") != std::string::npos) return false;
    // functions are allowed extra names cuz they don't infringe on other syntax
    if (!is_function_name && value.find('.') != std::string::npos) return false;
    if (value.front() == '<' || value.back() == '>') return false;
    // if token is builtin word or type name
    return !Op::symbols_map.contains(value) && !is_prim_type(value);
}

void Parser::check_name_is_free(const Token& name) const {
    std::string used_by;
    if (program.functions.contains(name.value))
        used_by = "function";
    else if (program.structs.contains(name.value))
        used_by = "struct";
    else if (program.consts.contains(name.value))
        used_by = "const";
    else
        return;

    print_error_at_loc(name.loc, "name '" + name.value + "' already exists as a " + used_by);
    exit(1);
}

std::optional<char> Parser::parse_escape_sequence(const std::string& esc) {
    if (esc.size() != 2 || esc.front() != '\\') return std::nullopt;

    switch (esc.back()) {
    case 'a': return '\a';
    case 'b': return '\b';
    case 'f': return '\f';
    case 'n': return '\n';
    case 'r': return '\r';
    case 't': return '\t';
    case 'v': return '\v';
    case '0': return '\0';
    case '\\': return '\\';
    case '\'': return '\'';
    case '"': return '"';
    default: return std::nullopt;
    }
}

// an unknown escape is kept as it was written
std::string Parser::add_escapes_to_string(const std::string& str) {
    std::string ret;
    for (std::size_t i = 0; i < str.length(); i++) {
        if (std::optional<char> escaped = parse_escape_sequence(str.substr(i, 2))) {
            ret.push_back(*escaped);
            i++;
        } else
            ret.push_back(str[i]);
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
            stack.push_back(
                static_cast<int64_t>(static_cast<uint64_t>(a) + static_cast<uint64_t>(b)));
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
            stack.push_back(
                static_cast<int64_t>(static_cast<uint64_t>(b) - static_cast<uint64_t>(a)));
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
            stack.push_back(
                static_cast<int64_t>(static_cast<uint64_t>(a) * static_cast<uint64_t>(b)));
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
            if (a == 0 || (a == -1 && b == std::numeric_limits<int64_t>::min())) {
                print_error_at_loc(op.loc, a == 0 ? "division by zero" : "division overflows");
                exit(1);
            }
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
                               std::to_string(stack.size()) + ")");
        exit(1);
    } else if (stack.size() < 1) {
        print_error_at_loc(definition_loc,
                           "not enough values on stack for definition (expected 1, got 0)");
        exit(1);
    }
    return stack.back();
}
