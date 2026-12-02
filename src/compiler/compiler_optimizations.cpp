#include "compiler.h"

void Compiler::optimize_func() {
    idx = 0;
    while (idx < fn_key.second.size()) {
        // (copied: the passes below insert and erase instructions)
        Instruction i = fn_key.second.at(idx);

        switch (i.type) {
        case Instruction::Type::ADD:
        case Instruction::Type::SUB:
            if (i.arguments.at(1).type == Argument::Type::INTEGER &&
                i.arguments.at(1).int_value == 0)
                erase_idx(idx);
            break;

        case Instruction::Type::MOV: optimize_consecutive_movs(idx); break;

        default: break;
        }
        idx++;
    }
}

void Compiler::perform_optimizations() {
    number_of_changes = 0;  // reset number of changes for current pass
    for (auto& [func_name, instructions] : asmp.code) {
        fn_key.first = func_name;
        fn_key.second = std::move(instructions);
        optimize_func();
        instructions = std::move(fn_key.second);
    }
}
