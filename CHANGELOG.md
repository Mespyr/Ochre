# CHANGELOG
- Fix bug where `delete` only unmapped the first page, leaking any heap allocation over 4 KB.
- Fix bug where heap memory was a shared mapping, so a forked process wrote into its parent's "heap".
- Fix bug where `\0` in a string or char wasn't recognised as an escape.
- Fix bug where extra parts of a member path were ignored (`&Foo.x.y` read `Foo.x`).
- Fix bug where duplicate struct members and consts, and a function reusing a const's name, were silently accepted.
- Fix bug where division by zero in a `const` crashed the compiler, and a negative array size was accepted.
- Fix bug where a truncated function signature aborted, and an empty function at the end of a file was rejected.
- Fix bug where the output file wasn't executable with some FASM builds.
- Fix bug where `&^Type` couldn't be used to read a pointer to a struct (`p &^String`), while `@^Type` could be used to set one. Without this there would have been no way to read a variable holding a pointer to a struct.
- Fix bug where setting a whole struct through a pointer (`src dst @String`) only copied the first 8 bytes of it.
- Fix bug where setting a whole struct through a pointer didn't check the type of the value being copied from (`12 s @String` compiled).
- Fix bug where a register was assumed to still hold a constant after an instruction which changes it (div, imul, sete, movzx, ...), resulting in 'mov' instructions being removed that were needed (e.g. `5 not pop 5 dump` printed 0).
- Fix bug where chained 'mov' instructions could be merged across a memory store, and where constants remembered for a removed 'mov' were used to remove a later one.
- Fix bug where consecutive move instructions was being collapsed at the wrong places, resulting in code crashing or unexpected output. 
- Fix bug where error messages pertaining to data on the stack pushed by a function would note where they exists in the function definition rather than the specific call which pushed them onto the stack inside the function.
- Fix bug where a char at end of line aborted inside the error printer.
- Fix bug where import as the last token aborted.
- Fix bug where a struct definition at end of file aborted.
- Fix bug where `fun f(^)` would abort in `parse_type_str`.
- Fix bug where a function could never start with a pop, and the compiler aborted with `out_of_range`.
- Make the number of optimization passes non-fixed, based on whether modifications in the previous pass were made, stopping only when no changes are made in a pass.
- Switch output assembly from swapping return stack with local data stack to just storing a seperate data_stack, reducing both instructions and number of swaps. This brought a measurable increase in speed, with some cases being almost twice as fast.
- Change primitive types to be more strict, with Char (characters) needing to be cast to Int (integer) type for arithmetic and logical code.
- Add 'not' keyword to flip 'boolean' values (non-zero integers to zero).
- Remove 'end' keyword to keep language design constistent and stay away from block syntax structures.
- Remove false conditional jumps (cjmpf, cjmpef) in favor of a keyword which is more simple to read (cjmp).
- Remove unused keywords resulting from changes (jmpe, cjmpet, cjmpef, cjmpt, cjmpf).
- Add conditional return statement (creturn) to exit functions if the top value on the stack is true.
- Unify op-codes which take arguments (jmp, cjmp, cast) to use same syntax. Now they look similar to C-style function calls.
- Remove the ability to access variables by name: `@x`, `&x`, `@s.member` and `&s.member` are now errors, and the error says what to write instead (`x @Int`, `x &Int`, `s @String.member`, `s &String.member`). Variables are reached by pushing them onto the stack (just their name) and using the type to access the data, the same way as any other pointer.
- Add a compile-time virtual data stack. Values that are pushed and popped again soon after no longer touch memory at all: constants and registers are tracked at compile time and only written to the data stack when something would overwrite them or the basic block ends. This replaces the old push/pop pair matching, which scanned backwards from every pop.
- Setting a struct member through a pointer now checks the type of the value strictly, as setting a pointer already did. Storing an `Int` in a `Char` member needs a `cast(Char)`, where previously it was let through when setting by variable name.
- Replace traditional variables with `as` keyword, which pops values into function-local names. Writing a name pushes its value, the rightmost name takes the top of the stack, and a name keeps its first type. Reading a name that a jump may have skipped setting is an error.
- Replace `<T>` and `Type name` declarations with `new()`: `new(T)` and `new(T:N)` allocate on the heap, `new(local T)` and `new(local T:N)` in the function's frame.
- Pass the arguments of a function (up to 6) and its results (up to 4) in registers instead of on the data stack in memory. The values of a call that are in registers are moved all at once, with cycles broken through a spare register, and a conditional return only puts its values in their registers on the way out. A function with more arguments or results still uses the data stack for all of them.
- Read operands straight from the register they were copied from (`cmp rax, rbp` instead of `mov rbx, rbp` and `cmp rax, rbx`), and delete the copy that is then not needed.
- Keep the `as` names a function uses most in registers (`rbp`, `r12`, `r13` and `r14`, callee saved) instead of in frame slots. Names in loops count for more, and names that don't get a register stay in the frame.
- When an instruction is about to overwrite a register that a pending stack value reads, move the value to a free register (found with a liveness pass over the function) instead of writing it to memory. `r11` is now used as a free register, and `r15` and `rsp` are never handed out.
- Teach the store/load forwarding that a register copy holds the same value, so that what it knew about a register carries over to its copy.
- Remove register writes that nothing reads, as a last pass.
- Branch directly on a comparison: a comparison followed by `cjmp` or `creturn` (with any number of `not` in between) is a `cmp` and a conditional jump instead of making a 0 or 1, testing it and jumping on it. A jump that only jumps over another jump becomes one jump the other way.
- Make `return` keyword clear stack after checking types in typechecker. Prevents need for popping values off the stack after using a "funcion-ending" keyword. Since `creturn` doesn't always exit, it keeps the values on the stack in the type-checker.
- Branch directly on `and`/`or` of comparisons (and of `not`s), nested in any way: each comparison is a `cmp` and a conditional jump, and later ones are skipped once the result is decided. Only when the skipped operands are names, numbers and arithmetic on them. Faster when the branches are predictable, but can be slower than before when the data is random.
- Replace `Int` and `Char` with `i8`, `i16`, `i32`, `i64`, `u8`, `u16`, `u32` and `u64`. Numbers take their type from what they are used with (`i64` otherwise), other types only mix through `cast()`, and arithmetic wraps at the type's width. `/`, comparisons and `dump` follow the sign, so `/` on a negative `i64` is now signed, and `dump` prints negative numbers with a `-`. Strings are a `u64` size and a `^u8`.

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
