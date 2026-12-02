#include <limits>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "compiler.h"

/*
  THE VIRTUAL DATA STACK

  The code generator emits abstract DATA_PUSH / DATA_POP instructions for every value that moves
  through the Ochre data stack. Doing each of them against memory would be slow, and most of them
  are pointless: a value is usually popped again a few instructions after it was pushed.

  This pass runs over each function once, in order, and keeps a compile-time model of the top of
  the data stack:

    slots     the values that have been pushed but are not in memory yet (slots[0] is the deepest).
              A slot is a register, a 32 bit immediate, or a label, which is exactly "what was
              pushed". Nothing is emitted for a DATA_PUSH.

    holds     registers that have been given a constant and haven't been written since, so
              asking for the same constant again costs nothing.

    pending   registers that are known to hold a constant but haven't been given it yet. A
              `mov rax, 5` is not emitted until some instruction reads rax, so constants flow
              through the stack without ever touching a register, and constants nobody reads
              disappear. Until it is written, the register still holds its old value, which is
              what a slot that reads the register refers to.

  A DATA_POP takes the top slot and turns it into a mov (or just a pending constant). A slot only
  gets written to memory (a real DATA_PUSH, in stack order) when it has to be:

    - an instruction is about to overwrite the register the slot reads
    - the basic block ends: labels, jumps, calls, ret and syscalls need memory and registers to be
      in their real state

  Popping from an empty model emits a real DATA_POP: that value is already in memory (a function
  argument, or something spilled earlier). lower_data_stack() turns whatever DATA_PUSH/DATA_POP is
  left into accesses relative to r15.

  Which registers an instruction reads and writes comes from register_effects(). It is
  conservative: anything it doesn't model is a barrier.
*/

namespace {

constexpr bool fits_imm32(int64_t value) {
    return value >= std::numeric_limits<int32_t>::min() &&
           value <= std::numeric_limits<int32_t>::max();
}

// rsp and r15 are the stacks themselves, and a byte register can't hold a whole value
bool is_trackable(Register reg) {
    return reg != Register::RSP && reg != Register::R15 && !is_partial_register(reg);
}

bool same_constant(const Argument& a, const Argument& b) {
    if (a.type != b.type) return false;
    return a.type == Argument::Type::INTEGER ? a.int_value == b.int_value
                                             : a.var_value == b.var_value;
}

bool is_plain_register(const Argument& arg) {
    return arg.type == Argument::Type::REGISTER && !arg.read_pointer && arg.add_amount == 0;
}

constexpr RegSet ALL_REGISTERS = ~RegSet{0};

// The registers an instruction that ends a basic block reads. No Ochre word leaves a value in a
// register for the next one (values live on the data stack), so every other register is dead at
// that point.
RegSet registers_read_by(const Instruction& inst) {
    switch (inst.type) {
    case Instruction::Type::SYSCALL:
        return reg_bit(Register::RAX) | reg_bit(Register::RDI) | reg_bit(Register::RSI) |
               reg_bit(Register::RDX) | reg_bit(Register::R10) | reg_bit(Register::R8) |
               reg_bit(Register::R9);
    case Instruction::Type::CALL:  // the dump routine takes its argument in rdi
        return reg_bit(Register::RDI) | reg_bit(Register::RSI) | reg_bit(Register::RDX) |
               reg_bit(Register::RCX) | reg_bit(Register::R8) | reg_bit(Register::R9);
    default: return 0;
    }
}

class DataStackSimulator {
  public:
    explicit DataStackSimulator(AssemblyProgram& asmp) : asmp(asmp) {}

    std::vector<Instruction> run(const std::vector<Instruction>& input) {
        out.clear();
        slots.clear();
        pending.clear();
        holds.clear();

        for (const Instruction& inst : input) handle(inst);

        // functions end with a ret, so there is nothing left here; this is just to be safe
        write_all_slots_to_memory();
        return std::move(out);
    }

  private:
    void handle(const Instruction& inst) {
        switch (inst.type) {
        case Instruction::Type::DATA_PUSH: handle_push(inst); return;
        case Instruction::Type::DATA_POP: handle_pop(inst); return;
        default: break;
        }

        if (register_effects(inst).barrier)
            handle_barrier(inst);
        else
            handle_other(inst);
    }

    // ---- DATA_PUSH / DATA_POP ------------------------------------------------------------

    void handle_push(const Instruction& inst) {
        const Argument& value = inst.arguments.front();

        switch (value.type) {
        case Argument::Type::INTEGER:
            if (!value.read_pointer && fits_imm32(value.int_value)) {
                slots.push_back(value);
                return;
            }
            break;

        case Argument::Type::VARIABLE:
            if (!value.read_pointer) {
                slots.push_back(value);
                return;
            }
            break;

        case Argument::Type::REGISTER: {
            if (!is_plain_register(value) || !is_trackable(value.reg_value)) break;

            auto constant = pending.find(value.reg_value);
            if (constant == pending.end()) {
                slots.push_back(value);
                return;
            }

            // pushing a register that is holding a constant: push the constant itself
            const Argument& known = constant->second;
            if (known.type == Argument::Type::VARIABLE || fits_imm32(known.int_value)) {
                slots.push_back(known);
                return;
            }
            // too big to store to memory as an immediate, so it has to go through the register
            write_pending_constants(reg_bit(value.reg_value));
            slots.push_back(value);
            return;
        }
        }

        handle_unmodeled(inst);
    }

