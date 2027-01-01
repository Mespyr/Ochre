#include "compiler.h"

void Compiler::optimize_func() {
    idx = 0;
    while (idx < fn_key.second.size()) {
        // (copied: the passes below insert and erase instructions)
        Instruction i = fn_key.second.at(idx);

        switch (i.type) {
        case Instruction::Type::ADD:
        case Instruction::Type::SUB:
            if (i.arguments.at(1).type == Argument::Type::INTEGER &&
                i.arguments.at(1).int_value == 0)
                erase_idx(idx);
            break;

        case Instruction::Type::MOV: optimize_consecutive_movs(idx); break;

        default: break;
        }
        idx++;
    }
}

void Compiler::perform_optimizations() {
    number_of_changes = 0;  // reset number of changes for current pass
    for (auto& [func_name, instructions] : asmp.code) {
        fn_key.first = func_name;
        fn_key.second = std::move(instructions);
        optimize_func();
        instructions = std::move(fn_key.second);
    }
}

/*
  The last pass: a register that is written and then not read before it is written again doesn't
  need the write. They are left over by the passes before it. For example the virtual stack
  moved a stack word to a free register, and then the store/load forwarding found that memory
  already had the value, so nothing reads the copy.

  It goes through a function backwards and keeps the set of registers that might still be read.
  At a label, jump, call, ret or syscall the registers that the instruction reads are live, and
  so is everything that has to survive a call: the registers that hold names, and the two stack
  pointers. Every other register is dead after a call, jump or ret, which is the rule the
  virtual stack already relies on (a word never leaves a value in a register for the next one).
*/
void Compiler::remove_dead_register_writes() {
    for (auto& [func_name, insts] : asmp.code) {
        auto homes = home_registers.find(func_name);
        // registers that are live whatever happens
        const RegSet always_live = (homes == home_registers.end() ? RegSet{0} : homes->second) |
                                   reg_bit(Register::R15) | reg_bit(Register::RSP);

        std::vector<bool> dead(insts.size(), false);
        RegSet            live = always_live;

        for (std::size_t i = insts.size(); i-- > 0;) {
            const Instruction& inst = insts[i];
            RegisterEffects    fx = register_effects(inst);

            switch (inst.type) {
            case Instruction::Type::LABEL: live |= always_live; continue;
            // the next instruction may or may not run
            case Instruction::Type::JZ:
            case Instruction::Type::JCC:
            case Instruction::Type::JNZ: live |= registers_read_by(inst) | always_live; continue;
            // control leaves: only what the target (or the callee) reads is live
            case Instruction::Type::JMP:
            case Instruction::Type::CALL:
            case Instruction::Type::RET:
            case Instruction::Type::SYSCALL: live = registers_read_by(inst) | always_live; continue;
            default: break;
            }
            if (fx.barrier) {
                live = ALL_REGISTERS;  // something we don't know about
                continue;
            }

            const Argument* dst = inst.arguments.empty() ? nullptr : &inst.arguments.front();
            bool            writes_one_register = inst.type == Instruction::Type::MOV &&
                                       dst->type == Argument::Type::REGISTER &&
                                       !dst->read_pointer && !is_partial_register(dst->reg_value);
            if (writes_one_register && !(live & reg_bit(dst->reg_value))) {
                dead[i] = true;
                number_of_changes++;
                continue;
            }
            live = (live & ~fx.writes) | fx.reads;
        }

        std::vector<Instruction> kept;
        for (std::size_t i = 0; i < insts.size(); i++)
            if (!dead[i]) kept.push_back(std::move(insts[i]));
        insts = std::move(kept);
    }
}

namespace {

// Is operand `index` of this instruction only read? (The first operand of add, imul and the
// like is read and written, and that of a mov is only written.) A register inside a memory
// operand, [rax+8], is always only read.
bool operand_is_only_read(Instruction::Type type, std::size_t index) {
    switch (type) {
    case Instruction::Type::MOV:
    case Instruction::Type::MOVZX:
    case Instruction::Type::EXTEND:
    case Instruction::Type::LEA:
    case Instruction::Type::ADD:
    case Instruction::Type::SUB:
    case Instruction::Type::IMUL:
    case Instruction::Type::AND:
    case Instruction::Type::OR:
    case Instruction::Type::CMOVE:
    case Instruction::Type::CMOVG:
    case Instruction::Type::CMOVL:
    case Instruction::Type::CMOVGE:
    case Instruction::Type::CMOVLE:
    case Instruction::Type::CMOVNE:
    case Instruction::Type::CMOVCC: return index == 1;
    case Instruction::Type::CMP:
    case Instruction::Type::TEST:
    case Instruction::Type::STORE:
    case Instruction::Type::IDIV:
    case Instruction::Type::DIV: return true;
    default: return false;
    }
}

}  // namespace

