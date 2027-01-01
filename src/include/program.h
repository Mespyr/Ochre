#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "location.h"
#include "op.h"

// PROGRAM TYPES

enum LangPrimType {
    TYPE_I8,
    TYPE_I16,
    TYPE_I32,
    TYPE_I64,
    TYPE_U8,
    TYPE_U16,
    TYPE_U32,
    TYPE_U64,
    PRIM_TYPES_COUNT
};

class LangType {
  public:
    LangType(Location loc, const std::string& type_str);
    LangType(Location loc, std::string base_type, int ptr_to_trace)
        : loc(std::move(loc)), base_type(std::move(base_type)), ptr_to_trace(ptr_to_trace) {}

    Location loc;
    // base type of the thing (ex: int, or some custom type)
    std::string base_type;
    // the amount of pointers to the type (ex: ^^int is a pointer to a pointer to an int, so it
    // would be 2)
    int ptr_to_trace = 0;
    // for a number whose type is not decided yet: its index in the type checker's literals
    int literal = -1;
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

    Location          loc;
    int               addr;
    FunctionSignature signature;
    std::vector<Op>   ops;

    // the stack frame holds one 8 byte slot per 'as' name and the memory of each 'new(local ...)'
    std::map<std::string, int64_t> names;  // name -> offset of its slot in the frame
    int64_t                        frame_size = 0;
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

// the type and offset of the member named by 'op', ex: 'String.size'
std::pair<LangType, int> struct_member_offset(const Op&                            op,
                                              const std::map<std::string, Struct>& structs);

std::string prim_type_name(LangPrimType type);

int sizeof_type(const LangType& type, const std::map<std::string, Struct>& structs);

bool types_equal(const LangType& a, const LangType& b);

bool is_prim_type(const std::string& t);

bool is_prim_type_int(const LangType& t);

bool is_pointer(const LangType& t);

bool is_signed_type(const LangType& t);

// can the integer type hold every value from min to max?
bool literals_fit(const LangType& t, int64_t min, int64_t max);
