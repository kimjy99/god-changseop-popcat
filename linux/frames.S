.section .rodata
.p2align 4
.globl closed_pixels
closed_pixels: .incbin "closed.rgba"
.p2align 4
.globl open_pixels
open_pixels: .incbin "open.rgba"
.section .note.GNU-stack,"",@progbits
