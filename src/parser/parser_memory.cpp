// '@' and '&': writing to and reading from a pointer

#include "parser.h"

Op::Mode Parser::access_mode(const LangType& type) const {
    // a pointer, whether to a primitive or a struct
    if (is_pointer(type)) return Op::Mode::BIT_64;
    if (program.structs.contains(type.base_type)) return Op::Mode::STRUCT;
    switch (sizeof_type(type, program.structs)) {
    case 1: return Op::Mode::BIT_8;
    case 2: return Op::Mode::BIT_16;
    case 4: return Op::Mode::BIT_32;
    default: return Op::Mode::BIT_64;
    }
}

void Parser::parse_memory_access(Op op, Function& func) {
    const bool                     setting = op.type == Op::Type::SET;
    const std::vector<std::string> path = split_by_dot(op.str_operand);
    const LangType                 type(op.loc, path.front());

    // '@x' and '&x' where 'x' is an 'as' name
    if (func.names.contains(path.front())) {
        const std::string& name = path.front();
        if (path.size() > 1)
            print_error_at_loc(op.loc, "'" + name +
                                           "' is a name, not a type: push it, then use the "
                                           "struct's type, ex: 'x &Type.member'");
        else if (setting)
            print_error_at_loc(op.loc,
                               "'" + name + "' is a name: use 'as(" + name + ")' to set it");
        else
            print_error_at_loc(op.loc, "'" + name + "' already pushes its value, '&' needs a type");
        exit(1);
    }

    if (!program.structs.contains(type.base_type) && !is_prim_type(type.base_type)) {
        print_error_at_loc(op.loc, "unknown type '" + path.front() + "'");
        exit(1);
    }

    if (path.size() == 1) {
        op.mode = access_mode(type);
        if (!setting && op.mode == Op::Mode::STRUCT) {
            print_error_at_loc(op.loc,
                               "Can't read and push struct onto the stack from a pointer to it "
                               "(type " +
                                   op.str_operand + ")");
            exit(1);
        }
        op.type = setting ? Op::Type::SET_PTR : Op::Type::READ_PTR;
        op.int_operand_2 = sizeof_type(type, program.structs);  // size of a copied struct
        op.is_signed = is_signed_type(type);
    } else {
        if (is_pointer(type)) {
            print_error_at_loc(op.loc, "'" + path.front() + "' doesn't have any members");
            exit(1);
        }
        const std::pair<LangType, int> member = struct_member_offset(op, program.structs);
        op.type = setting ? Op::Type::SET_PTR_STRUCT_MEMBER : Op::Type::READ_PTR_STRUCT_MEMBER;
        op.mode = access_mode(member.first);
        op.is_signed = is_signed_type(member.first);
        op.int_operand = member.second;  // offset of the member from the struct's pointer
        op.int_operand_2 = sizeof_type(member.first, program.structs);
    }
    func.ops.push_back(op);
}
