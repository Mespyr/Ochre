<div align="center">
  <img src="logo.png" alt="Ochre Logo" width="160">

  # Ochre

</div>
<br>

**Ochre** (pronounced *Oak-er*) is a simple, low-level stack programming language built on a single core principle: **minimalism.**
It draws inspiration from Assembly, modernizing and pruning its features for use in a pure stack-based environment.

## Features

*   **Stack-Centric:** All manipulation happens directly on the stack.
*   **Variables:** Control important instances while maintaining the stack-based architecture.
*   **Precise Control Flow:** Tighter control flow utilizing labels and conditional jump statements.
*   **Complex Types:** Support for complex data types backed by strict type-checking.
*   **Heap Allocation:** Create heap-allocated struct instances that can be passed around on the stack.
*   **Naming Freedom:** Extensive flexibility for naming conventions.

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
fun f(Int) [Int]
  dup 3 * swp 5 + +        # f(x) = 3x + (x + 5) = 4x + 5

fun main()
  10 f dump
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
| `imul rax, rbx`                 | it reads `rax`, so the constant must materialize. Slot 0 reads the old `rax`, so it spills first | `data_push rax`, `mov rax, 3`, `imul` | 
| ... |

A slot is written to memory (an actual `data_push`, in stack order, deepest first) in only two situations:

- Something is about to overwrite a register a slot reads.
- The basic block ends: a label, jump, call, ret or syscall. These are the "barriers", and at one, pending constants nobody reads are dropped (only a syscall's input registers, or rdi etc. for call dump, are written first).

The result is 12 instructions instead of 23:
```
data_pop rax
mov rbx, rax
data_push rax
mov rax, 3
imul rax, rbx
data_pop rbx
add rbx, 5
data_push rax
mov rax, rbx
data_pop rbx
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
- **`forward_data_stack_memory`**: tracks what each `[r15+k]` word holds. A store of the value already at that address is deleted, and a load of a value still in a register becomes a register move.
 
After all of the optimization steps, the function goes from 23 to 11 instructions:
```
mov rax, [r15]       ; x
mov rbx, rax
mov rax, 3
imul rax, rbx        ; 3x
mov rbx, [r15]       ; x again, from memory
add rbx, 5           ; x + 5
mov [r15], rax       ; spill 3x
mov rax, rbx
mov rbx, [r15]       ; reload 3x
add rbx, rax
mov [r15], rbx
```
