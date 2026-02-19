ENTRY(_start)

SECTIONS
{
  . = 0x00000000;
  .vectors :
  {
    *(.vectors)
  }

  . = 0x00010000;
  .text :
  {
    *(.text*)
  }

  .rodata :
  {
    *(.rodata*)
  }

  .data :
  {
    *(.data*)
  }

  .bss :
  {
    *(.bss*)
    *(COMMON)
  }

  . = ALIGN(8);
  __kernel_end = .;

  . = . + 0x4000;
  __svc_stack_top = .;

  . = . + 0x4000;
  __irq_stack_top = .;

  . = . + 0x4000;
  __user_stack_top = .;
}
