// SRAM monitoring for the ATmega328P (2048 bytes of SRAM).
//
// SRAM layout, low to high addresses:
//
//   0x100 [ .data | .bss ][ heap -> ]      free      [ <- stack ] 0x8FF
//         ^ static (fixed  ^ __heap_start             ^ SP
//           at link time)
//
// What each figure means and how exact it is:
//
//   staticBytes  .data + .bss, fixed at link time. Exact; it is the same
//                number the compiler prints as "Global variables use ...".
//   heapBytes    bytes handed out by malloc (__brkval - __heap_start).
//                Mini-OS never allocates, so this should stay 0.
//   freeNow      gap between the heap top and the stack pointer at the
//                moment of sampling. An ESTIMATE of the free memory: it is
//                taken inside a shallow task, not at the deepest call.
//   stackPeak    deepest stack use since reset, found by "stack painting":
//                at boot, before main(), the free region is filled with a
//                known byte, and a later scan finds how far down the stack
//                ever overwrote it. An ESTIMATE that can only under-report:
//                if a stack frame happened to store the paint value, or
//                reserved space it never wrote, those bytes still look
//                unused. Interrupt handlers use the same stack and are
//                included. Treat it as a lower bound and keep a margin.
//   neverUsed    free bytes the stack has never reached (= headroom left).
#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <stdint.h>

void sysmem_sample(void);  // updates the cached figures (scan takes ~0.3 ms)

uint16_t sysmem_staticBytes(void);
uint16_t sysmem_heapBytes(void);
uint16_t sysmem_freeNow(void);     // cached by sysmem_sample()
uint16_t sysmem_stackPeak(void);   // cached by sysmem_sample()
uint16_t sysmem_neverUsed(void);   // cached by sysmem_sample()
uint32_t sysmem_sampledAtMs(void);
uint16_t sysmem_totalBytes(void);  // 2048 on the Uno
