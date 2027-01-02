<div align="center">
  <img src="assets/logo.png" alt="Ochre Logo" width="160">

  # Ochre

</div>
<br>

**Ochre** (pronounced *Oak-er*) is a simple, low-level stack programming language built on a single core principle: **minimalism.**
It draws inspiration from Assembly, modernizing and pruning its features for use in a pure stack-based environment.

## Features

*   **Stack-Centric:** All manipulation happens directly on the stack.
*   **Names:** Take values off the stack with `as()` and push them back by name.
*   **Precise Control Flow:** Tighter control flow utilizing labels and conditional jump statements.
*   **Complex Types:** Support for complex data types backed by strict type-checking.
*   **Explicit Memory:** `new()` makes structs and arrays on the heap or in the function's frame.
*   **Naming Freedom:** Extensive flexibility for naming conventions.
*   **Relative Imports:** `import "file.och"` looks next to the file that imports it, so a program compiles the same from any directory. Each file is only read once.

## Integer Types

Signed: `i8` `i16` `i32` `i64`. Unsigned: `u8` `u16` `u32` `u64`. A character is a `u8`, and a string pushes its size as a `u64` and then a `^u8`.

*   A number such as `5` takes the type of what it is used with (`x 5 +`, `5 p @u16`), also through a name, and is an `i64` if nothing decides it. It is an error if it doesn't fit. The 0 or 1 of a comparison or `not` works the same way.
*   Other types don't mix: `cast()` one of the two values. A cast to a narrower type keeps the low bits.
*   Arithmetic wraps around at the width of the type.
*   `/`, the comparisons and `dump` follow the sign of the type. Signed division rounds toward 0, so the remainder of a negative number is negative or 0. Dividing the smallest `i64` by -1 crashes, like dividing by 0.
*   Numbers written in the source have to fit in an `i64`, so the largest `u64` values can't be written directly (`0 cast(u64) 1 -` is the largest one).

## Goals

Most think of minimalism in a language as a small feature-set, and while this is true for Ochre and will continue to be pruned, there are other ways we can build upon the idea.

