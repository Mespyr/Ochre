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

// A value that is 0 or 1 and decides a jump: a comparison, a value that 'not' tests for 0, or an
// 'and'/'or' of two of these (compiler_branches.cpp).
struct BoolExpr {
    enum class Kind { COMPARE, NONZERO, AND, OR };

    Kind                  kind = Kind::COMPARE;
    bool                  negated = false;  // an odd number of 'not's follow it
    std::size_t           at = 0;           // COMPARE: the comparison. NONZERO: the first 'not'
    std::size_t           first = 0;        // the first op that belongs to it, if it can be skipped
    std::vector<BoolExpr> sides;            // of AND and OR: left, right
};

// a condition and the cjmp or creturn that it decides
struct Branch {
    BoolExpr    condition;
    std::size_t jump;  // the op
};

struct BranchTarget {
    std::string label;
    bool        returns_values = false;  // leaving with values in registers: a RETURN_IF
};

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
    void gen_wrap(const Op& op, Register reg);
    // comparisons that decide a cjmp or creturn: compares and jumps (compiler_branches.cpp)
    [[nodiscard]] static std::map<std::size_t, Branch> find_branches(const std::vector<Op>& ops);
    void gen_branch(const std::vector<Op>& ops, const Branch& branch, int func_addr);
    void gen_condition(const std::vector<Op>& ops, const BoolExpr& expr, bool jump_if,
                       const BranchTarget& target, bool operands, int func_addr);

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

    std::size_t skip_count = 0;  // for the labels inside conditions

    std::size_t idx = 0;
    uint32_t    number_of_changes = std::numeric_limits<uint32_t>::max();
    std::pair<std::string, std::vector<Instruction>> fn_key;
};
