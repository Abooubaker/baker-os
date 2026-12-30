/* Switch between kernel task stacks while preserving callee-saved registers. */
.section .text
.code64
.global context_switch
context_switch:
    pushq %rbp
    pushq %rbx
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15

    movq %rsp, (%rdi)
    movq %rsi, %rsp

    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %rbx
    popq %rbp
    ret

/*
 * context_switch reaches this label with its ret, so rsp is 16-byte aligned
 * here (rsp % 16 == 0) rather than the usual function-entry value of 8. The
 * call below is what establishes the ABI alignment for scheduler_task_entry,
 * so do not push or call anything before it without re-aligning first.
 */
.global scheduler_task_trampoline
scheduler_task_trampoline:
    xorq %rbp, %rbp
    movq %r12, %rdi
    call scheduler_task_entry
.task_halt:
    cli
    hlt
    jmp .task_halt

.section .note.GNU-stack, "", @progbits
