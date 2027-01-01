#include <utility>

#include "assembly.h"

// backend
Instruction AssemblyProgram::inst_1_arity_backend(Instruction::Type type, Argument arg) {
    Instruction i(type);
    i.arguments.push_back(std::move(arg));
    return i;
}

Instruction AssemblyProgram::inst_2_arity_backend(Instruction::Type type, Argument arg1,
                                                  Argument arg2) {
    Instruction i(type);
    i.arguments.push_back(std::move(arg1));
    i.arguments.push_back(std::move(arg2));
    return i;
}

Instruction AssemblyProgram::inst_name_arg_backend(Instruction::Type type, std::string name) {
    return Instruction(type, std::move(name));
}

// frontent
Instruction AssemblyProgram::inst_data_push(Argument arg) {
    return inst_1_arity_backend(Instruction::Type::DATA_PUSH, std::move(arg));
}

Instruction AssemblyProgram::inst_data_pop(Argument arg) {
    return inst_1_arity_backend(Instruction::Type::DATA_POP, std::move(arg));
}

Instruction AssemblyProgram::inst_mov(Argument arg1, Argument arg2) {
    return inst_2_arity_backend(Instruction::Type::MOV, std::move(arg1), std::move(arg2));
}

Instruction AssemblyProgram::inst_movzx(Argument arg1, Argument arg2) {
    return inst_2_arity_backend(Instruction::Type::MOVZX, std::move(arg1), std::move(arg2));
}

Instruction AssemblyProgram::inst_lea(Argument arg1, Argument arg2) {
    return inst_2_arity_backend(Instruction::Type::LEA, std::move(arg1), std::move(arg2));
}

Instruction AssemblyProgram::inst_sete(Argument arg) {
    return inst_1_arity_backend(Instruction::Type::SETE, std::move(arg));
}

Instruction AssemblyProgram::inst_add(Argument arg1, Argument arg2) {
    return inst_2_arity_backend(Instruction::Type::ADD, std::move(arg1), std::move(arg2));
}

Instruction AssemblyProgram::inst_sub(Argument arg1, Argument arg2) {
    return inst_2_arity_backend(Instruction::Type::SUB, std::move(arg1), std::move(arg2));
}

Instruction AssemblyProgram::inst_imul(Argument arg1, Argument arg2) {
    return inst_2_arity_backend(Instruction::Type::IMUL, std::move(arg1), std::move(arg2));
}

Instruction AssemblyProgram::inst_div(Argument arg) {
    return inst_1_arity_backend(Instruction::Type::DIV, std::move(arg));
}

Instruction AssemblyProgram::inst_cmp(Argument arg1, Argument arg2) {
    return inst_2_arity_backend(Instruction::Type::CMP, std::move(arg1), std::move(arg2));
}

Instruction AssemblyProgram::inst_cmove(Argument arg1, Argument arg2) {
    return inst_2_arity_backend(Instruction::Type::CMOVE, std::move(arg1), std::move(arg2));
}

Instruction AssemblyProgram::inst_cmovg(Argument arg1, Argument arg2) {
    return inst_2_arity_backend(Instruction::Type::CMOVG, std::move(arg1), std::move(arg2));
}

Instruction AssemblyProgram::inst_cmovl(Argument arg1, Argument arg2) {
    return inst_2_arity_backend(Instruction::Type::CMOVL, std::move(arg1), std::move(arg2));
}

Instruction AssemblyProgram::inst_cmovge(Argument arg1, Argument arg2) {
    return inst_2_arity_backend(Instruction::Type::CMOVGE, std::move(arg1), std::move(arg2));
}

Instruction AssemblyProgram::inst_cmovle(Argument arg1, Argument arg2) {
    return inst_2_arity_backend(Instruction::Type::CMOVLE, std::move(arg1), std::move(arg2));
}

Instruction AssemblyProgram::inst_cmovne(Argument arg1, Argument arg2) {
    return inst_2_arity_backend(Instruction::Type::CMOVNE, std::move(arg1), std::move(arg2));
}

Instruction AssemblyProgram::inst_and(Argument arg1, Argument arg2) {
    return inst_2_arity_backend(Instruction::Type::AND, std::move(arg1), std::move(arg2));
}

Instruction AssemblyProgram::inst_or(Argument arg1, Argument arg2) {
    return inst_2_arity_backend(Instruction::Type::OR, std::move(arg1), std::move(arg2));
}

Instruction AssemblyProgram::inst_test(Argument arg1, Argument arg2) {
    return inst_2_arity_backend(Instruction::Type::TEST, std::move(arg1), std::move(arg2));
}

Instruction AssemblyProgram::inst_label(std::string label_name) {
    return inst_name_arg_backend(Instruction::Type::LABEL, std::move(label_name));
}

Instruction AssemblyProgram::inst_jz(std::string label_name) {
    return inst_name_arg_backend(Instruction::Type::JZ, std::move(label_name));
}

Instruction AssemblyProgram::inst_jcc(Condition condition, std::string label_name) {
    Instruction jump = inst_name_arg_backend(Instruction::Type::JCC, std::move(label_name));
    jump.condition = condition;
    return jump;
}

Instruction AssemblyProgram::inst_jnz(std::string label_name) {
    return inst_name_arg_backend(Instruction::Type::JNZ, std::move(label_name));
}

Instruction AssemblyProgram::inst_jmp(std::string label_name) {
    return inst_name_arg_backend(Instruction::Type::JMP, std::move(label_name));
}

Instruction AssemblyProgram::inst_call(std::string func_name) {
    return inst_name_arg_backend(Instruction::Type::CALL, std::move(func_name));
}

Instruction AssemblyProgram::inst_syscall() { return Instruction(Instruction::Type::SYSCALL); }

Instruction AssemblyProgram::inst_ret() { return Instruction(Instruction::Type::RET); }

Instruction AssemblyProgram::inst_idiv(Argument arg) {
    return inst_1_arity_backend(Instruction::Type::IDIV, std::move(arg));
}

Instruction AssemblyProgram::inst_cqo() { return Instruction(Instruction::Type::CQO); }

Instruction AssemblyProgram::inst_extend(Argument dst, Argument src, int bits, bool sign_extend) {
    Instruction inst =
        inst_2_arity_backend(Instruction::Type::EXTEND, std::move(dst), std::move(src));
    inst.bits = bits;
    inst.sign_extend = sign_extend;
    return inst;
}

Instruction AssemblyProgram::inst_store(Argument dst, Argument src, int bits) {
    Instruction inst =
        inst_2_arity_backend(Instruction::Type::STORE, std::move(dst), std::move(src));
    inst.bits = bits;
    return inst;
}

Instruction AssemblyProgram::inst_cmovcc(Condition condition, Argument arg1, Argument arg2) {
    Instruction inst =
        inst_2_arity_backend(Instruction::Type::CMOVCC, std::move(arg1), std::move(arg2));
    inst.condition = condition;
    return inst;
}
