# CHANGELOG
- Remove the ability to access variables by name: `@x`, `&x`, `@s.member` and `&s.member` are now errors, and the error says what to write instead (`x @Int`, `x &Int`, `s @String.member`, `s &String.member`). Variables are reached by pushing them onto the stack (just their name) and using the type to access the data, the same way as any other pointer.
- Fix bug where `&^Type` couldn't be used to read a pointer to a struct (`p &^String`), while `@^Type` could be used to set one. Without this there would have been no way to read a variable holding a pointer to a struct.
- Fix bug where setting a whole struct through a pointer (`src dst @String`) only copied the first 8 bytes of it.
- Fix bug where setting a whole struct through a pointer didn't check the type of the value being copied from (`12 s @String` compiled).
- Setting a struct member through a pointer now checks the type of the value strictly, as setting a pointer already did. Storing an `Int` in a `Char` member needs a `cast(Char)`, where previously it was let through when setting by variable name.
- Add a compile-time virtual data stack. Values that are pushed and popped again soon after no longer touch memory at all: constants and registers are tracked at compile time and only written to the data stack when something would overwrite them or the basic block ends. This replaces the old push/pop pair matching, which scanned backwards from every pop.
- Rename the abstract push/pop instructions to DATA_PUSH and DATA_POP so they can't be mistaken for the x86 instructions. If one ever reaches the assembler it is rejected instead of silently using the wrong stack.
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
- Examples: add Brainf*ck interpretor to showcase larger project potential.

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
