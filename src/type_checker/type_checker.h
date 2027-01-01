#pragma once

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "../include/error.h"
#include "../include/op.h"
#include "../include/program.h"

class TypeChecker {
  public:
    explicit TypeChecker(Program program) : program(std::move(program)) {}
    Program program;

    void verify();
    void perform_checks();

  private:
    std::string                                       func_name;
    Function*                                         function = nullptr;
    uint64_t                                          idx = 0;
    std::vector<LangType>                             type_stack;
    std::map<std::string, LangType>                   name_types;
    std::map<std::string, std::vector<LangType>>      label_stack_states;
    std::vector<std::pair<Op, std::vector<LangType>>> jump_op_stack_states;

    // The type of a number in the source (and of the 0 or 1 that a comparison gives) is decided by
    // what it is used with. Until then its LangType has the index of one of these. Values that
    // have to have the same type share one.
    struct Literal {
        std::size_t parent;    // another literal it has been joined with, or itself
        std::string type;      // empty until decided
        int64_t     min, max;  // the type has to hold these
        Location    loc;
    };
    std::vector<Literal> literals;
    // ops that need to know their type, which is read when the whole function has been checked
    std::vector<std::pair<std::size_t, LangType>> op_types;

    LangType    new_literal(const Location& loc, int64_t min, int64_t max);
    std::size_t root(std::size_t literal);
    void        resolve(LangType& t);
    // makes the two the same type if that is possible
    bool unify(LangType a, LangType b);
    void decide(std::size_t literal, const LangType& type);
    bool is_integer(LangType& t);
    void set_op_types();

    void handle_arithmetic_op(const Op& op);
    void handle_comparison_op(const Op& op);
    void handle_syscall_op(const Op& op);
    void check_op();
    void check_function();
    void check_function_return_stack();
    void bind_name(const Op& op);
    void push_name(const Op& op);
    void check_names_are_set() const;
    bool compare_type_stacks(const std::vector<LangType>& type_stack_1,
                             const std::vector<LangType>& type_stack_2);
};
