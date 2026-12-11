/*
 * The engine's set for the mini OS on an AVR (avr_main.c): the smallest
 * engine, its tables and the program in flash, read as flash is.
 */
#include <avr/pgmspace.h>

/* No validation, i64 or reference types: what the Uno's budget leaves out. */
#define WM_HAS_VALIDATION 0
#define WM_HAS_I64 0
#define WM_HAS_REF_TYPES 0
/* Small programs, memory in one block, a stack given whole, one copy of each numeric function, a switch. */
#define WM_SMALL_PROGRAMS 1
#define WM_FRAME_SIZE 0
#define WM_STACK_START 0u
#define WM_INLINE_OPS 0
#define WM_COMPUTED_GOTO 0
/* Tables and the program in flash. */
#define WM_ROM PROGMEM
#define WM_ROM8(p) pgm_read_byte(p)
#define WM_ROM32(p) pgm_read_dword(p)
#define WM_RD8(p) pgm_read_byte(p)
