#!/usr/bin/env python3
"""gen_fast.py: writes core/bfin-fast-gen.c, the block engine's handlers (core/bfin-fast.c).

A handler runs one instruction of a block the way dce_exec (core/bfin-sim.c) runs it, for a fixed length and a
fixed decoder: the same steps before and after, in the same order (but bfplus64_insn = 0, which nothing reads
before interp_insn_bfin sets it again), and the decoder's own call in place of the switch. A specialized handler
also fixes some of the first word's bits: it is chosen only for words w with (w & MASK) == VALUE, and it passes the
decoder (w & ~MASK) | VALUE, which is w itself; the compiler, seeing those bits as constants, folds the decoder's
tests of them away. The decoders are GDB's, unchanged (those used here are marked always_inline in bfin-sim.c).

The table of specializations below names, for each decoder, the field bits it switches on. Nothing here comes
from the firmware: it is the instruction set's encoding, as bfin-sim.c's decoders read it.
"""
import os

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(os.path.dirname(HERE), 'core', 'bfin-fast-gen.c')

# 16-bit decoders: name, the mask of the bits that are fixed per handler, whether it takes pc
SPEC16 = [
    ('CCflag', 0x07c0, False),      # G, opc, I
    ('LDST', 0x0fc0, False),        # Z, aop, W, sz
    ('BRCC', 0x0c00, True),         # B, T
    ('REGMV', 0x0fc0, False),       # gs, gd
    ('COMP3op', 0x0e00, False),     # opc
    ('COMPI2opD', 0x0400, False),   # op
    ('COMPI2opP', 0x0400, False),   # op
    ('LOGI2op', 0x0700, False),     # opc
    ('LDSTii', 0x1c00, False),      # op, W
    ('ALU2op', 0x03c0, False),      # opc
    ('ccMV', 0x01c0, False),        # s, d, T
    ('LDSTpmod', 0x0380, False),    # aop, W
    ('CC2stat', 0x00e0, False),     # op, D
    ('PTR2op', 0x01c0, False),      # opc
    ('UJUMP', 0x0000, True),
    ('CC2dreg', 0x0000, False),
    ('PushPopReg', 0x0000, False),
    ('PushPopMultiple', 0x0000, False),
    ('dagMODim', 0x0000, False),
    ('dagMODik', 0x0000, False),
    ('dspLDST', 0x03e0, False),     # m, aop, W
    ('LDSTiiFP', 0x0208, False),    # grp, W
    ('CaCTRL', 0x0000, False),
]
# 32-bit decoders (not multi-issue): name, the call
SPEC32 = [
    ('LDIMMhalf', 'decode_LDIMMhalf_0 (cpu, iw0, iw1)'),
    ('CALLa', 'decode_CALLa_0 (cpu, iw0, iw1, pc)'),
    ('LDSTidxI', 'decode_LDSTidxI_0 (cpu, iw0, iw1)'),
    ('linkage', 'decode_linkage_0 (cpu, iw0, iw1)'),
    ('dsp32mac', 'decode_dsp32mac_0 (cpu, iw0, iw1)'),
    ('mult32', 'decode_bfplus_mult32 (cpu, iw0, iw1)'),
    ('dsp32mult', 'decode_dsp32mult_0 (cpu, iw0, iw1)'),
    ('addc', 'decode_bfplus_addc (cpu, iw0, iw1)'),
    ('dsp32alu', 'decode_dsp32alu_0 (cpu, iw0, iw1)'),
    ('dsp32shiftimm', 'decode_dsp32shiftimm_0 (cpu, iw0, iw1)'),
]


# 32-bit and multi-issue decoders specialized by bits of their first word, as the 16-bit ones (MASK, contiguous):
# dsp32alu by aopcde, the 32-bit multiply by P, MM and mmod
MASK32 = {'dsp32alu': 0x001f, 'mult32': 0x01f8, 'dsp32shiftimm': 0x001f}


def shift_of(mask):
    return (mask & -mask).bit_length() - 1 if mask else 0


def bits_of(mask):
    return [b for b in range(16) if mask >> b & 1]


def value_of(k, mask):
    """the word's bits under MASK for the k-th handler: k's bits scattered onto MASK's"""
    return sum(((k >> i) & 1) << b for i, b in enumerate(bits_of(mask)))


