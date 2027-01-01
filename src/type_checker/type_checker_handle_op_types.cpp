#include "type_checker.h"

void TypeChecker::handle_arithmetic_op(const Op& op) {
    std::string fullname;

    switch (op.type) {
    case Op::Type::PLUS: fullname = "addition"; break;
    case Op::Type::MINUS: fullname = "subtraction"; break;
    case Op::Type::MUL: fullname = "multiplication"; break;
    case Op::Type::DIV: fullname = "division"; break;
    default:
        print_error_at_loc(op.loc,
                           "This is an error in the type checker. Non-arithmetic opcode was "
                           "sent to arithmetic handler");
        exit(1);
        break;
    }

    if (type_stack.size() < 2) {
        print_not_enough_arguments_error(op.loc, 2, type_stack.size(), Op::symbols_map.at(op.type),
                                         fullname);
        exit(1);
    }

    LangType a = std::move(type_stack.back());
    type_stack.pop_back();
    LangType b = std::move(type_stack.back());
    type_stack.pop_back();

    if (is_integer(a) && is_integer(b) && unify(b, a)) {
        resolve(b);
        b.loc = op.loc;
        op_types.emplace_back(idx, b);
        type_stack.push_back(b);
        if (op.type == Op::Type::DIV) type_stack.push_back(b);
    } else {
        print_invalid_combination_of_types_error(op.loc, {b, a}, Op::symbols_map.at(op.type),
                                                 fullname);
        print_note_at_loc(b.loc, "first value pushed here (" + human_readable_type(b) + ")");
        print_note_at_loc(a.loc, "second value pushed here (" + human_readable_type(a) + ")");
        exit(1);
    }
}

void TypeChecker::handle_comparison_op(const Op& op) {
    std::string fullname;

    switch (op.type) {
    case Op::Type::EQUAL: fullname = "equal to"; break;
    case Op::Type::GREATER: fullname = "greater than"; break;
    case Op::Type::LESS: fullname = "less than"; break;
    case Op::Type::GREATER_EQ: fullname = "greater than or equal to"; break;
    case Op::Type::LESS_EQ: fullname = "less than or equal to"; break;
    case Op::Type::NOT_EQ: fullname = "not equal to"; break;
    case Op::Type::AND:
    case Op::Type::OR: break;
    default:
        print_error_at_loc(op.loc,
                           "This is an error in the type checker. Non-comparison opcode was "
                           "sent to comparison handler");
        exit(1);
        break;
    }

    if (type_stack.size() < 2) {
        print_not_enough_arguments_error(op.loc, 2, type_stack.size(), Op::symbols_map.at(op.type),
                                         fullname);
        exit(1);
    }

    LangType a = std::move(type_stack.back());
    type_stack.pop_back();
    LangType b = std::move(type_stack.back());
    type_stack.pop_back();

    // 'and' and 'or' work on the bits of two integers and give the same type
    const bool bitwise = op.type == Op::Type::AND || op.type == Op::Type::OR;
    if ((!bitwise || (is_integer(a) && is_integer(b))) && unify(b, a)) {
        resolve(a);
        resolve(b);
        if (bitwise) {
            b.loc = op.loc;
            type_stack.push_back(b);
        } else {
            op_types.emplace_back(idx, b);
            type_stack.push_back(new_literal(op.loc, 0, 1));
        }
    } else {
        print_invalid_combination_of_types_error(op.loc, {b, a}, Op::symbols_map.at(op.type),
                                                 fullname);
        print_note_at_loc(b.loc, "first argument found here (" + human_readable_type(b) + ")");
        print_note_at_loc(a.loc, "second argument found here (" + human_readable_type(a) + ")");
        exit(1);
    }
}

void TypeChecker::handle_syscall_op(const Op& op) {
    std::size_t stack_size = 0;

    switch (op.type) {
    case Op::Type::SYSCALL0: stack_size = 1; break;
    case Op::Type::SYSCALL1: stack_size = 2; break;
    case Op::Type::SYSCALL2: stack_size = 3; break;
    case Op::Type::SYSCALL3: stack_size = 4; break;
    case Op::Type::SYSCALL4: stack_size = 5; break;
    case Op::Type::SYSCALL5: stack_size = 6; break;
    case Op::Type::SYSCALL6: stack_size = 7; break;
    default:
        print_error_at_loc(op.loc,
                           "This is an error in the type checker. Non-syscall "
                           "opcode was sent to syscall handler");
        exit(1);
        break;
    }

    if (type_stack.size() < stack_size) {
        print_not_enough_arguments_error(op.loc, stack_size, type_stack.size(),
                                         Op::symbols_map.at(op.type));
        exit(1);
    }

    LangType a = std::move(type_stack.back());
    type_stack.pop_back();
    for (std::size_t i = 1; i < stack_size; i++) type_stack.pop_back();

    if (!is_integer(a) || !unify(a, LangType(op.loc, prim_type_name(TYPE_I64), 0))) {
        print_invalid_type_error(op.loc, prim_type_name(TYPE_I64), human_readable_type(a),
                                 Op::symbols_map.at(op.type));
        print_note_at_loc(a.loc, "syscall number pushed here (" + human_readable_type(a) + ")");
        exit(1);
    }
    type_stack.emplace_back(op.loc, prim_type_name(TYPE_I64), 0);
}
