#include <optional>

#include "compiler.h"

/*
  BRANCHES ON COMPARISONS

  A comparison word makes a 0 or a 1 and pushes it:

      a b <         cmp rax, rbx / mov rcx, 0 / mov rdx, 1 / cmovl rcx, rdx / push rcx

  and a cjmp pops it again, tests it and jumps if it is not 0:

      cjmp(label)   pop rax / test rax, rax / jnz label

  When a comparison decides a cjmp or a creturn, the flags that the cmp has just set already say
  what the jump needs to know, so it is written as one cmp and one jump:

      a b < cjmp(label)       cmp rax, rbx / jl label

  A `not` in between inverts the condition. This is also how a word like `x not cjmp(label)`, which
  has no comparison, is a test and a jump on zero. The value is not made at all, so it can't be
  popped, tested or have the registers that built it written.

  The same goes for `and` and `or` of conditions, nested in any way. Each comparison gets its own
  cmp and jump, and the ones after the first are only reached if they can still change the result:

      a b = c d = and cjmp(label)     cmp a, b / jne skip / cmp c, d / je label / skip:

  `and` and `or` work on bits, so this is only right when both sides are 0 or 1: each one has to
  be a comparison, a `not`, or an `and`/`or` of those. And what is skipped must not be missed: the
  ops that make the operands of a side that may be skipped can only push values (names, numbers
  and arithmetic on them). Anything else, like a call or a read from memory, and the values are
  made and combined as usual.
*/

namespace {

std::optional<Condition> comparison_condition(Op::Type type) {
    switch (type) {
    case Op::Type::EQUAL: return Condition::EQ;
    case Op::Type::NOT_EQ: return Condition::NE;
    case Op::Type::LESS: return Condition::LT;
    case Op::Type::GREATER: return Condition::GT;
    case Op::Type::LESS_EQ: return Condition::LE;
    case Op::Type::GREATER_EQ: return Condition::GE;
    default: return std::nullopt;
    }
}

// Where the code starts that pushes the `count` values on top of the stack before ops[end], if all
// of it can be left out without anyone noticing: it does nothing but push them.
std::optional<std::size_t> start_of_pure_values(const std::vector<Op>& ops, std::size_t end,
                                                std::size_t count) {
    while (count > 0) {
        if (end == 0) return std::nullopt;
        switch (ops[--end].type) {
        case Op::Type::PUSH_INT:
        case Op::Type::PUSH_CHAR:
        case Op::Type::PUSH_NAME: count--; break;
        case Op::Type::TYPE_CAST: break;  // one value in, one out
        case Op::Type::PLUS:
        case Op::Type::MINUS:
        case Op::Type::MUL: count++; break;  // two in, one out
        default: return std::nullopt;
        }
    }
    return end;
}

// The condition whose value is pushed by the op before ops[end]. With `skippable` its code has to
// be pure too, and `first` says where it starts.
std::optional<BoolExpr> parse_condition(const std::vector<Op>& ops, std::size_t end,
                                        bool skippable) {
    std::size_t at = end;
    while (at > 0 && ops[at - 1].type == Op::Type::NOT) at--;
    const std::size_t nots = end - at;

    BoolExpr expr;
    expr.negated = nots % 2 != 0;

    if (at > 0 && comparison_condition(ops[at - 1].type)) {
        expr.kind = BoolExpr::Kind::COMPARE;
        expr.at = at - 1;
        if (skippable) {
            std::optional<std::size_t> first = start_of_pure_values(ops, expr.at, 2);
            if (!first) return std::nullopt;
            expr.first = *first;
        }
        return expr;
    }

    if (at > 0 && (ops[at - 1].type == Op::Type::AND || ops[at - 1].type == Op::Type::OR)) {
        std::optional<BoolExpr> right = parse_condition(ops, at - 1, true);
        std::optional<BoolExpr> left;
        if (right) left = parse_condition(ops, right->first, skippable);
        if (left) {
            expr.kind =
                ops[at - 1].type == Op::Type::AND ? BoolExpr::Kind::AND : BoolExpr::Kind::OR;
            expr.first = left->first;
            expr.sides.push_back(std::move(*left));
            expr.sides.push_back(std::move(*right));
            return expr;
        }
    }

    // whatever is under the nots is a value like any other, and the first not makes it 0 or 1
    if (nots == 0) return std::nullopt;
    expr.kind = BoolExpr::Kind::NONZERO;
    expr.at = at;
    if (skippable) {
        std::optional<std::size_t> first = start_of_pure_values(ops, at, 1);
        if (!first) return std::nullopt;
        expr.first = *first;
    }
    return expr;
}

// the op where the code of the leftmost comparison starts, its operands not counted
std::size_t first_test(const BoolExpr& expr) {
    return expr.sides.empty() ? expr.at : first_test(expr.sides.front());
}

}  // namespace

