section .data
    dev_path db "/dev/procname", 0

section .bss
    buf resb 20                 ; Buffer for ASCII conversion
    name_buf resb 17            ; 16 bytes + 1 byte for '\n'
    query_buf resb 20           ; 4 bytes (pid_t) + 16 bytes (comm)

section .text
    global _start

_start:
    ; Open /dev/procname once via sys_openat (257)
    mov rax, 257
    mov rdi, -100               ; AT_FDCWD
    lea rsi, [dev_path]
    xor rdx, rdx                ; O_RDONLY
    syscall

    test rax, rax
    js .done                    ; Exit if /dev/procname cannot be opened
    mov r15, rax                ; Save driver fd in r15

    mov r12, 1                  ; Start checking at PID 1

.pid_loop:
    cmp r12, 4194304            ; Max PID limit on 64-bit Linux (2^22)
    jg .close_dev               ; Stop when we reach the max

    ; 1. Ask kernel if PID in R12 exists: kill(r12, 0)
    mov rax, 62                 ; syscall number for sys_kill
    mov rdi, r12                ; Target PID
    xor rsi, rsi                ; Signal 0 (existence check only, sends no signal)
    syscall

    ; 2. Check kernel response in RAX
    cmp rax, 0                  ; 0 = PID exists and we have permission
    je .print_pid
    cmp rax, -1                 ; -1 (-EPERM) = PID exists, owned by another user/root
    je .print_pid
    jmp .next_pid               ; -3 (-ESRCH) = PID does not exist, skip it

.print_pid:
    ; Put current PID (r12d) into query_buf.pid
    mov dword [query_buf], r12d

    ; Query your driver: ioctl(r15, _IOWR('p', 1, struct proc_query), &query_buf)
    ; _IOWR('p', 1, 20 bytes) = 0xC0147001
    mov rax, 16                 ; sys_ioctl
    mov rdi, r15                ; Driver fd
    mov rsi, 0xC0147001         ; IOCTL_GET_PROC_NAME
    lea rdx, [query_buf]
    syscall

    test rax, rax
    js .next_pid                ; Skip if process exited right before lookup

    ; Copy 16-byte comm from [query_buf + 4] into name_buf
    mov rax, [query_buf + 4]
    mov [name_buf], rax
    mov rax, [query_buf + 12]
    mov [name_buf + 8], rax
    mov byte [name_buf + 16], 0

    ; 3. Convert current PID (R12) to ASCII text
    mov rax, r12                ; Copy PID into RAX for division
    lea rdi, [buf + 19]         ; Start at the end of buffer
    mov byte [rdi], 9           ; Append tab ('\t')
    mov rcx, 10                 ; Base-10 divisor

.convert:
    xor rdx, rdx                ; Clear remainder
    div rcx                     ; RAX = RAX / 10, RDX = remainder
    add dl, '0'                 ; Convert digit to ASCII
    dec rdi                     ; Step backward in buffer
    mov [rdi], dl               ; Store digit
     test rax, rax               ; More digits left?
    jnz .convert

    ; 4. Print the ASCII PID to stdout
    lea rdx, [buf + 20]         ; Calculate string length
    sub rdx, rdi
    mov rsi, rdi                ; Pointer to first digit
    mov rax, 1                  ; sys_write
    mov rdi, 1                  ; stdout
    syscall

    ; Measure length of name_buf
    xor rdx, rdx
.strlen_loop:
    cmp byte [name_buf + rdx], 0
    je .write_name
    inc rdx
    cmp rdx, 16
    jl .strlen_loop

.write_name:
    mov byte [name_buf + rdx], 10 ; Append '\n'
    inc rdx
    mov rax, 1                  ; sys_write
    mov rdi, 1                  ; stdout
    lea rsi, [name_buf]
    syscall

.next_pid:
    inc r12                     ; Move to next PID number
    jmp .pid_loop

.close_dev:
    mov rax, 3                  ; sys_close
    mov rdi, r15
    syscall

.done:
    mov rax, 60                 ; sys_exit
    xor rdi, rdi                ; Exit code 0
    syscall
