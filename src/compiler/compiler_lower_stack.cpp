#include <optional>
#include <utility>

#include "compiler.h"

/*
  The data stack is in r15 (it grows down). rsp is left as the real return stack: it only ever
  sees call/ret and the per-function locals frame.

  The code generator and the optimizer only deal with the abstract DATA_PUSH / DATA_POP
  instructions (see compiler_virtual_stack.cpp, which removes most of them). Whatever is left
  is turned into r15 accesses here, once all optimization is finished:

    1. lower_data_push_pop        DATA_PUSH/DATA_POP -> sub/add r15 and mov [r15]
    2. coalesce_data_stack_ptr    batch the r15 adjustments into fixed offsets
    3. forward_data_stack_memory  drop stores of values that are already there, and reuse
                                  registers instead of reloading
*/

void Compiler::lower_data_stack() {
    lower_data_push_pop();
    coalesce_data_stack_ptr();
    forward_data_stack_memory();
}

// push x  ->  sub r15, 8 ; mov [r15], x
// pop  x  ->  mov x, [r15] ; add r15, 8
void Compiler::lower_data_push_pop() {
    for (auto& [func_name, insts] : asmp.code) {
        std::vector<Instruction> lowered;
        for (Instruction& i : insts) {
            switch (i.type) {
            case Instruction::Type::DATA_PUSH: {
                Argument pushed = i.arguments.front();
                // storing an immediate/label to memory needs an explicit operand size
                AsmSizeInference size =
                    pushed.type == Argument::Type::REGISTER ? INFER_NONE : INFER_QWORD;
                lowered.push_back(asmp.inst_sub(Argument(Register::R15), Argument(8)));
                lowered.push_back(asmp.inst_mov(Argument(Register::R15, true, size), pushed));
            } break;
            case Instruction::Type::DATA_POP:
                lowered.push_back(
                    asmp.inst_mov(i.arguments.front(), Argument(Register::R15, true)));
                lowered.push_back(asmp.inst_add(Argument(Register::R15), Argument(8)));
                break;
            default: lowered.push_back(i); break;
            }
        }
        insts = std::move(lowered);
    }
}

/*
  Within a basic block, delay every 'add/sub r15, N' and fold the pending amount into the
  offsets of later [r15+k] operands. The pending amount is written back (with lea, which
  doesn't touch flags, so it is safe between a test/cmp and its jump) right before anything
  that leaves or enters the block: labels, jumps, calls and ret.
*/
void Compiler::coalesce_data_stack_ptr() {
    for (auto& [func_name, insts] : asmp.code) {
        std::vector<Instruction> out;
        int64_t                  pending = 0;  // logical r15 == real r15 + pending

        auto flush = [&]() {
            if (pending != 0)
                out.push_back(asmp.inst_lea(Argument(Register::R15),
                                            Argument(Register::R15, true, INFER_NONE, pending)));
            pending = 0;
        };

        for (Instruction i : insts) {
            switch (i.type) {
            case Instruction::Type::LABEL:
            case Instruction::Type::JMP:
            case Instruction::Type::JZ:
            case Instruction::Type::JCC:
            case Instruction::Type::JNZ:
            case Instruction::Type::CALL:
            case Instruction::Type::RET:
                flush();
                out.push_back(i);
                continue;

            case Instruction::Type::ADD:
            case Instruction::Type::SUB: {
                Argument dst = i.arguments.front();
                Argument amt = i.arguments.back();
                if (dst.type == Argument::Type::REGISTER && dst.reg_value == Register::R15 &&
                    !dst.read_pointer && amt.type == Argument::Type::INTEGER) {
                    pending += (i.type == Instruction::Type::ADD) ? amt.int_value : -amt.int_value;
                    continue;
                }
            } break;

            default: break;
            }

            for (Argument& a : i.arguments)
                if (a.type == Argument::Type::REGISTER && a.reg_value == Register::R15 &&
                    a.read_pointer)
                    a.add_amount += pending;
            out.push_back(i);
        }
        flush();
        insts = std::move(out);
    }
}

