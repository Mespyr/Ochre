#pragma once

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "../include/error.h"
#include "../include/file.h"
#include "../include/op.h"
#include "../include/program.h"
#include "../include/token.h"
#include "../lexer/lexer.h"

class Parser {
  public:
    // `include_dirs` are searched for an import that isn't next to the file that imports it
    explicit Parser(Lexer& l, const std::string& input_file,
                    std::vector<std::filesystem::path> include_dirs = {})
        : lexer(l), tokens(std::move(l.tokens)), include_dirs(std::move(include_dirs)) {
        imported.push_back(std::filesystem::weakly_canonical(input_file));
    }
    Program program;
    void    parse();

  private:
    Lexer&                             lexer;
    std::vector<Token>                 tokens;
    uint64_t                           i = 0;
    int                                function_addr = 0;
    std::vector<std::filesystem::path> include_dirs;
    // every file read so far, in canonical form, so each one is only read once
    std::vector<std::filesystem::path> imported;

    // the file that `import` in `importing_file` means, if there is one
    [[nodiscard]] std::optional<std::filesystem::path> find_import(
        const std::string& import, const std::string& importing_file) const;

    static bool                is_legal_name(const Token& name, bool is_function_name = false);
    static std::optional<char> parse_escape_sequence(const std::string& esc);
    static std::string         add_escapes_to_string(const std::string& str);
    // reports a name that is already used by a function, struct or constant
    void    check_name_is_free(const Token& name) const;
    int64_t eval_const_expression(const Location& definition_loc);

    Op convert_token_to_op(const Token& tok, const std::map<std::string, int64_t>& names = {});
    static void       link_ops(std::vector<Op>& ops, const std::map<std::string, uint64_t>& labels);
    void              parse_function(const Op& current_op);
    void              parse_struct(const Op& current_op);
    FunctionSignature parse_func_signature();
    std::vector<LangType> parse_type_list(const std::string& closer, const std::string& kind);
    void                  parse_func_body(Function& func);

    // the tokens between the parentheses of 'op(...)', leaves 'i' on the ')'
    std::vector<Token> parse_paren_args(const Op& op);
    Token              parse_paren_arg(const Op& op);  // exactly one of them

    void parse_as(const Op& op, Function& func);
    void parse_new(const Op& op, Function& func);
    void parse_cast(Op op, Function& func);
    // '@' and '&': writing to and reading from a pointer
    void parse_memory_access(Op op, Function& func);
    // how a value of this type has to be moved around
    [[nodiscard]] Op::Mode access_mode(const LangType& type) const;
};
