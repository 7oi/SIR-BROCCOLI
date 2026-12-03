/* SHRUB V1.59 on the SMK-37 Elite: trampolines into SHRUB's key path.
 *
 * SHRUB plays its own keys at a fixed velocity of 100 (FM-1 keys have none):
 *   app+0x10560  call 0xE57A(note, on)         local note on/off, once per chord note
 *   app+0xE626   call 0xDFDC(note, 100, 0)     engine note-on inside 0xE57A
 * The panel event that caused it sits in the main loop frame at sp+176
 * (type, id, value); value 2..127 is the played velocity from the Elite.
 * elite_velocity carries it from the first call to the second and is cleared
 * after use, so arpeggiator and sequencer notes keep SHRUB's own 100.
 * (V1.33: 0xCC48, 0xB400, event at sp+160.)
 *
 * SHRUB keeps the keyboard octave (-3..+3) in its main loop frame at sp+116
 * (V1.33 kept it in r6); app+0x108E0 (event pop) records it for the Elite keys
 * outside F3..G5. */
	.section .text.elite_stubs,"ax",@progbits
	.p2align 1

	.globl elite_key_note
elite_key_note:
	r3 = b[sp+178] (u)
	r2 = elite_velocity
	if (r3 < 2) goto 1f
	b[r2+0] = r3
	goto shrub_note
1:
	r3 = 0
	b[r2+0] = r3
	goto shrub_note

	.globl elite_noteon_vel
elite_noteon_vel:
	r3 = elite_velocity
	r3 = b[r3+0] (u)
	if (r3 != 0) goto 2f
	goto shrub_engine_note_on
2:
	r1 = r3
	b[sp+3] = r3              /* MIDI out velocity byte of 0xE57A's message */
	r3 = elite_velocity
	b[r3+0] = r2              /* r2 == 0: third argument of 0xDFDC */
	goto shrub_engine_note_on

/* r0 (the event buffer) is passed on to the pop untouched. */
	.globl elite_pop_hook
elite_pop_hook:
	r2 = [sp+116]
	r3 = elite_octave
	[r3+0] = r2
	goto shrub_event_pop

/* app+0x5AFE: last row callback of SHRUB's boot animation (title + shrub),
 * then the "broccoli" label over the title, then the animation's epilogue. */
	.globl elite_splash_last
elite_splash_last:
	r0 = 0
	r1 = 0
	r2 = 0
	r3 = [r7+4]
	call r3
	call elite_broccoli
	goto shrub_splash_epilogue