/*
  Now that every data stack access is a fixed [r15+k], remember what the stack words in a basic
  block are known to hold:

    mov rax, [r15]       rax = what is at [r15]
    mov [r15], rax       stores the value that is already there: removed
    mov [r15-8], rax     [r15-8] holds rax
    mov rbx, [r15-8]     -> mov rbx, rax

  An entry stays valid until the register it names is written. A register that was copied from
  another one (mov rbx, rax) is known to have its value, so when that register is overwritten the
  entries that named it go to the copy instead of being lost. This matters for a slot that the
  virtual stack moved to a free register: the stack word it came from still holds the same value.
  Calls, jumps, labels and syscalls forget everything. Only r15-relative addresses are tracked:
  nothing else in an Ochre program can point into the data stack (locals live on rsp, in the return
  stack).
*/
void Compiler::forward_data_stack_memory() {
    auto is_stack_slot = [](const Argument& arg) {
        return arg.type == Argument::Type::REGISTER && arg.reg_value == Register::R15 &&
               arg.read_pointer;
    };
    auto is_full_register = [](const Argument& arg) {
        return arg.type == Argument::Type::REGISTER && !arg.read_pointer &&
               !is_partial_register(arg.reg_value);
    };
    auto same_value = [](const Argument& a, const Argument& b) {
        if (a.type != b.type) return false;
        switch (a.type) {
        case Argument::Type::REGISTER: return a.reg_value == b.reg_value;
        case Argument::Type::INTEGER: return a.int_value == b.int_value;
        case Argument::Type::VARIABLE: return a.var_value == b.var_value;
        }
        return false;
    };

    for (auto& [func_name, insts] : asmp.code) {
        std::vector<Instruction>    out;
        std::map<int64_t, Argument> known;  // offset from r15 -> the value stored there
        // register -> the register it was copied from, while both still have that value. What a
        // register was copied from is never itself a copy.
        std::map<Register, Register> copy_of;

        auto root_of = [&](Register reg) {
            auto it = copy_of.find(reg);
            return it == copy_of.end() ? reg : it->second;
        };
        auto same_register_value = [&](Register a, Register b) { return root_of(a) == root_of(b); };

        auto forget_writes = [&](RegSet written) {
            // a register that is about to be overwritten but has a copy: the copy takes over
            for (std::size_t r = 0; r < std::to_underlying(Register::AL); r++) {
                Register overwritten = static_cast<Register>(r);
                if (!(written & reg_bit(overwritten))) continue;

                std::optional<Register> heir;
                for (const auto& [copy, original] : copy_of)
                    if (original == overwritten && !(written & reg_bit(copy))) {
                        heir = copy;
                        break;
                    }
                if (!heir) continue;

                for (auto& [offset, value] : known)
                    if (value.type == Argument::Type::REGISTER && value.reg_value == overwritten)
                        value = Argument(*heir);
                for (auto& [copy, original] : copy_of)
                    if (original == overwritten && copy != *heir) original = *heir;
                copy_of.erase(*heir);
            }

            std::erase_if(known, [&](const auto& entry) {
                return entry.second.type == Argument::Type::REGISTER &&
                       (written & reg_bit(entry.second.reg_value));
            });
            std::erase_if(copy_of, [&](const auto& entry) {
                return (written & reg_bit(entry.first)) || (written & reg_bit(entry.second));
            });
        };

        for (Instruction& inst : insts) {
            if (inst.type == Instruction::Type::MOV) {
                const Argument& dst = inst.arguments.at(0);
                const Argument& src = inst.arguments.at(1);

                // a store to the stack
                if (is_stack_slot(dst) && !src.read_pointer &&
                    (src.type == Argument::Type::INTEGER || is_full_register(src))) {
                    auto entry = known.find(dst.add_amount);
                    if (entry != known.end() &&
                        (same_value(entry->second, src) ||
                         (entry->second.type == Argument::Type::REGISTER &&
                          src.type == Argument::Type::REGISTER &&
                          same_register_value(entry->second.reg_value, src.reg_value))))
                        continue;
                    known.insert_or_assign(dst.add_amount, src);
                    out.push_back(std::move(inst));
                    continue;
                }

                // a load from the stack
                if (is_stack_slot(src) && is_full_register(dst)) {
                    int64_t  offset = src.add_amount;
                    Register into = dst.reg_value;
                    auto     entry = known.find(offset);

                    if (entry != known.end()) {
                        Argument value = entry->second;
                        if (value.type == Argument::Type::REGISTER && value.reg_value == into)
                            continue;  // the register already has it
                        forget_writes(reg_bit(into));
                        known.insert_or_assign(offset, value);
                        if (value.type == Argument::Type::REGISTER)
                            copy_of[into] = root_of(value.reg_value);
                        out.push_back(asmp.inst_mov(Argument(into), std::move(value)));
                    } else {
                        forget_writes(reg_bit(into));
                        known.insert_or_assign(offset, Argument(into));
                        out.push_back(std::move(inst));
                    }
                    continue;
                }
            }

            // lea r15, [r15+d] moves the base: an address that was [r15+k] is now [r15+k-d]
            if (inst.type == Instruction::Type::LEA &&
                inst.arguments.at(0).reg_value == Register::R15) {
                int64_t                     delta = inst.arguments.at(1).add_amount;
                std::map<int64_t, Argument> shifted;
                for (auto& [offset, value] : known) shifted.insert({offset - delta, value});
                known = std::move(shifted);
                out.push_back(std::move(inst));
                continue;
            }

            RegisterEffects fx = register_effects(inst);
            if (fx.barrier) {
                known.clear();
                copy_of.clear();
            } else {
                forget_writes(fx.writes);
                // mov rbx, rax: rbx has what rax has, until either is written
                if (inst.type == Instruction::Type::MOV && is_full_register(inst.arguments.at(0)) &&
                    is_full_register(inst.arguments.at(1)) &&
                    inst.arguments.at(0).reg_value != inst.arguments.at(1).reg_value)
                    copy_of[inst.arguments.at(0).reg_value] =
                        root_of(inst.arguments.at(1).reg_value);
            }
            out.push_back(std::move(inst));
        }
        insts = std::move(out);
    }
}
