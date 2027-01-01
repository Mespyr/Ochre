#include "type_checker.h"

/*
  NUMBERS WITHOUT A TYPE

  `5` can be any integer type that holds it. It gets one from what it is used with:

      x 5 +               5 has the type of x
      5 p @u16            5 is a u16
      0 as(i)  i size <   i has the type of size

  A number that is never used with a typed value is an i64. The same goes for the result of a
  comparison or 'not'.
*/

LangType TypeChecker::new_literal(const Location& loc, int64_t min, int64_t max) {
    // until it is decided it reads as an i64, which is what it becomes if nothing decides it
    LangType type(loc, prim_type_name(TYPE_I64), 0);
    type.literal = static_cast<int>(literals.size());
    literals.push_back({literals.size(), "", min, max, loc});
    return type;
}

std::size_t TypeChecker::root(std::size_t literal) {
    while (literals[literal].parent != literal) literal = literals[literal].parent;
    return literal;
}

void TypeChecker::resolve(LangType& t) {
    if (t.literal < 0) return;
    const Literal& literal = literals[root(static_cast<std::size_t>(t.literal))];
    if (literal.type.empty()) return;
    t.base_type = literal.type;
    t.literal = -1;
}

void TypeChecker::decide(std::size_t index, const LangType& type) {
    Literal& literal = literals[index];
    if (!literals_fit(type, literal.min, literal.max)) {
        const int64_t value =
            literals_fit(type, literal.min, literal.min) ? literal.max : literal.min;
        print_error_at_loc(literal.loc, "the number " + std::to_string(value) + " doesn't fit in " +
                                            human_readable_type(type));
        exit(1);
    }
    literal.type = type.base_type;
}

bool TypeChecker::unify(LangType a, LangType b) {
    resolve(a);
    resolve(b);
    if (a.literal < 0 && b.literal < 0) return types_equal(a, b);

    if (a.literal >= 0 && b.literal >= 0) {
        const std::size_t first = root(static_cast<std::size_t>(a.literal));
        const std::size_t second = root(static_cast<std::size_t>(b.literal));
        if (first != second) {
            literals[second].parent = first;
            literals[first].min = std::min(literals[first].min, literals[second].min);
            literals[first].max = std::max(literals[first].max, literals[second].max);
        }
        return true;
    }

    const LangType& typed = a.literal < 0 ? a : b;
    const LangType& number = a.literal < 0 ? b : a;
    if (!is_prim_type_int(typed)) return false;
    decide(root(static_cast<std::size_t>(number.literal)), typed);
    return true;
}

bool TypeChecker::is_integer(LangType& t) {
    resolve(t);
    return t.literal >= 0 || is_prim_type_int(t);
}

void TypeChecker::set_op_types() {
    for (auto& [index, type] : op_types) {
        resolve(type);
        Op& op = program.functions.at(func_name).ops.at(index);
        op.bits = is_pointer(type) ? 64 : 8 * sizeof_type(type, program.structs);
        op.is_signed = is_signed_type(type);
    }
}
