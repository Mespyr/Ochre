#include "type_checker.h"

void TypeChecker::check_op() {
    Op op = function->ops.at(idx);

    switch (op.type) {
    case Op::Type::DUMP: {
        if (type_stack.size() < 1) {
            print_not_enough_arguments_error(op.loc, 1, 0, Op::symbols_map.at(Op::Type::DUMP));
            exit(1);
        }
        type_stack.pop_back();
    } break;

    case Op::Type::PLUS:
    case Op::Type::MINUS:
    case Op::Type::MUL:
    case Op::Type::DIV: handle_arithmetic_op(op); break;

    case Op::Type::EQUAL:
    case Op::Type::GREATER:
    case Op::Type::LESS:
    case Op::Type::GREATER_EQ:
    case Op::Type::LESS_EQ:
    case Op::Type::NOT_EQ:
    case Op::Type::AND:
    case Op::Type::OR: handle_comparison_op(op); break;

    case Op::Type::NOT: {
        if (type_stack.size() < 1) {
            print_not_enough_arguments_error(op.loc, 1, 0, Op::symbols_map.at(Op::Type::NOT));
            exit(1);
        }
        LangType a = std::move(type_stack.back());
        type_stack.pop_back();
        if (!is_prim_type_int(a)) {
            print_invalid_type_error(op.loc, prim_type_name(TYPE_INT), human_readable_type(a),
                                     Op::symbols_map.at(Op::Type::NOT));
            exit(1);
        }
        type_stack.emplace_back(op.loc, prim_type_name(TYPE_INT));
    } break;

    case Op::Type::POP: {
        if (type_stack.size() < 1) {
            print_not_enough_arguments_error(op.loc, 1, 0, Op::symbols_map.at(Op::Type::POP));
            exit(1);
        }
        type_stack.pop_back();
    } break;

    case Op::Type::DUP: {
        if (type_stack.size() < 1) {
            print_not_enough_arguments_error(op.loc, 1, 0, Op::symbols_map.at(Op::Type::DUP));
            exit(1);
        }
        LangType a = type_stack.back();
        a.loc = op.loc;
        type_stack.push_back(a);
    } break;

    case Op::Type::SWP: {
        if (type_stack.size() < 2) {
            print_not_enough_arguments_error(op.loc, 2, type_stack.size(),
                                             Op::symbols_map.at(Op::Type::SWP));
            exit(1);
        }
        LangType a = std::move(type_stack.back());
        type_stack.pop_back();
        LangType b = std::move(type_stack.back());
        type_stack.pop_back();
        type_stack.push_back(a);
        type_stack.push_back(b);
    } break;

    case Op::Type::ROT: {
        if (type_stack.size() < 3) {
            print_not_enough_arguments_error(op.loc, 3, type_stack.size(),
                                             Op::symbols_map.at(Op::Type::ROT), "rotate");
            exit(1);
        }
        // [c, b, a] -> [b, a, c]
        LangType a = std::move(type_stack.back());
        type_stack.pop_back();
        LangType b = std::move(type_stack.back());
        type_stack.pop_back();
        LangType c = std::move(type_stack.back());
        type_stack.pop_back();
        type_stack.push_back(b);
        type_stack.push_back(a);
        type_stack.push_back(c);
    } break;

    case Op::Type::OVER: {
        if (type_stack.size() < 2) {
            print_not_enough_arguments_error(op.loc, 2, type_stack.size(),
                                             Op::symbols_map.at(Op::Type::OVER));
            exit(1);
        }
        // [b, a] -> [b, a, b]
        LangType a = std::move(type_stack.back());
        type_stack.pop_back();
        LangType b = std::move(type_stack.back());
        type_stack.pop_back();
        type_stack.push_back(b);
        type_stack.push_back(a);
        b.loc = op.loc;
        type_stack.push_back(b);
    } break;

    case Op::Type::SET_VAR: {
        if (type_stack.size() < 1) {
            print_not_enough_arguments_error(op.loc, 1, 0, "&", "set variable");
            exit(1);
        }
        LangType a = std::move(type_stack.back());
        type_stack.pop_back();
        LangType expected_type = function->var_offsets.at(op.str_operand).first;

        if (op.is_prim_type_mode()) {
            if (!types_equal(a, expected_type)) {
                // check in value on stack is a pointer to the said value (a
                // variable)
                expected_type.ptr_to_trace++;
                if (!types_equal(a, expected_type)) {
                    expected_type.ptr_to_trace--;
                    print_invalid_type_error(op.loc, human_readable_type(expected_type),
                                             human_readable_type(a), "@", "set variable");
                    exit(1);
                }
                op.type = Op::Type::SET_VAR_FROM_OTHER_PTR;
                program.functions.at(func_name).ops.at(idx) = op;
            }
        } else if (op.mode == Op::Mode::STRUCT) {
            expected_type.ptr_to_trace++;
            // a should be a pointer to the expected_type
            if (a.base_type != expected_type.base_type ||
                a.ptr_to_trace != expected_type.ptr_to_trace) {
                print_error_at_loc(op.loc, "Cannot set '" + op.str_operand + "' to type '" +
                                               human_readable_type(a) + "'. Expected type '" +
                                               human_readable_type(expected_type) + "'");
                exit(1);
            }
        }
    } break;

    case Op::Type::SET_VAR_STRUCT_MEMBER: {
        if (type_stack.size() < 1) {
            print_not_enough_arguments_error(op.loc, 1, 0, "@", "set struct member");
            exit(1);
        }
        LangType a = std::move(type_stack.back());
        type_stack.pop_back();
        std::pair<LangType, int> member_type_offset =
            variable_member_offset(op, function->var_offsets, program.structs);
        // the type needs to be a pointer to a struct
        // op-type Op::Type::SET_MEMBER_STRUCT assumes the value was a struct (no
        // pointers)
        if (op.mode == Op::Mode::STRUCT) member_type_offset.first.ptr_to_trace += 1;
        if (a.base_type != member_type_offset.first.base_type &&
            a.ptr_to_trace != member_type_offset.first.ptr_to_trace) {
            print_error_at_loc(op.loc, "Cannot set '" + op.str_operand + "' to type '" +
                                           human_readable_type(a) + "'. Expected type '" +
                                           human_readable_type(member_type_offset.first) + "'");
            exit(1);
        }
    } break;

    case Op::Type::READ_VAR: {
        // if it is a primitive type sizes as only primitive types can be read
        // directly
        if (op.is_prim_type_mode()) {
            LangType t = function->var_offsets.at(op.str_operand).first;
            t.loc = op.loc;
            type_stack.push_back(t);
        } else {
            print_error_at_loc(op.loc,
                               "compiler error: op Op::Type::READ_VAR is set in a non-primitive "
                               "mode, this is probably a bug in the parser");
            exit(1);
        }
    } break;

    case Op::Type::READ_VAR_STRUCT_MEMBER: {
        std::pair<LangType, int> member_type_offset =
            variable_member_offset(op, function->var_offsets, program.structs);
        member_type_offset.first.loc = op.loc;
        if (op.mode == Op::Mode::STRUCT) member_type_offset.first.ptr_to_trace++;
        type_stack.push_back(member_type_offset.first);
    } break;

    case Op::Type::PUSH_VAR:
        type_stack.emplace_back(op.loc, function->var_offsets.at(op.str_operand).first.base_type,
                                function->var_offsets.at(op.str_operand).first.ptr_to_trace + 1);
        break;

    case Op::Type::SET_PTR: {
        if (type_stack.size() < 2) {
            print_not_enough_arguments_error(op.loc, 2, type_stack.size(), "@", "set pointer");
            exit(1);
        }
        LangType a = std::move(type_stack.back());
        type_stack.pop_back();  // ptr
        LangType b = std::move(type_stack.back());
        type_stack.pop_back();  // value
        LangType expected_type(op.loc, op.str_operand);

        expected_type.ptr_to_trace++;
        if (!types_equal(expected_type, a)) {
            print_invalid_type_error(op.loc, human_readable_type(expected_type),
                                     human_readable_type(a), "@", "set pointer");
            exit(1);
        }
        expected_type.ptr_to_trace--;

        if (op.is_prim_type_mode()) {
            if (!types_equal(b, expected_type)) {
                // check in value on stack is a pointer to the said value (a
                // variable)
                expected_type.ptr_to_trace++;
                if (!types_equal(b, expected_type)) {
                    expected_type.ptr_to_trace--;
                    print_invalid_type_error(op.loc, human_readable_type(expected_type),
                                             human_readable_type(b), "@", "set pointer");
                    exit(1);
                }
                op.type = Op::Type::SET_PTR_FROM_OTHER_PTR;
                program.functions.at(func_name).ops.at(idx) = op;
            }
        } else if (op.mode == Op::Mode::STRUCT) {
            expected_type.ptr_to_trace++;
            // a should be a pointer to the expected_type, print error if not
            if (a.base_type != expected_type.base_type ||
                a.ptr_to_trace != expected_type.ptr_to_trace) {
                print_error_at_loc(op.loc, "Cannot set pointer of type '" + op.str_operand +
                                               "' to type '" + human_readable_type(a) +
                                               "'. Expected type '" +
                                               human_readable_type(expected_type) + "'");
                exit(1);
            }
        }
    } break;

    case Op::Type::SET_PTR_STRUCT_MEMBER: {
        if (type_stack.size() < 2) {
            print_not_enough_arguments_error(op.loc, 2, type_stack.size(), "@",
                                             "set pointer member");
            exit(1);
        }
        LangType a = std::move(type_stack.back());
        type_stack.pop_back();  // ptr
        LangType b = std::move(type_stack.back());
        type_stack.pop_back();  // value
        LangType expected_type(op.loc, split_by_dot(op.str_operand).front());

        expected_type.ptr_to_trace++;
        if (!types_equal(expected_type, a)) {
            print_invalid_type_error(op.loc, human_readable_type(expected_type),
                                     human_readable_type(a), "@", "set pointer member");
            exit(1);
        }
        expected_type.ptr_to_trace--;

        std::pair<LangType, int> member_type_offset = struct_member_offset(op, program.structs);
        if (op.mode == Op::Mode::STRUCT) member_type_offset.first.ptr_to_trace++;
        if (!types_equal(b, member_type_offset.first)) {
            print_error_at_loc(op.loc, "cannot set pointer of type '" + op.str_operand +
                                           "' to type '" + human_readable_type(b) +
                                           "'. Expected type '" +
                                           human_readable_type(member_type_offset.first) + "'");
            exit(1);
        }
    } break;

    case Op::Type::READ_PTR: {
        if (type_stack.size() < 1) {
            print_not_enough_arguments_error(op.loc, 1, 0, "&", "read pointer");
            exit(1);
        }
        LangType a = std::move(type_stack.back());
        type_stack.pop_back();
        LangType expected_type(op.loc, op.str_operand);

        expected_type.ptr_to_trace++;
        if (!types_equal(expected_type, a)) {
            print_invalid_type_error(op.loc, human_readable_type(expected_type),
                                     human_readable_type(a), "&", "read pointer");
            exit(1);
        }
        expected_type.ptr_to_trace--;
        type_stack.push_back(expected_type);
    } break;

    case Op::Type::READ_PTR_STRUCT_MEMBER: {
        if (type_stack.size() < 1) {
            print_not_enough_arguments_error(op.loc, 1, 0, "&", "read pointer member");
            exit(1);
        }
        LangType a = std::move(type_stack.back());
        type_stack.pop_back();
        LangType expected_type(op.loc,
                               split_by_dot(op.str_operand)
                                   .front());  // get type of struct we are getting the member from

        expected_type.ptr_to_trace++;
        if (!types_equal(expected_type, a)) {
            print_invalid_type_error(op.loc, human_readable_type(expected_type),
                                     human_readable_type(a), "&", "read pointer member");
            exit(1);
        }
        expected_type.ptr_to_trace--;

        std::pair<LangType, int> member_type_offset = struct_member_offset(op, program.structs);
        member_type_offset.first.loc = op.loc;
        if (op.mode == Op::Mode::STRUCT) member_type_offset.first.ptr_to_trace++;
        type_stack.push_back(member_type_offset.first);
    } break;

    case Op::Type::SYSCALL0:
    case Op::Type::SYSCALL1:
    case Op::Type::SYSCALL2:
    case Op::Type::SYSCALL3:
    case Op::Type::SYSCALL4:
    case Op::Type::SYSCALL5:
    case Op::Type::SYSCALL6: handle_syscall_op(op); break;

    case Op::Type::LABEL: label_stack_states.insert({op.str_operand, type_stack}); break;

    case Op::Type::JMP: jump_op_stack_states.emplace_back(op, type_stack); break;
    case Op::Type::CJMP: {
        if (type_stack.size() < 1) {
            print_not_enough_arguments_error(op.loc, 1, 0, Op::symbols_map.at(Op::Type::CJMP),
                                             "conditional jump");
            exit(1);
        }
        LangType a = std::move(type_stack.back());
        type_stack.pop_back();

        if (!is_prim_type_int(a)) {
            print_invalid_type_error(op.loc, prim_type_name(TYPE_INT), human_readable_type(a),
                                     Op::symbols_map.at(Op::Type::CJMP), "conditional jump");
            print_note_at_loc(a.loc, "first argument found here (" + human_readable_type(a) + ")");
            exit(1);
        }
        jump_op_stack_states.emplace_back(op, type_stack);
    } break;

    case Op::Type::PUSH_INT: type_stack.emplace_back(op.loc, prim_type_name(TYPE_INT), 0); break;

    case Op::Type::PUSH_CHAR: type_stack.emplace_back(op.loc, prim_type_name(TYPE_CHAR), 0); break;

    case Op::Type::PUSH_STR:
        type_stack.emplace_back(op.loc, prim_type_name(TYPE_INT), 0);
        type_stack.emplace_back(op.loc, prim_type_name(TYPE_CHAR),
                                1);  // pointer to array of chars (string)
        break;

    case Op::Type::PUSH_ARGV:
        type_stack.emplace_back(op.loc, prim_type_name(TYPE_INT), 0);
        type_stack.emplace_back(op.loc, prim_type_name(TYPE_CHAR),
                                2);  // pointer to array of char pointers (array of strings)
        break;

    case Op::Type::PUSH_TYPE_INSTANCE: {
        LangType t(op.loc, op.str_operand);
        t.ptr_to_trace++;
        type_stack.push_back(t);
    } break;

    case Op::Type::DELETE_PTR: {
        if (type_stack.size() < 1) {
            print_not_enough_arguments_error(op.loc, 1, 0, Op::symbols_map.at(Op::Type::DELETE_PTR),
                                             "delete pointer");
            exit(1);
        }
        LangType t = std::move(type_stack.back());
        type_stack.pop_back();
        if (t.ptr_to_trace == 0) {
            print_error_at_loc(op.loc, "Can't delete a non-pointer");
            exit(1);
        }
        op.int_operand = sizeof_type(t, program.structs);
        program.functions.at(func_name).ops.at(idx) = op;
    } break;

    case Op::Type::TYPE_CAST: {
        if (type_stack.size() < 1) {
            print_not_enough_arguments_error(op.loc, 1, 0, Op::symbols_map.at(Op::Type::TYPE_CAST),
                                             "type cast");
            exit(1);
        }
        type_stack.pop_back();
        type_stack.emplace_back(op.loc, op.str_operand);
    } break;

    case Op::Type::FUNCTION_CALL: {
        assert(program.functions.contains(op.str_operand));

        const Function& call_func = program.functions.at(op.str_operand);

        if (type_stack.size() < call_func.signature.argument_stack.size()) {
            print_not_enough_arguments_error(op.loc, call_func.signature.argument_stack.size(),
                                             type_stack.size(), op.str_operand, "", true);
            exit(1);
        }

        std::vector<LangType> args;
        for (uint64_t i = call_func.signature.argument_stack.size(); i > 0; i--) {
            args.push_back(std::move(type_stack.back()));
            type_stack.pop_back();
        }
        std::reverse(args.begin(), args.end());

        bool args_match_types = compare_type_stacks(args, call_func.signature.argument_stack);
        if (!args_match_types) {
            if (call_func.signature.argument_stack.size() == 1)
                print_invalid_type_error(
                    op.loc, human_readable_type(call_func.signature.argument_stack.at(0)),
                    human_readable_type(args.at(0)), op.str_operand, "", true);
            else {
                print_invalid_combination_of_types_error(op.loc, args, op.str_operand, "", true);
                for (const LangType& t : args)
                    print_note_at_loc(t.loc,
                                      "argument pushed here (" + human_readable_type(t) + ")");
            }
            exit(1);
        }

        for (LangType t : call_func.signature.return_stack) {
            t.loc = op.loc;
            type_stack.push_back(t);
        }
    } break;

    case Op::Type::RETURN: check_function_return_stack(); break;
    case Op::Type::CRETURN: {
        if (type_stack.size() < 1) {
            print_not_enough_arguments_error(op.loc, 1, 0, Op::symbols_map.at(Op::Type::CRETURN),
                                             "conditional return");
            exit(1);
        }
        LangType a = std::move(type_stack.back());
        type_stack.pop_back();

        if (!is_prim_type_int(a)) {
            print_invalid_type_error(op.loc, prim_type_name(TYPE_INT), human_readable_type(a),
                                     Op::symbols_map.at(Op::Type::CRETURN), "conditional return");
            print_note_at_loc(a.loc, "first argument found here (" + human_readable_type(a) + ")");
            exit(1);
        }
        check_function_return_stack();
    } break;

    case Op::Type::FUN:
    case Op::Type::STRUCT:
    case Op::Type::DEFINE_VAR:
    case Op::Type::CONST:
    case Op::Type::IMPORT:
    case Op::Type::SET:
    case Op::Type::READ:
    case Op::Type::COUNT:
        print_error_at_loc(op.loc,
                           "unreachable: op should be handled in the parsing "
                           "step. This is probably a bug.");
        exit(1);
        break;

    case Op::Type::SET_PTR_FROM_OTHER_PTR:
    case Op::Type::SET_VAR_FROM_OTHER_PTR:
        print_error_at_loc(op.loc,
                           "unreachable: op is created in type-checking step and shouldn't be "
                           "passed in to be type-checked. This is probably a bug.");
        exit(1);
        break;
    }
}
