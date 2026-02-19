ENTRY(_start)

SECTIONS
{
  . = 0x40000000;
  .vectors :
  {
    *(.vectors)
  }

  . = 0x40010000;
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

  . = ALIGN(16);
  __kernel_end = .;

  . = . + 0x8000;
  __svc_stack_top = .;

  . = . + 0x8000;
  __irq_stack_top = .;

  . = . + 0x8000;
  __user_stack_top = .;
}
