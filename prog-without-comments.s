default rel
section .text
bits 64
global _start
_start:
mov rbp, strict qword vars
main:
    mov qword [rbp], 0
    cmp.191.12:
    cmp qword [rbp], 0
    sete r15b
    bool.191.12.end:
    func.assert..191.5:
        if.39.24.191.5:
        cmp.39.27.191.5:
        je if.39.24.191.5.end
        if.39.24.191.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.191.5.end:
    func.assert..191.5.end:
    mov qword [rbp], -1
    cmp.194.12:
    cmp qword [rbp], -1
    sete r15b
    bool.194.12.end:
    func.assert..194.5:
        if.39.24.194.5:
        cmp.39.27.194.5:
        je if.39.24.194.5.end
        if.39.24.194.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.194.5.end:
    func.assert..194.5.end:
        func.assert..200.9:
            if.39.24.200.9:
            cmp.39.27.200.9:
            if.39.24.200.9.end:
        func.assert..200.9.end:
    func.assert..203.5:
        if.39.24.203.5:
        cmp.39.27.203.5:
        if.39.24.203.5.end:
    func.assert..203.5.end:
    cmp.205.12:
    cmp qword [rbp - 320], 1
    sete r15b
    jne bool.205.12.end
    cmp.205.29:
    cmp qword [rbp - 296], 0
    sete r15b
    bool.205.12.end:
    func.assert..205.5:
        if.39.24.205.5:
        cmp.39.27.205.5:
        test r15b, r15b
        jne if.39.24.205.5.end
        if.39.24.205.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.205.5.end:
    func.assert..205.5.end:
    cmp.206.12:
    cmp byte [rbp - 160], 3
    sete r15b
    jne bool.206.12.end
    cmp.206.30:
    cmp byte [rbp - 157], 122
    sete r15b
    bool.206.12.end:
    func.assert..206.5:
        if.39.24.206.5:
        cmp.39.27.206.5:
        test r15b, r15b
        jne if.39.24.206.5.end
        if.39.24.206.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.206.5.end:
    func.assert..206.5.end:
    mov qword [rbp + 8], 7
    cmp.209.12:
        mov r14, qword [rbp + 8]
        and r14, 3
    cmp r14, 3
    sete r15b
    bool.209.12.end:
    func.assert..209.5:
        if.39.24.209.5:
        cmp.39.27.209.5:
        je if.39.24.209.5.end
        if.39.24.209.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.209.5.end:
    func.assert..209.5.end:
    cmp.210.12:
        mov r14, qword [rbp + 8]
        or r14, 8
    cmp r14, 15
    sete r15b
    bool.210.12.end:
    func.assert..210.5:
        if.39.24.210.5:
        cmp.39.27.210.5:
        je if.39.24.210.5.end
        if.39.24.210.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.210.5.end:
    func.assert..210.5.end:
    cmp.211.12:
        mov r14, qword [rbp + 8]
        xor r14, 1
    cmp r14, 6
    sete r15b
    bool.211.12.end:
    func.assert..211.5:
        if.39.24.211.5:
        cmp.39.27.211.5:
        je if.39.24.211.5.end
        if.39.24.211.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.211.5.end:
    func.assert..211.5.end:
    cmp.212.12:
        mov r14, qword [rbp + 8]
        sal r14, 2
    cmp r14, 28
    sete r15b
    bool.212.12.end:
    func.assert..212.5:
        if.39.24.212.5:
        cmp.39.27.212.5:
        je if.39.24.212.5.end
        if.39.24.212.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.212.5.end:
    func.assert..212.5.end:
    cmp.213.12:
        mov r14, qword [rbp + 8]
        neg r14
        jo baz_overflow_line_213
        sar r14, 1
    cmp r14, -4
    sete r15b
    bool.213.12.end:
    func.assert..213.5:
        if.39.24.213.5:
        cmp.39.27.213.5:
        je if.39.24.213.5.end
        if.39.24.213.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.213.5.end:
    func.assert..213.5.end:
    cmp.216.12:
        mov r14, qword [rbp + 8]
        mov r13, qword [rbp + 8]
        sal r13, 1
        add r14, r13
        jo baz_overflow_line_216
    cmp r14, 21
    sete r15b
    bool.216.12.end:
    func.assert..216.5:
        if.39.24.216.5:
        cmp.39.27.216.5:
        je if.39.24.216.5.end
        if.39.24.216.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.216.5.end:
    func.assert..216.5.end:
    cmp.217.12:
        mov r14, qword [rbp + 8]
        add r14, qword [rbp + 8]
        jo baz_overflow_line_217
        sal r14, 1
    cmp r14, 28
    sete r15b
    bool.217.12.end:
    func.assert..217.5:
        if.39.24.217.5:
        cmp.39.27.217.5:
        je if.39.24.217.5.end
        if.39.24.217.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.217.5.end:
    func.assert..217.5.end:
    cmp.222.12:
    cmp qword [rbp + 8], 0
    setne r15b
    je bool.222.12.end
    cmp.222.23:
    cmp.222.24:
    cmp qword [rbp + 8], 7
    setge r15b
    jge bool.222.12.end
    cmp.222.34:
    cmp qword [rbp + 8], 0
    setl r15b
    bool.222.12.end:
    func.assert..222.5:
        if.39.24.222.5:
        cmp.39.27.222.5:
        test r15b, r15b
        jne if.39.24.222.5.end
        if.39.24.222.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.222.5.end:
    func.assert..222.5.end:
    mov byte [rbp + 16], 100
    mov r15b, byte [rbp + 16]
    add r15b, byte [rbp + 16]
    mov byte [rbp + 16], r15b
    cmp.227.12:
    cmp byte [rbp + 16], -56
    sete r15b
    bool.227.12.end:
    func.assert..227.5:
        if.39.24.227.5:
        cmp.39.27.227.5:
        je if.39.24.227.5.end
        if.39.24.227.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.227.5.end:
    func.assert..227.5.end:
    movsx r15w, byte [rbp + 16]
    movsx r15, r15w
    mov qword [rbp + 24], r15
    cmp.232.12:
    cmp qword [rbp + 24], -56
    sete r15b
    bool.232.12.end:
    func.assert..232.5:
        if.39.24.232.5:
        cmp.39.27.232.5:
        je if.39.24.232.5.end
        if.39.24.232.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.232.5.end:
    func.assert..232.5.end:
    mov qword [rbp + 32], 65
    cmp.240.12:
    cmp qword [rbp + 32], 65
    sete r15b
    bool.240.12.end:
    func.assert..240.5:
        if.39.24.240.5:
        cmp.39.27.240.5:
        je if.39.24.240.5.end
        if.39.24.240.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.240.5.end:
    func.assert..240.5.end:
    mov qword [rbp + 40], 0
    mov qword [rbp + 48], 0
    mov qword [rbp + 56], 1
    mov r15, qword [rbp + 56]
    cmp r15, 4
    jae baz_bounds_line_246
    mov dword [rbp + r15 * 4 + 40], 2
    mov r15, qword [rbp + 56]
    inc r15
    jo baz_overflow_line_247
    cmp r15, 4
    jae baz_bounds_line_247
    mov r14, qword [rbp + 56]
    cmp r14, 4
    jae baz_bounds_line_247
    mov r14d, dword [rbp + r14 * 4 + 40]
    mov dword [rbp + r15 * 4 + 40], r14d
    cmp.248.12:
    cmp dword [rbp + 44], 2
    sete r15b
    bool.248.12.end:
    func.assert..248.5:
        if.39.24.248.5:
        cmp.39.27.248.5:
        je if.39.24.248.5.end
        if.39.24.248.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.248.5.end:
    func.assert..248.5.end:
    cmp.249.12:
    cmp dword [rbp + 48], 2
    sete r15b
    bool.249.12.end:
    func.assert..249.5:
        if.39.24.249.5:
        cmp.39.27.249.5:
        je if.39.24.249.5.end
        if.39.24.249.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.249.5.end:
    func.assert..249.5.end:
    mov r15, qword [rbp + 48]
    mov qword [rbp + 40], r15
    cmp.252.12:
    cmp dword [rbp + 40], 2
    sete r15b
    bool.252.12.end:
    func.assert..252.5:
        if.39.24.252.5:
        cmp.39.27.252.5:
        je if.39.24.252.5.end
        if.39.24.252.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.252.5.end:
    func.assert..252.5.end:
    mov qword [rbp + 64], 0
    mov qword [rbp + 72], 0
    mov qword [rbp + 80], 0
    mov qword [rbp + 88], 0
    mov r15, qword [rbp + 40]
    mov qword [rbp + 64], r15
    mov r15, qword [rbp + 48]
    mov qword [rbp + 72], r15
    lea rsi, [rbp + 44]
    lea rdi, [rbp + 68]
    cmpsq
    jne .Lbaz_equal.0
    cmpsd
    .Lbaz_equal.0:
    sete byte [rbp + 96]
    func.assert..260.5:
        if.39.24.260.5:
        cmp.39.27.260.5:
        je if.39.24.260.5.end
        if.39.24.260.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.260.5.end:
    func.assert..260.5.end:
    mov dword [rbp + 72], -1
    cmp.263.12:
        lea rsi, [rbp + 40]
        lea rdi, [rbp + 64]
        cmpsq
        jne .Lbaz_equal.1
        cmpsq
        .Lbaz_equal.1:
        sete r15b
    test r15b, r15b
    sete r15b
    bool.263.12.end:
    func.assert..263.5:
        if.39.24.263.5:
        cmp.39.27.263.5:
        je if.39.24.263.5.end
        if.39.24.263.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.263.5.end:
    func.assert..263.5.end:
    mov r15, qword [rbp + 40]
    mov qword [rbp + 100], r15
    mov r15, qword [rbp + 48]
    mov qword [rbp + 108], r15
    cmp.266.12:
        lea rsi, [rbp + 40]
        lea rdi, [rbp + 100]
        cmpsq
        jne .Lbaz_equal.2
        cmpsq
        .Lbaz_equal.2:
        sete r15b
    bool.266.12.end:
    func.assert..266.5:
        if.39.24.266.5:
        cmp.39.27.266.5:
        je if.39.24.266.5.end
        if.39.24.266.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.266.5.end:
    func.assert..266.5.end:
    mov qword [rbp + 56], 3
    mov r15, qword [rbp + 56]
    dec r15
    jo baz_overflow_line_273
    cmp r15, 4
    jae baz_bounds_line_273
    func.inv..273.16:
        mov r14d, dword [rbp + r15 * 4 + 40]
        mov dword [rbp + 116], r14d
        not dword [rbp + 116]
    func.inv..273.16.end:
    not dword [rbp + 116]
    mov r15, qword [rbp + 56]
    cmp r15, 4
    jae baz_bounds_line_274
    mov r14d, dword [rbp + 116]
    mov dword [rbp + r15 * 4 + 40], r14d
    cmp.275.12:
    mov r14, qword [rbp + 56]
    cmp r14, 4
    jae baz_bounds_line_275
    cmp dword [rbp + r14 * 4 + 40], 2
    sete r15b
    bool.275.12.end:
    func.assert..275.5:
        if.39.24.275.5:
        cmp.39.27.275.5:
        je if.39.24.275.5.end
        if.39.24.275.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.275.5.end:
    func.assert..275.5.end:
    func.faz..277.5:
        mov dword [rbp + 44], 254
    func.faz..277.5.end:
    cmp.278.12:
    cmp dword [rbp + 44], 254
    sete r15b
    bool.278.12.end:
    func.assert..278.5:
        if.39.24.278.5:
        cmp.39.27.278.5:
        je if.39.24.278.5.end
        if.39.24.278.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.278.5.end:
    func.assert..278.5.end:
    mov qword [rbp + 120], 3
    mov qword [rbp + 128], 5
    lea r15, [rbp + 120]
    xor r14d, r14d
    foo.281.5:
        add qword [r15], r14
        jo baz_overflow_line_282
        add qword [r15], 2
        jo baz_overflow_line_282
        foo.281.5.continue:
            add r15, 8
            inc r14
            cmp r14, 2
            jne foo.281.5
    foo.281.5.end:
    cmp.284.12:
    cmp qword [rbp + 120], 5
    sete r15b
    bool.284.12.end:
    func.assert..284.5:
        if.39.24.284.5:
        cmp.39.27.284.5:
        je if.39.24.284.5.end
        if.39.24.284.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.284.5.end:
    func.assert..284.5.end:
    cmp.285.12:
    cmp qword [rbp + 128], 8
    sete r15b
    bool.285.12.end:
    func.assert..285.5:
        if.39.24.285.5:
        cmp.39.27.285.5:
        je if.39.24.285.5.end
        if.39.24.285.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.285.5.end:
    func.assert..285.5.end:
    mov qword [rbp + 136], 0
    mov qword [rbp + 144], 0
    func.point.fooz..293.7:
        mov qword [rbp + 136], 2
        mov qword [rbp + 144], 11
    func.point.fooz..293.7.end:
    cmp.296.12:
    cmp qword [rbp + 136], 2
    sete r15b
    bool.296.12.end:
    func.assert..296.5:
        if.39.24.296.5:
        cmp.39.27.296.5:
        je if.39.24.296.5.end
        if.39.24.296.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.296.5.end:
    func.assert..296.5.end:
    cmp.297.12:
    cmp qword [rbp + 144], 11
    sete r15b
    bool.297.12.end:
    func.assert..297.5:
        if.39.24.297.5:
        cmp.39.27.297.5:
        je if.39.24.297.5.end
        if.39.24.297.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.297.5.end:
    func.assert..297.5.end:
    mov r15, qword [rbp + 136]
    mov qword [rbp + 152], r15
    mov r15, qword [rbp + 144]
    mov qword [rbp + 160], r15
    cmp.302.12:
        lea rsi, [rbp + 136]
        lea rdi, [rbp + 152]
        cmpsq
        jne .Lbaz_equal.3
        cmpsq
        .Lbaz_equal.3:
        sete r15b
    bool.302.12.end:
    func.assert..302.5:
        if.39.24.302.5:
        cmp.39.27.302.5:
        je if.39.24.302.5.end
        if.39.24.302.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.302.5.end:
    func.assert..302.5.end:
    mov qword [rbp + 152], 3
    cmp.307.12:
        lea rsi, [rbp + 136]
        lea rdi, [rbp + 152]
        cmpsq
        jne .Lbaz_equal.4
        cmpsq
        .Lbaz_equal.4:
        setne r15b
    bool.307.12.end:
    func.assert..307.5:
        if.39.24.307.5:
        cmp.39.27.307.5:
        jne if.39.24.307.5.end
        if.39.24.307.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.307.5.end:
    func.assert..307.5.end:
    mov qword [rbp + 168], 0
    func.bar..310.5:
        if.61.5.310.5:
        cmp.61.8.310.5:
        cmp qword [rbp + 168], 0
        je func.bar..310.5.end
        if.61.5.310.5.code:
        if.61.5.310.5.end:
        mov qword [rbp + 168], 255
    func.bar..310.5.end:
    cmp.311.12:
    cmp qword [rbp + 168], 0
    sete r15b
    bool.311.12.end:
    func.assert..311.5:
        if.39.24.311.5:
        cmp.39.27.311.5:
        je if.39.24.311.5.end
        if.39.24.311.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.311.5.end:
    func.assert..311.5.end:
    mov qword [rbp + 168], 1
    func.bar..314.5:
        if.61.5.314.5:
        cmp.61.8.314.5:
        cmp qword [rbp + 168], 0
        je func.bar..314.5.end
        if.61.5.314.5.code:
        if.61.5.314.5.end:
        mov qword [rbp + 168], 255
    func.bar..314.5.end:
    cmp.315.12:
    cmp qword [rbp + 168], 255
    sete r15b
    bool.315.12.end:
    func.assert..315.5:
        if.39.24.315.5:
        cmp.39.27.315.5:
        je if.39.24.315.5.end
        if.39.24.315.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.315.5.end:
    func.assert..315.5.end:
    mov qword [rbp + 176], 1
    func.baz..318.13:
        mov r15, qword [rbp + 176]
        imul r15, 2
        jo baz_overflow_line_68
        mov qword [rbp + 184], r15
    func.baz..318.13.end:
    cmp.319.12:
    cmp qword [rbp + 184], 2
    sete r15b
    bool.319.12.end:
    func.assert..319.5:
        if.39.24.319.5:
        cmp.39.27.319.5:
        je if.39.24.319.5.end
        if.39.24.319.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.319.5.end:
    func.assert..319.5.end:
    func.baz..321.9:
        mov qword [rbp + 184], 2
    func.baz..321.9.end:
    cmp.322.12:
    cmp qword [rbp + 184], 2
    sete r15b
    bool.322.12.end:
    func.assert..322.5:
        if.39.24.322.5:
        cmp.39.27.322.5:
        je if.39.24.322.5.end
        if.39.24.322.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.322.5.end:
    func.assert..322.5.end:
    mov qword [rbp + 192], 5
    mov r15, strict qword vars.end - size.func.factorial - 208
    cmp r15, rbp
    jl baz_frame_overflow
    lea r15, [rbp + 200]
    mov qword [rbp + 208], r15
    lea r15, [rbp + 192]
    mov qword [rbp + 216], r15
    lea rbx, [rbp + 208]
    call func.factorial
    cmp.326.12:
    cmp qword [rbp + 200], 120
    sete r15b
    bool.326.12.end:
    func.assert..326.5:
        if.39.24.326.5:
        cmp.39.27.326.5:
        je if.39.24.326.5.end
        if.39.24.326.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.326.5.end:
    func.assert..326.5.end:
    func.baz..328.20:
        mov qword [rbp + 208], 6
    func.baz..328.20.end:
    mov qword [rbp + 216], 0
    cmp.329.12:
    cmp qword [rbp + 208], 6
    sete r15b
    bool.329.12.end:
    func.assert..329.5:
        if.39.24.329.5:
        cmp.39.27.329.5:
        je if.39.24.329.5.end
        if.39.24.329.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.329.5.end:
    func.assert..329.5.end:
    func.point.at..331.14:
        mov qword [rbp + 224], -1
        mov qword [rbp + 232], -2
    func.point.at..331.14.end:
    cmp.335.12:
    cmp qword [rbp + 224], -1
    sete r15b
    bool.335.12.end:
    func.assert..335.5:
        if.39.24.335.5:
        cmp.39.27.335.5:
        je if.39.24.335.5.end
        if.39.24.335.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.335.5.end:
    func.assert..335.5.end:
    cmp.336.12:
    cmp qword [rbp + 232], -2
    sete r15b
    bool.336.12.end:
    func.assert..336.5:
        if.39.24.336.5:
        cmp.39.27.336.5:
        je if.39.24.336.5.end
        if.39.24.336.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.336.5.end:
    func.assert..336.5.end:
    func.point.x..338.8:
        mov qword [rbp + 224], 2
    func.point.x..338.8.end:
    cmp.339.12:
    cmp qword [rbp + 224], 2
    sete r15b
    bool.339.12.end:
    func.assert..339.5:
        if.39.24.339.5:
        cmp.39.27.339.5:
        je if.39.24.339.5.end
        if.39.24.339.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.339.5.end:
    func.assert..339.5.end:
    cmp.340.12:
        func.point.sum..340.15:
            mov r14, qword [rbp + 224]
            add r14, qword [rbp + 232]
            jo baz_overflow_line_56
        func.point.sum..340.15.end:
    test r14, r14
    sete r15b
    bool.340.12.end:
    func.assert..340.5:
        if.39.24.340.5:
        cmp.39.27.340.5:
        je if.39.24.340.5.end
        if.39.24.340.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.340.5.end:
    func.assert..340.5.end:
    mov qword [rbp + 240], 1
    mov qword [rbp + 248], 2
    mov r15, qword [rbp + 240]
    imul r15, 10
    jo baz_overflow_line_345
    mov qword [rbp + 256], r15
    mov r15, qword [rbp + 248]
    mov qword [rbp + 264], r15
    mov dword [rbp + 272], 16711680
    mov dword [rbp + 276], 0
    cmp.346.12:
    cmp qword [rbp + 256], 10
    sete r15b
    bool.346.12.end:
    func.assert..346.5:
        if.39.24.346.5:
        cmp.39.27.346.5:
        je if.39.24.346.5.end
        if.39.24.346.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.346.5.end:
    func.assert..346.5.end:
    cmp.347.12:
    cmp qword [rbp + 264], 2
    sete r15b
    bool.347.12.end:
    func.assert..347.5:
        if.39.24.347.5:
        cmp.39.27.347.5:
        je if.39.24.347.5.end
        if.39.24.347.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.347.5.end:
    func.assert..347.5.end:
    cmp.348.12:
    cmp dword [rbp + 272], 16711680
    sete r15b
    bool.348.12.end:
    func.assert..348.5:
        if.39.24.348.5:
        cmp.39.27.348.5:
        je if.39.24.348.5.end
        if.39.24.348.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.348.5.end:
    func.assert..348.5.end:
    mov r15, qword [rbp + 240]
    mov qword [rbp + 280], r15
    neg qword [rbp + 280]
    jo baz_overflow_line_350
    mov r15, qword [rbp + 248]
    mov qword [rbp + 288], r15
    neg qword [rbp + 288]
    jo baz_overflow_line_350
    mov r15, qword [rbp + 280]
    mov qword [rbp + 256], r15
    mov r15, qword [rbp + 288]
    mov qword [rbp + 264], r15
    cmp.352.12:
    cmp qword [rbp + 256], -1
    sete r15b
    bool.352.12.end:
    func.assert..352.5:
        if.39.24.352.5:
        cmp.39.27.352.5:
        je if.39.24.352.5.end
        if.39.24.352.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.352.5.end:
    func.assert..352.5.end:
    cmp.353.12:
    cmp qword [rbp + 264], -2
    sete r15b
    bool.353.12.end:
    func.assert..353.5:
        if.39.24.353.5:
        cmp.39.27.353.5:
        je if.39.24.353.5.end
        if.39.24.353.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.353.5.end:
    func.assert..353.5.end:
    lea rsi, [rbp + 256]
    lea rdi, [rbp + 296]
    mov rcx, 24
    rep movsb
    cmp.356.12:
    cmp qword [rbp + 296], -1
    sete r15b
    bool.356.12.end:
    func.assert..356.5:
        if.39.24.356.5:
        cmp.39.27.356.5:
        je if.39.24.356.5.end
        if.39.24.356.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.356.5.end:
    func.assert..356.5.end:
    cmp.357.12:
    cmp qword [rbp + 304], -2
    sete r15b
    bool.357.12.end:
    func.assert..357.5:
        if.39.24.357.5:
        cmp.39.27.357.5:
        je if.39.24.357.5.end
        if.39.24.357.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.357.5.end:
    func.assert..357.5.end:
    cmp.358.12:
    cmp dword [rbp + 312], 16711680
    sete r15b
    bool.358.12.end:
    func.assert..358.5:
        if.39.24.358.5:
        cmp.39.27.358.5:
        je if.39.24.358.5.end
        if.39.24.358.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.358.5.end:
    func.assert..358.5.end:
    mov r15, qword [rbp + 240]
    mov qword [rbp + 296], r15
    mov r15, qword [rbp + 248]
    mov qword [rbp + 304], r15
    cmp.361.12:
    cmp qword [rbp + 296], 1
    sete r15b
    bool.361.12.end:
    func.assert..361.5:
        if.39.24.361.5:
        cmp.39.27.361.5:
        je if.39.24.361.5.end
        if.39.24.361.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.361.5.end:
    func.assert..361.5.end:
    mov r15, qword [rbp + 248]
    mov qword [rbp + 296], r15
    mov r15, qword [rbp + 240]
    mov qword [rbp + 304], r15
    cmp.363.12:
    cmp qword [rbp + 296], 2
    sete r15b
    bool.363.12.end:
    func.assert..363.5:
        if.39.24.363.5:
        cmp.39.27.363.5:
        je if.39.24.363.5.end
        if.39.24.363.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.363.5.end:
    func.assert..363.5.end:
    xor al, al
    lea rdi, [rbp + 320]
    mov rcx, 48
    rep stosb
    mov qword [rbp + 328], 73
    cmp.373.12:
    cmp qword [rbp + 328], 73
    sete r15b
    bool.373.12.end:
    func.assert..373.5:
        if.39.24.373.5:
        cmp.39.27.373.5:
        je if.39.24.373.5.end
        if.39.24.373.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.373.5.end:
    func.assert..373.5.end:
    mov dword [rbp + 364], 0
    func.object.at..374.13:
        func.point.at..121.16.374.13:
            mov qword [rbp + 344], 2
            mov qword [rbp + 352], 74
        func.point.at..121.16.374.13.end:
        mov dword [rbp + 360], 16777215
    func.object.at..374.13.end:
    cmp.375.12:
    cmp qword [rbp + 352], 74
    sete r15b
    bool.375.12.end:
    func.assert..375.5:
        if.39.24.375.5:
        cmp.39.27.375.5:
        je if.39.24.375.5.end
        if.39.24.375.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.375.5.end:
    func.assert..375.5.end:
    func.point.fooz..377.15:
        mov qword [rbp + 344], 2
        mov qword [rbp + 352], 11
    func.point.fooz..377.15.end:
    cmp.378.12:
        func.point.sum..378.22:
            mov r14, qword [rbp + 344]
            add r14, qword [rbp + 352]
            jo baz_overflow_line_56
        func.point.sum..378.22.end:
    cmp r14, 13
    sete r15b
    bool.378.12.end:
    func.assert..378.5:
        if.39.24.378.5:
        cmp.39.27.378.5:
        je if.39.24.378.5.end
        if.39.24.378.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.378.5.end:
    func.assert..378.5.end:
    xor al, al
    lea rdi, [rbp + 368]
    mov rcx, 512
    rep stosb
    mov qword [rbp + 440], 65518
    cmp.383.12:
    cmp qword [rbp + 440], 65518
    sete r15b
    bool.383.12.end:
    func.assert..383.5:
        if.39.24.383.5:
        cmp.39.27.383.5:
        je if.39.24.383.5.end
        if.39.24.383.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.383.5.end:
    func.assert..383.5.end:
    lea rsi, [rbp + 432]
    lea rdi, [rbp + 368]
    mov rcx, 64
    rep movsb
    cmp.392.12:
    cmp qword [rbp + 376], 65518
    sete r15b
    bool.392.12.end:
    func.assert..392.5:
        if.39.24.392.5:
        cmp.39.27.392.5:
        je if.39.24.392.5.end
        if.39.24.392.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.392.5.end:
    func.assert..392.5.end:
    lea rsi, [rbp + 368]
    lea rdi, [rbp + 432]
    mov rcx, 8
    repe cmpsq
    sete r15b
    func.assert..393.5:
        if.39.24.393.5:
        cmp.39.27.393.5:
        je if.39.24.393.5.end
        if.39.24.393.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.393.5.end:
    func.assert..393.5.end:
    mov qword [rbp + 880], -1
    mov qword [rbp + 888], 2
    func.assert..400.5:
        if.39.24.400.5:
        cmp.39.27.400.5:
        if.39.24.400.5.end:
    func.assert..400.5.end:
    cmp.401.12:
    cmp qword [rbp + 880], -1
    sete r15b
    bool.401.12.end:
    func.assert..401.5:
        if.39.24.401.5:
        cmp.39.27.401.5:
        je if.39.24.401.5.end
        if.39.24.401.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.401.5.end:
    func.assert..401.5.end:
    cmp.402.12:
    cmp qword [rbp + 888], 2
    sete r15b
    bool.402.12.end:
    func.assert..402.5:
        if.39.24.402.5:
        cmp.39.27.402.5:
        je if.39.24.402.5.end
        if.39.24.402.5.code:
            mov rdi, 1
            jmp baz_exit
        if.39.24.402.5.end:
    func.assert..402.5.end:
    mov qword [rbp + 896], 0
    xor al, al
    lea rdi, [rbp + 904]
    mov rcx, 128
    rep stosb
    func.print..406.5:
        mov rdi, 1
        lea rsi, [rbp - 384]
        mov rdx, 21
        call baz_write
    func.print..406.5.end:
    loop.407.5:
        inc qword [rbp + 896]
        jo baz_overflow_line_408
        mov r15, strict qword vars.end - size.func.print_num - 1032
        cmp r15, rbp
        jl baz_frame_overflow
        lea r15, [rbp + 896]
        mov qword [rbp + 1032], r15
        lea rbx, [rbp + 1032]
        call func.print_num
        func.print..410.9:
            mov rdi, 1
            lea rsi, [rbp - 323]
            mov rdx, 2
            call baz_write
        func.print..410.9.end:
        func.print..411.9:
            mov rdi, 1
            lea rsi, [rbp - 363]
            mov rdx, 12
            call baz_write
        func.print..411.9.end:
        func.str.input..412.12:
            xor edi, edi
            lea rsi, [rbp + 905]
            mov rdx, 127
            call baz_read
            mov qword [rbp + 1032], rax
            mov r15b, byte [rbp + 1032]
            mov byte [rbp + 904], r15b
            dec byte [rbp + 904]
        func.str.input..412.12.end:
        if.414.9:
        cmp.414.12:
        cmp byte [rbp + 904], 0
        jle loop.407.5.end
        if.414.9.code:
        if.414.9.1:
        cmp.416.19:
        cmp byte [rbp + 904], 4
        jg if.414.9.else
        if.414.9.1.code:
            func.print..417.13:
                mov rdi, 1
                lea rsi, [rbp - 351]
                mov rdx, 20
                call baz_write
            func.print..417.13.end:
            jmp loop.407.5
        if.414.9.else:
            func.greet..420.13:
                func.print..101.5.420.13:
                    mov rdi, 1
                    lea rsi, [rbp - 331]
                    mov rdx, 6
                    call baz_write
                func.print..101.5.420.13.end:
                func.str.print..102.10.420.13:
                    mov rdi, 1
                    lea rsi, [rbp + 905]
                    movsx rdx, byte [rbp + 904]
                    cmp rdx, 127
                    ja baz_bounds_line_97
                    call baz_write
                func.str.print..102.10.420.13.end:
                func.print..103.5.420.13:
                    mov rdi, 1
                    lea rsi, [rbp - 325]
                    mov rdx, 1
                    call baz_write
                func.print..103.5.420.13.end:
                func.print..104.5.420.13:
                    mov rdi, 1
                    lea rsi, [rbp - 324]
                    mov rdx, 1
                    call baz_write
                func.print..104.5.420.13.end:
                inc qword [rbp - 16]
                jo baz_overflow_line_105
            func.greet..420.13.end:
        if.414.9.end:
    jmp loop.407.5
    loop.407.5.end:
    func.print..424.5:
        mov rdi, 1
        lea rsi, [rbp - 32]
        mov rdx, 15
        call baz_write
    func.print..424.5.end:
    mov r15, strict qword vars.end - size.func.print_num - 1032
    cmp r15, rbp
    jl baz_frame_overflow
    lea r15, [rbp - 16]
    mov qword [rbp + 1032], r15
    lea rbx, [rbp + 1032]
    call func.print_num
    func.print..426.5:
        mov rdi, 1
        lea rsi, [rbp - 324]
        mov rdx, 1
        call baz_write
    func.print..426.5.end:
    mov dword [rbp + 1032], 543521122
    mov dword [rbp + 1036], 1836020326
    mov dword [rbp + 1040], 2053202464
    mov byte [rbp + 1044], 10
    mov rdi, 1
    lea rsi, [rbp + 1032]
    mov rdx, 3
    call baz_write
    mov rdi, 1
    lea rsi, [rbp + 1032]
    mov rdx, 1
    add rsi, 12
    call baz_write
    xor edi, edi
    jmp baz_exit
