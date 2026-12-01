#include "include/op.h"

bool Op::is_prim_type_mode() const {
    if (mode == Op::Mode::BIT_8 || mode == Op::Mode::BIT_64) return true;
    return false;
}

bool is_builtin_word(const std::string& word) { return Op::symbols_map.contains(word); };
