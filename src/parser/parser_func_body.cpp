#include <format>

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

std::vector<Token> Parser::parse_paren_args(const Op& op) {
    const std::string word = Op::symbols_map.at(op.type);

    if (i + 1 >= tokens.size() || tokens.at(i + 1).value != "(") {
        print_error_at_loc(op.loc, std::format("expected '(' after '{}'", word));
        exit(1);
    }

    std::vector<Token> args;
    for (i += 2; i < tokens.size() && tokens.at(i).value != ")"; i++) args.push_back(tokens.at(i));

    if (i >= tokens.size()) {
        print_error_at_loc(op.loc, std::format("unexpected EOF, missing ')' after '{}'", word));
        exit(1);
    }
    return args;
}

Token Parser::parse_paren_arg(const Op& op) {
    std::vector<Token> args = parse_paren_args(op);
    if (args.size() != 1) {
        print_error_at_loc(
            op.loc, std::format("'{}' takes exactly one argument", Op::symbols_map.at(op.type)));
        exit(1);
    }
    return args.front();
}

void Parser::parse_cast(Op op, Function& func) {
    const Token                       type_tok = parse_paren_arg(op);
    const std::pair<std::string, int> type = parse_type_str(type_tok.value);

    if (!is_prim_type(type.first) && !program.structs.contains(type.first)) {
        print_error_at_loc(type_tok.loc, "invalid type cast to '" + type_tok.value + "'");
        exit(1);
    }
    if (program.structs.contains(type.first) && type.second == 0) {
        print_error_at_loc(type_tok.loc,
                           "cannot cast type to a non-pointer struct since those cannot exist on "
                           "the stack");
        exit(1);
    }

    op.str_operand = type_tok.value;
    func.ops.push_back(op);
}

void Parser::parse_func_body(Function& func) {
    std::map<std::string, uint64_t> labels;

    for (; i < tokens.size(); i++) {
        Op op = convert_token_to_op(tokens.at(i), func.names);

        switch (op.type) {
        case Op::Type::LABEL: {
            if (!labels.insert({op.str_operand, i}).second) {
                print_error_at_loc(op.loc, "redefinition of label '" + op.str_operand + "'");
                exit(1);
            }
            op.int_operand = static_cast<int64_t>(i);
            func.ops.push_back(op);
        } break;

        case Op::Type::JMP:
        case Op::Type::CJMP: {
            op.str_operand = parse_paren_arg(op).value;
            func.ops.push_back(op);
        } break;

        case Op::Type::SET:
        case Op::Type::READ: parse_memory_access(op, func); break;

        case Op::Type::TYPE_CAST: parse_cast(op, func); break;
        case Op::Type::AS: parse_as(op, func); break;
        case Op::Type::NEW: parse_new(op, func); break;

        case Op::Type::PUSH_NAME: {
            op.int_operand = func.names.at(op.str_operand);
            func.ops.push_back(op);
        } break;

        // the next definition starts here, leave it for parse()
        case Op::Type::FUN:
        case Op::Type::STRUCT:
        case Op::Type::IMPORT:
        case Op::Type::CONST:
            i--;
            link_ops(func.ops, labels);
            return;

        default: func.ops.push_back(op); break;
        }
    }
    link_ops(func.ops, labels);
}