def index_expr(var, mask):
    """C: the handler's index of a word, MASK's bits gathered"""
    if not mask:
        return '0'
    b = bits_of(mask)
    if b == list(range(b[0], b[0] + len(b))):
        return '(%s >> %d) & %d' % (var, b[0], (1 << len(b)) - 1)
    return '(' + ' | '.join('((%s >> %d) & %d)' % (var, bb - i, 1 << i) for i, bb in enumerate(b)) + ')'


# 32-bit decoders that can open a multi-issue instruction: name, the call (slot 0)
SPEC8 = [
    ('MNOP', ''),
    ('dsp32mac', 'decode_dsp32mac_0 (cpu, iw0, iw1)'),
    ('dsp32alu', 'decode_dsp32alu_0 (cpu, iw0, iw1)'),
    ('mult32', 'decode_bfplus_mult32 (cpu, iw0, iw1)'),
    ('dsp32mult', 'decode_dsp32mult_0 (cpu, iw0, iw1)'),
    ('dsp32shiftimm', 'decode_dsp32shiftimm_0 (cpu, iw0, iw1)'),
    ('dsp32shift', 'decode_dsp32shift_0 (cpu, iw0, iw1)'),
    ('addc', 'decode_bfplus_addc (cpu, iw0, iw1)'),
]


