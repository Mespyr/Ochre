#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include "compiler/compiler.h"
#include "include/argparser.h"
#include "include/error.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "type_checker/type_checker.h"

extern char** environ;

// Runs a program directly and only prints output if it fails.
bool run_program(std::vector<std::string> command) {
    std::vector<char*> argv;
    for (std::string& arg : command) argv.push_back(arg.data());
    argv.push_back(nullptr);

    int pipe_fds[2];
    if (pipe(pipe_fds) != 0) {
        print_error(std::string("pipe() failed: ") + std::strerror(errno));
        return false;
    }

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, pipe_fds[1], STDOUT_FILENO);
    posix_spawn_file_actions_addclose(&actions, pipe_fds[0]);
    posix_spawn_file_actions_addclose(&actions, pipe_fds[1]);

    pid_t pid;
    int   spawn_error = posix_spawnp(&pid, argv.front(), &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    close(pipe_fds[1]);

    if (spawn_error != 0) {
        close(pipe_fds[0]);
        print_error("couldn't run '" + command.front() + "': " + std::strerror(spawn_error));
        return false;
    }

    // read until the child closes its stdout, then wait for it
    std::string output;
    char        buffer[256];
    ssize_t     bytes_read;
    while ((bytes_read = read(pipe_fds[0], buffer, sizeof buffer)) > 0)
        output.append(buffer, static_cast<std::size_t>(bytes_read));
    close(pipe_fds[0]);

    int status = 0;
    if (waitpid(pid, &status, 0) < 0) return false;

    bool succeeded = WIFEXITED(status) && WEXITSTATUS(status) == 0;
    if (!succeeded) std::cerr << output;
    return succeeded;
}

int main(int argc, const char* argv[]) {
    ArgParser args(argc, argv);

    if (args.has_error()) {
        print_error(args.error_message());
        std::cout << "\n";
        args.print_help();
        return 1;
    }

    if (args.needs_help()) {
        args.print_help();
        return 0;
    }

    Lexer lexer;
    lexer.set_file(args.input_filename());
    lexer.tokenize();

    // none yet: the standard library and directories given by the user go here
    const std::vector<std::filesystem::path> include_dirs;

    Parser parser(lexer, args.input_filename(), include_dirs);
    parser.parse();

    TypeChecker type_checker(std::move(parser.program));
    type_checker.verify();
    type_checker.perform_checks();

    Compiler compiler(std::move(type_checker.program));
    compiler.generate_asm();
    compiler.optimize_data_stack();
    while (compiler.changes_made()) compiler.perform_optimizations();
    compiler.lower_data_stack();
    compiler.remove_jumps_to_next_label();
    compiler.propagate_register_copies();
    compiler.remove_dead_register_writes();
    compiler.write_asm_to_file(args.asm_filename());

    if (!run_program({"fasm", args.asm_filename(), args.output_filename()})) {
        print_error("fasm failed to assemble '" + args.asm_filename() + "'");
        return 1;
    }

    // not every fasm build marks what it writes as executable
    using std::filesystem::perms;
    std::error_code error;
    std::filesystem::permissions(args.output_filename(),
                                 perms::owner_exec | perms::group_exec | perms::others_exec,
                                 std::filesystem::perm_options::add, error);
    if (error) {
        print_error("couldn't make '" + args.output_filename() +
                    "' executable: " + error.message());
        return 1;
    }
    return 0;
}
