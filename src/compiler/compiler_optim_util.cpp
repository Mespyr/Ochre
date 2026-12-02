#include <utility>

#include "compiler.h"

bool Compiler::changes_made() const { return number_of_changes > 0; }

void Compiler::erase_idx(std::size_t i) {
    fn_key.second.erase(fn_key.second.begin() + i);
    idx--;
    number_of_changes++;
}

void Compiler::set_idx(std::size_t i, Instruction inst) {
    fn_key.second.at(i) = std::move(inst);
    number_of_changes++;
}

bool Compiler::register_is_used_before_being_set_again(Register reg, std::size_t start_idx) {
    // true -> the register's value might still be read
    // false -> it is overwritten before anything reads it
    RegSet bit = reg_bit(reg);
    for (std::size_t i = start_idx + 1; i < fn_key.second.size(); i++) {
        RegisterEffects fx = register_effects(fn_key.second.at(i));
        if (fx.barrier) return true;  // we can't see what happens after control flow
        if (fx.reads & bit) return true;
        if (fx.writes & bit) return false;
    }
    return true;
}