# Multi-issue forms with a handler of their own (fb8x_N): the 32-bit part's decoder with the op fields of both its
# words fixed (name, iw0 mask, iw0 bits, iw1 mask, iw1 bits; 'MNOP' has none) and each slot's specialized decoder
# (SPEC16 name, its variant k; None: the slot is 0, NOP). The handler is FH8_STEPS with that decoder and the two
# slots' fs16 bodies in line, in the same order: no call through f->s1 / f->s2, and the compiler sees the whole
# instruction (the queue of pending writes included). Field masks: dsp32alu aopcde and HL / aop, s, x; mult32 mmod,
# MM, P / w0, op0; dsp32mult mmod, MM, P, w1, op1 / w0, op0; dsp32shiftimm sopcde / sop, HLs. A form is an encoding
# pattern, nothing of a program: the list is the 48 forms that ran most (counted over the instruction forms) in three
# sound states (a sound playing, a busier one, recording to tape): 71 to 79 % of their multi-issue instructions. Any
# other form takes fb8_* as before.
COMBO8 = [
    ('MNOP', 0x0000, 0x0000, 0x0000, 0x0000, ('dspLDST', 8), ('LDST', 0)),
    ('mult32', 0x01f8, 0x0000, 0x3800, 0x0800, ('dagMODik', 0), None),
    ('dsp32alu', 0x003f, 0x0004, 0xf000, 0x2000, ('dspLDST', 0), None),
    ('mult32', 0x01f8, 0x0030, 0x3800, 0x2000, ('dspLDST', 0), None),
    ('dsp32alu', 0x003f, 0x0004, 0xf000, 0x2000, ('dspLDST', 13), None),
    ('MNOP', 0x0000, 0x0000, 0x0000, 0x0000, ('LDSTii', 3), ('LDSTii', 0)),
    ('mult32', 0x01f8, 0x0030, 0x3800, 0x2000, ('LDSTii', 4), None),
    ('mult32', 0x01f8, 0x0070, 0x3800, 0x2000, ('LDST', 4), ('LDSTii', 4)),
    ('dsp32alu', 0x003f, 0x0004, 0xf000, 0x0000, ('LDST', 4), None),
    ('dsp32alu', 0x003f, 0x0004, 0xf000, 0x0000, ('LDSTii', 2), ('LDSTii', 0)),
    ('dsp32alu', 0x003f, 0x0004, 0xf000, 0x2000, ('LDST', 8), None),
    ('dsp32alu', 0x003f, 0x0004, 0xf000, 0x0000, ('LDSTii', 0), ('LDST', 4)),
    ('MNOP', 0x0000, 0x0000, 0x0000, 0x0000, ('LDST', 5), ('LDSTii', 1)),
    ('dsp32alu', 0x003f, 0x0007, 0xf000, 0x4000, ('LDSTii', 0), None),
    ('dsp32mult', 0x01ff, 0x008c, 0x3800, 0x0000, ('LDSTii', 3), None),
    ('dsp32alu', 0x003f, 0x0004, 0xf000, 0x2000, ('LDSTii', 0), None),
    ('dsp32shiftimm', 0x001f, 0x0002, 0xf000, 0x8000, ('LDSTii', 0), None),
    ('MNOP', 0x0000, 0x0000, 0x0000, 0x0000, ('LDSTii', 3), ('LDST', 20)),
    ('mult32', 0x01f8, 0x0030, 0x3800, 0x2000, ('LDSTii', 0), None),
    ('dsp32alu', 0x003f, 0x0004, 0xf000, 0x2000, ('LDSTii', 0), ('LDSTii', 0)),
    ('mult32', 0x01f8, 0x0030, 0x3800, 0x2000, ('LDST', 4), None),
    ('MNOP', 0x0000, 0x0000, 0x0000, 0x0000, ('LDST', 8), ('LDST', 0)),
    ('dsp32alu', 0x003f, 0x0004, 0xf000, 0x6000, ('LDST', 0), None),
    ('MNOP', 0x0000, 0x0000, 0x0000, 0x0000, ('LDST', 4), ('LDSTii', 0)),
    ('dsp32alu', 0x003f, 0x0007, 0xf000, 0x0000, ('LDSTii', 0), None),
    ('dsp32alu', 0x003f, 0x0004, 0xf000, 0x2000, ('LDST', 0), None),
    ('MNOP', 0x0000, 0x0000, 0x0000, 0x0000, ('LDSTiiFP', 1), ('LDST', 8)),
    ('dsp32shiftimm', 0x001f, 0x0002, 0xf000, 0x0000, ('LDST', 0), None),
    ('dsp32alu', 0x003f, 0x0004, 0xf000, 0x2000, ('LDST', 21), None),
    ('dsp32shiftimm', 0x001f, 0x0002, 0xf000, 0x0000, ('dspLDST', 9), None),
    ('MNOP', 0x0000, 0x0000, 0x0000, 0x0000, ('LDSTiiFP', 0), ('LDSTiiFP', 0)),
    ('mult32', 0x01f8, 0x0030, 0x3800, 0x2000, ('LDSTiiFP', 0), None),
    ('dsp32alu', 0x003f, 0x0004, 0xf000, 0x2000, ('LDSTii', 0), ('dspLDST', 0)),
    ('mult32', 0x01f8, 0x0030, 0x3800, 0x2000, ('LDSTii', 4), ('LDST', 4)),
    ('dsp32alu', 0x003f, 0x0004, 0xf000, 0x0000, ('LDST', 21), None),
    ('MNOP', 0x0000, 0x0000, 0x0000, 0x0000, ('LDSTii', 0), ('LDSTii', 0)),
    ('MNOP', 0x0000, 0x0000, 0x0000, 0x0000, ('LDSTiiFP', 2), ('LDSTii', 0)),
    ('dsp32alu', 0x003f, 0x0004, 0xf000, 0x0000, ('LDSTii', 0), None),
    ('dsp32alu', 0x003f, 0x0004, 0xf000, 0x4000, ('dspLDST', 0), ('dspLDST', 13)),
    ('MNOP', 0x0000, 0x0000, 0x0000, 0x0000, ('LDSTpmod', 3), ('LDSTii', 0)),
    ('MNOP', 0x0000, 0x0000, 0x0000, 0x0000, ('LDSTiiFP', 1), ('LDSTiiFP', 0)),
    ('dsp32alu', 0x003f, 0x0007, 0xf000, 0x0000, ('LDST', 0), None),
    ('dsp32shiftimm', 0x001f, 0x0002, 0xf000, 0xc000, ('LDST', 32), None),
    ('dsp32mult', 0x01ff, 0x0044, 0x3800, 0x0000, ('LDST', 8), None),
    ('mult32', 0x01f8, 0x0030, 0x3800, 0x2000, ('LDST', 8), None),
    ('dsp32alu', 0x003f, 0x0004, 0xf000, 0x4000, ('LDSTii', 4), ('LDSTii', 0)),
    ('dsp32alu', 0x003f, 0x0002, 0xf000, 0xa000, ('dspLDST', 16), None),
    ('dsp32alu', 0x003f, 0x0004, 0xf000, 0x0000, ('dspLDST', 16), None),
]
# the decoder code (D_*) of a COMBO8 32-bit part, and the bits of its words that make dis32 pick it, as masks and values
# (for the self-test's random words): dsp32alu 0xc400 (not aopcde 25), mult32 0xc201, dsp32mult 0xc200 (bits 0-1 not
# 01), dsp32shiftimm 0xc680; all with the multi-issue bit (0x0800)
COMBO8_D0 = {'MNOP': ('D_MNOP_OR_MAC', 0xffff, 0xc803, 0xfe00, 0x1800), 'dsp32alu': ('D_dsp32alu', 0xffc0, 0xcc00, 0, 0),
             'mult32': ('D_mult32', 0xfe03, 0xca01, 0, 0), 'dsp32mult': ('D_dsp32mult', 0xfe00, 0xca00, 0, 0),
             'dsp32shiftimm': ('D_dsp32shiftimm', 0xffe0, 0xce80, 0, 0)}

