#include <error.h>

#include "parser.h"

void Parser::link_ops(std::vector<Op>& ops, const std::map<std::string, uint64_t>& labels) {
    for (Op& op : ops) {
        if (op.type != Op::Type::JMP && op.type != Op::Type::CJMP) continue;

        auto label = labels.find(op.str_operand);
        if (label == labels.end()) {
            print_error_at_loc(op.loc, "label '" + op.str_operand + "' not found");
            exit(1);
        }
        op.int_operand = static_cast<int64_t>(label->second);
    }
}

void Parser::parse_func_body(Function& func) {
    std::map<std::string, uint64_t> labels;
    bool                            inside_function = true;

    while (inside_function) {
        Op f_op = convert_token_to_op(tokens.at(i), func.var_offsets);

        switch (f_op.type) {
        case Op::Type::LABEL: {
            if (labels.contains(f_op.str_operand)) {
                print_error_at_loc(f_op.loc, "redefinition of label '" + f_op.str_operand + "'");
                exit(1);
            }
            std::string label_name = f_op.str_operand;
            labels.insert({f_op.str_operand, i});
            f_op.int_operand = i;
            func.ops.push_back(f_op);
        } break;

        case Op::Type::DEFINE_VAR: {
            i++;
            if (i >= tokens.size()) break;
            Token var_name_tok = tokens.at(i);
            if (!is_legal_name(var_name_tok)) {
                print_error_at_loc(var_name_tok.loc, "illegal name for variable");
                exit(1);
            } else if (program.functions.contains(var_name_tok.value)) {
                print_error_at_loc(var_name_tok.loc, "name '" + var_name_tok.value +
                                                         "' already exists as a function");
                exit(1);
            } else if (program.structs.contains(var_name_tok.value)) {
                print_error_at_loc(var_name_tok.loc,
                                   "name '" + var_name_tok.value + "' already exists as a struct");
                exit(1);
            } else if (func.var_offsets.contains(var_name_tok.value)) {
                print_error_at_loc(var_name_tok.loc,
                                   "variable '" + var_name_tok.value + "' already exists");
                exit(1);
            }

            func.var_offsets.insert(
                {var_name_tok.value,
                 {LangType(var_name_tok.loc, f_op.str_operand), func.memory_capacity}});

            func.memory_capacity += sizeof_type(f_op.str_operand, program.structs);
        } break;

        case Op::Type::SET: {
            // if setting a variable
            if (func.var_offsets.contains(f_op.str_operand)) {
                LangType type = func.var_offsets.at(f_op.str_operand).first;
                if (is_prim_type(type.base_type) || is_pointer(type)) {
                    // 8bit values
                    if (sizeof_type(type) == 1) f_op.mode = Op::Mode::BIT_8;
                    // 64bit values
                    else if (sizeof_type(type) == 8)
                        f_op.mode = Op::Mode::BIT_64;
                } else
                    f_op.mode = Op::Mode::STRUCT;
                f_op.type = Op::Type::SET_VAR;
                f_op.int_operand =
                    func.var_offsets.at(f_op.str_operand).second;  // offset to location of variable
                f_op.int_operand_2 =
                    sizeof_type(type, program.structs);  // size of type (amount of data
                                                         // needed to move it around)
                func.ops.push_back(f_op);
            } else if (program.structs.contains(f_op.str_operand) ||
                       is_prim_type(f_op.str_operand) || is_pointer(f_op.str_operand)) {
                // if setting value of pointer
                if (is_pointer(f_op.str_operand)) {
                    std::pair<std::string, int> type_pair = parse_type_str(f_op.str_operand);
                    if (program.structs.contains(type_pair.first) || is_prim_type(type_pair.first))
                        f_op.mode = Op::Mode::BIT_64;
                    else {
                        print_error_at_loc(
                            f_op.loc, "unknown type or variable name '" + f_op.str_operand + "'");
                        exit(1);
                    }
                }
                // if setting primitive type
                else if (is_prim_type(f_op.str_operand)) {
                    // 8bit values
                    if (sizeof_type(f_op.str_operand) == 1) f_op.mode = Op::Mode::BIT_8;
                    // 64bit values
                    else if (sizeof_type(f_op.str_operand) == 8)
                        f_op.mode = Op::Mode::BIT_64;
                } else
                    f_op.mode = Op::Mode::STRUCT;
                f_op.type = Op::Type::SET_PTR;
                // since setting variable relatively via pointers, there is no
                // global offset to provide.
                f_op.int_operand = sizeof_type(f_op.str_operand,
                                               program.structs);  // size of type (amount of data
                                                                  // needed to move around)
                func.ops.push_back(f_op);
            }
            // if setting value of struct member
            else {
                std::vector<std::string> split_cmd = split_by_dot(f_op.str_operand);

                // if there is only one value in the command ie: String, meaning
                // that a variable String doesn't exist and a type String doesnt
                // exist because we check if it is one of those in the previous
                // if-statements
                if (split_cmd.size() == 1) {
                    print_error_at_loc(f_op.loc,
                                       "unknown type or variable name '" + split_cmd.front() + "'");
                    exit(1);
                }

                // if setting pointer member
                if (program.structs.contains(split_cmd.front())) {
                    std::pair<LangType, int> member_type_offset =
                        struct_member_offset(f_op, program.structs);
                    f_op.type = Op::Type::SET_PTR_STRUCT_MEMBER;
                    if (member_type_offset.first.ptr_to_trace > 0)  // if it is a pointer, whether
                                                                    // to a primitive or a struct
                        f_op.mode = Op::Mode::BIT_64;
                    else if (program.structs.contains(member_type_offset.first.base_type))
                        f_op.mode = Op::Mode::STRUCT;
                    // 8bit values
                    else if (sizeof_type(member_type_offset.first, program.structs) == 1)
                        f_op.mode = Op::Mode::BIT_8;
                    // 64bit values
                    else if (sizeof_type(member_type_offset.first, program.structs) == 8)
                        f_op.mode = Op::Mode::BIT_64;

                    f_op.int_operand =
                        member_type_offset.second;  // relative offset of member in pointer
                    f_op.int_operand_2 = sizeof_type(member_type_offset.first,
                                                     program.structs);  // size of member
                    func.ops.push_back(f_op);
                }
                // if setting variable member
                else {
                    std::pair<LangType, int> member_type_offset =
                        variable_member_offset(f_op, func.var_offsets, program.structs);
                    if (member_type_offset.first.ptr_to_trace > 0)  // if it is a pointer, whether
                                                                    // to a primitive or a struct
                        f_op.mode = Op::Mode::BIT_64;
                    else if (program.structs.contains(member_type_offset.first.base_type))
                        f_op.mode = Op::Mode::STRUCT;
                    // 8bit values
                    else if (sizeof_type(member_type_offset.first, program.structs) == 1)
                        f_op.mode = Op::Mode::BIT_8;
                    // 64bit values
                    else if (sizeof_type(member_type_offset.first, program.structs) == 8)
                        f_op.mode = Op::Mode::BIT_64;
                    f_op.type = Op::Type::SET_VAR_STRUCT_MEMBER;
                    f_op.int_operand =
                        member_type_offset.second;  // offset to where member is located
                    f_op.int_operand_2 = sizeof_type(member_type_offset.first,
                                                     program.structs);  // size of member
                    func.ops.push_back(f_op);
                }
            }
        } break;

        case Op::Type::READ: {
            // if reading a variable
            if (func.var_offsets.contains(f_op.str_operand)) {
                LangType type = func.var_offsets.at(f_op.str_operand).first;
                if (!is_prim_type(type) && !is_pointer(type)) {
                    print_error_at_loc(f_op.loc,
                                       "Can't read whole variable for a "
                                       "non-primitive type (type " +
                                           human_readable_type(type) + ")");
                    exit(1);
                }

                // 8bit values
                if (sizeof_type(type) == 1) f_op.mode = Op::Mode::BIT_8;
                // 64bit values
                else if (sizeof_type(type) == 8)
                    f_op.mode = Op::Mode::BIT_64;

                f_op.type = Op::Type::READ_VAR;
                f_op.int_operand = func.var_offsets.at(f_op.str_operand).second;
                func.ops.push_back(f_op);
            }
            // if reading value of pointer
            else if (program.structs.contains(f_op.str_operand) || is_prim_type(f_op.str_operand)) {
                if (!is_prim_type(f_op.str_operand) && !is_pointer(f_op.str_operand)) {
                    print_error_at_loc(f_op.loc,
                                       "Can't read and push struct onto the "
                                       "stack from a pointer to it (type " +
                                           f_op.str_operand + ")");
                    exit(1);
                }

                // 8bit values
                if (sizeof_type(f_op.str_operand) == 1) f_op.mode = Op::Mode::BIT_8;
                // 64bit values
                else if (sizeof_type(f_op.str_operand) == 8)
                    f_op.mode = Op::Mode::BIT_64;

                f_op.type = Op::Type::READ_PTR;
                f_op.int_operand = sizeof_type(f_op.str_operand, program.structs);
                func.ops.push_back(f_op);
            }
            // if reading value of struct member
            else {
                static_assert(PRIM_TYPES_COUNT == 2, "unhandled prim types in parse_tokens()");
                std::vector<std::string> split_cmd = split_by_dot(f_op.str_operand);

                // if reading pointer member
                if (program.structs.contains(split_cmd.front())) {
                    std::pair<LangType, int> member_type_offset =
                        struct_member_offset(f_op, program.structs);
                    f_op.type = Op::Type::READ_PTR_STRUCT_MEMBER;

                    if (member_type_offset.first.ptr_to_trace > 0)  // if it is a pointer, whether
                                                                    // to a primitive or a struct
                        f_op.mode = Op::Mode::BIT_64;
                    else if (program.structs.contains(member_type_offset.first.base_type))
                        f_op.mode = Op::Mode::STRUCT;
                    // 8bit values
                    else if (sizeof_type(member_type_offset.first, program.structs) == 1)
                        f_op.mode = Op::Mode::BIT_8;
                    // 64bit values
                    else if (sizeof_type(member_type_offset.first, program.structs) == 8)
                        f_op.mode = Op::Mode::BIT_64;

                    f_op.int_operand =
                        member_type_offset.second;  // relative offset of member in pointer
                    f_op.int_operand_2 = sizeof_type(member_type_offset.first, program.structs);
                    func.ops.push_back(f_op);
                }
                // if reading variable member
                else {
                    std::pair<LangType, int> member_type_offset =
                        variable_member_offset(f_op, func.var_offsets, program.structs);
                    if (member_type_offset.first.ptr_to_trace > 0)  // if it is a pointer, whether
                                                                    // to a primitive or a struct
                        f_op.mode = Op::Mode::BIT_64;
                    else if (program.structs.contains(member_type_offset.first.base_type))
                        f_op.mode = Op::Mode::STRUCT;
                    // 8bit values
                    else if (sizeof_type(member_type_offset.first, program.structs) == 1)
                        f_op.mode = Op::Mode::BIT_8;
                    // 64bit values
                    else if (sizeof_type(member_type_offset.first, program.structs) == 8)
                        f_op.mode = Op::Mode::BIT_64;

                    f_op.type = Op::Type::READ_VAR_STRUCT_MEMBER;
                    f_op.int_operand =
                        member_type_offset.second;  // offset to where member is located
                    f_op.int_operand_2 = sizeof_type(member_type_offset.first, program.structs);
                    func.ops.push_back(f_op);
                }
            }
        } break;

        case Op::Type::JMP:
        case Op::Type::CJMP: {
            i++;
            if (i + 2 >= tokens.size()) {
                print_error_at_loc(f_op.loc, std::format("unexpected EOF while parsing",
                                                         Op::symbols_map.at(f_op.type)));
                exit(1);
            };
            // look for beginning parentheses
            Token& next_tok = tokens.at(i);
            if (next_tok.value != "(") {
                print_error_at_loc(next_tok.loc,
                                   std::format("unexpected token '{}' found while parsing '{}'",
                                               next_tok.value, Op::symbols_map.at(f_op.type)));
                exit(1);
            }
            // label inside parentheses
            next_tok = tokens.at(++i);
            f_op.str_operand = next_tok.value;
            func.ops.push_back(f_op);
            // closing parentheses
            next_tok = tokens.at(++i);
            if (next_tok.value != ")") {
                print_error_at_loc(next_tok.loc,
                                   std::format("unexpected token '{}' found while parsing '{}'",
                                               next_tok.value, Op::symbols_map.at(f_op.type)));
                exit(1);
            }
        } break;

        case Op::Type::TYPE_CAST: {
            i++;
            if (i + 2 >= tokens.size()) {
                print_error_at_loc(f_op.loc, std::format("unexpected EOF while parsing",
                                                         Op::symbols_map.at(Op::Type::TYPE_CAST)));
                exit(1);
            };
            // look for beginning parentheses
            Token& next_tok = tokens.at(i);
            if (next_tok.value != "(") {
                print_error_at_loc(
                    next_tok.loc,
                    std::format("unexpected token '{}' found while parsing '{}'", next_tok.value,
                                Op::symbols_map.at(Op::Type::TYPE_CAST)));
                exit(1);
            }
            // type string inside of parentheses
            next_tok = tokens.at(++i);
            std::string                 full_type_str = next_tok.value;
            std::pair<std::string, int> type = parse_type_str(full_type_str);
            // if the type is a struct and not a pointer
            if (program.structs.contains(type.first) && type.second == 0) {
                print_error_at_loc(next_tok.loc,
                                   "cannot cast type to a non-pointer struct "
                                   "since those cannot exist on the stack");
                exit(1);
            } else if (!is_prim_type(type.first) && !program.structs.contains(type.first)) {
                print_error_at_loc(f_op.loc, "invalid type cast");
                exit(1);
            }
            // if the struct is a primitive type or a struct pointer
            f_op.str_operand = full_type_str;
            func.ops.push_back(f_op);
            // closing parentheses
            next_tok = tokens.at(++i);
            if (next_tok.value != ")") {
                print_error_at_loc(
                    next_tok.loc,
                    std::format("unexpected token '{}' found while parsing '{}'", next_tok.value,
                                Op::symbols_map.at(Op::Type::TYPE_CAST)));
                exit(1);
            }
        } break;

        case Op::Type::PUSH_VAR: {
            f_op.int_operand = func.var_offsets.at(f_op.str_operand).second;
            func.ops.push_back(f_op);
        } break;

        case Op::Type::PUSH_TYPE_INSTANCE: {
            f_op.int_operand = sizeof_type(f_op.str_operand, program.structs) * f_op.int_operand;
            func.ops.push_back(f_op);
        } break;

        case Op::Type::FUN:
        case Op::Type::STRUCT:
        case Op::Type::IMPORT:
        case Op::Type::CONST: inside_function = false; break;

        default: func.ops.push_back(f_op); break;
        };

        if (!inside_function)
            i--;
        else
            i++;

        if (i >= tokens.size()) inside_function = false;
    }
    link_ops(func.ops, labels);
};
