#include "include/program.h"

#include <utility>

#include "include/error.h"

LangType::LangType(Location loc, const std::string& type_str) : loc(std::move(loc)) {
    std::pair<std::string, int> pair = parse_type_str(type_str);
    ptr_to_trace = pair.second;
    base_type = pair.first;
}

std::vector<std::string> split_by_dot(const std::string& str) {
    std::vector<std::string> split;
    std::size_t              start = 0;
    while (true) {
        std::size_t pos = str.find('.', start);
        if (pos == std::string::npos) {
            split.push_back(str.substr(start));  // everything after the last period
            return split;
        }
        split.push_back(str.substr(start, pos - start));  // everything before the period
        start = pos + 1;
    }
}

std::pair<std::string, int> parse_type_str(const std::string& str) {
    // strip base_type of all '^' and count them (ptr_to_trace)
    std::size_t base_start = str.find_first_not_of('^');
    if (base_start == std::string::npos) base_start = str.size();

    return {str.substr(base_start), static_cast<int>(base_start)};
}

std::string human_readable_type(const LangType& t) {
    std::string str;
    for (int i = 0; i < t.ptr_to_trace; i++) str.push_back('^');

    return str + t.base_type;
}

std::pair<LangType, int> struct_member_offset(const Op&                            op,
                                              const std::map<std::string, Struct>& structs) {
    const std::vector<std::string> path = split_by_dot(op.str_operand);

    LangType type(op.loc, path.front(), 0);
    int      offset = 0;
    for (std::size_t i = 1; i < path.size(); i++) {
        // only a struct that is stored in place has members that can be reached from here
        if (is_pointer(type) || !structs.contains(type.base_type)) {
            print_error_at_loc(op.loc, "'" + path.at(i - 1) + "' (type " +
                                           human_readable_type(type) +
                                           ") doesn't have any members");
            exit(1);
        }
        const auto& members = structs.at(type.base_type).members;
        if (!members.contains(path.at(i))) {
            print_error_at_loc(op.loc, "struct '" + type.base_type + "' doesn't have the member '" +
                                           path.at(i) + "' defined");
            exit(1);
        }
        offset += members.at(path.at(i)).second;
        type = members.at(path.at(i)).first;
    }
    return {type, offset};
}

std::string prim_type_name(LangPrimType type) {
    switch (type) {
    case TYPE_INT: return "Int"; break;
    case TYPE_CHAR: return "Char"; break;
    case PRIM_TYPES_COUNT:
        print_error("DONT PASS PRIM_TYPES_COUNT INTO prim_type_name(LangPrimType)");
        exit(1);
    }
    exit(1);
}

int sizeof_type(const LangType& type, const std::map<std::string, Struct>& structs) {
    static_assert(PRIM_TYPES_COUNT == 2, "unhandled prim types in sizeof_type()");

    if (is_pointer(type)) return 8;
    if (type.base_type == prim_type_name(TYPE_CHAR)) return 1;
    if (type.base_type == prim_type_name(TYPE_INT)) return 8;
    return structs.at(type.base_type).size;
}

bool types_equal(const LangType& a, const LangType& b) {
    return (a.ptr_to_trace == b.ptr_to_trace && a.base_type == b.base_type);
}

bool is_prim_type(const std::string& t) {
    static_assert(PRIM_TYPES_COUNT == 2, "unhandled prim types in is_prim_type(std::string)");

    std::string base_t = parse_type_str(t).first;
    if (base_t == prim_type_name(TYPE_INT) || base_t == prim_type_name(TYPE_CHAR)) return true;

    return false;
}

bool is_prim_type_int(const LangType& t) {
    return (t.ptr_to_trace == 0 && (t.base_type == prim_type_name(TYPE_INT)));
}

bool is_pointer(const LangType& t) { return (t.ptr_to_trace > 0); }
