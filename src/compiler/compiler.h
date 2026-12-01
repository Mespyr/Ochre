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

class Compiler {
  public:
    explicit Compiler(Program program) : program(std::move(program)) {}

    void               generate_asm();
    void               perform_optimizations();
    [[nodiscard]] bool changes_made() const;
    void               lower_data_stack();
    void               write_asm_to_file(const std::string& output_filename);
  private:
    void gen_op_asm(const Op& op, int func_addr);

    void handle_write_data_to_ptr(const Op& op);
    void handle_copy_ptr_to_ptr(const Op& op);
    void handle_read_data_from_ptr(const Op& op);

    // data stack lowering (push/pop -> r15 accesses)
    void lower_push_pop();
    void coalesce_data_stack_ptr();

    void optimize_func();
    // stack optimizations
    void handle_stack_pop_optim();
    void handle_stack_push_optim();
    bool register_is_used_before(Register reg, std::size_t end_idx);
    bool register_is_used_before_being_set_again(Register reg, std::size_t start_idx);
    [[nodiscard]] std::optional<std::size_t> find_idx_for_top_push() const;

    // mov optimizations
    bool check_mov_reg_args(Instruction i);
    void handle_mov_reg_optim();
    void optimize_consecutive_movs(uint64_t idx);
    void compare_stored_values_mov(Instruction i, Register write_reg, int64_t save_value);

    static bool arguments_equal(const Argument& a, const Argument& b);
    void        erase_idx(std::size_t i);
    void        set_idx(std::size_t i, Instruction inst);
    void        remove_stored_register(Register reg);

    Program         program;
    AssemblyProgram asmp;

    std::map<Register, int64_t> stored_registers;
    std::size_t                 idx = 0;
    uint32_t                    number_of_changes = std::numeric_limits<uint32_t>::max();
    std::pair<std::string, std::vector<Instruction>> fn_key;
};
