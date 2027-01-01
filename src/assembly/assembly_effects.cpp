#include <utility>

#include "assembly.h"

Register full_register(Register reg) {
    switch (reg) {
    case Register::AL: return Register::RAX;
    case Register::BL: return Register::RBX;
    case Register::CL: return Register::RCX;
    default: return reg;
    }
}

bool is_partial_register(Register reg) { return full_register(reg) != reg; }

RegSet reg_bit(Register reg) { return RegSet{1} << std::to_underlying(full_register(reg)); }

namespace {

// every register named by the argument, whether it is used as a value or as an address
RegSet regs_in(const Argument& arg) {
    return arg.type == Argument::Type::REGISTER ? reg_bit(arg.reg_value) : 0;
}

bool is_register_destination(const Argument& arg) {
    return arg.type == Argument::Type::REGISTER && !arg.read_pointer;
}

}  // namespace

RegSet registers_read_by(const Instruction& inst) {
    if (inst.barrier_reads) return *inst.barrier_reads;

    switch (inst.type) {
    case Instruction::Type::SYSCALL:
        return reg_bit(Register::RAX) | reg_bit(Register::RDI) | reg_bit(Register::RSI) |
               reg_bit(Register::RDX) | reg_bit(Register::R10) | reg_bit(Register::R8) |
               reg_bit(Register::R9);
    case Instruction::Type::CALL:  // the dump routine takes its argument in rdi
        return reg_bit(Register::RDI) | reg_bit(Register::RSI) | reg_bit(Register::RDX) |
               reg_bit(Register::RCX) | reg_bit(Register::R8) | reg_bit(Register::R9);
    default: return 0;
    }
}

RegisterEffects register_effects(const Instruction& inst) {
    using Type = Instruction::Type;
    RegisterEffects fx;

    // `dst` is only written (mov, movzx, lea, the data stack pop), unless it's a byte register
    // (the other bytes of the full register survive) or a memory operand (its address registers
    // are read)
    auto write_only_destination = [&](const Argument& dst) {
        if (is_register_destination(dst)) {
            fx.writes |= reg_bit(dst.reg_value);
            if (is_partial_register(dst.reg_value)) fx.reads |= reg_bit(dst.reg_value);
        } else
            fx.reads |= regs_in(dst);
    };
    // `dst` is read and then written (add, imul, cmov, ...)
    auto read_write_destination = [&](const Argument& dst) {
        fx.reads |= regs_in(dst);
        if (is_register_destination(dst)) fx.writes |= reg_bit(dst.reg_value);
    };

    switch (inst.type) {
    case Type::MOV:
    case Type::MOVZX:
    case Type::EXTEND:
    case Type::LEA:
        write_only_destination(inst.arguments.at(0));
        fx.reads |= regs_in(inst.arguments.at(1));
        break;

    case Type::DATA_POP: write_only_destination(inst.arguments.at(0)); break;
    case Type::DATA_PUSH: fx.reads |= regs_in(inst.arguments.at(0)); break;

    case Type::SETE: write_only_destination(inst.arguments.at(0)); break;

    case Type::ADD:
    case Type::SUB:
    case Type::IMUL:
    case Type::AND:
    case Type::OR:
    case Type::CMOVE:
    case Type::CMOVG:
    case Type::CMOVL:
    case Type::CMOVGE:
    case Type::CMOVLE:
    case Type::CMOVNE:
    case Type::CMOVCC:
        read_write_destination(inst.arguments.at(0));
        fx.reads |= regs_in(inst.arguments.at(1));
        break;

    case Type::CMP:
    case Type::TEST:
    case Type::STORE:
        fx.reads |= regs_in(inst.arguments.at(0)) | regs_in(inst.arguments.at(1));
        break;

    case Type::CQO:
        fx.reads |= reg_bit(Register::RAX);
        fx.writes |= reg_bit(Register::RDX);
        break;

    case Type::IDIV:
    case Type::DIV:  // rdx:rax / arg -> rax (quotient), rdx (remainder)
        fx.reads |= regs_in(inst.arguments.at(0)) | reg_bit(Register::RAX) | reg_bit(Register::RDX);
        fx.writes |= reg_bit(Register::RAX) | reg_bit(Register::RDX);
        break;

    // the value that is tested has been popped into rax. What it returns is on the data stack as
    // far as the instructions before it can tell, and only the taken path reads it
    case Type::RETURN_IF:
        if (!inst.condition) fx.reads |= reg_bit(Register::RAX);  // otherwise it is the flags
        break;

    case Type::LABEL:
    case Type::JZ:
    case Type::JNZ:
    case Type::JCC:
    case Type::JMP:
    case Type::CALL:
    case Type::SYSCALL:
    case Type::RET:
    case Type::RETURN_VALUES: fx.barrier = true; break;
    }

    return fx;
}
