option casemap:none
.code
PUBLIC ds4_stub_begin, ds4_stub_end, ds4_stub_control, ds4_stub_tick, ds4_stub_original
ds4_stub_begin LABEL BYTE
    pushfq
    push rax
    push rcx
    push rdx
    push r8
    push r9
    push r10
    push r11
    push rsi
    push rdi
    push rbx
    sub rsp, 80h
    movdqu xmmword ptr [rsp+20h], xmm0
    movdqu xmmword ptr [rsp+30h], xmm1
    movdqu xmmword ptr [rsp+40h], xmm2
    movdqu xmmword ptr [rsp+50h], xmm3
    movdqu xmmword ptr [rsp+60h], xmm4
    movdqu xmmword ptr [rsp+70h], xmm5
    mov rsi, rcx
    mov rdi, qword ptr [ds4_stub_control]
    test rdi, rdi
    jz restore_state
    cmp dword ptr [rsi+810h], 843c78a4h
    jne restore_state
    cmp dword ptr [rsi+7d0h], 1
    jne restore_state
    cmp qword ptr [rsi+670h], 0
    je restore_state
    cmp dword ptr [rdi+8], 1
    jne restore_state
    cmp dword ptr [rdi+12], 1
    jne restore_state
    cmp dword ptr [rdi+32], 1
    jne restore_state
    cmp qword ptr [rdi+56], 0
    jne restore_state
    cmp dword ptr [rdi+10b04h], 1
    jne restore_state
    call qword ptr [ds4_stub_tick]
    sub rax, qword ptr [rdi+16]
    cmp rax, 250
    ja restore_state
    mov r10, qword ptr [rdi+24]
    mov rbx, r10
    and rbx, 31
    imul rbx, rbx, 840h
    lea rbx, [rdi+rbx+64]
    mov rax, r10
    shl rax, 1
    inc rax
    mov qword ptr [rbx], rax
    mfence
    mov r8, qword ptr [rsi+670h]
    lea rdx, [rbx+8]
    mov ecx, 256
copy_mono:
    mov eax, dword ptr [r8]
    mov dword ptr [rdx], eax
    mov dword ptr [rdx+4], eax
    add r8, 4
    add rdx, 8
    dec ecx
    jnz copy_mono
    mov rax, r10
    shl rax, 1
    add rax, 2
    mov qword ptr [rbx], rax
    inc r10
    mov qword ptr [rdi+24], r10
    inc qword ptr [rdi+40]
    cmp dword ptr [rdi+36], 1
    jne restore_state
    call qword ptr [ds4_stub_tick]
    sub rax, qword ptr [rdi+16]
    cmp rax, 250
    ja restore_state
    cmp dword ptr [rdi+8], 1
    jne restore_state
    cmp dword ptr [rdi+12], 1
    jne restore_state
    cmp dword ptr [rdi+32], 1
    jne restore_state
    cmp qword ptr [rdi+56], 0
    jne restore_state
    cmp dword ptr [rdi+10b04h], 1
    jne restore_state
    mov rdi, qword ptr [rsi+670h]
    xor eax, eax
    mov ecx, 256
    rep stosd
restore_state:
    movdqu xmm0, xmmword ptr [rsp+20h]
    movdqu xmm1, xmmword ptr [rsp+30h]
    movdqu xmm2, xmmword ptr [rsp+40h]
    movdqu xmm3, xmmword ptr [rsp+50h]
    movdqu xmm4, xmmword ptr [rsp+60h]
    movdqu xmm5, xmmword ptr [rsp+70h]
    add rsp, 80h
    pop rbx
    pop rdi
    pop rsi
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdx
    pop rcx
    pop rax
    popfq
    jmp qword ptr [ds4_stub_original]
ALIGN 8
ds4_stub_control dq 0
ds4_stub_tick dq 0
ds4_stub_original dq 0
ds4_stub_end LABEL BYTE
END
