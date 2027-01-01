#include "compiler.h"

void Compiler::gen_op_asm(const Op& op, int func_addr) {
    switch (op.type) {
    case Op::Type::DUMP: {
        asmp.uses_dump = true;  // dump_signed ends in it
        if (op.is_signed) asmp.uses_dump_signed = true;
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RDI)));
        asmp.new_inst(asmp.inst_call(op.is_signed ? "dump_signed" : "dump"));
    } break;

    case Op::Type::PLUS: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_add(Argument(Register::RBX), Argument(Register::RAX)));
        gen_wrap(op, Register::RBX);
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RBX)));
    } break;

    case Op::Type::MINUS: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_sub(Argument(Register::RBX), Argument(Register::RAX)));
        gen_wrap(op, Register::RBX);
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RBX)));
    } break;

    case Op::Type::MUL: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_imul(Argument(Register::RAX), Argument(Register::RBX)));
        gen_wrap(op, Register::RAX);
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
    } break;

    case Op::Type::DIV: {
        if (!op.is_signed) asmp.new_inst(asmp.inst_mov(Argument(Register::RDX), Argument(0)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        if (op.is_signed) {
            asmp.new_inst(asmp.inst_cqo());
            asmp.new_inst(asmp.inst_idiv(Argument(Register::RBX)));
        } else
            asmp.new_inst(asmp.inst_div(Argument(Register::RBX)));
        gen_wrap(op, Register::RAX);
        gen_wrap(op, Register::RDX);
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RDX)));
    } break;

    case Op::Type::EQUAL: {
        asmp.new_inst(asmp.inst_mov(Argument(Register::RCX), Argument(0)));
        asmp.new_inst(asmp.inst_mov(Argument(Register::RDX), Argument(1)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_cmp(Argument(Register::RAX), Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_cmove(Argument(Register::RCX), Argument(Register::RDX)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RCX)));
    } break;

    case Op::Type::GREATER: {
        asmp.new_inst(asmp.inst_mov(Argument(Register::RCX), Argument(0)));
        asmp.new_inst(asmp.inst_mov(Argument(Register::RDX), Argument(1)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_cmp(Argument(Register::RAX), Argument(Register::RBX)));
        if (op.is_signed)
            asmp.new_inst(asmp.inst_cmovg(Argument(Register::RCX), Argument(Register::RDX)));
        else
            asmp.new_inst(asmp.inst_cmovcc(as_unsigned(Condition::GT), Argument(Register::RCX),
                                           Argument(Register::RDX)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RCX)));
    } break;

    case Op::Type::LESS: {
        asmp.new_inst(asmp.inst_mov(Argument(Register::RCX), Argument(0)));
        asmp.new_inst(asmp.inst_mov(Argument(Register::RDX), Argument(1)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_cmp(Argument(Register::RAX), Argument(Register::RBX)));
        if (op.is_signed)
            asmp.new_inst(asmp.inst_cmovl(Argument(Register::RCX), Argument(Register::RDX)));
        else
            asmp.new_inst(asmp.inst_cmovcc(as_unsigned(Condition::LT), Argument(Register::RCX),
                                           Argument(Register::RDX)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RCX)));
    } break;

    case Op::Type::GREATER_EQ: {
        asmp.new_inst(asmp.inst_mov(Argument(Register::RCX), Argument(0)));
        asmp.new_inst(asmp.inst_mov(Argument(Register::RDX), Argument(1)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_cmp(Argument(Register::RAX), Argument(Register::RBX)));
        if (op.is_signed)
            asmp.new_inst(asmp.inst_cmovge(Argument(Register::RCX), Argument(Register::RDX)));
        else
            asmp.new_inst(asmp.inst_cmovcc(as_unsigned(Condition::GE), Argument(Register::RCX),
                                           Argument(Register::RDX)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RCX)));
    } break;

    case Op::Type::LESS_EQ: {
        asmp.new_inst(asmp.inst_mov(Argument(Register::RCX), Argument(0)));
        asmp.new_inst(asmp.inst_mov(Argument(Register::RDX), Argument(1)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_cmp(Argument(Register::RAX), Argument(Register::RBX)));
        if (op.is_signed)
            asmp.new_inst(asmp.inst_cmovle(Argument(Register::RCX), Argument(Register::RDX)));
        else
            asmp.new_inst(asmp.inst_cmovcc(as_unsigned(Condition::LE), Argument(Register::RCX),
                                           Argument(Register::RDX)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RCX)));
    } break;

    case Op::Type::NOT_EQ: {
        asmp.new_inst(asmp.inst_mov(Argument(Register::RCX), Argument(0)));
        asmp.new_inst(asmp.inst_mov(Argument(Register::RDX), Argument(1)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_cmp(Argument(Register::RAX), Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_cmovne(Argument(Register::RCX), Argument(Register::RDX)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RCX)));
    } break;

    case Op::Type::AND: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_and(Argument(Register::RBX), Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RBX)));
    } break;

    case Op::Type::OR: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_or(Argument(Register::RBX), Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RBX)));
    } break;

    case Op::Type::NOT: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_test(Argument(Register::RAX), Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_sete(Argument(Register::AL)));
        asmp.new_inst(asmp.inst_movzx(Argument(Register::RAX), Argument(Register::AL)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
    } break;

    case Op::Type::POP: asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX))); break;

    case Op::Type::DUP: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
    } break;

    case Op::Type::SWP: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RBX)));
    } break;

    case Op::Type::ROT: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RCX)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RCX)));
    } break;

    case Op::Type::OVER: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RBX)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RBX)));
    } break;

    // an 'as' name lives in a register if it has a home, and in its frame slot if it doesn't
    case Op::Type::BIND_NAME: {
        if (auto home = name_homes.find(op.str_operand); home != name_homes.end()) {
            asmp.new_inst(asmp.inst_data_pop(Argument(home->second)));
            break;
        }
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_mov(Argument(Register::RSP, true, INFER_NONE, op.int_operand),
                                    Argument(Register::RAX)));
    } break;

    case Op::Type::PUSH_NAME: {
        if (auto home = name_homes.find(op.str_operand); home != name_homes.end()) {
            asmp.new_inst(asmp.inst_data_push(Argument(home->second)));
            break;
        }
        asmp.new_inst(asmp.inst_mov(Argument(Register::RAX),
                                    Argument(Register::RSP, true, INFER_NONE, op.int_operand)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
    } break;

    case Op::Type::SET_PTR: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        handle_write_data_to_ptr(op);
    } break;

    case Op::Type::SET_PTR_FROM_OTHER_PTR: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        handle_copy_ptr_to_ptr(op);
    } break;

    case Op::Type::SET_PTR_STRUCT_MEMBER: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_add(Argument(Register::RAX), Argument(op.int_operand)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RBX)));
        handle_write_data_to_ptr(op);
    } break;

    case Op::Type::READ_PTR: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        handle_read_data_from_ptr(op);
    } break;

    case Op::Type::READ_PTR_STRUCT_MEMBER: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_add(Argument(Register::RAX), Argument(op.int_operand)));
        handle_read_data_from_ptr(op);
    } break;

    case Op::Type::SYSCALL0: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_syscall());
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
    } break;
    case Op::Type::SYSCALL1: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RDI)));
        asmp.new_inst(asmp.inst_syscall());
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
    } break;
    case Op::Type::SYSCALL2: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RDI)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RSI)));
        asmp.new_inst(asmp.inst_syscall());
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
    } break;
    case Op::Type::SYSCALL3: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RDI)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RSI)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RDX)));
        asmp.new_inst(asmp.inst_syscall());
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
    } break;
    case Op::Type::SYSCALL4: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RDI)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RSI)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RDX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::R10)));
        asmp.new_inst(asmp.inst_syscall());
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
    } break;
    case Op::Type::SYSCALL5: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RDI)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RSI)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RDX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::R10)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::R8)));
        asmp.new_inst(asmp.inst_syscall());
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
    } break;
    case Op::Type::SYSCALL6: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RDI)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RSI)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RDX)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::R10)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::R8)));
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::R9)));
        asmp.new_inst(asmp.inst_syscall());
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
    } break;

    case Op::Type::LABEL:
        asmp.new_inst(asmp.inst_label("addr_" + std::to_string(func_addr) + "_" +
                                      std::to_string(op.int_operand)));
        break;

    case Op::Type::JMP:
        asmp.new_inst(asmp.inst_jmp("addr_" + std::to_string(func_addr) + "_" +
                                    std::to_string(op.int_operand)));
        break;

    case Op::Type::CJMP: {
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_test(Argument(Register::RAX), Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_jnz("addr_" + std::to_string(func_addr) + "_" +
                                    std::to_string(op.int_operand)));
    } break;

    case Op::Type::PUSH_INT: {
        asmp.new_inst(asmp.inst_mov(Argument(Register::RAX), Argument(op.int_operand)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
    } break;

    case Op::Type::PUSH_CHAR: {
        asmp.new_inst(asmp.inst_mov(Argument(Register::RAX), Argument(op.int_operand)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
    } break;

    case Op::Type::PUSH_STR: {
        asmp.string_data.push_back(op.str_operand);
        asmp.new_inst(asmp.inst_mov(Argument(Register::RAX), Argument(op.str_operand.length())));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
        asmp.new_inst(
            asmp.inst_data_push(Argument("str_" + std::to_string(asmp.string_data.size() - 1))));
    } break;

    case Op::Type::PUSH_ARGV: {
        asmp.new_inst(asmp.inst_mov(Argument(Register::RAX), Argument("args_ptr", true)));
        asmp.new_inst(asmp.inst_mov(Argument(Register::RBX), Argument(Register::RAX, true)));
        asmp.new_inst(asmp.inst_add(Argument(Register::RAX), Argument(8)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RBX)));  // the length of argv
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));  // argv itself
    } break;

    case Op::Type::PUSH_LOCAL_TYPE_INSTANCE: {
        asmp.new_inst(asmp.inst_mov(Argument(Register::RAX), Argument(Register::RSP)));
        asmp.new_inst(asmp.inst_add(Argument(Register::RAX), Argument(op.int_operand)));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
    } break;

    case Op::Type::PUSH_HEAP_TYPE_INSTANCE: {
        asmp.uses_heap_new = true;
        asmp.new_inst(asmp.inst_mov(Argument(Register::RSI), Argument(op.int_operand)));
        asmp.new_inst(asmp.inst_call("heap_new"));
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
    } break;

    case Op::Type::DELETE_PTR: {
        asmp.uses_heap_delete = true;
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RDI)));
        asmp.new_inst(asmp.inst_call("heap_delete"));
    } break;

    // a value is already extended to 64 bits, so only a cast to a narrower type changes it
    case Op::Type::TYPE_CAST: {
        if (op.bits == 64) break;
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        gen_wrap(op, Register::RAX);
        asmp.new_inst(asmp.inst_data_push(Argument(Register::RAX)));
    } break;

    case Op::Type::FUNCTION_CALL: {
        const Function& callee = program.functions.at(op.str_operand);
        const auto      convention = call_convention(callee.signature);

        Instruction call = asmp.inst_call("func_addr_" + std::to_string(callee.addr));
        // what the callee reads: its arguments, if they are in registers
        call.barrier_reads =
            convention.args_in_registers ? argument_registers(convention.n_args) : RegSet{0};
        asmp.new_inst(std::move(call));
    } break;

    // A function that returns values in registers doesn't know where they are until the virtual
    // stack has run, so that expands these. With nothing to return they are plain jumps.
    case Op::Type::RETURN: {
        const std::string label = "addr_" + std::to_string(func_addr) + "_return";
        if (current_convention.returns_in_registers && current_convention.n_rets > 0) {
            asmp.new_inst(Instruction(Instruction::Type::RETURN_VALUES, label));
            break;
        }
        Instruction jump = asmp.inst_jmp(label);
        if (current_convention.returns_in_registers) jump.barrier_reads = 0;
        asmp.new_inst(std::move(jump));
    } break;
    case Op::Type::CRETURN: {
        const std::string label = "addr_" + std::to_string(func_addr) + "_return";
        asmp.new_inst(asmp.inst_data_pop(Argument(Register::RAX)));
        if (current_convention.returns_in_registers && current_convention.n_rets > 0) {
            asmp.new_inst(Instruction(Instruction::Type::RETURN_IF, label));
            break;
        }
        asmp.new_inst(asmp.inst_test(Argument(Register::RAX), Argument(Register::RAX)));
        asmp.new_inst(asmp.inst_jnz(label));
    } break;

    case Op::Type::CONST:
    case Op::Type::NEW:
    case Op::Type::AS:
    case Op::Type::FUN:
    case Op::Type::IMPORT:
    case Op::Type::READ:
    case Op::Type::SET:
    case Op::Type::STRUCT:
    case Op::Type::COUNT:
        print_error_at_loc(op.loc, "compiler error! this opcode (" +
                                       std::to_string(std::to_underlying(op.type)) +
                                       ") shouldn't be passed into compiling stage");
        exit(1);
    }
}

// Values on the stack are always extended to 64 bits the way their type says: with the sign for
// i8 i16 i32, with zeros for u8 u16 u32. A result that can be out of range is cut down again.
void Compiler::gen_wrap(const Op& op, Register reg) {
    if (op.bits < 64)
        asmp.new_inst(asmp.inst_extend(Argument(reg), Argument(reg), op.bits, op.is_signed));
}
