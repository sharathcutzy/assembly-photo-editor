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
global sepia_row
global threshold_row
global saturation_row
global posterize_row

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

; Sepia uses the conventional RGB matrix at 1/1000 integer precision.
; Keep all three originals until every output channel has been computed.
%macro sepia_channel 4
    imul eax, r10d, %1
    imul edx, r11d, %2
    add eax, edx
    imul edx, r8d, %3
    add eax, edx
    xor edx, edx
    div dword [thousand]
    cmp eax, 255
    jbe %%write
    mov eax, 255
%%write:
    mov [rcx + %4], al
%endmacro

sepia_row:
    mov r9d, edx
    test r9d, r9d
    jz .done
.next:
    movzx r10d, byte [rcx]
    movzx r11d, byte [rcx + 1]
    movzx r8d, byte [rcx + 2]
    sepia_channel 393, 769, 189, 0
    sepia_channel 349, 686, 168, 1
    sepia_channel 272, 534, 131, 2
    add rcx, 3
    dec r9d
    jnz .next
.done:
    ret

; Average >= threshold is equivalent to sum >= 3 * threshold.
threshold_row:
    lea r8d, [r8 + r8 * 2]
    test edx, edx
    jz .done
.next:
    movzx eax, byte [rcx]
    movzx r9d, byte [rcx + 1]
    movzx r10d, byte [rcx + 2]
    add eax, r9d
    add eax, r10d
    cmp eax, r8d
    setae al
    neg al
    mov [rcx], al
    mov [rcx + 1], al
    mov [rcx + 2], al
    add rcx, 3
    dec edx
    jnz .next
.done:
    ret

; Scale each channel's distance from the original pixel's RGB mean.
%macro saturate_channel 1
    movzx eax, byte [rcx + %1]
    sub eax, r10d
    imul eax, r8d
    cdq
    idiv dword [hundred]
    add eax, r10d
    xor edx, edx
    test eax, eax
    cmovs eax, edx
    mov edx, 255
    cmp eax, edx
    cmovg eax, edx
    mov [rcx + %1], al
%endmacro

saturation_row:
    mov r9d, edx
    test r9d, r9d
    jz .done
.next:
    movzx eax, byte [rcx]
    movzx edx, byte [rcx + 1]
    add eax, edx
    movzx edx, byte [rcx + 2]
    add eax, edx
    xor edx, edx
    div dword [three]
    mov r10d, eax
    saturate_channel 0
    saturate_channel 1
    saturate_channel 2
    add rcx, 3
    dec r9d
    jnz .next
.done:
    ret

; Re-map the top n bits to evenly spaced levels over the full 0-255 range.
posterize_row:
    lea r9d, [rdx + rdx * 2]
    test r9d, r9d
    jz .done
    mov r11, rcx
    mov ecx, r8d
    mov r10d, 1
    shl r10d, cl
    dec r10d
    mov ecx, 8
    sub ecx, r8d
.next:
    movzx eax, byte [r11]
    shr eax, cl
    imul eax, eax, 255
    xor edx, edx
    div r10d
    mov [r11], al
    inc r11
    dec r9d
    jnz .next
.done:
    ret

section .rdata align=4
three: dd 3
hundred: dd 100
thousand: dd 1000
