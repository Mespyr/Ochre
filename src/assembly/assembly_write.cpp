#include <sstream>

#include "assembly.h"

void AssemblyProgram::write_to_file(const std::string& filename) {
    File outfile(filename, File::Mode::WRITE);

    // start code segment
    outfile.writeln("format ELF64 executable 3");
    outfile.writeln("segment readable executable");
    outfile.writeln("entry start");
    write_runtime(&outfile);
    for (const auto& [func_name, instructions] : code) {
        outfile.writeln(func_name + ":");
        for (const Instruction& i : instructions) outfile.writeln("\t" + i.to_string());
    }

    // start data segment
    outfile.writeln("segment readable writable");
    for (uint64_t i = 0; i < string_data.size(); i++) {
        const std::string& str = string_data.at(i);
        std::stringstream  ss;
        if (str.empty())
            ss << "0x0";
        else {
            for (char a : str) ss << static_cast<int>(a) << ",";
            ss << 0;
        }
        outfile.writeln("str_" + std::to_string(i) + ": db " + ss.str());
    }

    outfile.writeln("args_ptr: rq 1");
    outfile.writeln("data_stack: rb 1048576");
    outfile.writeln("data_stack_end:");
}
