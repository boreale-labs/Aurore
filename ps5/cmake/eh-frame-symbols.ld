/* SPDX-License-Identifier: Apache-2.0 */
/* The bounds of the unwind tables, which libunwind (built for the SDK's
 * "bare metal" kind of program, as its libcxx.sh has it) reads instead of
 * asking the loader. ps5-pie.ld has the sections, not the symbols; the SDK's
 * own linker script (host/elf_x86_64.x) defines the same four. */
PROVIDE_HIDDEN(__eh_frame_hdr_start = ADDR(.eh_frame_hdr));
PROVIDE_HIDDEN(__eh_frame_hdr_end = ADDR(.eh_frame_hdr) + SIZEOF(.eh_frame_hdr));
PROVIDE_HIDDEN(__eh_frame_start = ADDR(.eh_frame));
PROVIDE_HIDDEN(__eh_frame_end = ADDR(.eh_frame) + SIZEOF(.eh_frame));
