.section .rodata
.global sticky_orb_start
.global sticky_orb_end
sticky_orb_start:
.incbin "../docs/images/orb.bmp"
sticky_orb_end:
#if !defined(__XTENSA__)
.section .note.GNU-stack,"",@progbits
#endif
