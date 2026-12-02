#include "compiler.h"

void Compiler::optimize_consecutive_movs(std::size_t mov_idx) {
    /*
      after we create a mov instruction after a push/pop, there is a small
      chance that this mov is right after another mov instruction. if the
      previous mov instruction sets the register we are currently using to set
      another, we can combine the two into one mov instruction, as long as the
      contents of the register in question aren't being used in a future
      instruction. We can check this by peering into future instructions and
      making sure the register is set to a new value before being read.

      ex:
        mov rax, 10
        mov rdx, rax
      converts to:
        mov rdx, 10
    */

    if (mov_idx == 0) return;

    Instruction instruction = fn_key.second.at(mov_idx);
    Argument    set_register = instruction.arguments.at(0);
    Argument    read_register = instruction.arguments.at(1);

    if (read_register.type != Argument::Type::REGISTER || read_register.read_pointer) return;

    Instruction previous_instruction = fn_key.second.at(mov_idx - 1);
    if (previous_instruction.type != Instruction::Type::MOV) return;

    Argument previous_set_register = previous_instruction.arguments.at(0);
    if (previous_set_register.type != Argument::Type::REGISTER ||
        previous_set_register.read_pointer || set_register.read_pointer)
        return;
    if (previous_set_register.reg_value != read_register.reg_value) return;

    if (register_is_used_before_being_set_again(read_register.reg_value, mov_idx)) return;

    set_idx(mov_idx, asmp.inst_mov(set_register, previous_instruction.arguments.at(1)));
    erase_idx(mov_idx - 1);
}
