// 'as' (naming values) and 'new' (making memory)

#include <set>

#include "parser.h"

namespace {

// 'sub rsp, N' takes a 32 bit immediate, and the kernel's stack is far smaller than this anyway
constexpr int64_t MAX_FRAME_SIZE = int64_t{1} << 30;
// leaves room for the header that heap_new adds
constexpr int64_t MAX_HEAP_SIZE = int64_t{1} << 62;

// frame slots stay 8 byte aligned
constexpr int64_t round_up_to_8(int64_t size) { return (size + 7) / 8 * 8; }

void check_frame_size(const Location& loc, int64_t frame_size) {
    if (frame_size <= MAX_FRAME_SIZE) return;
    print_error_at_loc(loc, "the local memory of this function is too large");
    exit(1);
}

}  // namespace

// as(a b) is emitted as 'bind b, bind a': the rightmost name takes the top of the stack
void Parser::parse_as(const Op& op, Function& func) {
    const std::vector<Token> args = parse_paren_args(op);
    if (args.empty()) {
        print_error_at_loc(op.loc, "'as' needs at least one name");
        exit(1);
    }

    std::set<std::string> seen;
    for (const Token& name : args) {
        if (!is_legal_name(name)) {
            print_error_at_loc(name.loc, "illegal name '" + name.value + "'");
            exit(1);
        }
        check_name_is_free(name);
        if (!seen.insert(name.value).second) {
            print_error_at_loc(name.loc, "name '" + name.value + "' is repeated in 'as'");
            exit(1);
        }
        if (func.names.insert({name.value, func.frame_size}).second) func.frame_size += 8;
        check_frame_size(name.loc, func.frame_size);
    }

    for (std::size_t remaining = args.size(); remaining > 0; remaining--) {
        const Token& name = args.at(remaining - 1);
        Op           bind(name.loc, Op::Type::BIND_NAME, name.value);
        bind.int_operand = func.names.at(name.value);
        bind.int_operand_2 = static_cast<int64_t>(remaining);  // names still waiting for a value
        func.ops.push_back(bind);
    }
}

// new(Type), new(Type:N), new(local Type), new(local Type:N)
void Parser::parse_new(const Op& op, Function& func) {
    const std::vector<Token> args = parse_paren_args(op);
    const bool               local = !args.empty() && args.front().value == "local";
    if (args.size() != (local ? 2U : 1U)) {
        print_error_at_loc(op.loc, "expected 'new(Type)' or 'new(local Type)'");
        exit(1);
    }

    const Token& type_tok = args.back();
    std::string  type = type_tok.value;
    int64_t      count = 1;

    const std::size_t colon = type.find(':');
    if (colon != std::string::npos) {
        const std::string amount = type.substr(colon + 1);
        type.resize(colon);

        if (program.consts.contains(amount))
            count = program.consts.at(amount).value;
        else if (is_number(amount) && parse_int(amount))
            count = *parse_int(amount);
        else {
            print_error_at_loc(type_tok.loc,
                               "expected an array size (integer or const), got '" + amount + "'");
            exit(1);
        }
        if (count < 1) {
            print_error_at_loc(type_tok.loc, "array size must be at least 1");
            exit(1);
        }
    }

    const std::string base_type = parse_type_str(type).first;
    if (!program.structs.contains(base_type) && !is_prim_type(base_type)) {
        print_error_at_loc(type_tok.loc, "unknown type '" + base_type + "' in 'new'");
        exit(1);
    }

    const int64_t element_size = sizeof_type(LangType(type_tok.loc, type), program.structs);
    if (count > MAX_HEAP_SIZE / element_size) {
        print_error_at_loc(type_tok.loc, "allocation is too large");
        exit(1);
    }
    const int64_t size = count * element_size;

    if (local) {
        // every 'new(local ...)' in the source owns one fixed part of the frame
        Op instance(op.loc, Op::Type::PUSH_LOCAL_TYPE_INSTANCE, type);
        instance.int_operand = func.frame_size;
        check_frame_size(type_tok.loc, size);
        func.frame_size += round_up_to_8(size);
        check_frame_size(type_tok.loc, func.frame_size);
        func.ops.push_back(instance);
    } else {
        Op instance(op.loc, Op::Type::PUSH_HEAP_TYPE_INSTANCE, type);
        instance.int_operand = size;
        func.ops.push_back(instance);
    }
}
