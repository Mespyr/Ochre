#include <algorithm>
#include <array>
#include <vector>

#include "compiler.h"

/*
  NAME REGISTERS

  An 'as' name used to live in a slot of the function's frame, so every read was a load and every
  bind a store. The names a function uses the most are given a register of their own instead
  (their "home"), for the whole function.

  The homes are rbp, r12, r13 and r14. They are the registers that nothing else in the generated
  code writes, so a value in one of them stays put while the code computes in rax, rbx, ... .
  They are callee saved: a function saves the homes it uses in its frame when it is entered and
  puts them back before it returns, so a call doesn't change them and the caller never has to
  save anything around a call. (The kernel keeps them across a syscall too.) r15 and rsp are the
  data stack and the return stack and are never given out.

  A name is worth a register when its binds and reads are used often enough to pay for the two
  movs that save and restore the register. Uses count more the deeper in a loop they are (a loop
  is a jump back to a label), so the names that the inner loops use come first.
*/

namespace {

constexpr std::array<Register, 4> HOME_REGISTERS = {Register::RBP, Register::R12, Register::R13,
                                                    Register::R14};

// a use in a loop counts 8 times for every level of loop it is in, up to this many levels
constexpr int MAX_LOOP_DEPTH = 4;
// what a name has to add up to: for example a bind and a read, in a loop, or five reads outside
constexpr int64_t MIN_WEIGHT = 5;

}  // namespace

std::map<std::string, Register> Compiler::choose_name_homes(const Function& function) const {
    const std::vector<Op>& ops = function.ops;

    std::map<std::string, std::size_t> label_index;
    for (std::size_t i = 0; i < ops.size(); i++)
        if (ops[i].type == Op::Type::LABEL) label_index.insert({ops[i].str_operand, i});

    // loop depth of every op: a jump back to a label before it makes everything between them
    // one level deeper
    std::vector<int> deeper(ops.size() + 1, 0);
    for (std::size_t i = 0; i < ops.size(); i++) {
        if (ops[i].type != Op::Type::JMP && ops[i].type != Op::Type::CJMP) continue;
        auto label = label_index.find(ops[i].str_operand);
        if (label == label_index.end() || label->second > i) continue;
        deeper[label->second]++;
        deeper[i + 1]--;
    }

    std::map<std::string, int64_t> weight;
    int                            depth = 0;
    for (std::size_t i = 0; i < ops.size(); i++) {
        depth += deeper[i];
        if (ops[i].type != Op::Type::BIND_NAME && ops[i].type != Op::Type::PUSH_NAME) continue;

        int64_t use = 1;
        for (int level = 0; level < std::min(depth, MAX_LOOP_DEPTH); level++) use *= 8;
        weight[ops[i].str_operand] += use;
    }

    std::vector<std::pair<int64_t, std::string>> ranked;
    for (const auto& [name, total] : weight)
        if (total >= MIN_WEIGHT) ranked.emplace_back(total, name);
    std::ranges::sort(ranked, [](const auto& a, const auto& b) {
        return a.first != b.first ? a.first > b.first : a.second < b.second;
    });

    std::map<std::string, Register> homes;
    for (std::size_t i = 0; i < std::min(ranked.size(), HOME_REGISTERS.size()); i++)
        homes.insert({ranked[i].second, HOME_REGISTERS[i]});
    return homes;
}
