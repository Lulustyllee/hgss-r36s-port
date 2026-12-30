/*
 * null_read_pc.h - AArch64: survive accesses through a NULL pointer, as the DS does.
 *
 * On the DS the first 32 MB of the address space are ITCM mirrors: reading or
 * writing through a NULL pointer (or a member of one) is silent there, and the
 * game has such bugs that nobody ever noticed. Here the same access is a
 * SIGSEGV. The signal handler decodes the faulting load/store, makes loads
 * return 0, drops stores, applies the base write-back and continues with the
 * next instruction. Everything it does not recognise stays a crash.
 */
#ifndef PHG_NULL_READ_PC_H
#define PHG_NULL_READ_PC_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    bool    load;       /* false: store, nothing to write to rt */
    bool    vec;        /* rt/rt2 are SIMD registers */
    bool    pair;
    bool    writeback;
    uint8_t rt, rt2, rn;
    int32_t offset;     /* added to rn when writeback */
} PcA64Access;

/* false: not a plain load/store (atomics, exclusives, structure loads, anything else) */
__attribute__((unused)) static bool pc_a64_decode(uint32_t in, PcA64Access *a) {
    memset(a, 0, sizeof *a);
    a->rt = in & 31;
    a->rn = (in >> 5) & 31;
    a->vec = (in >> 26) & 1;
    if ((in & 0x3A000000u) == 0x28000000u) {   /* LDP/STP, LDNP/STNP, LDPSW */
        uint32_t opc = in >> 30, mode = (in >> 23) & 3;
        int32_t imm7 = (int32_t)(in << 10) >> 25;
        if (opc == 3) return false;
        a->pair = true;
        a->load = (in >> 22) & 1;
        a->rt2 = (in >> 10) & 31;
        a->writeback = mode & 1;
        a->offset = imm7 * (a->vec ? 4 << opc : (opc == 2 ? 8 : 4));
        return true;
    }
    if ((in & 0x3A000000u) == 0x38000000u) {   /* LDR/STR, one register */
        uint32_t opc = (in >> 22) & 3, size = in >> 30;
        a->load = a->vec ? (opc & 1) != 0 : opc != 0;
        if (!a->vec && size == 3 && opc >= 2) return false;   /* PRFM / unallocated */
        if ((in >> 24) & 1) return true;                      /* unsigned offset */
        if ((in >> 21) & 1) return ((in >> 10) & 3) == 2;     /* register offset; the others are atomics */
        a->writeback = (in >> 10) & 1;                        /* 01 post-index, 11 pre-index */
        a->offset = (int32_t)(in << 11) >> 23;
        return true;
    }
    return false;
}

#if defined(__linux__) && defined(__aarch64__)
#include <ucontext.h>
#include <asm/sigcontext.h>

#define PC_NULL_LIMIT 0x01FF0000u   /* ITCM mirrors; the port maps its DS memory from here on */

/* true: the access was emulated, return from the signal handler to continue */
static bool pc_null_access_skip(uintptr_t addr, void *uctx) {
    mcontext_t *m = &((ucontext_t *)uctx)->uc_mcontext;
    PcA64Access a;
    if (addr >= PC_NULL_LIMIT) return false;
    if (m->pc < 0x10000000u) {          /* the fault is the instruction fetch: NULL function pointer */
        return false;
    }
    if (!pc_a64_decode(*(const uint32_t *)(uintptr_t)m->pc, &a)) return false;
    if (a.load && !a.vec) {
        if (a.rt != 31) m->regs[a.rt] = 0;
        if (a.pair && a.rt2 != 31) m->regs[a.rt2] = 0;
    } else if (a.load) {
        struct _aarch64_ctx *h = (struct _aarch64_ctx *)m->__reserved;
        while (h->magic != 0 && h->magic != FPSIMD_MAGIC) {
            if (h->size == 0) return false;
            h = (struct _aarch64_ctx *)((char *)h + h->size);
        }
        if (h->magic != FPSIMD_MAGIC) return false;
        struct fpsimd_context *f = (struct fpsimd_context *)h;
        f->vregs[a.rt] = 0;
        if (a.pair) f->vregs[a.rt2] = 0;
    }
    if (a.writeback) {
        if (a.rn == 31) m->sp += (int64_t)a.offset;
        else m->regs[a.rn] += (int64_t)a.offset;
    }
    m->pc += 4;
    return true;
}
#endif

#endif
