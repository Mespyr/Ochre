#include <array>
#include <cstddef>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>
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
  leaves its register when it has to:

    - an instruction is about to overwrite the register the slot reads. The slot is moved to a
      register that is free at that point (one mov, and no memory access at all), or, if there
      is none, written to memory (a real DATA_PUSH, in stack order) with all the slots below it.
      Which registers are free comes from a liveness pass over the function: a register is free
      if nothing reads its value before it is written again, and no slot, pending constant or
      the instruction itself is using it.
    - the basic block ends: labels, jumps, calls, ret and syscalls need memory and registers to be
      in their real state

  The registers that hold 'as' names (compiler_registers.cpp) are the exception to "every register
  is dead when a block ends": they are live across labels, jumps and calls. Their constants are
  given to them before a block ends, except when the block leaves the function, which restores
  them anyway. They are never used as free registers.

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

constexpr std::size_t REGISTER_COUNT = std::to_underlying(Register::AL);  // the full registers
constexpr std::size_t NEVER = std::numeric_limits<std::size_t>::max();

std::size_t register_index(Register reg) { return std::to_underlying(full_register(reg)); }

// The registers a slot can be moved to, the one that has been unused for the longest first.
// r11 is never written by the code generator, the others are its work registers.
constexpr std::array<Register, 10> FREE_REGISTER_CANDIDATES = {
    Register::R11, Register::R10, Register::R9,  Register::R8,  Register::RSI,
    Register::RDI, Register::RDX, Register::RCX, Register::RBX, Register::RAX};

// The end of a function: the code after it restores the registers that hold names, so it doesn't
// need them to have their values.
bool leaves_function(const Instruction& inst) {
    auto is_return_label = [&]() {
        constexpr std::string_view suffix = "_return";
        return inst.arg_name.size() >= suffix.size() &&
               inst.arg_name.compare(inst.arg_name.size() - suffix.size(), suffix.size(), suffix) ==
                   0;
    };
    switch (inst.type) {
    case Instruction::Type::RET: return true;
    case Instruction::Type::LABEL:
    case Instruction::Type::JMP: return is_return_label();
    default: return false;
    }
}

class DataStackSimulator {
  public:
    explicit DataStackSimulator(AssemblyProgram& asmp) : asmp(asmp) {}

    // `homes` are the registers that hold names in this function, `own` is how it takes arguments
    // and returns values, and `conventions` is the same for the functions that it calls
    std::vector<Instruction> run(const std::vector<Instruction>& input, RegSet homes,
                                 const CallConvention&                        own,
                                 const std::map<std::string, CallConvention>& conventions) {
        out.clear();
        slots.clear();
        pending.clear();
        holds.clear();
        skip_labels = 0;
        this->homes = homes;
        this->own = own;
        this->conventions = &conventions;
        compute_liveness(input);

        for (current = 0; current < input.size(); current++) handle(input[current]);

        // functions end with a ret, so there is nothing left here; this is just to be safe
        write_all_slots_to_memory();
        return std::move(out);
    }

  private:
    // ---- which registers are free ---------------------------------------------------------

    // For every instruction, the registers whose value is still needed when it starts (live_in),
    // and when each register is next read or written after it (next_reference). Every Ochre word
    // leaves its values on the data stack, so at a label, jump, call or ret only the registers
    // that the instruction itself reads are live.
    void compute_liveness(const std::vector<Instruction>& input) {
        live_in.assign(input.size(), 0);
        next_reference.assign(input.size(), {});

        std::array<std::size_t, REGISTER_COUNT> next;
        next.fill(NEVER);
        RegSet live = 0;

        for (std::size_t i = input.size(); i-- > 0;) {
            next_reference[i] = next;

            RegisterEffects fx = register_effects(input[i]);
            if (fx.barrier) {
                live = registers_read_by(input[i]);
                next.fill(NEVER);
                for (std::size_t r = 0; r < REGISTER_COUNT; r++)
                    if (live & (RegSet{1} << r)) next[r] = i;
            } else {
                live = (live & ~fx.writes) | fx.reads;
                for (std::size_t r = 0; r < REGISTER_COUNT; r++)
                    if ((fx.reads | fx.writes) & (RegSet{1} << r)) next[r] = i;
            }
            live_in[i] = live;
        }
    }

    RegSet registers_of_slots() const {
        RegSet used = 0;
        for (const Argument& slot : slots)
            if (slot.type == Argument::Type::REGISTER) used |= reg_bit(slot.reg_value);
        return used;
    }

