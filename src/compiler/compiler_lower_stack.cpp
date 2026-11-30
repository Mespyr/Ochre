#include "compiler.h"

/*
  The data stack is in r15 (it grows down). rsp is left as the real return stack
  it only ever sees call/retand the per-function locals frame.

  The optimizer works on abstract PUSH/POP instructions, so lowering to r15 happens after
  all optimization passes have finished.
*/

void Compiler::lower_data_stack() {
    lower_push_pop();
    coalesce_data_stack_ptr();
}

// push x  ->  sub r15, 8 ; mov [r15], x
// pop  x  ->  mov x, [r15] ; add r15, 8
void Compiler::lower_push_pop() {
    for (auto& [func_name, insts] : asmp.code) {
        std::vector<Instruction> lowered;
        for (Instruction& i : insts) {
            switch (i.type) {
            case Instruction::Type::PUSH: {
                Argument pushed = i.arguments.front();
                // storing an immediate/label to memory needs an explicit operand size
                AsmSizeInference size =
                    pushed.type == Argument::Type::REGISTER ? INFER_NONE : INFER_QWORD;
                lowered.push_back(asmp.inst_sub(Argument(Register::R15), Argument(8)));
                lowered.push_back(asmp.inst_mov(Argument(Register::R15, true, size), pushed));
            } break;
            case Instruction::Type::POP:
                lowered.push_back(
                    asmp.inst_mov(i.arguments.front(), Argument(Register::R15, true)));
                lowered.push_back(asmp.inst_add(Argument(Register::R15), Argument(8)));
                break;
            default: lowered.push_back(i); break;
            }
        }
        insts = std::move(lowered);
    }
}

/*
  Within a basic block, delay every 'add/sub r15, N' and fold the pending amount into the
  offsets of later [r15+k] operands. The pending amount is written back (with lea, which
  doesn't touch flags, so it is safe between a test/cmp and its jump) right before anything
  that leaves or enters the block: labels, jumps, calls and ret.
*/
void Compiler::coalesce_data_stack_ptr() {
    for (auto& [func_name, insts] : asmp.code) {
        std::vector<Instruction> out;
        int64_t                  pending = 0;  // logical r15 == real r15 + pending

        auto flush = [&]() {
            if (pending != 0)
                out.push_back(asmp.inst_lea(Argument(Register::R15),
                                            Argument(Register::R15, true, INFER_NONE, pending)));
            pending = 0;
        };

        for (Instruction i : insts) {
            switch (i.type) {
            case Instruction::Type::LABEL:
            case Instruction::Type::JMP:
            case Instruction::Type::JZ:
            case Instruction::Type::JNZ:
            case Instruction::Type::CALL:
            case Instruction::Type::RET:
                flush();
                out.push_back(i);
                continue;

            case Instruction::Type::ADD:
            case Instruction::Type::SUB: {
                Argument dst = i.arguments.front();
                Argument amt = i.arguments.back();
                if (dst.type == Argument::Type::REGISTER && dst.reg_value == Register::R15 &&
                    !dst.read_pointer && amt.type == Argument::Type::INTEGER) {
                    pending += (i.type == Instruction::Type::ADD) ? amt.int_value : -amt.int_value;
                    continue;
                }
            } break;

            default: break;
            }

            for (Argument& a : i.arguments)
                if (a.type == Argument::Type::REGISTER && a.reg_value == Register::R15 &&
                    a.read_pointer)
                    a.add_amount += pending;
            out.push_back(i);
        }
        flush();
        insts = std::move(out);
    }
}