Ochre uses the Flat Assembler (FASM) for its compiler backend, which gives it the advantage of small file sizes. 
Even without optimizations, we get ridiculously low binary sizes thanks to how FASM utilizes multiple passes to optimize instruction sizes. 
Pair this with Ochre's virtual stack simulation, instruction reduction, and lowering of abstract stack instructions, and you can get binaries that are literal bytes.
For more insight on how the compiler optimizes code, see [Optimization Walkthrough.](#optimization-walkthrough)

An unexpected perk of this is that Ochre is suprisingly fast.
The virtual stack optimization means that, unless necessary, most stack movement doesn't actually happen in the machine code.
Instead, they get folded into `mov` instructions that move the data directly.
Because Ochre doesn't even use the return stack to simulate a real stack, we also remove the necessity of swapping stack pointers around to handle return addresses.
Instead, a seperate 'data stack' is allocated which still gets minimally used.

In order for Ochre to be a pure stack programming language, it needs to *flow*. 
Stack languages almost describe the program state, and in a way, the stack *is* the program state.
The code continuously acts upon the state to produce an *outcome*, which is what the user of a program is delivered.
In this ideal programming world, variables can't exist in the traditional sense. 
Rather, they exist only to move data easily to be manipulated, again, on the stack.

**TLDR:** Ochre's goal is to as pure of a stack programming language as possible while also *flowing*.

## Quick Start

### Prerequisites

Ensure you have the following installed on your Linux system:
*   A C++23-compatible compiler (configured for `clang++` by default)
*   [GNU Make](https://www.gnu.org/software/make/)
*   [Flat Assembler 1 (FASM)](https://flatassembler.net/)

### Installation

Once dependencies are met, install Ochre to your PATH with a single command:

```bash
sudo make install
```

You can now run `ochre` from anywhere on your system.

### Testing

Verify your installation by running the built-in test suite:

```bash
make test
```

## Usage

```bash
Usage: ochre [options] <input_file>

Options:
    -h, --help    Display this information
    -o <file>     Place the output into <file> (default: a.out)
    --asm <file>  Output assembly code to <file> (default: /tmp/out.asm)
```

## Optimization Walkthrough
The best way to explain this is to trace one small program through every stage and show what each stage does to it.

```
fun f(i64) [i64]
  dup 3 * swp 5 + +        # f(x) = 3x + (x + 5)
```

### Step 1: Generation
Every Ochre word expands to a self-contained sequence. It pops its inputs into scratch registers, computes, and pushes the result. Here is `f` straight out of the generator (23 instructions):
```
data_pop rax        ; dup
data_push rax
data_push rax
mov rax, 3          ; 3
data_push rax
data_pop rax        ; *
data_pop rbx
imul rax, rbx
data_push rax
...                 ; swp, 5, +, + the same way
```

### Step 2: The Virtual Stack
One forward pass keeps a compile-time model of the top of the data stack with three pieces of state:

- **slots:** values pushed but not in memory yet. Each is a register, an imm32, or a label.
- **pending:** registers promised a constant that hasn't been emitted (mov rax, 3 is held back).
- **holds:** registers that already contain a constant, so asking again is free.

When walking function `f`:

| Input                           | What the model does                                                                              | Emitted        | 
| ---                             | ---                                                                                              | ---            |
| `data_pop rax`                  | model empty, so the value is in memory                                                           | `data_pop rax` |
| `data_push rax` ×2 (dup)        | slots `[rax, rax]`                                                                               | nothing        |
| `mov rax, 3`                    | pending `{rax: 3}`; physical `rax` is still x                                                    | nothing        |
| `data_push rax`                 | `rax` is a pending constant, so push the constant: slots `[rax, rax, 3]`                         | nothing        |
| `data_pop rax` / `data_pop rbx` | `rax` becomes pending 3 again; `rbx` takes slot `rax`                                            | `mov rbx, rax` |
| `imul rax, rbx`                 | it reads `rax`, so the constant must materialize. Slot 0 reads the old `rax`, so it moves to a free register first | `mov r11, rax`, `mov rax, 3`, `imul` | 
| ... |

A slot leaves its register in only two situations:

- Something is about to overwrite a register a slot reads. The slot is **moved to a free register** with one `mov`, and no memory is touched. Only if there is no free register is it written to memory (an actual `data_push`, in stack order, deepest first).
- The basic block ends: a label, jump, call, ret or syscall. These are the "barriers" (a call of a function of the program is handled specially, see below), and at one, pending constants nobody reads are dropped (only a syscall's input registers, or rdi etc. for call dump, are written first).

A register is free if nothing reads its value before it is written again. That comes from a liveness pass over the function, run before the virtual stack, and it is combined with what the model knows: no slot or pending constant uses the register, the instruction being handled doesn't touch it, and it is not one of the registers that hold names (see below). Of the free registers the one that is not used again for the longest time is picked. The scratch registers are `rax rbx rcx rdx rsi rdi r8 r9 r10`, and `r11`, which the generator never uses otherwise. `r15` (the data stack) and `rsp` (the return stack) are never handed out.

The result is 12 instructions instead of 23, and the stack is only touched at the start and at the end:
```
data_pop rax
mov rbx, rax
mov r11, rax          ; the second slot reading rax moved here, since rax is about to be 3
mov rax, 3
imul rax, rbx
mov rbx, r11
add rbx, 5
mov r11, rax          ; and 3x is moved out of the way of rax
mov rax, rbx
mov rbx, r11
add rbx, rax
data_push rbx
```

### Step 3: Cleanup
This loop is small now and does two things:

- Erase `add/sub x, 0` (here, the `sub rsp, 0` / `add rsp, 0` from a function with no locals).
- Merge `mov A, X; mov B, A` into `mov B, X`, but only if A is overwritten before anything reads it.

While this doesn't happen in this example, you can see in this assembly snippet how this process would be detected:
```
mov rax, rsp          mov rax, rsp
add rax, 0            mov rsi, rsp      ; `add rax,0` erased, then the movs merged
mov rsi, rax    →     mov rax, 1        ; rax is overwritten here before any read
mov rax, 1
```

This pass repeats until it changes nothing else.

### Step 4: Lowering
This pass consists of 3 sub-steps *(specific functions called within the compiler)*:

- **`lower_data_push_pop`**: Every abstract `data_pop` becomes `mov r, [r15]; add r15, 8`, and `data_push` becomes `sub r15, 8; mov [r15], r`.
- **`coalesce_data_stack_ptr`**: Every `add/sub r15, N` is deferred and folded into the offsets of later `[r15+k]` operands. The pending amount is written back with `lea` (which doesn't touch flags) before a label, jump, call or ret.
- **`forward_data_stack_memory`**: tracks what each `[r15+k]` word holds. A store of the value already at that address is deleted, and a load of a value still in a register becomes a register move. It also knows which registers are copies of each other (`mov rbx, rax`), so that when a register is overwritten, what it was known to hold carries over to its copy. That is how a stack word that the virtual stack moved to a free register is still recognised as the value that is already in memory.

After all of the optimization steps, the function goes from 23 to 12 instructions, and only two of them touch memory:
```
mov rax, [r15]       ; x
mov rbx, rax
mov r11, rax         ; a second copy of x
mov rax, 3
imul rax, rbx        ; 3x
mov rbx, r11         ; x again, from the copy
add rbx, 5           ; x + 5
mov r11, rax         ; 3x, out of the way of rax
mov rax, rbx
mov rbx, r11
add rbx, rax
mov [r15], rbx
```
The older version of this walkthrough had 11 instructions here, but five of them were loads and stores: it wrote a slot to memory where this one moves it to a free register.

### Step 5: Copies and dead register writes
Two passes run last. The first one reads operands from where they are. A word pops its inputs into the registers it computes in, which is a copy (`mov rbx, rbp`) when the input already is in a register, as a name is. After a copy the two registers have the same value until one of them is written, so an instruction that only reads the copy reads the original:
```
mov rbx, rbp                 cmp rax, rbp
cmp rax, rbx            →
```
The copy is then dead. Only operands that an instruction reads are changed: not the first operand of `add` or `imul` (it is written too) and not the registers that `div` uses without naming them.

The second pass goes through each function backwards, keeping the set of registers that might still be read, and deletes a `mov` into a register that nothing reads before it is written again. The earlier steps leave these behind. For example the virtual stack moved a stack word to a free register, and then `forward_data_stack_memory` found that memory already had the value, so nothing reads the copy. At a label, jump, call, ret or syscall only the registers the instruction itself reads are live, plus the registers that have to survive a call (the name registers below, and `r15` and `rsp`).

### Passing values in registers
A function takes its arguments from the top of the data stack and leaves its results there. That is still what a call means, but when there are few enough of them the top values travel in registers (`call_convention.h`):

- A function with at most 6 arguments gets them in `rdi rsi r8 r9 r10 r11`, with the value on top of the stack (the last argument) in the first.
- A function that returns at most 4 values returns them in `rax rbx rsi rdi`, the value on top first.
- Otherwise all of them are on the data stack in memory, as before. It is all or nothing, for the arguments and for the results, so that the caller and the callee never have to agree on a mix.

**The callee** begins by pushing its argument registers onto the virtual stack, so the first word that uses an argument takes it from the register: `as(a b)` copies it into the register of the name, and an operator computes with it directly. Where it returns (`return`, `creturn`, the end of the function) the virtual stack puts the top slots in the result registers. It has to be the virtual stack, because only it knows which register each value is in. A `creturn` becomes

```
test rax, rax
jz stay
mov rax, ...          ; the values go to their registers on the way out
jmp return
stay:
```

and the code after `stay:` keeps the stack as it was, so the path that does not return pays nothing for the registers.

**The caller** takes the top slots as the arguments. Everything below them goes to memory first, because the callee overwrites every register except the name registers. Then the arguments are moved into their registers, all at once: `mov rdi, rsi` followed by `mov rsi, rdi` would give both registers the same value, so a move waits until nobody needs its destination any more, and a cycle is broken by saving one of its registers in a spare one. When the call returns, the result registers are slots again.

For example, `fibonacci` (`dup 2 < creturn  dup 1 - fibonacci  swp 2 - fibonacci +`) gets its argument in `rdi`, and its two recursive calls load `rdi` and use the result in `rax`:
```
mov rax, rdi          ; n, a copy for the result and for after the test
cmp rdi, 2
jl return             ; n is the result: it is in rax already
mov rbx, rax
sub rbx, 1
mov [r15-8], rax      ; n has to be kept across the call, so it goes to memory
mov rdi, rbx          ; the argument
lea r15, [r15-8]
call fibonacci
mov rbx, [r15]
sub rbx, 2
mov [r15], rax        ; the result of the first call, kept across the second
mov rdi, rbx
call fibonacci
mov rbx, [r15]
add rbx, rax
mov rax, rbx
lea r15, [r15+8]
return:
ret
```
The version before had 12 loads and stores in this function, and this one has 6.

### Branches on comparisons
A comparison word makes a 0 or a 1 and pushes it, and a `cjmp` pops it again, tests it and jumps if it is not 0. When the next op after a comparison is a `cjmp` or a `creturn`, the flags that the `cmp` has just set already say what the jump needs to know, and the 0 or 1 is never made:

```
a b < cjmp(label)        cmp rax, rbx
                    →    jl label
```

Each `not` in between turns the condition around (`jl` becomes `jge`), and `x not cjmp(label)`, which has no comparison, is a `test` and a jump on zero. A `creturn` on a comparison jumps out on the condition in the same way, and the values it returns are put in their registers only on the way out. Nothing may change the flags between the `cmp` and the jump: the spills in between are movs and a `lea` (the stack pointer changes are folded into a `lea` for that reason), which leave them alone. One more rewrite takes the `jge stay / jmp return / stay:` that a conditional return that has nothing to place leaves, and makes it `jl return`.

### Names in registers
`as` names (`as(x)`) are kept in registers too. A function gives its most used names a register of their own for its whole body: `rbp`, `r12`, `r13` and `r14`, which nothing else in the generated code writes. A use counts for 8 times as much for every loop it is in (a loop is a jump back to a label), so the names that the inner loops use come first. A name is only worth a register if its uses add up to at least 5, because saving and restoring it costs two `mov`s. The other names stay in slots of the stack frame.

The four registers are **callee saved**. A function that uses them saves them in its frame when it starts and puts them back before it returns, so a call never changes them, and the caller never has to save anything around one. This also means that a name bound to a constant can stay a constant at compile time: the virtual stack hands its register the constant only when a label, jump or call needs it there.
