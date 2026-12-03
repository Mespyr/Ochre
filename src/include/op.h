#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "bimap.h"
#include "location.h"
#include "token.h"

class Op {
  public:
    enum class Mode {
        BIT_8,
        BIT_64,
        STRUCT,
    };

    enum class Type {
        // debugging
        DUMP,
        // arithmetics
        PLUS,
        MINUS,
        MUL,
        DIV,
        // comparisons
        EQUAL,
        GREATER,
        LESS,
        GREATER_EQ,
        LESS_EQ,
        NOT_EQ,
        AND,
        OR,
        NOT,
        // stack manipulation
        POP,
        DUP,   // [a] -> [a, a]
        SWP,   // [a, b] -> [b, a]
        ROT,   // [a, b, c] -> [b, c, a]
        OVER,  // [a, b] -> [a, b a]
        // keywords
        FUN,
        STRUCT,
        CONST,
        IMPORT,
        // variables
        DEFINE_VAR,
        SET,
        READ,

        SET_VAR,
        SET_VAR_FROM_OTHER_PTR,
        SET_VAR_STRUCT_MEMBER,
        READ_VAR,
        READ_VAR_STRUCT_MEMBER,
        PUSH_VAR,

        SET_PTR,
        SET_PTR_FROM_OTHER_PTR,
        SET_PTR_STRUCT_MEMBER,
        READ_PTR,
        READ_PTR_STRUCT_MEMBER,

        // syscalls
        SYSCALL0,
        SYSCALL1,
        SYSCALL2,
        SYSCALL3,
        SYSCALL4,
        SYSCALL5,
        SYSCALL6,
        // labels
        LABEL,
        JMP,
        CJMP,
        // other
        PUSH_INT,
        PUSH_CHAR,
        PUSH_STR,
        PUSH_ARGV,
        PUSH_TYPE_INSTANCE,
        DELETE_PTR,
        TYPE_CAST,
        FUNCTION_CALL,
        RETURN,
        CRETURN,
        // count | must always be last
        COUNT
    };

    static_assert(std::to_underlying(Op::Type::COUNT) == 57,
                  "unhandled op types in Op::symbols_map");
    static inline const bimap<std::string, Type> symbols_map = {
        {"dump", Type::DUMP},      {"+", Type::PLUS},         {"-", Type::MINUS},
        {"*", Type::MUL},          {"/", Type::DIV},          {"=", Type::EQUAL},
        {">", Type::GREATER},      {"<", Type::LESS},         {">=", Type::GREATER_EQ},
        {"<=", Type::LESS_EQ},     {"!=", Type::NOT_EQ},      {"and", Type::AND},
        {"or", Type::OR},          {"not", Type::NOT},        {"pop", Type::POP},
        {"dup", Type::DUP},        {"swp", Type::SWP},        {"rot", Type::ROT},
        {"over", Type::OVER},      {"call0", Type::SYSCALL0}, {"call1", Type::SYSCALL1},
        {"call2", Type::SYSCALL2}, {"call3", Type::SYSCALL3}, {"call4", Type::SYSCALL4},
        {"call5", Type::SYSCALL5}, {"call6", Type::SYSCALL6}, {"fun", Type::FUN},
        {"const", Type::CONST},    {"struct", Type::STRUCT},  {"import", Type::IMPORT},
        {"jmp", Type::JMP},        {"cjmp", Type::CJMP},      {"delete", Type::DELETE_PTR},
        {"argv", Type::PUSH_ARGV}, {"return", Type::RETURN},  {"creturn", Type::CRETURN},
        {"cast", Type::TYPE_CAST}};

    Op(Location loc, Type type) : loc(std::move(loc)), type(type) {}

    Op(Location loc, Type type, int64_t int_operand)
        : loc(std::move(loc)), type(type), int_operand(int_operand) {}

    Op(Location loc, Type type, std::string str_operand)
        : loc(std::move(loc)), type(type), str_operand(std::move(str_operand)) {}

    Op(Location loc, Type type, int64_t int_operand, std::string str_operand)
        : loc(std::move(loc)),
          type(type),
          int_operand(int_operand),
          str_operand(std::move(str_operand)) {}

    [[nodiscard]] bool is_prim_type_mode() const;

    Location loc;
    Type     type;

    int64_t     int_operand = 0;
    int64_t     int_operand_2 = 0;
    std::string str_operand;
    Mode        mode = Mode::BIT_64;
};

bool is_builtin_word(const std::string& word);
