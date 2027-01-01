#include <utility>

#include "compiler.h"

void Compiler::generate_asm() {
    for (const auto& [name, function] : program.functions)
        conventions.insert(
            {"func_addr_" + std::to_string(function.addr), call_convention(function.signature)});

    // entry code
    asmp.start_new_function("start");
    asmp.new_inst(asmp.inst_mov(Argument("args_ptr", true), Argument(Register::RSP)));
    asmp.new_inst(asmp.inst_mov(Argument(Register::R15), Argument("data_stack_end")));
    Instruction call_main =
        asmp.inst_call("func_addr_" + std::to_string(program.functions.at("main").addr));
    call_main.barrier_reads = 0;  // it takes no arguments
    asmp.new_inst(std::move(call_main));
    asmp.new_inst(asmp.inst_mov(Argument(Register::RAX), Argument(60)));
    asmp.new_inst(asmp.inst_mov(Argument(Register::RDI), Argument(0)));
    asmp.new_inst(asmp.inst_syscall());

    for (auto fn_key = program.functions.begin(); fn_key != program.functions.end(); fn_key++) {
        const Function&   function = fn_key->second;
        const std::string asm_name = "func_addr_" + std::to_string(function.addr);
        asmp.start_new_function(asm_name);
        current_convention = conventions.at(asm_name);

        // the homes are saved in the frame, behind the slots and the local memory
        name_homes = choose_name_homes(function);
        int64_t                                   frame_size = function.frame_size;
        std::vector<std::pair<Register, int64_t>> saved;
        RegSet                                    used = 0;
        for (const auto& [name, reg] : name_homes) {
            saved.emplace_back(reg, frame_size);
            frame_size += 8;
            used |= reg_bit(reg);
        }
        home_registers.insert({asm_name, used});

        asmp.new_inst(asmp.inst_sub(Argument(Register::RSP), Argument(frame_size)));
        for (const auto& [reg, offset] : saved)
            asmp.new_inst(
                asmp.inst_mov(Argument(Register::RSP, true, INFER_NONE, offset), Argument(reg)));

        // the arguments come in registers: they are the first values on the stack
        if (current_convention.args_in_registers)
            for (std::size_t k = current_convention.n_args; k-- > 0;)
                asmp.new_inst(asmp.inst_data_push(Argument(ARGUMENT_REGISTERS[k])));

        const std::map<std::size_t, Branch> branches = find_branches(function.ops);
        for (std::size_t i = 0; i < function.ops.size(); i++) {
            if (auto branch = branches.find(i); branch != branches.end()) {
                gen_branch(function.ops, branch->second, function.addr);
                i = branch->second.jump;
                continue;
            }
            gen_op_asm(function.ops[i], function.addr);
        }

        // what is left on the stack at the end of the function is what it returns
        const std::string return_label = "addr_" + std::to_string(function.addr) + "_return";
        if (current_convention.returns_in_registers && current_convention.n_rets > 0)
            asmp.new_inst(Instruction(Instruction::Type::RETURN_VALUES, return_label));
        asmp.new_inst(asmp.inst_label(return_label));
        for (const auto& [reg, offset] : saved)
            asmp.new_inst(
                asmp.inst_mov(Argument(reg), Argument(Register::RSP, true, INFER_NONE, offset)));
        asmp.new_inst(asmp.inst_add(Argument(Register::RSP), Argument(frame_size)));
        Instruction ret = asmp.inst_ret();
        if (current_convention.returns_in_registers)
            ret.barrier_reads = return_registers(current_convention.n_rets);
        asmp.new_inst(std::move(ret));
    }
}

void Compiler::write_asm_to_file(const std::string& output_filename) {
    asmp.write_to_file(output_filename);
}
