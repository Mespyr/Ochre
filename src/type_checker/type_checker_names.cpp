#include <optional>
#include <set>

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

    std::map<std::string, std::size_t> label_idx;
    for (std::size_t i = 0; i < ops.size(); i++)
        if (ops[i].type == Op::Type::LABEL) label_idx.insert({ops[i].str_operand, i});

    // the names set on every path to each op, empty while no path to the op has been found
    std::vector<std::optional<std::set<std::string>>> set_before(ops.size());
    std::vector<std::size_t>                          work;

    auto reach = [&](std::size_t target, const std::set<std::string>& names) {
        if (target >= ops.size()) return;
        std::optional<std::set<std::string>>& state = set_before[target];
        if (!state)
            state = names;
        else if (std::erase_if(*state, [&](const std::string& n) { return !names.contains(n); }) ==
                 0)
            return;
        work.push_back(target);
    };

    reach(0, {});
    while (!work.empty()) {
        const std::size_t i = work.back();
        work.pop_back();

        std::set<std::string> names = *set_before[i];
        const Op&             op = ops[i];
        if (op.type == Op::Type::BIND_NAME) names.insert(op.str_operand);
        if (op.type == Op::Type::JMP || op.type == Op::Type::CJMP)
            reach(label_idx.at(op.str_operand), names);
        if (op.type != Op::Type::JMP && op.type != Op::Type::RETURN) reach(i + 1, names);
    }

    for (std::size_t i = 0; i < ops.size(); i++) {
        const Op& op = ops[i];
        if (op.type == Op::Type::PUSH_NAME && set_before[i] &&
            !set_before[i]->contains(op.str_operand)) {
            print_error_at_loc(op.loc, "name '" + op.str_operand +
                                           "' may be read before it is set (a jump skips its "
                                           "'as')");
            exit(1);
        }
    }
}
