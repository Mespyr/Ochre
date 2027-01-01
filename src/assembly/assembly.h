#pragma once

#include <cstdint>
#include <cstdlib>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "../include/file.h"

// all used registers (as far as I know)
//
// rsp  the return stack, r15  the data stack: nothing else may use them
// rax rbx rcx rdx rsi rdi r8 r9 r10    what the code generator computes in
// r11                                  never written by the code generator, so it is always free
//                                        (a syscall clobbers it, which doesn't matter: the data
//                                        stack is in memory then)
// rbp r12 r13 r14                      hold 'as' names, see compiler_registers.cpp
//
// The full registers have to come before the byte registers: a RegSet has a bit for each of them.
enum class Register {
    RAX,
    RBX,
    RCX,
    RSP,
    RDI,
    RSI,
    RDX,
    R10,
    R8,
    R9,
    R11,
    R15,  // data stack pointer
    RBP,
    R12,
    R13,
    R14,

    AL,
    BL,
    CL,
};
std::string register_to_string(Register reg);

enum AsmSizeInference { INFER_QWORD, INFER_NONE };

class Argument {
  public:
    enum class Type { VARIABLE, INTEGER, REGISTER };

    Argument(std::string value, bool read_pointer = false,
             AsmSizeInference size_inference = INFER_NONE, int64_t add_amount = 0)
        : read_pointer(read_pointer),
          size_inference(size_inference),
          type(Type::VARIABLE),
          var_value(std::move(value)),
          add_amount(add_amount) {}

    Argument(int64_t value, bool read_pointer = false, AsmSizeInference size_inference = INFER_NONE,
             int64_t add_amount = 0)
        : read_pointer(read_pointer),
          size_inference(size_inference),
          type(Type::INTEGER),
          int_value(value),
          add_amount(add_amount) {}

    Argument(Register value, bool read_pointer = false,
             AsmSizeInference size_inference = INFER_NONE, int64_t add_amount = 0)
        : read_pointer(read_pointer),
          size_inference(size_inference),
          type(Type::REGISTER),
          reg_value(value),
          add_amount(add_amount) {}

    bool             read_pointer = false;
    AsmSizeInference size_inference;

    Type        type;
    std::string var_value;
    int64_t     int_value = 0;
    Register    reg_value = Register::RAX;

    int64_t add_amount;

    [[nodiscard]] std::string to_string() const;
};

// what a cmp can be asked about. LT GT LE GE are for signed values, the last four for unsigned ones
enum class Condition { EQ, NE, LT, GT, LE, GE, BELOW, ABOVE, BELOW_EQ, ABOVE_EQ };

// the condition that compares unsigned values the way `condition` compares signed ones
inline Condition as_unsigned(Condition condition) {
    switch (condition) {
    case Condition::LT: return Condition::BELOW;
    case Condition::GT: return Condition::ABOVE;
    case Condition::LE: return Condition::BELOW_EQ;
    case Condition::GE: return Condition::ABOVE_EQ;
    default: return condition;
    }
}

inline Condition inverse(Condition condition) {
    switch (condition) {
    case Condition::EQ: return Condition::NE;
    case Condition::NE: return Condition::EQ;
    case Condition::LT: return Condition::GE;
    case Condition::GT: return Condition::LE;
    case Condition::LE: return Condition::GT;
    case Condition::GE: return Condition::LT;
    case Condition::BELOW: return Condition::ABOVE_EQ;
    case Condition::ABOVE: return Condition::BELOW_EQ;
    case Condition::BELOW_EQ: return Condition::ABOVE;
    case Condition::ABOVE_EQ: return Condition::BELOW;
    }
    std::unreachable();
}

class Instruction {
  public:
    enum class Type {
        // DATA_PUSH / DATA_POP are abstract instructions: they mean "push/pop a value on the
        // Ochre data stack", NOT the x86 push/pop (the data stack lives in r15, rsp is the
        // return stack). The virtual stack pass removes most of them, and lower_data_stack()
        // turns the rest into r15 accesses. They never reach the assembler.
        DATA_PUSH,
        DATA_POP,
        MOV,
        MOVZX,
        LEA,
        SETE,

        ADD,
        SUB,
        IMUL,
        DIV,
        IDIV,
        CQO,  // sign extends rax into rdx, before an idiv

        // the low `bits` of a register or of memory, extended to a whole register
        EXTEND,
        // writes the low `bits` of a register to memory
        STORE,

        CMP,
        CMOVE,
        CMOVG,
        CMOVL,
        CMOVGE,
        CMOVLE,
        CMOVNE,
        CMOVCC,  // cmov on `condition`
        AND,
        OR,
        TEST,

        LABEL,  // not an instruction, but an indicator to place a label
        JZ,
        JNZ,
        JCC,  // jumps if the condition holds
        JMP,

        CALL,
        SYSCALL,
        RET,

