# SHA-256 ceiling reference: dispatches once via CPUID to Intel SHA-NI when the
# CPU reports SHA + SSSE3 + SSE4.1, and to an unrolled register-resident scalar
# compression otherwise.
#
# Modes:
#   ref [n]   hash `n` passes (default 1) of the 64 KiB buffer buf[i] = i*73+19,
#             matching run.jet byte for byte, and print "sha256 <hex>\n".
#   ref -     hash stdin to EOF through the same compression path and print
#             "sha256 <hex>\n" (for published FIPS 180-4 vector verification).
#
# Assemble with `--defsym FORCE_SCALAR=1` to exercise the scalar path on a CPU
# that supports SHA-NI.
    .intel_syntax noprefix
    .set BUF_SIZE, 65536
    .set BUF_BLOCKS, 1024
    .set CTX_STATE, 0
    .set CTX_TOTAL, 32
    .set CTX_USED, 40
    .set CTX_TAIL, 48
    .set OUT_BUF, 112
    .set FRAME, 192

    .text
_start:
    mov r12, [rsp + 16]          # argv[1] (NULL when argc < 2)
    sub rsp, FRAME               # rsp stays 16-byte aligned

    call dispatch
    mov r14, rax                 # compression kernel pointer

    # mmap(NULL, BUF_SIZE, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANON, -1, 0)
    xor edi, edi
    mov esi, BUF_SIZE
    mov edx, 3
    mov r10d, 0x22
    mov r8, -1
    xor r9d, r9d
    mov eax, 9
    syscall
    mov r13, rax                 # 64 KiB buffer

    # Initialize SHA-256 context (FIPS 180-4 5.3.3).
    lea rdi, [rsp + CTX_STATE]
    lea rsi, [rip + IV_SHA256]
    mov ecx, 8
    rep movsd
    mov qword ptr [rsp + CTX_TOTAL], 0
    mov qword ptr [rsp + CTX_USED], 0

    # Check for stdin mode: argv[1] == "-"
    test r12, r12
    jz .Lbench_default
    cmp byte ptr [r12], '-'
    jne .Lbench_parse
    cmp byte ptr [r12 + 1], 0
    jne .Lbench_parse

.Lstdin_loop:
    xor edi, edi                 # fd 0 (stdin)
    mov rsi, r13
    mov edx, BUF_SIZE
    xor eax, eax                 # sys_read
    syscall
    cmp rax, -4                  # EINTR
    je .Lstdin_loop
    test rax, rax
    jle .Lfinalize
    mov rdi, rsp                 # ctx
    mov rsi, r13                 # buf
    mov rdx, rax                 # len
    mov rcx, r14                 # compress_fn
    call sha256_update
    jmp .Lstdin_loop

.Lbench_default:
    mov rbx, 1
    jmp .Lbench_run

.Lbench_parse:
    xor ebx, ebx
    mov rsi, r12
1:  movzx eax, byte ptr [rsi]
    sub eax, '0'
    cmp eax, 9
    ja 2f
    imul rbx, rbx, 10
    add rbx, rax
    inc rsi
    jmp 1b
2:  test rbx, rbx
    jnz .Lbench_run
    mov ebx, 1

.Lbench_run:
    # Fill 64 KiB buffer: buf[i] = (i * 73 + 19) & 255.
    xor ecx, ecx
    mov eax, 19
3:  mov [r13 + rcx], al
    add eax, 73
    inc rcx
    cmp ecx, BUF_SIZE
    jb 3b

    # Hash `rbx` passes of 1024 blocks directly through the dispatched kernel.
4:  lea rdi, [rsp + CTX_STATE]
    mov rsi, r13
    mov edx, BUF_BLOCKS
    call r14
    add qword ptr [rsp + CTX_TOTAL], BUF_SIZE
    dec rbx
    jnz 4b

.Lfinalize:
    mov rdi, rsp
    mov rsi, r14
    call sha256_final

    # Format "sha256 <64-hex>\n" (72 bytes) into [rsp + OUT_BUF].
    lea rdi, [rsp + OUT_BUF]
    lea rsi, [rip + prefix]
    mov ecx, 7
    rep movsb
    lea r8, [rip + hex_digits]
    xor ecx, ecx
