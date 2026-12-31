#pragma once

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "../assembly/assembly.h"
#include "../include/error.h"
#include "../include/file.h"
#include "../include/op.h"
#include "../include/program.h"
#include "call_convention.h"

class Compiler {
  public:
    explicit Compiler(Program program) : program(std::move(program)) {}

    void               generate_asm();
    void               perform_optimizations();
    [[nodiscard]] bool changes_made() const;
    void               optimize_data_stack();
    void               lower_data_stack();
    void               remove_jumps_to_next_label();
    void               propagate_register_copies();
    void               remove_dead_register_writes();
    void               write_asm_to_file(const std::string& output_filename);

  private:
    void gen_op_asm(const Op& op, int func_addr);
    // a comparison or not that is followed by a cjmp or creturn: one cmp and one jump
    std::size_t gen_fused_branch(const std::vector<Op>& ops, std::size_t i, int func_addr);

    // 'as' names that live in a register (compiler_registers.cpp)
    [[nodiscard]] std::map<std::string, Register> choose_name_homes(const Function& function) const;

    void handle_write_data_to_ptr(const Op& op);
    void handle_copy_ptr_to_ptr(const Op& op);
    void handle_read_data_from_ptr(const Op& op);

    // data stack lowering (DATA_PUSH/DATA_POP -> r15 accesses)
    void lower_data_push_pop();
    void coalesce_data_stack_ptr();
    void forward_data_stack_memory();

    void optimize_func();
    bool register_is_used_before_being_set_again(Register reg, std::size_t start_idx);

    // mov optimizations
    void optimize_consecutive_movs(std::size_t mov_idx);

    void erase_idx(std::size_t i);
    void set_idx(std::size_t i, Instruction inst);

    Program         program;
    AssemblyProgram asmp;

    // how each function ("func_addr_3") gets its arguments and gives its results
    std::map<std::string, CallConvention> conventions;
    // the one of the function that is being generated
    CallConvention current_convention;

    // the names of the function being generated that are kept in a register
    std::map<std::string, Register> name_homes;
    // for each assembly function, the registers that are live across its labels and jumps
    std::map<std::string, RegSet> home_registers;

    std::size_t idx = 0;
    uint32_t    number_of_changes = std::numeric_limits<uint32_t>::max();
    std::pair<std::string, std::vector<Instruction>> fn_key;
};
