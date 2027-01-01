#include <algorithm>
#include <cstdint>
#include <deque>
#include <string>

#include "type_checker.h"

namespace {

using LabelIndex = std::map<std::string, std::size_t>;

// calls 'visit' with each op that can run right after ops[i]
template <typename Visit>
void for_each_successor(const std::vector<Op>& ops, const LabelIndex& labels, std::size_t i,
                        Visit&& visit) {
    const Op& op = ops[i];
    if (op.type == Op::Type::JMP || op.type == Op::Type::CJMP) visit(labels.at(op.str_operand));
    if (op.type != Op::Type::JMP && op.type != Op::Type::RETURN) visit(i + 1);
}

// Shows how ops[read] can run before its name is set: the shortest path from the start of the
// function that doesn't pass an 'as' for the name, as the jumps it takes.
[[noreturn]] void report_unset_name(const std::vector<Op>& ops, const LabelIndex& labels,
                                    std::size_t read) {
    const std::string& name = ops[read].str_operand;
    constexpr auto     NO_OP = static_cast<std::size_t>(-1);

    std::vector<std::size_t> came_from(ops.size(), NO_OP);
    std::vector<bool>        seen(ops.size(), false);
    std::deque<std::size_t>  work{0};
    seen[0] = true;
    while (!work.empty() && work.front() != read) {
        const std::size_t i = work.front();
        work.pop_front();
        for_each_successor(ops, labels, i, [&](std::size_t next) {
            const bool sets_name = next < ops.size() && ops[next].type == Op::Type::BIND_NAME &&
                                   ops[next].str_operand == name;
            if (next >= ops.size() || seen[next] || sets_name) return;
            seen[next] = true;
            came_from[next] = i;
            work.push_back(next);
        });
    }

    std::vector<std::size_t> path;  // the ops from the read back to the start
    for (std::size_t i = seen[read] ? read : NO_OP; i != NO_OP; i = came_from[i]) path.push_back(i);
    std::ranges::reverse(path);

    std::vector<std::size_t> jumps;  // the jumps that are taken along the path
    for (std::size_t k = 0; k + 1 < path.size(); k++) {
        const Op& op = ops[path[k]];
        if ((op.type == Op::Type::JMP || op.type == Op::Type::CJMP) && path[k + 1] != path[k] + 1)
            jumps.push_back(path[k]);
    }

    print_error_at_loc(ops[read].loc, "name '" + name + "' may be read before it is set");
    for (const Op& op : ops)
        if (op.type == Op::Type::BIND_NAME && op.str_operand == name) {
            print_note_at_loc(op.loc, "'" + name + "' is set here, but not on the path below");
            break;
        }
    for (std::size_t k = 0; k < jumps.size(); k++)
        print_note_at_loc(ops[jumps[k]].loc,
                          "jump " + std::to_string(k + 1) + " of " + std::to_string(jumps.size()) +
                              " on the path: goes to '" + ops[jumps[k]].str_operand + "'");
    exit(1);
}

}  // namespace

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
    if (!is_new && !unify(name->second, value)) {
        resolve(name->second);
        resolve(value);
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
        for_each_successor(ops, label_idx, i, reach);
    }

    for (std::size_t i = 0; i < ops.size(); i++) {
        const Op& op = ops[i];
        if (op.type != Op::Type::PUSH_NAME || !reached[i]) continue;

        const std::size_t bit = name_index.at(op.str_operand);
        if (!((set_before[i * words + bit / 64] >> (bit % 64)) & 1))
            report_unset_name(ops, label_idx, i);
    }
}