/*
  After `mov rbx, rbp` the register rbx has the value of rbp until either is written, so an
  instruction that only reads rbx can read rbp instead. That is how the operands of a word are
  fetched: it pops its inputs into the registers it computes in, which is a copy when the input
  already is in a register (a name, or something the virtual stack moved). Reading the original
  makes the copy dead, and remove_dead_register_writes() deletes it:

      mov rbx, rbp                 cmp rax, rbp
      cmp rax, rbx            →
*/
void Compiler::propagate_register_copies() {
    for (auto& [func_name, insts] : asmp.code) {
        std::map<Register, Register> copy_of;  // register -> the register it was copied from
        std::vector<bool>            useless(insts.size(), false);

        for (std::size_t i = 0; i < insts.size(); i++) {
            Instruction& inst = insts[i];

            bool has_partial_register = false;
            for (const Argument& arg : inst.arguments)
                if (arg.type == Argument::Type::REGISTER && is_partial_register(arg.reg_value))
                    has_partial_register = true;

            if (!has_partial_register) {
                for (std::size_t a = 0; a < inst.arguments.size(); a++) {
                    Argument& arg = inst.arguments[a];
                    if (arg.type != Argument::Type::REGISTER) continue;
                    if (!arg.read_pointer && !operand_is_only_read(inst.type, a)) continue;

                    auto copy = copy_of.find(arg.reg_value);
                    if (copy != copy_of.end()) arg.reg_value = copy->second;
                }
            }

            RegisterEffects fx = register_effects(inst);
            if (fx.barrier) {
                copy_of.clear();
                continue;
            }

            // mov rbx, rbx is what a copy turns into when it is read from itself
            const bool is_plain_mov =
                inst.type == Instruction::Type::MOV && inst.arguments.size() == 2 &&
                !has_partial_register && inst.arguments[0].type == Argument::Type::REGISTER &&
                inst.arguments[1].type == Argument::Type::REGISTER &&
                !inst.arguments[0].read_pointer && !inst.arguments[1].read_pointer;
            if (is_plain_mov && inst.arguments[0].reg_value == inst.arguments[1].reg_value) {
                useless[i] = true;
                number_of_changes++;
                continue;
            }

            std::erase_if(copy_of, [&](const auto& entry) {
                return (fx.writes & reg_bit(entry.first)) || (fx.writes & reg_bit(entry.second));
            });
            if (is_plain_mov) {
                auto original = copy_of.find(inst.arguments[1].reg_value);
                copy_of[inst.arguments[0].reg_value] =
                    original == copy_of.end() ? inst.arguments[1].reg_value : original->second;
            }
        }

        std::vector<Instruction> kept;
        for (std::size_t i = 0; i < insts.size(); i++)
            if (!useless[i]) kept.push_back(std::move(insts[i]));
        insts = std::move(kept);
    }
}

// Two things that leave a jump that is not needed. They come from leaving a function: the
// code that puts the returned values in their registers ends with a jump to the return label.
//
//   jmp label                       a jump to the next label is a fall through
//   label:
//
//   jge stay                        a jump over a jump is a jump the other way
//   jmp return              =>      jl return
//   stay:                           stay:
void Compiler::remove_jumps_to_next_label() {
    for (auto& [func_name, insts] : asmp.code) {
        std::vector<Instruction> kept;
        for (std::size_t i = 0; i < insts.size(); i++) {
            Instruction& inst = insts[i];

            const bool jumps_to_next = inst.type == Instruction::Type::JMP &&
                                       i + 1 < insts.size() &&
                                       insts[i + 1].type == Instruction::Type::LABEL &&
                                       insts[i + 1].arg_name == inst.arg_name;
            if (jumps_to_next) {
                number_of_changes++;
                continue;
            }

            const bool jumps_over_a_jump =
                (inst.type == Instruction::Type::JCC || inst.type == Instruction::Type::JZ ||
                 inst.type == Instruction::Type::JNZ) &&
                i + 2 < insts.size() && insts[i + 1].type == Instruction::Type::JMP &&
                insts[i + 2].type == Instruction::Type::LABEL &&
                insts[i + 2].arg_name == inst.arg_name;
            if (jumps_over_a_jump) {
                Instruction jump = inst;
                jump.arg_name = insts[i + 1].arg_name;
                jump.barrier_reads = insts[i + 1].barrier_reads;
                switch (inst.type) {
                case Instruction::Type::JCC: jump.condition = inverse(*inst.condition); break;
                case Instruction::Type::JZ: jump.type = Instruction::Type::JNZ; break;
                default: jump.type = Instruction::Type::JZ; break;
                }
                kept.push_back(std::move(jump));
                i++;  // the jmp is gone, the label stays
                number_of_changes++;
                continue;
            }
            kept.push_back(std::move(inst));
        }
        insts = std::move(kept);
    }
}
