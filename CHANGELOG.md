# CHANGELOG
Language Syntax:
- Remove `end` keyword to keep language design constistent and stay away from block syntax structures.
- Add `not` keyword to flip 'boolean' values (non-zero integers to zero).
- Simplify control flow by keeping only `jmp` and `cjmp`, removing  `jmpe`, `cjmpt`, `cjmpf`, `cjmpet` and `cjmpef`
- Add conditional return statement (`creturn`) to exit functions if the top value on the stack is true.
- Make `return` keyword clear stack after checking types in type-checker. Prevents need for popping values off the stack after using a "funcion-ending" keyword. Since `creturn` doesn't always exit, it keeps the values on the stack in the type-checker.
- Replace variables with names: `as()` pops values into function-local names, and writing a name pushes its value. `<T>` and `Type name` declarations are replaced by `new(T)`, `new(T:N)`, `new(local T)` and `new(local T:N)`. `@x`, `&x`, `@s.member` and `&s.member` are now errors: push the name and use the type (`x @i64`, `s &String.member`).
- Unify op-codes which take arguments (jmp, cjmp, cast, as) to use same syntax. Now they look similar to C-style function calls.
- Replace `Int` and `Char` with `i8`, `i16`, `i32`, `i64`, `u8`, `u16`, `u32` and `u64`. Numbers take their type from what they are used with (`i64` otherwise), other types only mix through `cast()`, and arithmetic wraps at the type's width. `/`, comparisons and `dump` follow the sign. Strings are a `u64` size and a `^u8`. Setting a struct member through a pointer is type checked.
- `import` paths are relative to the importing file, no longer to the directory the compiler is run from.

Performance:
- Make the number of optimization passes non-fixed, based on whether modifications in the previous pass were made, stopping only when no changes are made in a pass.
- Switch output assembly from swapping return stack with local data stack to just storing a seperate data_stack, reducing both instructions and number of swaps. This brought a measurable increase in speed, with some cases being almost twice as fast.
- Keep stack values out of memory with a compile-time virtual stack, which replaces push/pop pair matching, and use a separate data stack instead of swapping it with the return stack.
- Use registers for arguments (up to 6), results (up to 4) and the most used names, and remove redundant copies, reloads and register writes.
- Branch directly on `and/or/not` comparisons nested in any way: each comparison is a `cmp` and a conditional jump, and later ones are skipped once the result is decided. Only when the skipped operands are names, numbers and arithmetic on them. Faster when the branches are predictable, but can be slower than before when the data is random.

Bug Fixes:
- Delete only unmapped the first page, leaking any heap allocation over 4 KB.
- Heap memory was a shared mapping, so a forked process wrote into its parent's "heap".
- `\0` in a string or char wasn't recognised as an escape.
- Extra parts of a member path were ignored (`&Foo.x.y` read `Foo.x`).
- Duplicate struct members and consts, and a function reusing a const's name, were silently accepted.
- Division by zero in a const crashed the compiler, and a negative array size was accepted.
- A truncated function signature aborted, and an empty function at the end of a file was rejected.
- The output file wasn't executable with some FASM builds.
- `&^Type` couldn't be used to read a pointer to a struct (`p &^String`), while `@^Type` could be used to set one. Without this there would have been no way to read a variable holding a pointer to a struct.
- Setting a whole struct through a pointer (`src dst @String`) only copied the first 8 bytes of it.
- Setting a whole struct through a pointer didn't check the type of the value being copied from (`12 s @String` compiled).
- A register was assumed to still hold a constant after an instruction which changes it (`div`, `imul`, `sete`, `movzx`, ...), resulting in `mov` instructions being removed that were needed (e.g. `5 not pop 5 dump` printed `0`).
- Chained `mov` instructions could be merged across a memory store, and where constants remembered for a removed `mov` were used to remove a later one.
- Consecutive move instructions was being collapsed at the wrong places, resulting in code crashing or unexpected output.
- Error messages pertaining to data on the stack pushed by a function would note where they exists in the function definition rather than the specific call which pushed them onto the stack inside the function.
- A char at end of line aborted inside the error printer.
- `import` as the last token aborted.
- A struct definition at end of file aborted.
- `fun f(^)` would abort in `parse_type_str`.
- A function could never start with a pop, and the compiler aborted with `out_of_range` error.

### v0.2.1 Release Notes (2026-10-13)
- Optimize chained 'mov' instructions to reduce them down to a single instruction.
- Fix bug where conditional 'mov' instructions weren't tracking saved registers, resulting in optimizations breaking code.
- Update forgotten version number to latest version.

### v0.2.0 Release Notes (2026-10-12)
- Add syntax for characters (e.g., 'A', '\n') to be pushed onto the stack.
- Add ability to read arguments through 'argv' keyword which pushes the number of arguments then the argument array.
- Add early return keyword ('return'), which programs can use to prematurely exit functions as long as the stack matches the return stack (obviously).
- Update compatible escape sequences for strings and characters.

### v0.1.0 Release Notes (2026-10-10)
- Added fixed-length array allocation in the form of heap pointers.
- Added type casting for both primitive and struct pointers.
- Updated naming convention allowance to exclude colons (':') from all names in a program.
- Allowed the inclusion of periods ('.') in function names.
- For Emacs: added simple syntax highlighting.