func.factorial:
    mov r15, qword [rbx]
    mov qword [r15], 1
    if.179.5:
    cmp.179.8:
    mov r15, qword [rbx + 8]
    cmp qword [r15], 1
    jg if.179.5.end
    if.179.5.code:
        ret
    if.179.5.end:
    mov r15, qword [rbx + 8]
    mov r15, qword [r15]
    mov qword [rbx + 16], r15
    dec qword [rbx + 16]
    jo baz_overflow_line_181
    mov r15, strict qword vars.end - size.func.factorial - 32
    cmp r15, rbx
    jl baz_frame_overflow
    lea r15, [rbx + 24]
    mov qword [rbx + 32], r15
    lea r15, [rbx + 16]
    mov qword [rbx + 40], r15
    push rbx
    lea rbx, [rbx + 32]
    call func.factorial
    pop rbx
    mov r15, qword [rbx]
    mov r13, qword [rbx + 8]
    mov r14, qword [r13]
    imul r14, qword [rbx + 24]
    jo baz_overflow_line_183
    mov qword [r15], r14
    ret
size.func.factorial equ 32
func.print_num:
    mov qword [rbx + 8], 0
    mov qword [rbx + 16], 0
    mov dword [rbx + 24], 0
    mov r15, qword [rbx]
    mov r15, qword [r15]
    mov qword [rbx + 32], r15
    mov byte [rbx + 40], 0
    if.146.5:
    cmp.146.8:
    cmp qword [rbx + 32], 0
    jge if.146.5.end
    if.146.5.code:
        mov byte [rbx + 40], 1
    if.146.5.end:
    if.149.5:
    cmp.149.8:
    cmp qword [rbx + 32], 0
    jle if.149.5.end
    if.149.5.code:
        neg qword [rbx + 32]
        jo baz_overflow_line_150
    if.149.5.end:
    mov qword [rbx + 48], 20
    loop.154.5:
        dec qword [rbx + 48]
        jo baz_overflow_line_155
        mov r15, qword [rbx + 48]
        cmp r15, 20
        jae baz_bounds_line_156
        mov r14, 48
        mov rax, qword [rbx + 32]
        mov r12, 10
        cqo
        idiv r12
        mov r13, rdx
        sub r14, r13
        mov byte [rbx + r15 + 8], r14b
        mov rax, qword [rbx + 32]
        mov r15, 10
        cqo
        idiv r15
        mov qword [rbx + 32], rax
        if.158.9:
        cmp.158.12:
        cmp qword [rbx + 32], 0
        jne loop.154.5
        if.158.9.code:
        if.158.9.end:
    loop.154.5.end:
    if.161.5:
    cmp.161.8:
    cmp byte [rbx + 40], 0
    je if.161.5.end
    if.161.5.code:
        dec qword [rbx + 48]
        jo baz_overflow_line_162
        mov r15, qword [rbx + 48]
        cmp r15, 20
        jae baz_bounds_line_163
        mov byte [rbx + r15 + 8], 45
    if.161.5.end:
    mov qword [rbx + 56], 0
    loop.167.5:
        mov r15, qword [rbx + 56]
        cmp r15, 20
        jae baz_bounds_line_168
        mov r14, qword [rbx + 48]
        cmp r14, 20
        jae baz_bounds_line_168
        mov r14b, byte [rbx + r14 + 8]
        mov byte [rbx + r15 + 8], r14b
        inc qword [rbx + 56]
        jo baz_overflow_line_169
        inc qword [rbx + 48]
        jo baz_overflow_line_170
        if.171.9:
        cmp.171.12:
        cmp qword [rbx + 48], 20
        jne loop.167.5
        if.171.9.code:
        if.171.9.end:
    loop.167.5.end:
    mov rdi, 1
    lea rsi, [rbx + 8]
    mov rdx, qword [rbx + 56]
    cmp rdx, 20
    ja baz_bounds_line_174
    call baz_write
    ret
