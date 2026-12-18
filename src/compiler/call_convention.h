#pragma once

#include <array>
#include <cstddef>

#include "../assembly/assembly.h"
#include "../include/program.h"

/*
  HOW VALUES CROSS A CALL

  An Ochre function takes its arguments from the top of the data stack and leaves its results
  there. To keep that the meaning of a call, but not the way it works, the top values are passed
  in registers when there are few enough of them:

    - A function with at most 6 arguments gets them in ARGUMENT_REGISTERS. The value on top of
      the stack (the last argument) is in the first register.
    - A function that returns at most 4 values returns them in RETURN_REGISTERS, again the value
      on top first.
    - Otherwise all of them are on the data stack in memory, as they are on any other stack word.

  It is all or nothing for the arguments, and for the results, so that the caller and the callee
  never have to agree on a mix.

  The caller doesn't have to keep anything in a register across a call: every register but the
  name registers (compiler_registers.cpp) is overwritten, so it writes what it still needs to
  the data stack first. The callee begins by pushing its argument registers onto the virtual
  stack, so the first word that uses an argument takes it from there.
*/

inline constexpr std::size_t MAX_ARGUMENTS_IN_REGISTERS = 6;
inline constexpr std::size_t MAX_RETURNS_IN_REGISTERS = 4;

// the registers that are never used for names, and that the code generator computes in least
inline constexpr std::array<Register, MAX_ARGUMENTS_IN_REGISTERS> ARGUMENT_REGISTERS = {
    Register::RDI, Register::RSI, Register::R8, Register::R9, Register::R10, Register::R11};
inline constexpr std::array<Register, MAX_RETURNS_IN_REGISTERS> RETURN_REGISTERS = {
    Register::RAX, Register::RBX, Register::RSI, Register::RDI};

struct CallConvention {
    std::size_t n_args = 0;
    std::size_t n_rets = 0;
    bool        args_in_registers = false;
    bool        returns_in_registers = false;
};

inline CallConvention call_convention(const FunctionSignature& signature) {
    CallConvention convention;
    convention.n_args = signature.argument_stack.size();
    convention.n_rets = signature.return_stack.size();
    convention.args_in_registers = convention.n_args <= MAX_ARGUMENTS_IN_REGISTERS;
    convention.returns_in_registers = convention.n_rets <= MAX_RETURNS_IN_REGISTERS;
    return convention;
}

// the registers the first `count` values use
inline RegSet argument_registers(std::size_t count) {
    RegSet set = 0;
    for (std::size_t i = 0; i < count; i++) set |= reg_bit(ARGUMENT_REGISTERS[i]);
    return set;
}

inline RegSet return_registers(std::size_t count) {
    RegSet set = 0;
    for (std::size_t i = 0; i < count; i++) set |= reg_bit(RETURN_REGISTERS[i]);
    return set;
}
