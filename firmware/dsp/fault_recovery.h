#ifndef FROST_FAULT_RECOVERY_H
#define FROST_FAULT_RECOVERY_H
/* Numeric-fault recovery (line-test profile; user decision 2026-12-06).
 * A numeric fault (NaN/Inf or a sample beyond +/-16 between stages,
 * engine/effect.h) silences the block and latches FROST_LINE_NUMERIC; the
 * guarded chain has already reset every slot history. Instead of staying
 * silent until reboot, the output resumes after FROST_FAULT_QUIET samples of
 * silence: the latch is cleared and the existing output gain ramp (~372 ms
 * full range, line_output.h) fades audio back in. Stays silent until reboot:
 *  - the FROST_FAULT_LIMIT-th fault within FROST_FAULT_WINDOW samples (a
 *    persistent cause, e.g. an unusable parameter, would only repeat);
 *  - a fault before the output ever opened (the boot rehearsal, fw_prepare:
 *    a failed rehearsal is never hidden).
 * Other latches (route, level, invalid output, overload) keep their own rules.
 * Runs only in blocks that are already shed (silent), from dsp-data flash. */
#define FROST_FAULT_QUIET 2240u   /* samples (35 blocks, ~51 ms) */
#define FROST_FAULT_WINDOW 88200u /* samples (2 s) */
#define FROST_FAULT_LIMIT 3u
typedef struct {
    uint32_t at[FROST_FAULT_LIMIT - 1u]; /* sample clock of the previous faults, newest first */
    uint32_t seen;
    uint32_t since;
    uint32_t events;
    uint32_t recoveries;
    uint32_t latched;
} FrostFaultRecovery;
static FrostFaultRecovery frost_fault_recovery FROST_RAM_TAIL;
/* now: sample clock (fw_process sample_number). Returns 1 when the output was
 * released this block. */
FROST_XCODE_TAIL __attribute__((noinline)) static unsigned frost_fault_recover_step(
    FrostFaultRecovery *f, FrostLineOutput *line, FrostChain *chain, uint32_t now)
{
    unsigned i;
    if (!(line->flags & FROST_LINE_NUMERIC) || f->latched) {
        return 0;
    }
    if (!f->seen) { /* a new fault event */
        ++f->events;
        f->seen = 1;
        f->since = now;
        if (!line->opened) {
            f->latched = 1;
            return 0;
        }
        if (f->events >= FROST_FAULT_LIMIT &&
            (uint32_t)(now - f->at[FROST_FAULT_LIMIT - 2u]) < FROST_FAULT_WINDOW) {
            f->latched = 1;
            return 0;
        }
        for (i = FROST_FAULT_LIMIT - 2u; i > 0; --i) {
            f->at[i] = f->at[i - 1u];
        }
        f->at[0] = now;
        return 0;
    }
    if ((uint32_t)(now - f->since) < FROST_FAULT_QUIET) {
        return 0;
    }
    /* the only history outside the chain's reset */
    frost_global_eq.z[1] = 0.0f;
    frost_global_eq.z[0] = 0.0f;
    chain->faults = 0;
    line->flags &= ~(uint32_t)FROST_LINE_NUMERIC;
    f->seen = 0;
    ++f->recoveries;
    return 1;
}
/* Shed-block entry used by fw_process: silence, then the recovery step. */
FROST_XCODE_TAIL __attribute__((noinline, used)) static void frost_line_shed(float *wet)
{
    unsigned i;
    for (i = 0; i < GP5_BLOCK; ++i) {
        wet[i] = 0.0f;
    }
    (void)frost_fault_recover_step(
        &frost_fault_recovery, &line_output, &frost_chain, sample_number);
}
#endif
