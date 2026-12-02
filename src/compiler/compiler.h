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
    void               optimize_data_stack();
    void               lower_data_stack();
    void               write_asm_to_file(const std::string& output_filename);

  private:
    void gen_op_asm(const Op& op, int func_addr);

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

    std::size_t idx = 0;
    uint32_t    number_of_changes = std::numeric_limits<uint32_t>::max();
    std::pair<std::string, std::vector<Instruction>> fn_key;
};
