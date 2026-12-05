#pragma once

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <map>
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
    explicit Parser(Lexer& l) : lexer(l), tokens(std::move(l.tokens)) {}
    Program program;
    void    parse();

  private:
    Lexer&                   lexer;
    std::vector<Token>       tokens;
    uint64_t                 i = 0;
    int                      function_addr = 0;
    std::vector<std::string> import_paths;

    static bool        is_legal_name(Token token_name, bool is_function_name = false);
    static std::string parse_single_escape_sequence(const std::string& esc);
    std::string        add_escapes_to_string(std::string str);
    int64_t            eval_const_expression(const Location& definition_loc);

    Op convert_token_to_op(Token                                                  tok,
                           const std::map<std::string, std::pair<LangType, int>>& var_offsets = {});
    static void       link_ops(std::vector<Op>& ops, const std::map<std::string, uint64_t>& labels);
    void              parse_function(const Op& current_op);
    void              parse_struct(const Op& current_op);
    FunctionSignature parse_func_signature();
    void              parse_func_body(Function& func);

    // 'x @Int' / 'x &Int' are the only ways to reach a variable, this reports '@x' / '&x'
    [[noreturn]] void error_access_by_name(const Op& op, const Function& func) const;
    // how a struct member of this type has to be moved around
    [[nodiscard]] Op::Mode member_mode(const LangType& member_type) const;
};
