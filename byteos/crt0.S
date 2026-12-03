/* byteos/crt0.S - точка входа .byte-программы в ByteOS.
 *
 * Ядро выкладывает на верх пользовательского стека [argc][argv0..argvN][NULL]
 * и передаёт этот RSP в регистр RSP при старте. Здесь читаем argc/argv,
 * зовём main(argc, argv) и выходим через SYS_EXIT.
 */
    .section .text.startup
    .global _start
    .global __wrap_main
    .extern main
_start:
    xorq %rbp, %rbp
    movq %rsp, %r12          /* блок argc/argv */
    movq (%r12), %rdi        /* argc */
    leaq 8(%r12), %rsi       /* argv */
    call main
    movq %rax, %rbx          /* код выхода */
    movq $1, %rax            /* SYS_EXIT */
    int $0x80
1:  hlt
    jmp 1b