5:  mov eax, [rsp + CTX_STATE + rcx * 4]
    mov edx, 28
6:  mov r9d, eax
    push rcx
    mov ecx, edx
    shr r9d, cl
    pop rcx
    and r9d, 15
    movzx r9d, byte ptr [r8 + r9]
    mov [rdi], r9b
    inc rdi
    sub edx, 4
    jns 6b
    inc ecx
    cmp ecx, 8
    jb 5b
    mov byte ptr [rdi], 10

    # write(1, out, 72) retrying EINTR and short writes.
    lea rsi, [rsp + OUT_BUF]
    mov edx, 72
7:  mov edi, 1
    mov eax, 1
    syscall
    cmp rax, -4
    je 7b
    test rax, rax
    jle 8f
    add rsi, rax
    sub rdx, rax
    jnz 7b

8:  xor edi, edi
    mov eax, 231                 # sys_exit_group
    syscall

# -----------------------------------------------------------------------------
# dispatch() -> rax: sha256_blocks_shani when CPUID reports SSSE3 (1:ECX[9]),
# SSE4.1 (1:ECX[19]) and SHA (7.0:EBX[29]); else sha256_blocks_scalar.
# -----------------------------------------------------------------------------
    .type dispatch, @function
dispatch:
    push rbx
    lea r8, [rip + sha256_blocks_scalar]
.ifndef FORCE_SCALAR
    xor eax, eax
    cpuid
    cmp eax, 7
    jb 9f
    mov eax, 1
    cpuid
    and ecx, 0x00080200          # SSSE3 (bit 9) | SSE4.1 (bit 19)
    cmp ecx, 0x00080200
    jne 9f
    mov eax, 7
    xor ecx, ecx
    cpuid
    test ebx, 0x20000000         # SHA (bit 29)
    jz 9f
    lea r8, [rip + sha256_blocks_shani]
9:
.endif
    mov rax, r8
    pop rbx
    ret
    .size dispatch, . - dispatch

# -----------------------------------------------------------------------------
# sha256_update(rdi = ctx, rsi = data, rdx = len, rcx = compress_fn)
# -----------------------------------------------------------------------------
    .type sha256_update, @function
sha256_update:
    test rdx, rdx
    jz .Lu_ret
    push rbx
    push r12
    push r13
    push r14
    push r15
    mov r12, rdi                 # ctx
    mov r13, rsi                 # data
    mov r14, rdx                 # len
    mov r15, rcx                 # compress_fn
    add [r12 + CTX_TOTAL], r14

    mov rbx, [r12 + CTX_USED]
    test rbx, rbx
    jz .Lu_whole
    mov rcx, 64
    sub rcx, rbx                 # room = 64 - used
    cmp r14, rcx
    cmovb rcx, r14               # take = min(len, room)
    lea rdi, [r12 + CTX_TAIL + rbx]
    mov rsi, r13
    add rbx, rcx
    add r13, rcx
    sub r14, rcx
    rep movsb
    cmp rbx, 64
    jb .Lu_save_used
    lea rdi, [r12 + CTX_STATE]
    lea rsi, [r12 + CTX_TAIL]
    mov edx, 1
    call r15
    xor ebx, ebx

.Lu_whole:
    mov rdx, r14
    shr rdx, 6                   # whole blocks
    test rdx, rdx
    jz .Lu_tail
    lea rdi, [r12 + CTX_STATE]
    mov rsi, r13
    push rdx
    call r15
    pop rdx
    shl rdx, 6
    add r13, rdx
    sub r14, rdx

.Lu_tail:
    test r14, r14
    jz .Lu_save_used
    lea rdi, [r12 + CTX_TAIL]
    mov rsi, r13
    mov rcx, r14
    rep movsb
    mov rbx, r14

.Lu_save_used:
    mov [r12 + CTX_USED], rbx
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbx
.Lu_ret:
    ret
    .size sha256_update, . - sha256_update

# -----------------------------------------------------------------------------
# sha256_final(rdi = ctx, rsi = compress_fn)
# -----------------------------------------------------------------------------
    .type sha256_final, @function