    // A register that can be written right now without anyone noticing: not used by the current
    // instruction or a slot, not one of the name registers and not needed later. Of those, the
    // one that is not touched again for the longest time.
    std::optional<Register> free_register(RegSet also_busy) const {
        RegSet busy = avoid | also_busy | live_in.at(current) | registers_of_slots() | homes;

        std::optional<Register> best;
        std::size_t             best_distance = 0;
        for (Register candidate : FREE_REGISTER_CANDIDATES) {
            if (busy & reg_bit(candidate)) continue;
            std::size_t distance = next_reference.at(current)[register_index(candidate)];
            if (!best || distance > best_distance) {
                best = candidate;
                best_distance = distance;
            }
        }
        return best;
    }

    void handle(const Instruction& inst) {
        // what this instruction touches: free registers can't be any of those
        RegisterEffects own = register_effects(inst);
        avoid = own.reads | own.writes;
        can_move_slots = true;

        switch (inst.type) {
        case Instruction::Type::DATA_PUSH: handle_push(inst); return;
        case Instruction::Type::DATA_POP: handle_pop(inst); return;
        case Instruction::Type::RETURN_VALUES: handle_return_values(inst); return;
        case Instruction::Type::RETURN_IF: handle_return_if(inst); return;
        case Instruction::Type::CALL:
            // a function of the program, as opposed to dump or heap_new
            if (auto callee = conventions->find(inst.arg_name); callee != conventions->end()) {
                handle_call(inst, callee->second);
                return;
            }
            break;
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
            avoid |= reg_bit(slot.reg_value);  // the mov below still has to read it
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
        can_move_slots = false;  // everything goes to memory now anyway
        // the name registers are live across the block boundary, unless it leaves the function
        write_pending_constants(registers_read_by(inst) | (leaves_function(inst) ? 0 : homes));
        pending.clear();
        holds.clear();
        write_all_slots_to_memory();
        out.push_back(inst);
    }

    // ---- calls and returns ----------------------------------------------------------------

    struct Move {
        Register dst;
        Argument src;
    };

    // Does all the moves as if they happened at the same time. `mov rdi, rsi` followed by
    // `mov rsi, rdi` would give both the same value, so a move waits until nobody needs its
    // destination any more. What is left in the end are cycles, and one register of each is
    // saved in `temp`, which is not the destination of any move.
    void emit_parallel_moves(std::vector<Move> moves, Register temp) {
        std::erase_if(moves, [](const Move& move) {
            return move.src.type == Argument::Type::REGISTER && move.src.reg_value == move.dst;
        });
        auto reads = [](const Move& move, Register reg) {
            return move.src.type == Argument::Type::REGISTER && move.src.reg_value == reg;
        };

        while (!moves.empty()) {
            bool did_one = false;
            for (std::size_t i = 0; i < moves.size() && !did_one; i++) {
                bool needed = false;
                for (std::size_t j = 0; j < moves.size(); j++)
                    if (j != i && reads(moves[j], moves[i].dst)) needed = true;
                if (needed) continue;

                out.push_back(asmp.inst_mov(Argument(moves[i].dst), moves[i].src));
                moves.erase(moves.begin() + static_cast<std::ptrdiff_t>(i));
                did_one = true;
            }
            if (did_one) continue;

            Register saved = moves.front().dst;
            out.push_back(asmp.inst_mov(Argument(temp), Argument(saved)));
            for (Move& move : moves)
                if (reads(move, saved)) move.src = Argument(temp);
        }
    }

    // A call of a function of the program. The arguments that are in registers are the top slots
    // (or, if there are not enough of them, they are popped from memory). Everything below them
    // goes to memory, because the callee overwrites every register but the name registers. The
    // values it returns are in registers afterwards, and are slots again.
    void handle_call(const Instruction& inst, const CallConvention& callee) {
        can_move_slots = false;
        write_pending_constants(homes);  // they live across the call

        const std::size_t     count = callee.args_in_registers ? callee.n_args : 0;
        const std::size_t     from_slots = std::min(count, slots.size());
        std::vector<Argument> arguments(slots.end() - static_cast<std::ptrdiff_t>(from_slots),
                                        slots.end());  // the deepest first
        slots.erase(slots.end() - static_cast<std::ptrdiff_t>(from_slots), slots.end());
        write_all_slots_to_memory();  // what is under the arguments

        std::vector<Move> moves;
        for (std::size_t i = 0; i < from_slots; i++)
            moves.push_back({ARGUMENT_REGISTERS[i], arguments[from_slots - 1 - i]});
        emit_parallel_moves(std::move(moves), Register::RAX);
        // the arguments that no slot had are on the data stack, below
        for (std::size_t i = from_slots; i < count; i++)
            out.push_back(asmp.inst_data_pop(Argument(ARGUMENT_REGISTERS[i])));

        out.push_back(inst);
        pending.clear();
        holds.clear();

        if (callee.returns_in_registers)
            for (std::size_t i = callee.n_rets; i-- > 0;)
                slots.push_back(Argument(RETURN_REGISTERS[i]));
    }

    // Puts the values that this function returns in their registers: the top slots, and if there
    // are not enough of them, the values that are on the data stack below. It changes nothing
    // that the code after it needs to know about, which is why it can be used on the way out of
    // a conditional return.
    void emit_returned_values() {
        const std::size_t from_slots = std::min(own.n_rets, slots.size());

        std::vector<Move> moves;
        for (std::size_t i = 0; i < from_slots; i++)
            moves.push_back({RETURN_REGISTERS[i], slots[slots.size() - 1 - i]});
        emit_parallel_moves(std::move(moves), Register::R10);
        for (std::size_t i = from_slots; i < own.n_rets; i++)
            out.push_back(asmp.inst_data_pop(Argument(RETURN_REGISTERS[i])));
    }

    Instruction jump_out(const std::string& label) const {
        Instruction jump = asmp.inst_jmp(label);
        jump.barrier_reads = return_registers(own.n_rets);
        return jump;
    }

    void handle_return_values(const Instruction& inst) {
        emit_returned_values();
        out.push_back(jump_out(inst.arg_name));
        slots.clear();
        pending.clear();
        holds.clear();
    }

    // rax is not 0: leave. The test and the jump come first, and the values are only put in their
    // registers on the way out. The code that follows keeps the stack as it was.
    void handle_return_if(const Instruction& inst) {
        const std::string stay = inst.arg_name + "_stay" + std::to_string(skip_labels++);
        if (inst.condition) {
            // a cmp has set the flags, and nothing between it and this jump changes them
            out.push_back(asmp.inst_jcc(inverse(*inst.condition), stay));
        } else {
            write_pending_constants(reg_bit(Register::RAX));
            out.push_back(asmp.inst_test(Argument(Register::RAX), Argument(Register::RAX)));
            out.push_back(asmp.inst_jz(stay));
        }
        emit_returned_values();
        out.push_back(jump_out(inst.arg_name));
        out.push_back(asmp.inst_label(stay));
    }

    // a push/pop of something we don't track: just keep program order
    void handle_unmodeled(const Instruction& inst) {
        can_move_slots = false;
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

    // A slot that reads one of `written` is about to lose its value. It is moved to a free register
    // if there is one. If not it goes to memory, along with every slot below it (they have to be in
    // memory first to keep the stack in order).
    void save_slots_reading(RegSet written) {
        while (true) {
            std::optional<std::size_t> top;  // the highest slot that is about to lose its value
            for (std::size_t i = slots.size(); i-- > 0 && !top;)
                if (slots[i].type == Argument::Type::REGISTER &&
                    (written & reg_bit(slots[i].reg_value)))
                    top = i;
            if (!top) return;

            Register reg = slots[*top].reg_value;
            if (can_move_slots) {
                if (std::optional<Register> free = free_register(reg_bit(reg))) {
                    move_slots_reading(reg, *free);
                    continue;
                }
            }
            write_slots_to_memory(*top + 1);
        }
    }

    // the slots that read `from` read `to` instead, which gets its value with one mov
    void move_slots_reading(Register from, Register to) {
        out.push_back(asmp.inst_mov(Argument(to), Argument(from)));
        pending.erase(to);  // a constant nobody is waiting for
        holds.erase(to);
        for (Argument& slot : slots)
            if (slot.type == Argument::Type::REGISTER && slot.reg_value == from)
                slot = Argument(to);
    }

    // the `count` deepest slots, in order
    void write_slots_to_memory(std::size_t count) {
        for (std::size_t i = 0; i < count; i++) out.push_back(asmp.inst_data_push(slots[i]));
        slots.erase(slots.begin(), slots.begin() + static_cast<std::ptrdiff_t>(count));
    }

    void write_all_slots_to_memory() { write_slots_to_memory(slots.size()); }

    AssemblyProgram&                                     asmp;
    RegSet                                               homes = 0;
    std::vector<RegSet>                                  live_in;
    std::vector<std::array<std::size_t, REGISTER_COUNT>> next_reference;
    std::size_t                                  current = 0;  // the instruction being handled
    RegSet                                       avoid = 0;    // what it reads and writes
    bool                                         can_move_slots = true;
    CallConvention                               own;
    const std::map<std::string, CallConvention>* conventions = nullptr;
    std::size_t                                  skip_labels = 0;
    std::vector<Instruction>                     out;
    std::vector<Argument>                        slots;
    std::map<Register, Argument>                 pending;
    std::map<Register, Argument>                 holds;
};

}  // namespace

void Compiler::optimize_data_stack() {
    DataStackSimulator simulator(asmp);
    for (auto& [func_name, instructions] : asmp.code) {
        auto homes = home_registers.find(func_name);
        auto own = conventions.find(func_name);  // start is not a function of the program
        instructions =
            simulator.run(instructions, homes == home_registers.end() ? RegSet{0} : homes->second,
                          own == conventions.end() ? CallConvention{} : own->second, conventions);
    }
}
