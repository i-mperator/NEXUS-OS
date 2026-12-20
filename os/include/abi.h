#pragma once
/* int 0x80, RAX = number/result, RDI/RSI/RDX = arguments */
#define N_EXIT 1
#define N_WRITE 2
#define N_SLEEP 3
#define N_TICKS 4
#define N_YIELD 5
#define N_PID 6
#define N_INPUT 7
#define N_PUBLISH 8
#define N_RESULT 9
#define N_FRAME 10
#define USER_BASE 0x40000000u
#define USER_END 0x40200000u
#define USER_STACK_PAGES 4
#define USER_HZ 100u
#define FRAME_ADDR 0x40010000
#define FRAME_W 320
#define FRAME_H 192
#define FRAME_SIZE (FRAME_W*FRAME_H)
#define N_SCORE 11
#define SCORE_STEPS 256

/* Interactive surfaces. One 8-bit palette index per pixel, packed rows.
 * N_WINDOW returns zero on a normal open, or -1 on failure. A new
 * Notes preview that opted into a state transfer starts with its next
 * frame index in the high 32 bits and zero input in the low 32 bits.
 * N_PRESENT returns queued input in bits 0..31 and the held direction
 * mask in bits 32..35 for the next update when the window is focused.
 * Bits 36..59 hold eight 3-bit note levels, 60..63 the sixteenth step. */
#define N_WINDOW 12
/* Optional RDX hint. Shorten the audio queue while this surface is
 * actively presenting in the foreground. This does not grant audio. */
#define WINDOW_INSTRUMENT 0x4e584d31
#define N_PRESENT 13
#define N_DIAG 14
#define N_DOCUMENT 15
#define N_OUTPUT 16
#define N_SIGNED 17
/* Synchronous private word exchange. SEND returns 1 on delivery. RECV
 * returns bit 32 and a word on success, its u32 fallback on failure. */
#define N_SEND 18
#define N_RECV 19
#define N_PEER 20
/* Active scene only. CHIME plays an eight-bit chord. PHRASE snapshots
 * sixteen bytes for an explicit user transfer to the music editor. */
#define N_CHIME 21
#define N_PHRASE 22
#define PHRASE_STEPS 16
/* The next N_PRESENT commits indices 0..15 from 16 little-endian RGB words. */
#define N_INKS 23
#define INK_COUNT 16
/* Snapshot bytes for the user. No filesystem operation takes place. */
#define N_OFFER 24
/* Defer the next PRESENT return until input or a foreground transition. */
#define N_WAIT_INPUT 25
/* Only for a compiler with a build grant. N_INPUT maps the root into
 * slot 0. N_MODULE names the quoted slice of a loaded source (RDI/RSI)
 * and the next slot (RDX). Sources are read-only, length delimited.
 * N_DIAG takes the slot in RDX[63:32] and the byte offset in RDX[31:0]. */
#define N_MODULE 26
#define MODULE_BASE 0x40100000u
#define MODULE_STRIDE 12288u
#define MODULE_LIMIT 8
#define MODULE_BYTES 8192u
#define OFFER_SIZE 4096
#define DOCUMENT_SIZE 8192
#define VIEW_W 160
#define VIEW_H 96
#define VIEW_BYTES (VIEW_W*VIEW_H)
#define STATE_ADDR (FRAME_ADDR+16384)
#define STATE_SIZE 4096
#define KEYBIT_LEFT 1
#define KEYBIT_RIGHT 2
#define KEYBIT_UP 4
#define KEYBIT_DOWN 8
#define KEYBIT_ACTION 16
#define KEYBIT_ENTER 32
#define KEYBIT_RESET 64
#define KEYBIT_MOUSE 128
#define KEYBIT_BACKGROUND 0x01000000
#define KEYBIT_NOTE 0x02000000
#define NOTE_SHIFT 26
#define KEYBIT_UNDO 0x20000000
#define KEYBIT_DUPLICATE 0x40000000
/* Distinguish the start of a stroke from its following samples. */
#define KEYBIT_DRAG 0x80000000