sha256_final:
    push rbx
    push r12
    push r13
    mov r12, rdi
    mov r13, rsi
    mov rbx, [r12 + CTX_USED]
    mov byte ptr [r12 + CTX_TAIL + rbx], 0x80
    inc rbx
    # Zero tail[used+1 .. 63].
    mov rcx, 64
    sub rcx, rbx
    lea rdi, [r12 + CTX_TAIL + rbx]
    xor eax, eax
    rep stosb
    cmp rbx, 56
    jbe .Lf_len
    # Need a second padding block.
    lea rdi, [r12 + CTX_STATE]
    lea rsi, [r12 + CTX_TAIL]
    mov edx, 1
    call r13
    lea rdi, [r12 + CTX_TAIL]
    xor eax, eax
    mov ecx, 64
    rep stosb
.Lf_len:
    mov rax, [r12 + CTX_TOTAL]
    shl rax, 3                   # bit length
    bswap rax
    mov [r12 + CTX_TAIL + 56], rax
    lea rdi, [r12 + CTX_STATE]
    lea rsi, [r12 + CTX_TAIL]
    mov edx, 1
    call r13
    pop r13
    pop r12
    pop rbx
    ret
    .size sha256_final, . - sha256_final

# -----------------------------------------------------------------------------
# sha256_blocks_shani(rdi = state[8], rsi = data, rdx = blocks)
#
# Intel SHA-NI (sha256rnds2 / sha256msg1 / sha256msg2):
#   xmm1 = STATE0 [A, B, E, F], xmm2 = STATE1 [C, D, G, H]
#   xmm4..xmm7 = rolling message schedule MSG0..MSG3
#   xmm9 = big-endian dword byte-swap mask
#   xmm10, xmm11 = saved STATE0, STATE1 across each block
# -----------------------------------------------------------------------------
.macro SHANI_STEP k_off, m0, m1, m2, m3, do_msg2, do_msg1
    movdqa xmm0, \m0
    paddd xmm0, [r8 + \k_off]
    sha256rnds2 xmm2, xmm1, xmm0
.if \do_msg2
    movdqa xmm3, \m0
    palignr xmm3, \m3, 4
    paddd \m1, xmm3
    sha256msg2 \m1, \m0
.endif
    pshufd xmm0, xmm0, 0x0e
    sha256rnds2 xmm1, xmm2, xmm0
.if \do_msg1
    sha256msg1 \m3, \m0
.endif
.endm

    .p2align 5
    .type sha256_blocks_shani, @function
sha256_blocks_shani:
    test rdx, rdx
    jz .Lni_done
    lea r8, [rip + K_SHA256]
    movdqa xmm9, [rip + SHUF_MASK]

    # Load [A,B,C,D] and [E,F,G,H] -> STATE0=[A,B,E,F], STATE1=[C,D,G,H].
    movdqu xmm1, [rdi]
    movdqu xmm2, [rdi + 16]
    pshufd xmm1, xmm1, 0xb1      # [C, D, A, B]
    pshufd xmm2, xmm2, 0x1b      # [E, F, G, H]
    movdqa xmm8, xmm1
    palignr xmm1, xmm2, 8        # [A, B, E, F]
    pblendw xmm2, xmm8, 0xf0     # [C, D, G, H]