    void handle_pop(const Instruction& inst) {
        const Argument& dst = inst.arguments.front();
        if (!is_plain_register(dst) || !is_trackable(dst.reg_value)) {
            handle_unmodeled(inst);
            return;
        }
        Register reg = dst.reg_value;

        if (slots.empty()) {
            // the value is already in memory
            pending.erase(reg);
            holds.erase(reg);
            out.push_back(inst);
            return;
        }

        Argument slot = std::move(slots.back());
        slots.pop_back();

        if (slot.type == Argument::Type::REGISTER) {
            if (slot.reg_value == reg) {
                // popping a register into itself changes nothing, but it does cancel a constant
                // that was promised to the register in the meantime
                pending.erase(reg);
                return;
            }
            save_slots_reading(reg_bit(reg));
            pending.erase(reg);
            holds.erase(reg);
            out.push_back(asmp.inst_mov(Argument(reg), std::move(slot)));
        } else {
            // an immediate or a label: only give it to the register once something reads it
            pending.insert_or_assign(reg, std::move(slot));
        }
    }

    // ---- everything else -----------------------------------------------------------------

    // the end of a basic block, a call or a syscall: the stack has to be in memory
    void handle_barrier(const Instruction& inst) {
        write_pending_constants(registers_read_by(inst));
        pending.clear();
        holds.clear();
        write_all_slots_to_memory();
        out.push_back(inst);
    }

    // a push/pop of something we don't track: just keep program order
    void handle_unmodeled(const Instruction& inst) {
        write_pending_constants(ALL_REGISTERS);
        holds.clear();
        write_all_slots_to_memory();
        out.push_back(inst);
    }

    void handle_other(Instruction inst) {
        if (inst.type == Instruction::Type::MOV && try_defer_constant_mov(inst)) return;
        use_immediate_operand(inst);

        RegisterEffects fx = register_effects(inst);
        write_pending_constants(fx.reads);
        save_slots_reading(fx.writes);
        std::erase_if(pending, [&](const auto& entry) { return fx.writes & reg_bit(entry.first); });
        std::erase_if(holds, [&](const auto& entry) { return fx.writes & reg_bit(entry.first); });

        out.push_back(std::move(inst));
    }

    // mov reg, <constant>   or   mov reg, <register holding a pending constant>
    // doesn't need to happen yet
    bool try_defer_constant_mov(const Instruction& mov) {
        const Argument& dst = mov.arguments.at(0);
        const Argument& src = mov.arguments.at(1);
        if (!is_plain_register(dst) || !is_trackable(dst.reg_value) || src.read_pointer)
            return false;

        std::optional<Argument> constant;
        if (src.type == Argument::Type::INTEGER || src.type == Argument::Type::VARIABLE)
            constant = src;
        else if (is_plain_register(src) && is_trackable(src.reg_value)) {
            auto known = pending.find(src.reg_value);
            if (known != pending.end()) constant = known->second;
        }
        if (!constant) return false;

        pending.insert_or_assign(dst.reg_value, std::move(*constant));
        return true;
    }

    // add rbx, rax   ->   add rbx, 5      when rax is a pending constant, so rax never needs it
    void use_immediate_operand(Instruction& inst) {
        switch (inst.type) {
        case Instruction::Type::ADD:
        case Instruction::Type::SUB:
        case Instruction::Type::AND:
        case Instruction::Type::OR:
        case Instruction::Type::CMP: break;
        default: return;
        }

        if (!is_plain_register(inst.arguments.at(0))) return;
        const Argument& src = inst.arguments.at(1);
        if (!is_plain_register(src) || !is_trackable(src.reg_value)) return;

        auto known = pending.find(src.reg_value);
        if (known == pending.end() || known->second.type != Argument::Type::INTEGER ||
            !fits_imm32(known->second.int_value))
            return;

        inst.arguments.at(1) = Argument(known->second.int_value);
    }

    // ---- keeping the model and the real machine in step ----------------------------------

    // give the registers in `which` the constants they were promised
    void write_pending_constants(RegSet which) {
        for (auto it = pending.begin(); it != pending.end();) {
            if (!(which & reg_bit(it->first))) {
                ++it;
                continue;
            }

            auto held = holds.find(it->first);
            if (held == holds.end() || !same_constant(held->second, it->second)) {
                save_slots_reading(reg_bit(it->first));  // they read the register's old value
                out.push_back(asmp.inst_mov(Argument(it->first), it->second));
                holds.insert_or_assign(it->first, it->second);
            }
            it = pending.erase(it);
        }
    }

    // a slot that reads one of `written` is about to lose its value, so it goes to memory, along
    // with every slot below it (they have to be in memory first to keep the stack in order)
    void save_slots_reading(RegSet written) {
        for (std::size_t i = slots.size(); i-- > 0;) {
            if (slots[i].type != Argument::Type::REGISTER ||
                !(written & reg_bit(slots[i].reg_value)))
                continue;
            write_slots_to_memory(i + 1);
            return;
        }
    }

    // the `count` deepest slots, in order
    void write_slots_to_memory(std::size_t count) {
        for (std::size_t i = 0; i < count; i++) out.push_back(asmp.inst_data_push(slots[i]));
        slots.erase(slots.begin(), slots.begin() + static_cast<std::ptrdiff_t>(count));
    }

    void write_all_slots_to_memory() { write_slots_to_memory(slots.size()); }

    AssemblyProgram&             asmp;
    std::vector<Instruction>     out;
    std::vector<Argument>        slots;
    std::map<Register, Argument> pending;
    std::map<Register, Argument> holds;
};

}  // namespace

void Compiler::optimize_data_stack() {
    DataStackSimulator simulator(asmp);
    for (auto& [func_name, instructions] : asmp.code) instructions = simulator.run(instructions);
}