// The branches of a function that are written as compares and jumps, by the op where that starts.
// Everything before it is generated as usual.
std::map<std::size_t, Branch> Compiler::find_branches(const std::vector<Op>& ops) {
    std::map<std::size_t, Branch> branches;
    for (std::size_t i = 0; i < ops.size(); i++) {
        if (ops[i].type != Op::Type::CJMP && ops[i].type != Op::Type::CRETURN) continue;
        if (std::optional<BoolExpr> condition = parse_condition(ops, i, false)) {
            const std::size_t start = first_test(*condition);
            branches.emplace(start, Branch{std::move(*condition), i});
        }
    }
    return branches;
}

// Jumps to `target` if the condition is `jump_if`, and goes on to the next instruction if it isn't.
// With `operands` the ops that push what is compared are generated too; without, they have been.
void Compiler::gen_condition(const std::vector<Op>& ops, const BoolExpr& expr, bool jump_if,
                             const BranchTarget& target, bool operands, int func_addr) {
    const bool want = jump_if != expr.negated;

    if (!expr.sides.empty()) {
        // 'and' is decided by a side that is false, 'or' by one that is true
        const bool deciding = expr.kind == BoolExpr::Kind::OR;
        if (want == deciding) {
            gen_condition(ops, expr.sides[0], want, target, operands, func_addr);
            gen_condition(ops, expr.sides[1], want, target, true, func_addr);
            return;
        }
        const BranchTarget skip{
            "addr_" + std::to_string(func_addr) + "_skip" + std::to_string(skip_count++), false};
        gen_condition(ops, expr.sides[0], deciding, skip, operands, func_addr);
        gen_condition(ops, expr.sides[1], want, target, true, func_addr);
        asmp.new_inst(asmp.inst_label(skip.label));
        return;
    }

    if (operands)
        for (std::size_t i = expr.first; i < expr.at; i++) gen_op_asm(ops[i], func_addr);

    Condition condition = Condition::NE;  // a value that is not 0
    if (expr.kind == BoolExpr::Kind::COMPARE) {
        condition = *comparison_condition(ops[expr.at].type);
        if (!ops[expr.at].is_signed) condition = as_unsigned(condition);
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_cmp(Argument(Register::RAX), Argument(Register::RBX)));
    } else {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_test(Argument(Register::RAX), Argument(Register::RAX)));
    }
    if (!want) condition = inverse(condition);

    if (target.returns_values) {
        Instruction leave(Instruction::Type::RETURN_IF, target.label);
        leave.condition = condition;
        asmp.new_inst(std::move(leave));
    } else
        asmp.new_inst(asmp.inst_jcc(condition, target.label));
}

void Compiler::gen_branch(const std::vector<Op>& ops, const Branch& branch, int func_addr) {
    const Op&         jump = ops[branch.jump];
    const std::string prefix = "addr_" + std::to_string(func_addr) + "_";

    BranchTarget target;
    if (jump.type == Op::Type::CJMP)
        target = {prefix + std::to_string(jump.int_operand), false};
    else
        target = {prefix + "return",
                  current_convention.returns_in_registers && current_convention.n_rets > 0};

    gen_condition(ops, branch.condition, true, target, false, func_addr);
}