.Lni_block:
    movdqa xmm10, xmm1
    movdqa xmm11, xmm2

    # Rounds 0..3
    movdqu xmm4, [rsi]
    pshufb xmm4, xmm9
    movdqa xmm0, xmm4
    paddd xmm0, [r8 + 0]
    sha256rnds2 xmm2, xmm1, xmm0
    pshufd xmm0, xmm0, 0x0e
    sha256rnds2 xmm1, xmm2, xmm0

    # Rounds 4..7
    movdqu xmm5, [rsi + 16]
    pshufb xmm5, xmm9
    movdqa xmm0, xmm5
    paddd xmm0, [r8 + 16]
    sha256rnds2 xmm2, xmm1, xmm0
    pshufd xmm0, xmm0, 0x0e
    sha256rnds2 xmm1, xmm2, xmm0
    sha256msg1 xmm4, xmm5

    # Rounds 8..11
    movdqu xmm6, [rsi + 32]
    pshufb xmm6, xmm9
    movdqa xmm0, xmm6
    paddd xmm0, [r8 + 32]
    sha256rnds2 xmm2, xmm1, xmm0
    pshufd xmm0, xmm0, 0x0e
    sha256rnds2 xmm1, xmm2, xmm0
    sha256msg1 xmm5, xmm6

    # Rounds 12..15
    movdqu xmm7, [rsi + 48]
    pshufb xmm7, xmm9
    SHANI_STEP 48,  xmm7, xmm4, xmm5, xmm6, 1, 1

    # Rounds 16..51
    SHANI_STEP 64,  xmm4, xmm5, xmm6, xmm7, 1, 1
    SHANI_STEP 80,  xmm5, xmm6, xmm7, xmm4, 1, 1
    SHANI_STEP 96,  xmm6, xmm7, xmm4, xmm5, 1, 1
    SHANI_STEP 112, xmm7, xmm4, xmm5, xmm6, 1, 1
    SHANI_STEP 128, xmm4, xmm5, xmm6, xmm7, 1, 1
    SHANI_STEP 144, xmm5, xmm6, xmm7, xmm4, 1, 1
    SHANI_STEP 160, xmm6, xmm7, xmm4, xmm5, 1, 1
    SHANI_STEP 176, xmm7, xmm4, xmm5, xmm6, 1, 1
    SHANI_STEP 192, xmm4, xmm5, xmm6, xmm7, 1, 1

    # Rounds 52..63
    SHANI_STEP 208, xmm5, xmm6, xmm7, xmm4, 1, 0
    SHANI_STEP 224, xmm6, xmm7, xmm4, xmm5, 1, 0
    SHANI_STEP 240, xmm7, xmm4, xmm5, xmm6, 0, 0

    paddd xmm1, xmm10
    paddd xmm2, xmm11
    add rsi, 64
    dec rdx
    jnz .Lni_block

    # Store STATE0=[A,B,E,F] and STATE1=[C,D,G,H] -> [A,B,C,D], [E,F,G,H].
    pshufd xmm1, xmm1, 0x1b      # [F, E, B, A]
    pshufd xmm2, xmm2, 0xb1      # [D, C, H, G]
    movdqa xmm8, xmm1
    pblendw xmm1, xmm2, 0xf0     # [D, C, B, A]
    palignr xmm2, xmm8, 8        # [H, G, F, E]
    movdqu [rdi], xmm1
    movdqu [rdi + 16], xmm2

.Lni_done:
    ret
    .size sha256_blocks_shani, . - sha256_blocks_shani

# -----------------------------------------------------------------------------
# sha256_blocks_scalar(rdi = state[8], rsi = data, rdx = blocks)
#
# Fully unrolled 64 rounds: state words a..h stay in r8d..r15d with static
# register rotation (zero word moves), 16-word rolling schedule in [rsp+0..60].
# -----------------------------------------------------------------------------
.macro SCALAR_ROUND a, b, c, d, e, f, g, h, idx, expand
.if \expand
    mov eax, [rsp + 4 * (((\idx) - 15) & 15)]
    mov ebx, eax
    mov ecx, eax
    ror eax, 7
    ror ebx, 18
    shr ecx, 3
    xor eax, ebx
    xor eax, ecx
    add eax, [rsp + 4 * ((\idx) & 15)]
    add eax, [rsp + 4 * (((\idx) - 7) & 15)]
    mov ebx, [rsp + 4 * (((\idx) - 2) & 15)]
    mov ecx, ebx
    mov edx, ebx
    ror ebx, 17
    ror ecx, 19
    shr edx, 10
    xor ebx, ecx
    xor ebx, edx
    add eax, ebx
    mov [rsp + 4 * ((\idx) & 15)], eax
.else
    mov eax, [rsp + 4 * ((\idx) & 15)]
.endif
    add eax, [rbp + 4 * (\idx)]
    add \h, eax
    mov ebx, \f
    xor ebx, \g
    and ebx, \e
    xor ebx, \g
    add \h, ebx
    mov ebx, \e
    mov ecx, \e
    mov edx, \e
    ror ebx, 6
    ror ecx, 11
    ror edx, 25
    xor ebx, ecx
    xor ebx, edx
    add \h, ebx
    add \d, \h
    mov ebx, \a
    mov ecx, \a
    and ebx, \b
    or ecx, \b
    and ecx, \c
    or ebx, ecx
    add \h, ebx
    mov ebx, \a
    mov ecx, \a
    mov edx, \a
    ror ebx, 2
    ror ecx, 13
    ror edx, 22
    xor ebx, ecx
    xor ebx, edx
    add \h, ebx