size.func.print_num equ 64
baz_frame_overflow:
    mov rax, 1
    mov rdi, 2
    lea rsi, [baz_frame_overflow_message]
    mov rdx, 23
    syscall
    mov rdi, 254
    jmp baz_exit
section .rodata
baz_frame_overflow_message:
db `\npanic: frame overflow\n`
section .text
baz_overflow_line_56:
    mov rbp, 56
    jmp baz_overflow_panic_file_0
baz_overflow_line_68:
    mov rbp, 68
    jmp baz_overflow_panic_file_0
baz_overflow_line_105:
    mov rbp, 105
    jmp baz_overflow_panic_file_0
baz_overflow_line_150:
    mov rbp, 150
    jmp baz_overflow_panic_file_0
baz_overflow_line_155:
    mov rbp, 155
    jmp baz_overflow_panic_file_0
baz_overflow_line_162:
    mov rbp, 162
    jmp baz_overflow_panic_file_0
baz_overflow_line_169:
    mov rbp, 169
    jmp baz_overflow_panic_file_0
baz_overflow_line_170:
    mov rbp, 170
    jmp baz_overflow_panic_file_0
baz_overflow_line_181:
    mov rbp, 181
    jmp baz_overflow_panic_file_0
baz_overflow_line_183:
    mov rbp, 183
    jmp baz_overflow_panic_file_0