# and of a slot's decoder, as bfin_dispatch_init tests them (an earlier test there can still take the word: the
# self-test draws again)
SLOT_ID = {'LDST': (0xf000, 0x9000), 'LDSTii': (0xe000, 0xa000), 'dspLDST': (0xfc00, 0x9c00), 'LDSTiiFP': (0xfc00, 0xb800),
           'dagMODik': (0xfff0, 0x9f60), 'LDSTpmod': (0xf000, 0x8000), 'dagMODim': (0xff60, 0x9e60)}


# 16-bit decoders that queue a register write even outside a multi-issue instruction (STORE, or dagadd / dagsub,
# which STORE the I register), and the one that reads DISALGNEXCPT's bit: they keep all of dce_exec's steps
QUEUE16 = ('dspLDST', 'LDSTpmod', 'dagMODim', 'dagMODik')
TERM16 = ('UJUMP',)
# a conditional branch goes on in its block when it is not taken (did_jump stays clear: TH_MID), and leaves it with
# all of step_once's steps when it is (TH_LAST); so it does not end a block (fb_ends)
COND16 = ('BRCC',)
# decoders that touch neither memory nor a device: they cannot write a page (its count of writes), latch an
# interrupt (cec_pending) or stop the emulator but by longjmp (stop_flag); their epilogue leaves those tests out
# (TH_MID_PURE). REGMV reaches the system registers through reg_read / reg_write only (the lazy CYCLES sync is
# core state); the DSP decoders, the shifts and the multiplies work on registers alone.
PURE16 = ('CCflag', 'COMP3op', 'COMPI2opD', 'COMPI2opP', 'LOGI2op', 'ALU2op', 'ccMV', 'CC2stat', 'PTR2op', 'CC2dreg',
          'REGMV', 'BRCC')
PURE32 = ('LDIMMhalf', 'dsp32alu', 'dsp32mac', 'mult32', 'dsp32mult', 'addc', 'dsp32shiftimm', 'MNOP', 'dsp32shift')        # 16-bit decoders that end a block (core/bfin-fast.c, fb_ends)
TERM32 = ('CALLa',)


