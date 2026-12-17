bits 64
default rel
section .text

; Windows x64 leaf routines. RCX points to RGB24 bytes and EDX holds
; the pixel count. R8D carries the setting where used. Only volatile
; registers are changed. C skips any padding between rows.
global invert_row
global grayscale_row
global brightness_row
global contrast_row

invert_row:
    lea r8d, [rdx + rdx * 2]
    test r8d, r8d
    jz .done
.next:
    not byte [rcx]
    inc rcx
    dec r8d
    jnz .next
.done:
    ret

grayscale_row:
    mov r9d, edx
    test r9d, r9d
    jz .done
    mov r8d, 3
.next:
    movzx eax, byte [rcx]
    movzx r10d, byte [rcx + 1]
    add eax, r10d
    movzx r10d, byte [rcx + 2]
    add eax, r10d
    xor edx, edx
    div r8d
    mov [rcx], al
    mov [rcx + 1], al
    mov [rcx + 2], al
    add rcx, 3
    dec r9d
    jnz .next
.done:
    ret

; Keep the wider signed result until it has been clamped to a byte.
%macro clamp_channel 0
    xor r10d, r10d
    test eax, eax
    cmovs eax, r10d
    mov r10d, 255
    cmp eax, r10d
    cmovg eax, r10d
%endmacro

brightness_row:
    lea r9d, [rdx + rdx * 2]
    test r9d, r9d
    jz .done
.next:
    movzx eax, byte [rcx]
    add eax, r8d
    clamp_channel
    mov [rcx], al
    inc rcx
    dec r9d
    jnz .next
.done:
    ret

; factor is an integer percentage. IDIV rounds toward zero on either
; side of 128, so 100 percent is the identity for every byte.
contrast_row:
    lea r9d, [rdx + rdx * 2]
    test r9d, r9d
    jz .done
    mov r11d, 100
.next:
    movzx eax, byte [rcx]
    sub eax, 128
    imul eax, r8d
    cdq
    idiv r11d
    add eax, 128
    clamp_channel
    mov [rcx], al
    inc rcx
    dec r9d
    jnz .next
.done:
    ret
