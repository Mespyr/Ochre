#include <algorithm>
#include <cstdint>
#include <deque>

#include "type_checker.h"

// takes the value on top of the stack, a name keeps the type it was first given
void TypeChecker::bind_name(const Op& op) {
    const auto remaining = static_cast<std::size_t>(op.int_operand_2);
    if (type_stack.size() < remaining) {
        print_not_enough_arguments_error(op.loc, remaining, type_stack.size(),
                                         Op::symbols_map.at(Op::Type::AS));
        exit(1);
    }
    LangType value = std::move(type_stack.back());
    type_stack.pop_back();

    LangType bound = value;
    bound.loc = op.loc;
    const auto [name, is_new] = name_types.insert({op.str_operand, bound});
    if (!is_new && !types_equal(name->second, value)) {
        print_error_at_loc(op.loc, "name '" + op.str_operand + "' has type " +
                                       human_readable_type(name->second) + ", it can't be set to " +
                                       human_readable_type(value));
        print_note_at_loc(name->second.loc, "first set here");
        exit(1);
    }
}

void TypeChecker::push_name(const Op& op) {
    // the parser only knows a name after an 'as' for it, so its type has been recorded
    LangType value = name_types.at(op.str_operand);
    value.loc = op.loc;
    type_stack.push_back(value);
}

// Jumps can skip over an 'as', so follow the control flow of the function: a name is only set at an
// op if every path from the start of the function to that op has passed an 'as' for it.
void TypeChecker::check_names_are_set() const {
    const std::vector<Op>& ops = function->ops;

    // number the names, so that the names set at an op are a row of bits
    std::map<std::string, std::size_t> name_index;
    std::map<std::string, std::size_t> label_idx;
    for (std::size_t i = 0; i < ops.size(); i++) {
        if (ops[i].type == Op::Type::BIND_NAME)
            name_index.insert({ops[i].str_operand, name_index.size()});
        else if (ops[i].type == Op::Type::LABEL)
            label_idx.insert({ops[i].str_operand, i});
    }
    if (name_index.empty()) return;
    const std::size_t words = (name_index.size() + 63) / 64;

    // the names set on every path to each op, a bit for each name
    std::vector<uint64_t>   set_before(ops.size() * words);
    std::vector<bool>       reached(ops.size(), false);
    std::vector<bool>       queued(ops.size(), false);
    std::deque<std::size_t> work;
    std::vector<uint64_t>   set_after(words);

    // a path with the names in 'set_after' arrives at 'target'
    auto reach = [&](std::size_t target) {
        if (target >= ops.size()) return;
        uint64_t* before = &set_before[target * words];
        bool      changed = !reached[target];
        if (!reached[target]) {
            std::copy(set_after.begin(), set_after.end(), before);
            reached[target] = true;
        } else {
            for (std::size_t w = 0; w < words; w++) {
                const uint64_t common = before[w] & set_after[w];
                changed |= common != before[w];
                before[w] = common;
            }
        }
        if (changed && !queued[target]) {
            queued[target] = true;
            work.push_back(target);
        }
    };

    reach(0);  // nothing is set when the function starts
    while (!work.empty()) {
        const std::size_t i = work.front();
        work.pop_front();
        queued[i] = false;

        const Op& op = ops[i];
        std::copy_n(&set_before[i * words], words, set_after.begin());
        if (op.type == Op::Type::BIND_NAME) {
            const std::size_t bit = name_index.at(op.str_operand);
            set_after[bit / 64] |= uint64_t{1} << (bit % 64);
        }
        if (op.type == Op::Type::JMP || op.type == Op::Type::CJMP)
            reach(label_idx.at(op.str_operand));
        if (op.type != Op::Type::JMP && op.type != Op::Type::RETURN) reach(i + 1);
    }

    for (std::size_t i = 0; i < ops.size(); i++) {
        const Op& op = ops[i];
        if (op.type != Op::Type::PUSH_NAME || !reached[i]) continue;

        const std::size_t bit = name_index.at(op.str_operand);
        if (!((set_before[i * words + bit / 64] >> (bit % 64)) & 1)) {
            print_error_at_loc(op.loc, "name '" + op.str_operand +
                                           "' may be read before it is set (a jump skips its "
                                           "'as')");
            exit(1);
        }
    }
}
