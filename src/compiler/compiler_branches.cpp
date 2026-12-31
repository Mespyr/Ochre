#include <optional>

#include "compiler.h"

/*
  BRANCHES ON COMPARISONS

  A comparison word makes a 0 or a 1 and pushes it:

      a b <         cmp rax, rbx / mov rcx, 0 / mov rdx, 1 / cmovl rcx, rdx / push rcx

  and a cjmp pops it again, tests it and jumps if it is not 0:

      cjmp(label)   pop rax / test rax, rax / jnz label

  When the next op after a comparison is a cjmp or a creturn, the flags that the cmp has just set
  already say what the jump needs to know, so it is written as one cmp and one jump:

      a b < cjmp(label)       cmp rax, rbx / jl label

  A `not` in between inverts the condition. This is also how a word like `x not cjmp(label)`, which
  has no comparison, is a test and a jump on zero. The value is not made at all, so it can't be
  popped, tested or have the registers that built it written.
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

}  // namespace

// Generates the code for ops[i] and the ops after it that it is fused with, and returns how many
// ops that is. It returns 0 if ops[i] doesn't start a fusable branch.
std::size_t Compiler::gen_fused_branch(const std::vector<Op>& ops, std::size_t i, int func_addr) {
    std::optional<Condition> condition = comparison_condition(ops[i].type);
    const bool               tests_a_value = !condition && ops[i].type == Op::Type::NOT;
    if (!condition && !tests_a_value) return 0;

    // what the jump is taken for: the comparison, or a value that is not 0
    std::size_t next = tests_a_value ? i : i + 1;
    if (tests_a_value) condition = Condition::NE;
    while (next < ops.size() && ops[next].type == Op::Type::NOT) {
        condition = inverse(*condition);
        next++;
    }
    if (next >= ops.size()) return 0;
    const Op& jump = ops[next];
    if (jump.type != Op::Type::CJMP && jump.type != Op::Type::CRETURN) return 0;

    if (tests_a_value) {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_test(Argument(Register::RAX), Argument(Register::RAX)));
    } else {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_cmp(Argument(Register::RAX), Argument(Register::RBX)));
    }

    if (jump.type == Op::Type::CJMP) {
        asmp.new_inst(asmp.inst_jcc(*condition, "addr_" + std::to_string(func_addr) + "_" +
                                                    std::to_string(jump.int_operand)));
        return next - i + 1;
    }

    const std::string label = "addr_" + std::to_string(func_addr) + "_return";
    if (current_convention.returns_in_registers && current_convention.n_rets > 0) {
        Instruction leave(Instruction::Type::RETURN_IF, label);
        leave.condition = condition;
        asmp.new_inst(std::move(leave));
    } else
        asmp.new_inst(asmp.inst_jcc(*condition, label));
    return next - i + 1;
}
