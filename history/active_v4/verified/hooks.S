.syntax unified
.thumb
.section .skip,"ax"
bl initialize
.section .hook,"ax"
// Immediately after HAL_DCMI_Stop. Original main keeps its locals at r7.
ldrb.w r0,[r7,#373] // HAL_DCMI_Start_DMA status
cmp r0,#0
bne 1f
ldr.w r0,[r7,#356]  // remaining DMA words
cmp r0,#0
bne 1f
bl preview
1: b.w tail