baz_overflow_line_213:
    mov rbp, 213
    jmp baz_overflow_panic_file_0
baz_overflow_line_216:
    mov rbp, 216
    jmp baz_overflow_panic_file_0
baz_overflow_line_217:
    mov rbp, 217
    jmp baz_overflow_panic_file_0
baz_overflow_line_247:
    mov rbp, 247
    jmp baz_overflow_panic_file_0
baz_overflow_line_273:
    mov rbp, 273
    jmp baz_overflow_panic_file_0
baz_overflow_line_282:
    mov rbp, 282
    jmp baz_overflow_panic_file_0
baz_overflow_line_345:
    mov rbp, 345
    jmp baz_overflow_panic_file_0
baz_overflow_line_350:
    mov rbp, 350
    jmp baz_overflow_panic_file_0
baz_overflow_line_408:
    mov rbp, 408
baz_overflow_panic_file_0:
    mov rax, 1
    mov rdi, 2
    lea rsi, [baz_overflow_panic_file_0_message]
    mov rdx, 29
    syscall
    mov rbx, 249
    jmp baz_report_line
section .rodata
baz_overflow_panic_file_0_message:
db `\npanic: overflow at prog.baz:`
section .text
baz_bounds_line_97:
    mov rbp, 97
    jmp baz_bounds_panic_file_0