        // Not instructions either: the virtual stack turns these into real ones, once it knows
        // where the values that are returned are (see compiler_virtual_stack.cpp). They never
        // get as far as the assembly file.
        RETURN_VALUES,  // leaves the function by jumping to the label in arg_name
        RETURN_IF       // the same if rax isn't 0 (it has been popped), or if `condition` holds
    };

    explicit Instruction(Type t) : type(t) {}

    Instruction(Type t, std::string arg_name) : type(t), arg_name(std::move(arg_name)) {}

    Type                  type;
    std::vector<Argument> arguments;
    std::string           arg_name;  // used by LABEL, JZ, JNZ, JMP, CALL, RETURN_VALUES, RETURN_IF

    // for EXTEND and STORE: 8, 16 or 32, and how EXTEND fills the upper bits
    int  bits = 64;
    bool sign_extend = false;

    // for JCC, CMOVCC, and RETURN_IF when it follows a cmp: the condition that makes it jump (or
    // return)
    std::optional<Condition> condition;

    // The registers that a CALL, RET or JMP out of a function reads, when that is known exactly:
    // the arguments of the function that is called, or the values that the function returns.
    // When it is not set, registers_read_by() assumes the worst.
    std::optional<std::uint32_t> barrier_reads;

    std::string to_string() const;
};

// ---- which registers an instruction touches ------------------------------------------------

// AL/BL/CL are the low byte of RAX/RBX/RCX, so they count as that register
Register full_register(Register reg);
bool     is_partial_register(Register reg);

using RegSet = std::uint32_t;  // one bit per full register
RegSet reg_bit(Register reg);

struct RegisterEffects {
    RegSet reads = 0;
    RegSet writes = 0;
    // control flow, syscalls and anything we don't model: every register has to be assumed to be
    // read and written, and nothing can be tracked across it
    bool barrier = false;
};
RegisterEffects register_effects(const Instruction& inst);

constexpr RegSet ALL_REGISTERS = ~RegSet{0};

// The registers an instruction that ends a basic block reads. No Ochre word leaves a value in a
// register for the next one (values live on the data stack), so every other register is dead at
// that point.
RegSet registers_read_by(const Instruction& inst);

class AssemblyProgram {
  public:
    // which runtime routines have to be written
    bool                                            uses_dump = false;
    bool                                            uses_dump_signed = false;  // needs dump too
    bool                                            uses_heap_new = false;
    bool                                            uses_heap_delete = false;
    std::map<std::string, std::vector<Instruction>> code;
    std::vector<std::string>                        string_data;

    void start_new_function(const std::string& func_name);
    void new_inst(Instruction inst);

    void write_to_file(const std::string& filename);

    Instruction inst_data_push(Argument arg);
    Instruction inst_data_pop(Argument arg);
    Instruction inst_mov(Argument arg1, Argument arg2);
    Instruction inst_movzx(Argument arg1, Argument arg2);
    Instruction inst_lea(Argument arg1, Argument arg2);
    Instruction inst_sete(Argument arg);

    Instruction inst_add(Argument arg1, Argument arg2);
    Instruction inst_sub(Argument arg1, Argument arg2);
    Instruction inst_imul(Argument arg1, Argument arg2);
    Instruction inst_div(Argument arg);
    Instruction inst_idiv(Argument arg);
    Instruction inst_cqo();
    Instruction inst_extend(Argument dst, Argument src, int bits, bool sign_extend);
    Instruction inst_store(Argument dst, Argument src, int bits);
    Instruction inst_cmovcc(Condition condition, Argument arg1, Argument arg2);

    Instruction inst_cmp(Argument arg1, Argument arg2);
    Instruction inst_cmove(Argument arg1, Argument arg2);
    Instruction inst_cmovg(Argument arg1, Argument arg2);
    Instruction inst_cmovl(Argument arg1, Argument arg2);
    Instruction inst_cmovge(Argument arg1, Argument arg2);
    Instruction inst_cmovle(Argument arg1, Argument arg2);
    Instruction inst_cmovne(Argument arg1, Argument arg2);
    Instruction inst_and(Argument arg1, Argument arg2);
    Instruction inst_or(Argument arg1, Argument arg2);
    Instruction inst_test(Argument arg1, Argument arg2);

    Instruction inst_label(std::string label_name);
    Instruction inst_jz(std::string label_name);
    Instruction inst_jcc(Condition condition, std::string label_name);
    Instruction inst_jnz(std::string label_name);
    Instruction inst_jmp(std::string label_name);

    Instruction inst_call(std::string func_name);
    Instruction inst_syscall();
    Instruction inst_ret();

  private:
    std::string current_func_name;
    void        write_runtime(File* outfile) const;

    Instruction inst_1_arity_backend(Instruction::Type type, Argument arg);
    Instruction inst_2_arity_backend(Instruction::Type type, Argument arg1, Argument arg2);
    Instruction inst_name_arg_backend(Instruction::Type type, std::string name);
};