def main():
    o = []
    w = o.append
    w('/* generated by tools/gen_fast.py: the block engine\'s handlers (core/bfin-fast.c). Do not edit. */')
    w('')
    w('#define FH_FLUSH \\')
    w('  for (int i_ = 0; i_ < BFIN_CPU_STATE.n_stores; i_++) \\')
    w('    *BFIN_CPU_STATE.stores[i_].addr = BFIN_CPU_STATE.stores[i_].val;')
    w('/* dce_exec\'s steps for a 16-bit instruction, around one decoder\'s call */')
    w('#define FH16_STEPS(call) \\')
    w('  BFIN_CPU_STATE.n_stores = 0; PARALLEL_GROUP = BFIN_PARALLEL_NONE; DIS_ALGN_EXPT &= ~1; CYCLE_DELAY = 1; \\')
    w('  INSN_LEN = 0; BFIN_CPU_STATE.multi_pc = pc; INSN_LEN = 2; \\')
    w('  call; \\')
    w('  FH_FLUSH \\')
    w('  INSN_LEN = 0; \\')
    w('  return 2;')
    w('/* the lean steps, for a 16-bit decoder that neither queues a write nor reads DISALGNEXCPT\'s bit (QUEUE16 in')
    w('   tools/gen_fast.py): of dce_exec\'s steps only those such a decoder can see. n_stores (no write is queued: no')
    w('   STORE, and with PARALLEL_GROUP NONE the SET_ macros write at once) and the flush; DIS_ALGN_EXPT (read only by')
    w('   dspLDST, whose every path clears it at its own start); INSN_LEN (read only inside instructions whose steps set')
    w('   it first, and by cec_raise for EXCPT\'s exception; between instructions it is 0 as before: every path ends with')
    w('   it 0, and the run loop sets it to 0 after an exception\'s longjmp) are left as they are. --self-test fast runs')
    w('   these from random leftovers of all three. */')
    w('#define FH16_STEPS_LEAN(call) \\')
    w('  PARALLEL_GROUP = BFIN_PARALLEL_NONE; CYCLE_DELAY = 1; BFIN_CPU_STATE.multi_pc = pc; \\')
    w('  call; \\')
    w('  return 2;')
    w('/* and for a 32-bit one (not multi-issue) */')
    w('#define FH32_STEPS(call) \\')
    w('  BFIN_CPU_STATE.n_stores = 0; PARALLEL_GROUP = BFIN_PARALLEL_NONE; DIS_ALGN_EXPT &= ~1; CYCLE_DELAY = 1; \\')
    w('  INSN_LEN = 0; BFIN_CPU_STATE.multi_pc = pc; INSN_LEN = 4; \\')
    w('  call; \\')
    w('  FH_FLUSH \\')
    w('  INSN_LEN = 0; \\')
    w('  return 4;')
    w('/* and for a multi-issue one: slot 0\'s call, then the two 16-bit slots through the decoders the block chose */')
    w('#define FH8_STEPS(call) \\')
    w('  BFIN_CPU_STATE.n_stores = 0; PARALLEL_GROUP = BFIN_PARALLEL_NONE; DIS_ALGN_EXPT &= ~1; CYCLE_DELAY = 1; \\')
    w('  INSN_LEN = 0; BFIN_CPU_STATE.multi_pc = pc; \\')
    w('  PARALLEL_GROUP = BFIN_PARALLEL_GROUP0; INSN_LEN = 8; \\')
    w('  call; \\')
    w('  PARALLEL_GROUP = BFIN_PARALLEL_GROUP1; \\')
    w('  if (f->x.w[2]) { BFIN_CPU_STATE.multi_pc = pc + 4; f->s1 (cpu, f->x.w[2], pc + 4); } \\')
    w('  PARALLEL_GROUP = BFIN_PARALLEL_GROUP2; \\')
    w('  if (f->x.w[3]) { BFIN_CPU_STATE.multi_pc = pc + 6; f->s2 (cpu, f->x.w[3], pc + 6); } \\')
    w('  FH_FLUSH \\')
    w('  INSN_LEN = 0; \\')
    w('  return 8;')
    w('/* and for a multi-issue form of COMBO8 (tools/gen_fast.py): FH8_STEPS with the slots\' decoders in line, s1 and s2')
    w('   each the slot\'s whole step (empty for a slot that is 0, which FH8_STEPS passes by) */')
    w('#define FH8X_STEPS(call, s1, s2) \\')
    w('  BFIN_CPU_STATE.n_stores = 0; PARALLEL_GROUP = BFIN_PARALLEL_NONE; DIS_ALGN_EXPT &= ~1; CYCLE_DELAY = 1; \\')
    w('  INSN_LEN = 0; BFIN_CPU_STATE.multi_pc = pc; \\')
    w('  PARALLEL_GROUP = BFIN_PARALLEL_GROUP0; INSN_LEN = 8; \\')
    w('  call; \\')
    w('  PARALLEL_GROUP = BFIN_PARALLEL_GROUP1; \\')
    w('  s1 \\')
    w('  PARALLEL_GROUP = BFIN_PARALLEL_GROUP2; \\')
    w('  s2 \\')
    w('  FH_FLUSH \\')
    w('  INSN_LEN = 0; \\')
    w('  return 8;')
    w('')
    w('/* each body three times: fb* (the steps, inlined), fh* (a plain call of it, returning the length: the')
    w('   self-test\'s), th* (threaded: the body, then the instruction\'s epilogue and the next instruction\'s handler,')
    w('   TH_MID; or, for a decoder that ends a block, TH_LAST) */')
    for name, mask, takes_pc in SPEC16:
        n = 1 << bin(mask).count('1')
        args = '(cpu, iw0, pc)' if takes_pc else '(cpu, iw0)'
        for k in range(n):
            w('static inline __attribute__((always_inline)) bu32 fb16_%s_%d (SIM_CPU *cpu, const struct fins *f, bu32 pc)' % (name, k))
            w('{ bu16 iw0 = (bu16) ((f->x.w[0] & ~0x%04x) | 0x%04x); %s (decode_%s_0 %s) }' % (mask, value_of(k, mask), 'FH16_STEPS' if name in QUEUE16 else 'FH16_STEPS_LEAN', name, args))
            w('static bu32 fh16_%s_%d (SIM_CPU *cpu, const struct fins *f, bu32 pc) { return fb16_%s_%d (cpu, f, pc); }' % (name, k, name, k))
            if name in COND16:
                w('static int th16_%s_%d (SIM_CPU *cpu, const struct fins *x, bu32 pc)' % (name, k))
                w('{ BFIN_CPU_STATE.did_jump = false; bu32 len = fb16_%s_%d (cpu, x, pc); if (BFIN_CPU_STATE.did_jump) TH_LAST (len); %s (2); }' % (name, k, 'TH_MID_PURE' if name in PURE16 else 'TH_MID'))
            elif name in TERM16:
                w('static int th16_%s_%d (SIM_CPU *cpu, const struct fins *x, bu32 pc)' % (name, k))
                w('{ BFIN_CPU_STATE.did_jump = false; bu32 len = fb16_%s_%d (cpu, x, pc); TH_LAST (len); }' % (name, k))
            else:
                w('static int th16_%s_%d (SIM_CPU *cpu, const struct fins *x, bu32 pc) { fb16_%s_%d (cpu, x, pc); %s (2); }' % (name, k, name, k, 'TH_MID_PURE' if name in PURE16 else 'TH_MID'))
            w('static void fs16_%s_%d (SIM_CPU *cpu, bu16 w, bu32 pc)' % (name, k))
            w('{ bu16 iw0 = (bu16) ((w & ~0x%04x) | 0x%04x); decode_%s_0 %s; }' % (mask, value_of(k, mask), name, args))
        for kind in ('fh', 'th'):
            w('static %s_fn const %s16_%s_tab[%d] = {' % (kind, kind, name, n))
            w('  ' + ', '.join('%s16_%s_%d' % (kind, name, k) for k in range(n)))
            w('};')
        w('static fs_fn const fs16_%s_tab[%d] = {' % (name, n))
        w('  ' + ', '.join('fs16_%s_%d' % (name, k) for k in range(n)))
        w('};')
        w('')
    def variants(name):
        mask = MASK32.get(name, 0)
        n = 1 << bin(mask).count('1')
        sh = shift_of(mask)
        assert mask == ((n - 1) << sh), name
        return mask, n, sh
    for name, call in SPEC32 + [('MNOP', ''), ('dsp32shift', 'decode_dsp32shift_0 (cpu, iw0, iw1)')]:
        mask, n, sh = variants(name)
        for k in range(n):
            v = '%s_%d' % (name, k) if mask else name
            w('static inline __attribute__((always_inline)) bu32 fb32_%s (SIM_CPU *cpu, const struct fins *f, bu32 pc)' % v)
            w('{ bu16 iw0 = (bu16) ((f->x.w[0] & ~0x%04x) | 0x%04x), iw1 = f->x.w[1]; (void) iw0; (void) iw1; FH32_STEPS (%s) }' % (mask, k << sh, call))
            w('static bu32 fh32_%s (SIM_CPU *cpu, const struct fins *f, bu32 pc) { return fb32_%s (cpu, f, pc); }' % (v, v))
            if name in TERM32:
                w('static int th32_%s (SIM_CPU *cpu, const struct fins *x, bu32 pc)' % v)
                w('{ BFIN_CPU_STATE.did_jump = false; bu32 len = fb32_%s (cpu, x, pc); TH_LAST (len); }' % v)
            else:
                w('static int th32_%s (SIM_CPU *cpu, const struct fins *x, bu32 pc) { fb32_%s (cpu, x, pc); %s (4); }' % (v, v, 'TH_MID_PURE' if name in PURE32 else 'TH_MID'))
        if mask:
            for kind in ('fh', 'th'):
                w('static %s_fn const %s32_%s_tab[%d] = { %s };' % (kind, kind, name, n, ', '.join('%s32_%s_%d' % (kind, name, k) for k in range(n))))
    for name, call in SPEC8:
        mask, n, sh = variants(name)
        for k in range(n):
            v = '%s_%d' % (name, k) if mask else name
            w('static inline __attribute__((always_inline)) bu32 fb8_%s (SIM_CPU *cpu, const struct fins *f, bu32 pc)' % v)
            w('{ bu16 iw0 = (bu16) ((f->x.w[0] & ~0x%04x) | 0x%04x), iw1 = f->x.w[1]; (void) iw0; (void) iw1; FH8_STEPS (%s) }' % (mask, k << sh, call))
            w('static bu32 fh8_%s (SIM_CPU *cpu, const struct fins *f, bu32 pc) { return fb8_%s (cpu, f, pc); }' % (v, v))
            w('static int th8_%s (SIM_CPU *cpu, const struct fins *x, bu32 pc) { fb8_%s (cpu, x, pc); TH_MID (8); }' % (v, v))
        if mask:
            for kind in ('fh', 'th'):
                w('static %s_fn const %s8_%s_tab[%d] = { %s };' % (kind, kind, name, n, ', '.join('%s8_%s_%d' % (kind, name, k) for k in range(n))))
    spec16 = {name: (mask, takes_pc) for name, mask, takes_pc in SPEC16}
    calls8 = dict(SPEC8)
    calls8['dsp32mult'] = 'decode_dsp32mult_0_inl (cpu, iw0, iw1)'   # in line here (bfin-sim.c)
    def slot_cond(var, dvar, sl):
        if sl is None:
            return '%s == 0' % var
        name, k = sl
        mask = spec16[name][0]
        return '%s == D_%s && (%s & 0x%04x) == 0x%04x' % (dvar, name, var, mask, value_of(k, mask))
    def slot_step(word, off, sl):
        if sl is None:
            return ''
        name, k = sl
        mask, takes_pc = spec16[name]
        return ('{ BFIN_CPU_STATE.multi_pc = pc + %d; bu16 iw0 = (bu16) ((f->x.w[%d] & ~0x%04x) | 0x%04x); decode_%s_0 %s; }'
                % (off, word, mask, value_of(k, mask), name, '(cpu, iw0, pc + %d)' % off if takes_pc else '(cpu, iw0)'))
    conds = []
    for i, (name, m0, v0, m1, v1, s1, s2) in enumerate(COMBO8):
        assert v0 & ~m0 == 0 and v1 & ~m1 == 0
        call = calls8[name]
        w('static inline __attribute__((always_inline)) bu32 fb8x_%d (SIM_CPU *cpu, const struct fins *f, bu32 pc)' % i)
        w('{ bu16 iw0 = (bu16) ((f->x.w[0] & ~0x%04x) | 0x%04x), iw1 = (bu16) ((f->x.w[1] & ~0x%04x) | 0x%04x); (void) iw0; (void) iw1;'
          % (m0, v0, m1, v1))
        w('  FH8X_STEPS (%s, %s, %s) }' % (call, slot_step(2, 4, s1), slot_step(3, 6, s2)))
        w('static bu32 fh8x_%d (SIM_CPU *cpu, const struct fins *f, bu32 pc) { return fb8x_%d (cpu, f, pc); }' % (i, i))
        w('static int th8x_%d (SIM_CPU *cpu, const struct fins *x, bu32 pc) { fb8x_%d (cpu, x, pc); TH_MID (8); }' % (i, i))
        d0, im0, iv0, im1, iv1 = COMBO8_D0[name]
        c = ['x->d0 == %s' % d0]
        if m0:
            c.append('(x->w[0] & 0x%04x) == 0x%04x' % (m0, v0))
        if name == 'MNOP':
            c.append('(x->w[1] & 0xfe00) == 0x1800')
        if m1:
            c.append('(x->w[1] & 0x%04x) == 0x%04x' % (m1, v1))
        c.append(slot_cond('x->w[2]', 'x->d1', s1))
        c.append(slot_cond('x->w[3]', 'x->d2', s2))
        conds.append(' && '.join(c))
    for kind in ('fh', 'th'):
        w('static %s_fn const %s8x_tab[%d] = { %s };' % (kind, kind, len(COMBO8), ', '.join('%s8x_%d' % (kind, i) for i in range(len(COMBO8)))))
    w('/* the COMBO8 form of a multi-issue instruction (x->len 8, as dce_decode made it), -1 for none */')
    w('static int')
    w('c8_find (const struct dce_x *x)')
    w('{')
    for i, c in enumerate(conds):
        w('  if (%s)' % c)
        w('    return %d;' % i)
    w('  return -1;')
    w('}')
    w('/* for the self-test: each COMBO8 form\'s fixed bits of the four words (the decoders\' own and the fields), as masks')
    w('   and values */')
    w('#define C8_N %d' % len(COMBO8))
    w('static const bu16 c8_bits[C8_N][8] = {')
    for (name, m0, v0, m1, v1, s1, s2) in COMBO8:
        d0, im0, iv0, im1, iv1 = COMBO8_D0[name]
        ws = [(im0 | m0, iv0 | v0), (im1 | m1, iv1 | v1)]
        for sl in (s1, s2):
            if sl is None:
                ws.append((0xffff, 0))
            else:
                mask = spec16[sl[0]][0]
                im, iv = SLOT_ID[sl[0]]
                ws.append((mask | im, value_of(sl[1], mask) | iv))
        w('  { %s },' % ', '.join('0x%04x, 0x%04x' % mv for mv in ws))
    w('};')
    w('')
    w('/* the decoder of a 16-bit word in a slot of a multi-issue instruction: dispatch16\'s choice, specialized */')
    w('static void fs_generic (SIM_CPU *cpu, bu16 w, bu32 pc) { dispatch16 (cpu, dis16[w], w, pc); }')
    w('static fs_fn')
    w('fs_pick (int d, bu16 w)')
    w('{')
    w('  switch (d)')
    w('    {')
    for name, mask, takes_pc in SPEC16:
        w('    case D_%s: return fs16_%s_tab[%s];' % (name, name, index_expr('w', mask)))
    w('    }')
    w('  return fs_generic;')
    w('}')
    w('')
    for kind, generic in (('fh', 'fh_generic'), ('th', 'th_generic_mid')):
        w('/* the %s handler for a decoded instruction: a specialized one when there is one, else %s */' % ('plain' if kind == 'fh' else 'threaded', generic))
        w('static %s_fn' % kind)
        w('%s_pick (const struct dce_x *x)' % kind)
        w('{')
        w('  if (x->len == 2)')
        w('    switch (x->d0)')
        w('      {')
        for name, mask, takes_pc in SPEC16:
            w('      case D_%s: return %s16_%s_tab[%s];' % (name, kind, name, index_expr('x->w[0]', mask)))
        w('      }')
        w('  if (x->len == 4)')
        w('    switch (x->d0)')
        w('      {')
        for name, call in SPEC32:
            if name in MASK32:
                m = MASK32[name]
                w('      case D_%s: return %s32_%s_tab[(x->w[0] >> %d) & %d];' % (name, kind, name, shift_of(m), (m >> shift_of(m))))
            else:
                w('      case D_%s: return %s32_%s;' % (name, kind, name))
        w('      case D_MNOP_OR_MAC: return (x->w[1] & 0xfe00) == 0x1800 ? %s32_MNOP : %s32_dsp32mac;' % (kind, kind))
        w('      case D_SHIFT_OR_ILL: return (x->w[1] & 0x01c0) == 0 ? %s32_dsp32shift : %s;' % (kind, generic))
        w('      }')
        w('  if (x->len == 8)')
        w('    {')
        w('      int c = c8_find (x);')
        w('      if (c >= 0)')
        w('        return %s8x_tab[c];' % kind)
        w('    }')
        w('  if (x->len == 8)')
        w('    switch (x->d0)')
        w('      {')
        for name, call in SPEC8:
            if name in ('MNOP', 'dsp32shift'):
                continue
            if name in MASK32:
                m = MASK32[name]
                w('      case D_%s: return %s8_%s_tab[(x->w[0] >> %d) & %d];' % (name, kind, name, shift_of(m), (m >> shift_of(m))))
            else:
                w('      case D_%s: return %s8_%s;' % (name, kind, name))
        w('      case D_MNOP_OR_MAC: return (x->w[1] & 0xfe00) == 0x1800 ? %s8_MNOP : %s8_dsp32mac;' % (kind, kind))
        w('      case D_SHIFT_OR_ILL: return (x->w[1] & 0x01c0) == 0 ? %s8_dsp32shift : %s;' % (kind, generic))
        w('      }')
        w('  return %s;' % generic)
        w('}')
        w('')
    with open(OUT, 'w') as f:
        f.write('\n'.join(o) + '\n')
    print('wrote', OUT, len(o), 'lines')


if __name__ == '__main__':
    main()