baz_bounds_line_156:
    mov rbp, 156
    jmp baz_bounds_panic_file_0
baz_bounds_line_163:
    mov rbp, 163
    jmp baz_bounds_panic_file_0
baz_bounds_line_168:
    mov rbp, 168
    jmp baz_bounds_panic_file_0
baz_bounds_line_174:
    mov rbp, 174
    jmp baz_bounds_panic_file_0
baz_bounds_line_246:
    mov rbp, 246
    jmp baz_bounds_panic_file_0
baz_bounds_line_247:
    mov rbp, 247
    jmp baz_bounds_panic_file_0
baz_bounds_line_273:
    mov rbp, 273
    jmp baz_bounds_panic_file_0
baz_bounds_line_274:
    mov rbp, 274
    jmp baz_bounds_panic_file_0
baz_bounds_line_275:
    mov rbp, 275
baz_bounds_panic_file_0:
    mov rax, 1
    mov rdi, 2
    lea rsi, [baz_bounds_panic_file_0_message]
    mov rdx, 27
    syscall
    mov rbx, 255
section .rodata
baz_bounds_panic_file_0_message:
db `\npanic: bounds at prog.baz:`
section .text
baz_report_line:
    mov rax, rbp
    lea rdi, [rsp - 1]
    mov byte [rdi], 10
    dec rdi
    mov rcx, 10
.convert_loop:
    xor edx, edx
    div rcx
    add dl, '0'
    mov [rdi], dl
    dec rdi
    test rax, rax
    jne .convert_loop
    inc rdi
    mov rax, 1
    mov rsi, rdi
    mov rdx, rsp
    sub rdx, rdi
    mov rdi, 2
    syscall
    mov rdi, rbx
baz_exit:
    mov rax, 60
    syscall
baz_read:
    test rdi, rdi
    jne baz_bad_descriptor
    xor eax, eax
    syscall
    ret
baz_write:
    lea rax, [rdi - 1]
    cmp rax, 2
    jae baz_bad_descriptor
    mov eax, 1
    syscall
    ret
baz_bad_descriptor:
    mov rax, -9
    ret
section .data
align 16
dat:
db `hello world from baz\n`
db `enter name:\n`
db `that is not a name.\n`
db `hello `
db `.`
db `\n`
db `: `
times 1 db 0
dq 1
times 24 db 0
db 3
times 127 db 0
db 3
db `baz`
times 124 db 0
db `names greeted: `
times 1 db 0
dq 0
dat.end:
section .bss.vars nobits alloc write
align 16
vars:
resb 65536
vars.end:
