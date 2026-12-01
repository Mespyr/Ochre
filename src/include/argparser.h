#pragma once

#include <string>

#include "error.h"

class ArgParser {
  public:
    ArgParser(int argc, const char* argv[]);
    void print_help();

    std::string        input_filename();
    std::string        output_filename();
    std::string        asm_filename();
    std::string        error_message();
    [[nodiscard]] bool has_error() const;
    [[nodiscard]] bool needs_help() const;

  private:
    std::string program_name;
    std::string input_file;
    std::string output_file = "./a.out";
    std::string asm_file = "/tmp/out.asm";

    std::string error_msg;
    bool        error = false;
    bool        help = false;
};
