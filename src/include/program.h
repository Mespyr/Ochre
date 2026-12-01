#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "location.h"
#include "op.h"

// PROGRAM TYPES

enum LangPrimType { TYPE_CHAR, TYPE_INT, PRIM_TYPES_COUNT };

class LangType {
  public:
    explicit LangType(Location loc) : loc(std::move(loc)) {}
    LangType(Location loc, const std::string& type_str);
    LangType(Location loc, std::string base_type, int ptr_to_trace)
        : loc(std::move(loc)), base_type(std::move(base_type)), ptr_to_trace(ptr_to_trace) {}

    Location loc;
    // base type of the thing (ex: int, or some custom type)
    std::string base_type;
    // the amount of pointers to the type (ex: ^^int is a pointer to a pointer to an int, so it
    // would be 2)
    int ptr_to_trace = 0;
};

// PROGRAM BLOCKS

class Const {
  public:
    Const(Location loc, int64_t value) : loc(std::move(loc)), value(value) {}

    Location loc;
    int64_t  value;
};

struct FunctionSignature {
    std::vector<LangType> argument_stack;
    std::vector<LangType> return_stack;
};

class Function {
  public:
    Function(Location loc, int addr, FunctionSignature signature)
        : loc(std::move(loc)), addr(addr), signature(std::move(signature)) {}

    Location                                        loc;
    int                                             addr;
    FunctionSignature                               signature;
    std::vector<Op>                                 ops;
    std::map<std::string, std::pair<LangType, int>> var_offsets;
    int                                             memory_capacity = 0;
};

class Struct {
  public:
    Struct(Location loc, std::map<std::string, std::pair<LangType, int>> members, int size)
        : loc(std::move(loc)), members(std::move(members)), size(size) {}

    Location                                        loc;
    std::map<std::string, std::pair<LangType, int>> members;
    int                                             size;
};

class Program {
  public:
    std::map<std::string, Function> functions;
    std::map<std::string, Const>    consts;
    std::map<std::string, Struct>   structs;
};

// UTIL

std::vector<std::string>    split_by_dot(const std::string& str);
std::pair<std::string, int> parse_type_str(const std::string& str);
std::string                 human_readable_type(const LangType& t);

std::pair<LangType, int> struct_member_offset(const Op& op, std::map<std::string, Struct> structs);
std::pair<LangType, int> variable_member_offset(
    const Op& op, std::map<std::string, std::pair<LangType, int>> var_offsets,
    std::map<std::string, Struct> structs);

std::string prim_type_name(LangPrimType type);

int sizeof_type(const LangType& type, std::map<std::string, Struct> structs = {});
int sizeof_type(const std::string& type, std::map<std::string, Struct> structs = {});

bool types_equal(const LangType& a, const LangType& b);

bool is_prim_type(const LangType& t);
bool is_prim_type(const std::string& t);

bool is_prim_type_int(const LangType& t);
bool is_prim_type_int(const std::string& t);

bool is_pointer(const LangType& t);
bool is_pointer(const std::string& t);