.endm

.macro SCALAR_OCTET base, expand
    SCALAR_ROUND r8d,  r9d,  r10d, r11d, r12d, r13d, r14d, r15d, \base + 0, \expand
    SCALAR_ROUND r15d, r8d,  r9d,  r10d, r11d, r12d, r13d, r14d, \base + 1, \expand
    SCALAR_ROUND r14d, r15d, r8d,  r9d,  r10d, r11d, r12d, r13d, \base + 2, \expand
    SCALAR_ROUND r13d, r14d, r15d, r8d,  r9d,  r10d, r11d, r12d, \base + 3, \expand
    SCALAR_ROUND r12d, r13d, r14d, r15d, r8d,  r9d,  r10d, r11d, \base + 4, \expand
    SCALAR_ROUND r11d, r12d, r13d, r14d, r15d, r8d,  r9d,  r10d, \base + 5, \expand
    SCALAR_ROUND r10d, r11d, r12d, r13d, r14d, r15d, r8d,  r9d,  \base + 6, \expand
    SCALAR_ROUND r9d,  r10d, r11d, r12d, r13d, r14d, r15d, r8d,  \base + 7, \expand
.endm

    .p2align 5
    .type sha256_blocks_scalar, @function
sha256_blocks_scalar:
    test rdx, rdx
    jz .Lsc_done
    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15
    sub rsp, 88                  # [0..63]: W[0..15], [64]: blocks, [72]: state
    mov [rsp + 64], rdx
    mov [rsp + 72], rdi
    lea rbp, [rip + K_SHA256]

    mov r8d,  [rdi + 0]
    mov r9d,  [rdi + 4]
    mov r10d, [rdi + 8]
    mov r11d, [rdi + 12]
    mov r12d, [rdi + 16]
    mov r13d, [rdi + 20]
    mov r14d, [rdi + 24]
    mov r15d, [rdi + 28]

.Lsc_block:
    # Load 16 big-endian message words into W[0..15].
    xor ecx, ecx
1:  mov eax, [rsi + rcx * 4]
    bswap eax
    mov [rsp + rcx * 4], eax
    inc ecx
    cmp ecx, 16
    jb 1b

    SCALAR_OCTET 0,  0
    SCALAR_OCTET 8,  0
    SCALAR_OCTET 16, 1
    SCALAR_OCTET 24, 1
    SCALAR_OCTET 32, 1
    SCALAR_OCTET 40, 1
    SCALAR_OCTET 48, 1
    SCALAR_OCTET 56, 1

    mov rdi, [rsp + 72]
    add r8d,  [rdi + 0]
    add r9d,  [rdi + 4]
    add r10d, [rdi + 8]
    add r11d, [rdi + 12]
    add r12d, [rdi + 16]
    add r13d, [rdi + 20]
    add r14d, [rdi + 24]
    add r15d, [rdi + 28]
    mov [rdi + 0],  r8d
    mov [rdi + 4],  r9d
    mov [rdi + 8],  r10d
    mov [rdi + 12], r11d
    mov [rdi + 16], r12d
    mov [rdi + 20], r13d
    mov [rdi + 24], r14d
    mov [rdi + 28], r15d

    add rsi, 64
    dec qword ptr [rsp + 64]
    jnz .Lsc_block

    add rsp, 88
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx
.Lsc_done:
    ret
    .size sha256_blocks_scalar, . - sha256_blocks_scalar

# -----------------------------------------------------------------------------
# Read-only constants kept inside .text for objcopy -O binary -j .text.
# -----------------------------------------------------------------------------
    .p2align 4
SHUF_MASK:
    .byte 3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12

    .p2align 4
IV_SHA256:
    .long 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a
    .long 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19

    .p2align 4
K_SHA256:
    .long 0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5
    .long 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5
    .long 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3
    .long 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174
    .long 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc
    .long 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da
    .long 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7
    .long 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967
    .long 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13
    .long 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85
    .long 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3
    .long 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070
    .long 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5
    .long 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3
    .long 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208
    .long 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2

prefix:     .ascii "sha256 "
hex_digits: .ascii "0123456789abcdef"
