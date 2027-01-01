#include "assembly.h"

namespace {

// prints rdi as an unsigned integer
constexpr const char* DUMP_ROUTINE = R"(dump:
	mov r9, -3689348814741910323
	sub rsp, 40
	mov BYTE [rsp+31], 10
	lea rcx, [rsp+30]
.L2:
	mov rax, rdi
	lea r8, [rsp+32]
	mul r9
	mov rax, rdi
	sub r8, rcx
	shr rdx, 3
	lea rsi, [rdx+rdx*4]
	add rsi, rsi
	sub rax, rsi
	add eax, 48
	mov BYTE [rcx], al
	mov rax, rdi
	mov rdi, rdx
	mov rdx, rcx
	sub rcx, 1
	cmp rax, 9
	ja .L2
	lea rax, [rsp+32]
	mov edi, 1
	sub rdx, rax
	xor eax, eax
	lea rsi, [rsp+32+rdx]
	mov rdx, r8
	mov rax, 1
	syscall
	add rsp, 40
	ret)";

// prints rdi as a signed integer: the sign, then what is left like an unsigned one
constexpr const char* DUMP_SIGNED_ROUTINE = R"(dump_signed:
	test rdi, rdi
	jns dump
	push rdi
	push 45
	mov rax, 1
	mov rdi, 1
	mov rsi, rsp
	mov rdx, 1
	syscall
	add rsp, 8
	pop rdi
	neg rdi
	jmp dump)";

// Heap memory is a private mapping that starts with a 16 byte header: a tag, then the length of
// the mapping. heap_new takes the wanted size in rsi and returns the memory after the header.
constexpr const char* HEAP_NEW_ROUTINE = R"(heap_new:
	add rsi, 16
	xor edi, edi
	mov rdx, 3
	mov r10, 34
	mov r8, -1
	xor r9d, r9d
	mov rax, 9
	syscall
	mov rcx, 0x4F63687265486561
	mov [rax], rcx
	mov [rax+8], rsi
	add rax, 16
	ret)";

// Frees the pointer in rdi. Memory from heap_new is unmapped completely. Anything else (a mapping
// the program made itself) has no header, so only the page the pointer starts is unmapped.
constexpr const char* HEAP_DELETE_ROUTINE = R"(heap_delete:
	mov rsi, 1
	mov rax, rdi
	and rax, 4095
	cmp rax, 16
	jne .unmap
	mov rax, 0x4F63687265486561
	cmp [rdi-16], rax
	jne .unmap
	mov rsi, [rdi-8]
	sub rdi, 16
.unmap:
	mov rax, 11
	syscall
	ret)";

}  // namespace

void AssemblyProgram::write_runtime(File* outfile) const {
    if (uses_dump) outfile->writeln(DUMP_ROUTINE);
    if (uses_dump_signed) outfile->writeln(DUMP_SIGNED_ROUTINE);
    if (uses_heap_new) outfile->writeln(HEAP_NEW_ROUTINE);
    if (uses_heap_delete) outfile->writeln(HEAP_DELETE_ROUTINE);
}
