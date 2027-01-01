#include <array>
#include <cstdint>
#include <utility>

#include "assembly.h"

std::string Argument::to_string() const {
    std::string output;

    switch (size_inference) {
    case INFER_QWORD: output.append("QWORD "); break;
    case INFER_NONE: break;
    }

    if (read_pointer) output.append("[");

    switch (type) {
    case Argument::Type::INTEGER: output.append(std::to_string(int_value)); break;
    case Argument::Type::VARIABLE: output.append(var_value); break;
    case Argument::Type::REGISTER: output.append(register_to_string(reg_value)); break;
    }

    if (add_amount > 0) output.append("+" + std::to_string(add_amount));
    if (add_amount < 0) output.append("-" + std::to_string(-add_amount));

    if (read_pointer) output.append("]");

    return output;
}

namespace {

const char* condition_suffix(Condition condition) {
    static constexpr std::array<const char*, 10> SUFFIXES = {"e",  "ne", "l", "g",  "le",
                                                             "ge", "b",  "a", "be", "ae"};
    return SUFFIXES.at(std::to_underlying(condition));
}

// the name of the low 8, 16 or 32 bits of a register
std::string low_register(Register reg, int bits) {
    const std::string name = register_to_string(full_register(reg));
    if (name[1] >= '0' && name[1] <= '9')  // r8 to r15
        return name + (bits == 8 ? "b" : bits == 16 ? "w" : "d");
    if (bits == 32) return "e" + name.substr(1);
    const std::string middle = name.substr(1);  // "ax", "si"
    if (bits == 16) return middle;
    return middle.back() == 'x' ? middle.substr(0, 1) + "l" : middle + "l";
}

std::string memory_size(int bits) { return bits == 8 ? "BYTE " : bits == 16 ? "WORD " : "DWORD "; }

// EXTEND and STORE
std::string sized_to_string(const Instruction& inst) {
    const Argument& dst = inst.arguments.at(0);
    const Argument& src = inst.arguments.at(1);

    if (inst.type == Instruction::Type::STORE)
        return "mov " + memory_size(inst.bits) + dst.to_string() + ", " +
               low_register(src.reg_value, inst.bits);

    const std::string from = src.read_pointer ? memory_size(inst.bits) + src.to_string()
                                              : low_register(src.reg_value, inst.bits);
    const std::string whole = register_to_string(dst.reg_value);
    if (inst.sign_extend) return (inst.bits == 32 ? "movsxd " : "movsx ") + whole + ", " + from;
    // writing the low 32 bits of a register clears the rest
    return (inst.bits == 32 ? "mov " : "movzx ") + low_register(dst.reg_value, 32) + ", " + from;
}

}  // namespace

std::string Instruction::to_string() const {
    std::string output;

    switch (type) {
    case Instruction::Type::DATA_PUSH:
        output.append("data_push");
        break;                                                           // abstract, see assembly.h
    case Instruction::Type::DATA_POP: output.append("data_pop"); break;  // abstract, see assembly.h
    case Instruction::Type::MOV: output.append("mov"); break;
    case Instruction::Type::MOVZX: output.append("movzx"); break;
    case Instruction::Type::LEA: output.append("lea"); break;
    case Instruction::Type::SETE: output.append("sete"); break;
    case Instruction::Type::ADD: output.append("add"); break;
    case Instruction::Type::SUB: output.append("sub"); break;
    case Instruction::Type::IMUL: output.append("imul"); break;
    case Instruction::Type::DIV: output.append("div"); break;
    case Instruction::Type::IDIV: output.append("idiv"); break;
    case Instruction::Type::CQO: return "cqo"; break;
    case Instruction::Type::EXTEND:
    case Instruction::Type::STORE: return sized_to_string(*this); break;
    case Instruction::Type::CMOVCC:
        output.append("cmov" + std::string(condition_suffix(*condition)));
        break;
    case Instruction::Type::CMP: output.append("cmp"); break;
    case Instruction::Type::CMOVE: output.append("cmove"); break;
    case Instruction::Type::CMOVG: output.append("cmovg"); break;
    case Instruction::Type::CMOVL: output.append("cmovl"); break;
    case Instruction::Type::CMOVGE: output.append("cmovge"); break;
    case Instruction::Type::CMOVLE: output.append("cmovle"); break;
    case Instruction::Type::CMOVNE: output.append("cmovne"); break;
    case Instruction::Type::AND: output.append("and"); break;
    case Instruction::Type::OR: output.append("or"); break;
    case Instruction::Type::LABEL: return arg_name + ":"; break;
    case Instruction::Type::JZ: return "jz " + arg_name; break;
    case Instruction::Type::JNZ: return "jnz " + arg_name; break;
    case Instruction::Type::JCC:
        return "j" + std::string(condition_suffix(*condition)) + " " + arg_name;
    case Instruction::Type::RETURN_VALUES: return "return_values " + arg_name; break;  // abstract
    case Instruction::Type::RETURN_IF: return "return_if " + arg_name; break;          // abstract
    case Instruction::Type::JMP: return "jmp " + arg_name; break;
    case Instruction::Type::TEST: output.append("test"); break;
    case Instruction::Type::CALL: return "call " + arg_name; break;
    case Instruction::Type::SYSCALL: return "syscall"; break;
    case Instruction::Type::RET: return "ret"; break;
    }

    if (arguments.size() == 0) return output;

    output.append(" ");
    for (uint64_t i = 0; i < arguments.size() - 1; i++)
        output.append(arguments.at(i).to_string() + ", ");
    output.append(arguments.back().to_string());

    return output;
}
