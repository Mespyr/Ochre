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

    void        handle_arithmetic_op(const Op& op);
    void        handle_comparison_op(const Op& op);
    void        handle_syscall_op(const Op& op);
    void        check_op();
    void        check_function();
    void        check_function_return_stack();
    void        bind_name(const Op& op);
    void        push_name(const Op& op);
    void        check_names_are_set() const;
    static bool compare_type_stacks(std::vector<LangType> type_stack_1,
                                    std::vector<LangType> type_stack_2);
};
