/* text_style and mui_style are ints in every file. Both headers used to define the enum when they came first and an int when they came second,
 * and the 3DS compiler (-fshort-enums) makes an enum 1 byte, so a struct holding one was a different size in the files that included mui.h
 * first (optlist: 228 bytes in 26 files, 324 in 10). The host's enums are int-sized, which hid it. abi_a() sees the structs with ui_text.h
 * included first, abi_b() with mui.h first; this runs with -fshort-enums and fails if the two disagree or a style is not 4 bytes. */
#include <stdio.h>
#include <stdlib.h>

unsigned abi_a_optlist(void), abi_b_optlist(void), abi_a_style(void), abi_b_style(void), abi_a_mui(void), abi_b_mui(void);

int main(void)
{
  int bad = 0;
  if (abi_a_optlist() != abi_b_optlist()) { fprintf(stderr, "optlist is %u bytes with ui_text.h first, %u with mui.h first\n", abi_a_optlist(), abi_b_optlist()); bad = 1; }
  if (abi_a_style() != 4 || abi_b_style() != 4) { fprintf(stderr, "text_style is %u / %u bytes (want 4 in both orders)\n", abi_a_style(), abi_b_style()); bad = 1; }
  if (abi_a_mui() != 4 || abi_b_mui() != 4) { fprintf(stderr, "mui_style is %u / %u bytes (want 4 in both orders)\n", abi_a_mui(), abi_b_mui()); bad = 1; }
  if (bad) return 1;
  printf("text_style / mui_style: int in both include orders under -fshort-enums, optlist %u bytes in both; passed\n", abi_a_optlist());
  return 0;
}
