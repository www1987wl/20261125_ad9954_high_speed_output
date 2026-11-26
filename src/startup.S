.syntax unified
.cpu cortex-m3
.thumb

.section .vectors,"a",%progbits
.word __stack_top
.word Reset_Handler
.rept 74
.word Default_Handler
.endr

.section .text.Reset_Handler,"ax",%progbits
.thumb_func
.global Reset_Handler
Reset_Handler:
    cpsid i
    // The smoke image uses no initialized writable data. Clear .bss.
    ldr r0, =__bss_start
    ldr r1, =__bss_end
    movs r2, #0
1:
    cmp r0, r1
    bhs 2f
    str r2, [r0], #4
    b 1b
2:
    bl main
.thumb_func
Default_Handler:
    b Default_Handler

.section .note.GNU-stack,"",%progbits
