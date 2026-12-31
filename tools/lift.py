"""ARM (A32) -> C lifter for the main library.

Each guest function becomes `void fn_<guestaddr>(CPUState* c)` operating on the CPU state and guest
memory (runtime/cpu_state.h, runtime/lifted_rt.h). Registers and flags live in locals and are
written back at every exit. Every instruction keeps its condition code. Semantics come from the
encoding bits (ARMv7-A ARM pseudocode), not from disassembler text; capstone is used only for the
listing comments.

Code is found by recursive descent from the entry, so literal pools inside a function are never
decoded as instructions. Literal loads from the read-only segment are folded to constants taken
from the *relocated* image (M3: .text contains relocated words).

Anything not lifted exactly raises Unsupported with a short form name; nothing is skipped silently.
Current scope (M4): functions without calls, tail calls, indirect jumps, or NEON.

usage: python tools/lift.py survey             -> liftability over all functions (analysis/lift_survey.txt)
       python tools/lift.py emit <addr|name>   -> print C for one function (guest or ELF address)
"""
import collections
import json
import os
import re
import sys

from capstone import CS_ARCH_ARM, CS_MODE_ARM, Cs

sys.path.insert(0, os.path.dirname(__file__))

IMAGE_BASE = 0x10000          # guest = ELF vaddr + IMAGE_BASE
RX_END = IMAGE_BASE + 0x902744  # end of the read-only (R-X) segment in guest addresses

COND = ["z", "!z", "cf", "!cf", "n", "!n", "v", "!v", "cf && !z", "!cf || z",
        "n == v", "n != v", "!z && n == v", "z || n != v", None]
SHIFT_C = ["lsl_c", "lsr_c", "asr_c", "ror_c"]
SHIFT_R = ["lsl_r", "lsr_r", "asr_r", "ror_r"]


class Unsupported(Exception):
    def __init__(self, form, addr=None):
        super().__init__(form)
        self.form = form
        self.addr = addr


def bits(w, hi, lo):
    return (w >> lo) & ((1 << (hi - lo + 1)) - 1)


def ror32(x, s):
    s &= 31
    return ((x >> s) | (x << (32 - s))) & 0xFFFFFFFF if s else x


def h(v):
    return f"0x{v & 0xFFFFFFFF:x}u"


class Image:
    """Relocated guest image, read from Unicorn after mapping it exactly like the runtime loader."""

    def __init__(self):
        from loader_check import build_unicorn
        from elfmap import MAIN_LIB
        self.uc, _, _, self.imports, _ = build_unicorn(MAIN_LIB)

    def u32(self, a):
        return int.from_bytes(self.uc.mem_read(a, 4), "little")

    def read(self, a, n):
        return bytes(self.uc.mem_read(a, n))


class Ctx:
    """Per-instruction emission context."""

    def __init__(self, fn, addr, w, prev_w):
        self.fn, self.addr, self.w, self.prev_w = fn, addr, w, prev_w
        self.lines = []
        self.succ = []        # successor guest addresses within the function
        self.falls = True     # control can reach addr + 4
        self.calls = []       # (kind, target) for bookkeeping

    def R(self, n):
        if n == 15:
            return h(self.addr + 8)
        return f"r{n}"

    def emit(self, s):
        self.lines.append(s)

    def ret(self, expr):
        self.emit(f"c->r[15] = {expr}; goto L_exit;")

    def direct(self, target, thumb=False):
        """C expression calling the code at a known guest address."""
        mode = "T" if thumb else "A"
        if not self.fn.prog.valid(target, mode):
            self.fn.traps.append((self.addr, "direct call/branch to an address outside .text"))
            return f'guest_trap(c, {h(self.addr)}, "direct call/branch to an address outside .text")'
        self.fn.prog.note_entry(target, mode)
        return fn_name(target, mode) + "(c)"

    def branch(self, target):
        if self.fn.start <= target < self.fn.end:
            self.succ.append(target)
            self.emit(f"goto L_{target:08x};")
            return
        # tail call: the callee returns straight to our caller
        self.calls.append(("tail", target))
        self.emit(f"SYNC_OUT(); {self.direct(target)}; return;")

    def call(self, target, thumb=False):
        ret = (self.addr + 4) & 0xFFFFFFFF
        self.calls.append(("call", target))
        self.emit(f"r14 = {h(ret)}; SYNC_OUT(); {self.direct(target, thumb)}; "
                  f"if (c->r[15] != {h(ret)}) guest_bad_return(c, {h(ret)}, {h(self.addr)}); SYNC_IN();")
        self.noreturn_check(target)

    def noreturn_check(self, target):
        """Calls to imports that never return: stop decoding (the following words are often data)."""
        if self.fn.prog.is_noreturn(target):
            self.emit(f'guest_trap(c, {h(self.addr)}, "returned from a noreturn function");')
            self.falls = False

    def indirect_call(self, expr):
        ret = (self.addr + 4) & 0xFFFFFFFF
        self.calls.append(("icall", None))
        self.emit(f"uint32_t j_ = {expr}; r14 = {h(ret)}; SYNC_OUT(); guest_call(c, j_); "
                  f"if (c->r[15] != {h(ret)}) guest_bad_return(c, {h(ret)}, {h(self.addr)}); SYNC_IN();")

    def indirect_jump(self, expr):
        """Jump to a computed address with the current lr. After `mov lr, pc` this is a call that
        returns to addr + 4 (Wwise uses `mov lr, pc; ldr pc, [..]`); otherwise a tail call."""
        self.calls.append(("ijump", None))
        mov_lr_pc = (self.prev_w is not None and (self.prev_w & 0x0FFFFFFF) == 0x01A0E00F
                     and (self.prev_w >> 28) in (0xE, self.w >> 28))
        self.emit(f"uint32_t j_ = {expr}; SYNC_OUT(); guest_call(c, j_);")
        if mov_lr_pc:
            nxt = (self.addr + 4) & 0xFFFFFFFF
            self.emit(f"if (c->r[15] != {h(nxt)}) guest_bad_return(c, {h(nxt)}, {h(self.addr)}); SYNC_IN();")
            if self.fn.start <= nxt < self.fn.end:
                self.succ.append(nxt)
                self.emit(f"goto L_{nxt:08x};")
            else:
                self.emit(f"SYNC_OUT(); {self.direct(nxt)}; return;")
        else:
            self.emit("return;")
        self.falls = False


# ---------------------------------------------------------------------------------------------
# operand helpers

def shift_imm_pure(cx, rm, typ, imm5):
    x = cx.R(rm)
    if typ == 0:
        return x if imm5 == 0 else f"({x} << {imm5})"
    if typ == 1:
        return "0u" if imm5 == 0 else f"({x} >> {imm5})"
    if typ == 2:
        return f"(uint32_t)((int32_t){x} >> {31 if imm5 == 0 else imm5})"
    if imm5 == 0:
        return f"((cf << 31) | ({x} >> 1))"
    return f"ror_r({x}, {imm5})"


def shift_imm_carry(cx, rm, typ, imm5):
    """Returns (value expr, carry expr) and may emit temporaries."""
    x = cx.R(rm)
    if typ == 0 and imm5 == 0:
        return x, "cf"
    cx.emit("uint32_t sc_;")
    if typ == 3 and imm5 == 0:
        cx.emit(f"uint32_t sv_ = rrx_c({x}, cf, &sc_);")
    else:
        amt = imm5 if imm5 else 32
        cx.emit(f"uint32_t sv_ = {SHIFT_C[typ]}({x}, {amt}, cf, &sc_);")
    return "sv_", "sc_"


def operand2(cx, w, want_carry):
    """Data-processing operand 2. Returns (expr, carry expr or None)."""
    if bits(w, 25, 25):
        imm8, rot = bits(w, 7, 0), bits(w, 11, 8) * 2
        val = ror32(imm8, rot)
        return h(val), ("cf" if rot == 0 else str(val >> 31))
    rm, typ = bits(w, 3, 0), bits(w, 6, 5)
    if bits(w, 4, 4) == 0:
        imm5 = bits(w, 11, 7)
        if want_carry:
            return shift_imm_carry(cx, rm, typ, imm5)
        return shift_imm_pure(cx, rm, typ, imm5), None
    rs = bits(w, 11, 8)
    if 15 in (rm, rs, bits(w, 15, 12), bits(w, 19, 16)):
        raise Unsupported("register-shifted register with pc")
    amt = f"({cx.R(rs)} & 0xffu)"
    if want_carry:
        cx.emit("uint32_t sc_;")
        cx.emit(f"uint32_t sv_ = {SHIFT_C[typ]}({cx.R(rm)}, {amt}, cf, &sc_);")
        return "sv_", "sc_"
    return f"{SHIFT_R[typ]}({cx.R(rm)}, {amt})", None


# ---------------------------------------------------------------------------------------------
# instruction classes

def dp(cx, w):
    op, s = bits(w, 24, 21), bits(w, 20, 20)
    rn, rd = bits(w, 19, 16), bits(w, 15, 12)
    logical = op in (0, 1, 8, 9, 12, 13, 14, 15)
    if rd == 15 and op not in (8, 9, 10, 11):
        if s:
            raise Unsupported("data-processing to pc with S (exception return)")
        if op == 13 and not bits(w, 25, 25) and bits(w, 11, 4) == 0 and bits(w, 3, 0) == 14:
            cx.ret("r14")
            cx.falls = False
            return
        sw = cx.fn.prog.switches.get(cx.addr)
        if sw is not None:
            if not (op == 4 and rn == 15 and not bits(w, 25, 25) and bits(w, 11, 4) == 0x10):
                raise Unsupported("switch table with unexpected form")
            idx = cx.R(bits(w, 3, 0))
            cases = " ".join(f"case {k}: goto L_{t:08x};" for k, t in enumerate(sw))
            cx.succ.extend(sw)
            cx.emit(f"switch ({idx}) {{ {cases} default: guest_trap(c, {h(cx.addr)}, \"switch index out of range\"); }}")
            cx.falls = False
            return
        b, _ = operand2(cx, w, want_carry=False)
        a = cx.R(rn)
        val = {0: f"{a} & {b}", 1: f"{a} ^ {b}", 2: f"{a} - {b}", 3: f"{b} - {a}", 4: f"{a} + {b}",
               5: f"{a} + {b} + cf", 6: f"{a} + ~{b} + cf", 7: f"{b} + ~{a} + cf", 12: f"{a} | {b}",
               13: b, 14: f"{a} & ~{b}", 15: f"~{b}"}[op]
        cx.indirect_jump(val)
        return
    b, carry = operand2(cx, w, want_carry=bool(s and logical))
    a = cx.R(rn)
    res = {0: f"{a} & {b}", 1: f"{a} ^ {b}", 12: f"{a} | {b}", 13: b, 14: f"{a} & ~{b}", 15: f"~{b}",
           8: f"{a} & {b}", 9: f"{a} ^ {b}"}
    if logical:
        cx.emit(f"uint32_t res_ = {res[op]};")
        if s:
            cx.emit("n = res_ >> 31; z = res_ == 0;")
            if carry != "cf":
                cx.emit(f"cf = {carry};")
        if op not in (8, 9):
            cx.emit(f"r{rd} = res_;")
        return
    # arithmetic: (x, y, carry-in)
    arith = {2: (a, f"~{b}", "1"), 3: (b, f"~{a}", "1"), 4: (a, b, "0"), 5: (a, b, "cf"),
             6: (a, f"~{b}", "cf"), 7: (b, f"~{a}", "cf"), 10: (a, f"~{b}", "1"), 11: (a, b, "0")}
    x, y, ci = arith[op]
    if s:
        cx.emit(f"uint32_t res_ = add_c({x}, {y}, {ci}, &n, &z, &cf, &v);")
    else:
        cx.emit(f"uint32_t res_ = {x} + ({y}) + {ci};")
    if op not in (10, 11):
        cx.emit(f"r{rd} = res_;")


def movw_movt(cx, w):
    rd = bits(w, 15, 12)
    imm = (bits(w, 19, 16) << 12) | bits(w, 11, 0)
    if rd == 15:
        raise Unsupported("movw/movt pc")
    if bits(w, 22, 22):
        cx.emit(f"r{rd} = (r{rd} & 0xffffu) | {h(imm << 16)};")
    else:
        cx.emit(f"r{rd} = {h(imm)};")


def fold_literal(cx, addr, size):
    """Constant value for a pc-relative load from the read-only segment, else None."""
    if IMAGE_BASE <= addr and addr + size <= RX_END:
        data = cx.fn.img.read(addr, size)
        return int.from_bytes(data, "little")
    return None


def ldst(cx, w):
    """LDR/STR/LDRB/STRB, immediate or register offset."""
    p, u, bb, wb, l = (bits(w, i, i) for i in (24, 23, 22, 21, 20))
    rn, rt = bits(w, 19, 16), bits(w, 15, 12)
    if p == 0 and wb == 1:
        raise Unsupported("ldrt/strt")
    reg = bits(w, 25, 25)
    if reg:
        rm = bits(w, 3, 0)
        if rm == 15:
            raise Unsupported("ldr/str with pc offset register")
        off = shift_imm_pure(cx, rm, bits(w, 6, 5), bits(w, 11, 7))
    else:
        off = h(bits(w, 11, 0))
    sign = "+" if u else "-"
    writeback = (p == 0) or wb
    if rn == 15 and reg:
        if writeback or not l:
            raise Unsupported("pc-relative register-offset store or writeback")
        if rt == 15:
            cx.indirect_jump(f"ld32({h(cx.addr + 8)} {sign} {off})")
            return
        cx.emit(f"r{rt} = {'ld8' if bb else 'ld32'}({h(cx.addr + 8)} {sign} {off});")
        return
    if rn == 15:
        if writeback:
            raise Unsupported("pc-relative ldr/str with writeback")
        ea = (cx.addr + 8 + (bits(w, 11, 0) if u else -bits(w, 11, 0))) & 0xFFFFFFFF
        if not l:
            raise Unsupported("store pc-relative")
        val = fold_literal(cx, ea, 1 if bb else 4)
        if rt == 15:
            if bb:
                raise Unsupported("ldrb pc")
            cx.indirect_jump(h(val) if val is not None else f"ld32({h(ea)})")
            return
        cx.emit(f"r{rt} = {h(val)};" if val is not None else f"r{rt} = {'ld8' if bb else 'ld32'}({h(ea)});")
        return
    if writeback and (rn == rt):
        raise Unsupported("ldr/str writeback with rn == rt")
    cx.emit(f"uint32_t ea_ = {cx.R(rn)} {sign} {off};")
    addr = "ea_" if p else cx.R(rn)
    if l:
        val = f"ld8({addr})" if bb else f"ld32({addr})"
        if rt == 15:
            if bb:
                raise Unsupported("ldrb pc")
            cx.emit(f"uint32_t t_ = {val};")
            if writeback:
                cx.emit(f"r{rn} = ea_;")
            if rn == 13 and p == 0 and u == 1 and not reg and bits(w, 11, 0) == 4:
                cx.ret("t_")  # pop {pc}
                cx.falls = False
            else:
                cx.indirect_jump("t_")
            return
        cx.emit(f"uint32_t t_ = {val};")
        if writeback:
            cx.emit(f"r{rn} = ea_;")
        cx.emit(f"r{rt} = t_;")
    else:
        if rt == 15:
            raise Unsupported("str pc")
        cx.emit(f"{'st8' if bb else 'st32'}({addr}, {cx.R(rt)});")
        if writeback:
            cx.emit(f"r{rn} = ea_;")


def ldst_extra(cx, w):
    """LDRH/STRH/LDRSB/LDRSH/LDRD/STRD."""
    p, u, imm_form, wb, l = (bits(w, i, i) for i in (24, 23, 22, 21, 20))
    rn, rt, op2 = bits(w, 19, 16), bits(w, 15, 12), bits(w, 6, 5)
    if p == 0 and wb == 1:
        raise Unsupported("ldrht/strht family")
    writeback = (p == 0) or wb
    dual = (not l) and op2 in (2, 3)
    if imm_form:
        offv = (bits(w, 11, 8) << 4) | bits(w, 3, 0)
        off = h(offv)
    else:
        rm = bits(w, 3, 0)
        if rm == 15 or (dual and rm in (rt, rt + 1)):
            raise Unsupported("extra load/store register offset pc or overlap")
        off = f"r{rm}"
    if rt == 15 or (dual and (rt % 2 or rt == 14)):
        raise Unsupported("extra load/store bad rt")
    if writeback and (rn == rt or (dual and rn == rt + 1) or rn == 15):
        raise Unsupported("extra load/store writeback overlap")
    sign = "+" if u else "-"
    if rn == 15:
        if not imm_form:
            raise Unsupported("pc-relative extra load with register")
        ea = (cx.addr + 8 + (offv if u else -offv)) & 0xFFFFFFFF
        cx.emit(f"uint32_t ea_ = {h(ea)};")
    else:
        cx.emit(f"uint32_t ea_ = r{rn} {sign} {off};")
    addr = "ea_" if p else cx.R(rn)
    if op2 == 1:
        if l:
            cx.emit(f"uint32_t t_ = ld16({addr});")
        else:
            cx.emit(f"st16({addr}, r{rt});")
    elif op2 == 2 and l:
        cx.emit(f"uint32_t t_ = (uint32_t)(int32_t)(int8_t)ld8({addr});")
    elif op2 == 3 and l:
        cx.emit(f"uint32_t t_ = (uint32_t)(int32_t)(int16_t)ld16({addr});")
    elif op2 == 2:  # LDRD
        cx.emit(f"uint32_t t_ = ld32({addr}); uint32_t t2_ = ld32({addr} + 4u);")
    else:  # STRD
        cx.emit(f"st32({addr}, r{rt}); st32({addr} + 4u, r{rt + 1});")
    if writeback:
        cx.emit(f"r{rn} = ea_;")
    if l or op2 == 2:
        cx.emit(f"r{rt} = t_;")
        if dual:
            cx.emit(f"r{rt + 1} = t2_;")


def ldm_stm(cx, w):
    p, u, s, wb, l = (bits(w, i, i) for i in (24, 23, 22, 21, 20))
    rn, lst = bits(w, 19, 16), bits(w, 15, 0)
    regs = [i for i in range(16) if lst >> i & 1]
    if s:
        raise Unsupported("ldm/stm user registers or exception return")
    if not regs or rn == 15:
        raise Unsupported("ldm/stm empty list or pc base")
    cnt = len(regs)
    start = {(0, 1): "0u", (1, 1): "4u", (0, 0): f"-{4 * cnt - 4}u", (1, 0): f"-{4 * cnt}u"}[(p, u)]
    cx.emit(f"uint32_t ba_ = r{rn} + {start};")
    step = f"{'+' if u else '-'} {4 * cnt}u"
    if l:
        if wb and rn in regs:
            raise Unsupported("ldm writeback with base in list")
        for i, r in enumerate(regs):
            cx.emit(f"uint32_t t{r}_ = ld32(ba_ + {4 * i}u);")
        if wb:
            cx.emit(f"r{rn} = r{rn} {step};")
        for r in regs:
            if r != 15:
                cx.emit(f"r{r} = t{r}_;")
        if 15 in regs:
            if rn == 13:
                cx.ret("t15_")
                cx.falls = False
            else:
                cx.indirect_jump("t15_")
    else:
        if wb and rn in regs and regs[0] != rn:
            raise Unsupported("stm writeback with base in list not lowest")
        for i, r in enumerate(regs):
            cx.emit(f"st32(ba_ + {4 * i}u, {cx.R(r)});")  # pc stores addr + 8
        if wb:
            cx.emit(f"r{rn} = r{rn} {step};")


def multiply(cx, w):
    op, s = bits(w, 23, 21), bits(w, 20, 20)
    rd, ra, rm, rn = bits(w, 19, 16), bits(w, 15, 12), bits(w, 11, 8), bits(w, 3, 0)
    if 15 in (rd, rm, rn) or (op in (1, 2, 3, 4, 5, 6, 7) and ra == 15):
        raise Unsupported("multiply with pc")
    if op == 0:
        cx.emit(f"uint32_t res_ = r{rn} * r{rm};")
    elif op == 1:
        cx.emit(f"uint32_t res_ = r{rn} * r{rm} + r{ra};")
    elif op == 3 and not s:
        cx.emit(f"uint32_t res_ = r{ra} - r{rn} * r{rm};")
    elif op == 2 and not s:  # UMAAL
        if rd == ra:
            raise Unsupported("umaal rdhi == rdlo")
        cx.emit(f"uint64_t p_ = (uint64_t)r{rn} * r{rm} + r{rd} + r{ra};")
        cx.emit(f"r{ra} = (uint32_t)p_; r{rd} = (uint32_t)(p_ >> 32);")
        return
    elif op >= 4:
        if rd == ra:
            raise Unsupported("long multiply rdhi == rdlo")
        signed, acc = op >= 6, op & 1
        if signed:
            cx.emit(f"int64_t p_ = (int64_t)(int32_t)r{rn} * (int32_t)r{rm};")
        else:
            cx.emit(f"uint64_t p_ = (uint64_t)r{rn} * r{rm};")
        if acc:
            cx.emit(f"p_ += (({'int64_t' if signed else 'uint64_t'})(((uint64_t)r{rd} << 32) | r{ra}));")
        cx.emit(f"r{ra} = (uint32_t)(uint64_t)p_; r{rd} = (uint32_t)((uint64_t)p_ >> 32);")
        if s:
            cx.emit(f"n = r{rd} >> 31; z = (r{rd} | r{ra}) == 0;")
        return
    else:
        raise Unsupported("multiply form")
    if s:
        cx.emit("n = res_ >> 31; z = res_ == 0;")
    cx.emit(f"r{rd} = res_;")


def sync(cx, w):
    op = bits(w, 23, 20)
    rn, rd, rt = bits(w, 19, 16), bits(w, 15, 12), bits(w, 3, 0)
    ld = {0x9: "ldrex32", 0xD: "ldrex8", 0xF: "ldrex16"}
    st = {0x8: "strex32", 0xC: "strex8", 0xE: "strex16"}
    if 15 in (rn, rd):
        raise Unsupported("exclusive with pc")
    # exclusive monitor emulated with a per-thread record + host compare-and-swap (lifted_rt.h)
    if op in ld:
        cx.emit(f"r{rd} = {ld[op]}(r{rn});")
    elif op in st:
        if rt == 15 or rd in (rn, rt):
            raise Unsupported("strex operand overlap")
        cx.emit(f"r{rd} = {st[op]}(r{rn}, r{rt});")
    elif op == 0xB:  # LDREXD Rt, Rt+1, [Rn]
        if rd % 2 or rd == 14:
            raise Unsupported("ldrexd bad rt")
        cx.emit(f"{{ uint64_t x_ = ldrex64(r{rn}); r{rd} = (uint32_t)x_; r{rd + 1} = (uint32_t)(x_ >> 32); }}")
    elif op == 0xA:  # STREXD Rd, Rt, Rt+1, [Rn]
        if rt % 2 or rt == 14 or rd in (rn, rt, rt + 1):
            raise Unsupported("strexd operands")
        cx.emit(f"r{rd} = strex64(r{rn}, ((uint64_t)r{rt + 1} << 32) | r{rt});")
    else:
        raise Unsupported("swp / swpb")


def misc(cx, w):
    op, op2 = bits(w, 22, 21), bits(w, 7, 4)
    rd, rm = bits(w, 15, 12), bits(w, 3, 0)
    if op2 == 0:
        if op in (0, 2):
            if bits(w, 22, 22):
                raise Unsupported("mrs spsr")
            cx.emit(f"r{rd} = (n << 31) | (z << 30) | (cf << 29) | (v << 28) | (q << 27) | (ge << 16);")
            return
        if op == 1:
            mask = bits(w, 19, 18)
            if mask & 2:
                cx.emit(f"n = r{rm} >> 31; z = (r{rm} >> 30) & 1; cf = (r{rm} >> 29) & 1; "
                        f"v = (r{rm} >> 28) & 1; q = (r{rm} >> 27) & 1;")
            if mask & 1:
                cx.emit(f"ge = (r{rm} >> 16) & 0xfu;")
            return
        raise Unsupported("msr cpsr/spsr")
    if op2 == 1 and op == 1:
        if rm == 14:
            cx.ret("r14")
            cx.falls = False
            return
        if rm == 15:
            raise Unsupported("bx pc")
        cx.indirect_jump(f"r{rm}")
        return
    if op2 == 1 and op == 3:
        cx.emit(f"r{rd} = clz32(r{rm});")
        return
    if op2 == 3 and op == 1:
        if rm == 15:
            raise Unsupported("blx pc")
        cx.indirect_call(f"r{rm}")
        return
    if op2 == 5:
        rn = bits(w, 19, 16)
        a, b = f"(int64_t)(int32_t)r{rm}", f"(int64_t)(int32_t)r{rn}"
        if op & 2:
            b = f"(int64_t)(int32_t)ssat(2 * {b}, 32, &q)"
        expr = f"{a} + {b}" if op & 1 == 0 else f"{a} - {b}"
        cx.emit(f"r{rd} = ssat({expr}, 32, &q);")
        return
    if (op2 & 0x9) == 0x8:  # halfword multiplies
        rdh, ra, rmm, rnn = bits(w, 19, 16), bits(w, 15, 12), bits(w, 11, 8), bits(w, 3, 0)
        nb, mb = bits(w, 5, 5), bits(w, 6, 6)
        hn = f"(int32_t)(int16_t)(r{rnn} >> {16 if nb else 0})"
        hm = f"(int32_t)(int16_t)(r{rmm} >> {16 if mb else 0})"
        if op == 3:
            cx.emit(f"r{rdh} = (uint32_t)({hn} * {hm});")
        elif op == 0:  # SMLAxy: Q set on signed overflow of the accumulate
            cx.emit(f"{{ int64_t s_ = (int64_t)({hn} * {hm}) + (int32_t)r{ra}; "
                    f"if (s_ != (int32_t)s_) q = 1; r{rdh} = (uint32_t)s_; }}")
        elif op == 1:
            prod = f"(((int64_t)(int32_t)r{rnn} * {hm}) >> 16)"
            if nb:  # SMULWy
                cx.emit(f"r{rdh} = (uint32_t){prod};")
            else:   # SMLAWy
                cx.emit(f"{{ int64_t s_ = {prod} + (int32_t)r{ra}; if (s_ != (int32_t)s_) q = 1; r{rdh} = (uint32_t)s_; }}")
        else:  # SMLALxy
            cx.emit(f"{{ int64_t s_ = (int64_t)(((uint64_t)r{rdh} << 32) | r{ra}) + (int64_t)({hn} * {hm}); "
                    f"r{ra} = (uint32_t)s_; r{rdh} = (uint32_t)((uint64_t)s_ >> 32); }}")
        return
    raise Unsupported(f"misc op={op} op2={op2:x}")


def media(cx, w):
    o1, o2 = bits(w, 24, 20), bits(w, 7, 5)
    rn, rd, rm = bits(w, 19, 16), bits(w, 15, 12), bits(w, 3, 0)
    if rd == 15 or (rm == 15 and (o1 & 0x1E) != 0x1C):
        raise Unsupported("media with pc")
    if (o1 & 0x18) == 0x08 and o2 == 3:  # extend (01xxx with 011)
        rot = bits(w, 11, 10) * 8
        x = f"ror_r(r{rm}, {rot})" if rot else f"r{rm}"
        kind = o1 & 7
        ext = {2: f"(uint32_t)(int32_t)(int8_t){x}", 3: f"(uint32_t)(int32_t)(int16_t){x}",
               6: f"({x} & 0xffu)", 7: f"({x} & 0xffffu)",
               0: f"(((uint32_t)(int32_t)(int8_t){x} & 0xffffu) | ((uint32_t)(int32_t)(int8_t)({x} >> 16) << 16))",
               4: f"({x} & 0x00ff00ffu)"}
        if kind not in ext:
            raise Unsupported("extend form")
        if rn == 15:
            cx.emit(f"r{rd} = {ext[kind]};")
        elif kind in (0, 4):
            cx.emit(f"{{ uint32_t e_ = {ext[kind]}; r{rd} = ((r{rn} + e_) & 0xffffu) | "
                    f"(((r{rn} >> 16) + (e_ >> 16)) << 16); }}")
        else:
            cx.emit(f"r{rd} = r{rn} + {ext[kind]};")
        return
    if o1 == 0x0B and o2 == 1:
        cx.emit(f"r{rd} = rev32(r{rm});")
        return
    if o1 == 0x0B and o2 == 5:
        cx.emit(f"r{rd} = rev16(r{rm});")
        return
    if o1 == 0x0F and o2 == 1:
        cx.emit(f"r{rd} = rbit32(r{rm});")
        return
    if o1 == 0x0F and o2 == 5:
        cx.emit(f"r{rd} = revsh(r{rm});")
        return
    if o1 == 0x08 and o2 == 5:  # SEL
        cx.emit(f"{{ uint32_t m_ = ((ge & 1) ? 0xffu : 0) | ((ge & 2) ? 0xff00u : 0) | ((ge & 4) ? 0xff0000u : 0)"
                f" | ((ge & 8) ? 0xff000000u : 0); r{rd} = (r{rn} & m_) | (r{rm} & ~m_); }}")
        return
    if o1 == 0x08 and (o2 & 1) == 0:  # PKHBT / PKHTB
        imm5, tb = bits(w, 11, 7), bits(w, 6, 6)
        if tb:
            sh = f"(uint32_t)((int32_t)r{rm} >> {imm5 if imm5 else 31})"
            cx.emit(f"r{rd} = (r{rn} & 0xffff0000u) | ({sh} & 0xffffu);")
        else:
            cx.emit(f"r{rd} = ((r{rm} << {imm5}) & 0xffff0000u) | (r{rn} & 0xffffu);")
        return
    if (o1 & 0x1A) == 0x0A and (o2 & 1) == 0:  # SSAT / USAT
        sat, imm5, sh, src = bits(w, 20, 16), bits(w, 11, 7), bits(w, 6, 6), rm
        val = (f"(int64_t)((int32_t)r{src} >> {imm5 if imm5 else 31})" if sh
               else f"(int64_t)(int32_t)(r{src} << {imm5})")
        if o1 & 4:
            cx.emit(f"r{rd} = usat({val}, {sat}, &q);")
        else:
            cx.emit(f"r{rd} = ssat({val}, {sat + 1}, &q);")
        return
    if (o1 & 0x1E) in (0x1A, 0x1E) and (o2 & 3) == 2:  # SBFX / UBFX
        wm1, lsb = bits(w, 20, 16), bits(w, 11, 7)
        if lsb + wm1 > 31:
            raise Unsupported("bfx out of range")
        width = wm1 + 1
        if (o1 & 0x1E) == 0x1E:
            mask = (1 << width) - 1
            cx.emit(f"r{rd} = (r{rm} >> {lsb}) & {h(mask)};")
        else:
            cx.emit(f"r{rd} = (uint32_t)((int32_t)(r{rm} << {32 - lsb - width}) >> {32 - width});")
        return
    if (o1 & 0x1E) == 0x1C and (o2 & 3) == 0:  # BFI / BFC  (Rn in bits 3:0 here)
        msb, lsb = bits(w, 20, 16), bits(w, 11, 7)
        if msb < lsb:
            raise Unsupported("bfi msb < lsb")
        mask = ((1 << (msb - lsb + 1)) - 1) << lsb
        src = bits(w, 3, 0)
        if src == 15:
            cx.emit(f"r{rd} &= {h(~mask)};")
        else:
            cx.emit(f"r{rd} = (r{rd} & {h(~mask)}) | ((r{src} << {lsb}) & {h(mask)});")
        return
    raise Unsupported(f"media o1={o1:02x} o2={o2}")


# ---- VFP -------------------------------------------------------------------------------------

def sreg(v4, b):
    return (v4 << 1) | b


def dreg(v4, b):
    return (b << 4) | v4


def vfp_dp(cx, w):
    sz = bits(w, 8, 8)
    D, N, M, opb = bits(w, 22, 22), bits(w, 7, 7), bits(w, 5, 5), bits(w, 6, 6)
    vn, vd, vm = bits(w, 19, 16), bits(w, 15, 12), bits(w, 3, 0)
    o1 = (bits(w, 23, 23) << 2) | bits(w, 21, 20)
    if sz:
        d, n, m, R, T = dreg(vd, D), dreg(vn, N), dreg(vm, M), "c->d", "64"
    else:
        d, n, m, R, T = sreg(vd, D), sreg(vn, N), sreg(vm, M), "c->s", "32"
    Dd, Dn, Dm = f"{R}[{d}]", f"{R}[{n}]", f"{R}[{m}]"
    fn = lambda op, *a: f"f{op}{T}({', '.join(a)})"  # noqa: E731
    if o1 < 4 or o1 == 4:
        prod = fn("mul", Dn, Dm)
        if o1 == 0:
            e = fn("add", Dd, prod if not opb else fn("neg", prod))      # VMLA / VMLS
        elif o1 == 1:
            e = fn("add", fn("neg", Dd), prod if not opb else fn("neg", prod))  # VNMLS / VNMLA
        elif o1 == 2:
            e = prod if not opb else fn("neg", prod)                      # VMUL / VNMUL
        elif o1 == 3:
            e = fn("sub" if opb else "add", Dn, Dm)                      # VADD / VSUB
        else:
            if opb:
                raise Unsupported("vfp opc1=1x00 op=1")
            e = fn("div", Dn, Dm)
        cx.emit(f"{Dd} = {e};")
        return
    if o1 != 7:
        raise Unsupported("vfma/vfms (VFPv4)")
    opc2, opc3 = bits(w, 19, 16), bits(w, 7, 6)
    if (opc3 & 1) == 0:  # VMOV immediate
        imm8 = (bits(w, 19, 16) << 4) | bits(w, 3, 0)
        cx.emit(f"{Dd} = vfp_imm{T}({imm8});")
        return
    if opc2 == 0:
        cx.emit(f"{Dd} = {Dm};" if opc3 == 1 else f"{Dd} = fabs{T}({Dm});")
        return
    if opc2 == 1:
        cx.emit(f"{Dd} = fneg{T}({Dm});" if opc3 == 1 else f"{Dd} = fsqrt{T}({Dm});")
        return
    if opc2 in (4, 5):
        other = Dm if opc2 == 4 else "0"
        cx.emit(f"c->fpscr = (c->fpscr & 0x0fffffffu) | (fcmp{T}({Dd}, {other}) << 28);")
        return
    if opc2 == 7 and opc3 == 3:
        if sz:
            cx.emit(f"c->s[{sreg(vd, D)}] = cvt_f64_f32(c->d[{dreg(vm, M)}]);")
        else:
            cx.emit(f"c->d[{dreg(vd, D)}] = cvt_f32_f64(c->s[{sreg(vm, M)}]);")
        return
    if opc2 == 8:  # int -> float, source is always a single register
        src = f"c->s[{sreg(vm, M)}]"
        signed = bits(w, 7, 7)
        cx.emit(f"{Dd} = cvt_f{T}_{'s' if signed else 'u'}32({src});")
        return
    if opc2 in (12, 13):  # float -> int, dest is always a single register
        signed, rz = opc2 & 1, bits(w, 7, 7)
        src = f"f64_of(c->d[{m}])" if sz else f"(double)f32_of(c->s[{m}])"
        cx.emit(f"c->s[{sreg(vd, D)}] = cvt_{'s' if signed else 'u'}32_f64({src}, {rz});")
        return
    if opc2 in (10, 11, 14, 15) and opc3 & 1:  # VCVT between floating-point and fixed-point
        unsigned, size = opc2 & 1, 32 if bits(w, 7, 7) else 16
        imm = (bits(w, 3, 0) << 1) | bits(w, 5, 5)
        fbits = size - imm
        if fbits < 0:
            raise Unsupported("vcvt fixed: fbits < 0")
        reg = f"c->{'d' if sz else 's'}[{d}]"  # operand and result share Vd
        if opc2 < 14:  # fixed -> float (round to nearest; scaling by 2^-fbits is exact)
            src = f"c->s[{2 * d}]" if sz else reg  # double form: low word of Dd holds the integer
            ival = (f"(int32_t)({'(int16_t)' if size == 16 else ''}{src})" if not unsigned
                    else f"(uint32_t)({'(uint16_t)' if size == 16 else ''}{src})")
            if sz:
                cx.emit(f"{reg} = bits_f64((double){ival} / {float(2 ** fbits)!r});")
            else:
                cx.emit(f"{reg} = bits_f32((float){ival} / {float(2 ** fbits)!r}f);")
        else:          # float -> fixed (round toward zero, saturate)
            val = f"f64_of({reg})" if sz else f"(double)f32_of({reg})"
            conv = f"cvt_fixed({val}, {fbits}, {size}, {unsigned})"
            cx.emit(f"{reg} = ({'uint64_t' if sz else 'uint32_t'}){conv};")  # Extend(result, 64/32)
        return
    if opc2 in (2, 3) and not sz and opc3 & 1:  # VCVTB / VCVTT  (half <-> single)
        top = bits(w, 7, 7)
        sd, sm = sreg(vd, D), sreg(vm, M)
        if opc2 == 2:  # f16 -> f32
            cx.emit(f"c->s[{sd}] = f16_to_f32((c->s[{sm}] >> {16 if top else 0}) & 0xffffu);")
        else:          # f32 -> f16 into one half of Sd
            sh = 16 if top else 0
            cx.emit(f"c->s[{sd}] = (c->s[{sd}] & {h(0xFFFF << (16 - sh))}) | (f32_to_f16(c->s[{sm}]) << {sh});")
        return
    raise Unsupported(f"vfp other opc2={opc2} opc3={opc3}")


def vfp_ldst(cx, w):
    p, u, D, wb, l = (bits(w, i, i) for i in (24, 23, 22, 21, 20))
    rn, vd, sz, imm8 = bits(w, 19, 16), bits(w, 15, 12), bits(w, 8, 8), bits(w, 7, 0)
    first = dreg(vd, D) if sz else sreg(vd, D)
    if p == 1 and wb == 0:  # VLDR / VSTR
        off = imm8 * 4
        if rn == 15:
            base = (cx.addr + 8) & ~3
            ea = (base + (off if u else -off)) & 0xFFFFFFFF
            if l:
                val = fold_literal(cx, ea, 8 if sz else 4)
                if val is not None:
                    cx.emit(f"c->d[{first}] = {val:#x}ull;" if sz else f"c->s[{first}] = {h(val)};")
                    return
            cx.emit(f"uint32_t ea_ = {h(ea)};")
        else:
            cx.emit(f"uint32_t ea_ = r{rn} {'+' if u else '-'} {off}u;")
        if l:
            cx.emit(f"c->d[{first}] = ld64(ea_);" if sz else f"c->s[{first}] = ld32(ea_);")
        else:
            cx.emit(f"st64(ea_, c->d[{first}]);" if sz else f"st32(ea_, c->s[{first}]);")
        return
    # VLDM / VSTM (IA, optional writeback) or DB with writeback (vpush/vpop)
    if not ((p == 0 and u == 1) or (p == 1 and u == 0 and wb == 1)):
        raise Unsupported("vldm/vstm addressing")
    if rn == 15:
        raise Unsupported("vldm/vstm pc base")
    count = imm8 // 2 if sz else imm8  # FLDMX/FSTMX: odd word count, last word unused
    if count == 0 or first + count > (32 if sz else 32):
        raise Unsupported("vldm/vstm register range")
    words = imm8
    cx.emit(f"uint32_t ba_ = r{rn}{'' if u else f' - {4 * words}u'};")
    for i in range(count):
        if sz:
            cx.emit(f"c->d[{first + i}] = ld64(ba_ + {8 * i}u);" if l else f"st64(ba_ + {8 * i}u, c->d[{first + i}]);")
        else:
            cx.emit(f"c->s[{first + i}] = ld32(ba_ + {4 * i}u);" if l else f"st32(ba_ + {4 * i}u, c->s[{first + i}]);")
    if wb:
        cx.emit(f"r{rn} = r{rn} {'+' if u else '-'} {4 * words}u;")


def vfp_xfer(cx, w):
    """VMOV core<->single, core<->scalar(32-bit), VMRS."""
    op, rt = bits(w, 20, 20), bits(w, 15, 12)
    if bits(w, 11, 8) == 0xA and bits(w, 23, 21) == 0:  # core <-> single
        sn = sreg(bits(w, 19, 16), bits(w, 7, 7))
        if rt == 15:
            raise Unsupported("vmov pc")
        cx.emit(f"r{rt} = c->s[{sn}];" if op else f"c->s[{sn}] = r{rt};")
        return
    if bits(w, 11, 8) == 0xA and bits(w, 23, 21) == 7:  # VMRS / VMSR
        if op and bits(w, 19, 16) == 1:
            if rt == 15:
                cx.emit("n = c->fpscr >> 31; z = (c->fpscr >> 30) & 1; cf = (c->fpscr >> 29) & 1; v = (c->fpscr >> 28) & 1;")
                return
            raise Unsupported("vmrs rt, fpscr (cumulative flags not modeled)")
        raise Unsupported("vmsr / vmrs system register")
    if bits(w, 11, 8) == 0xB and bits(w, 23, 23) == 1 and bits(w, 20, 20) == 0 and bits(w, 6, 6) == 0:
        return vdup_core(cx, w)
    if bits(w, 11, 8) == 0xB and bits(w, 6, 5) == 0 and bits(w, 22, 22) == 0:  # 32-bit scalar
        dn = dreg(bits(w, 19, 16), bits(w, 7, 7))
        x = bits(w, 21, 21)
        if rt == 15 or (op and bits(w, 23, 23)):
            raise Unsupported("vmov scalar form")
        idx = 2 * dn + x
        cx.emit(f"r{rt} = c->s[{idx}];" if op else f"c->s[{idx}] = r{rt};")
        return
    if bits(w, 11, 8) == 0xB:
        return vmov_scalar_small(cx, w)
    raise Unsupported("vfp transfer form")


def vfp_xfer64(cx, w):
    """VMOV two core registers <-> double / two singles."""
    op, rt2, rt = bits(w, 20, 20), bits(w, 19, 16), bits(w, 15, 12)
    if 15 in (rt, rt2) or (op and rt == rt2):
        raise Unsupported("vmov 64 operands")
    if bits(w, 11, 8) == 0xB:
        dm = dreg(bits(w, 3, 0), bits(w, 5, 5))
        if op:
            cx.emit(f"r{rt} = (uint32_t)c->d[{dm}]; r{rt2} = (uint32_t)(c->d[{dm}] >> 32);")
        else:
            cx.emit(f"c->d[{dm}] = ((uint64_t)r{rt2} << 32) | r{rt};")
    else:
        sm = sreg(bits(w, 3, 0), bits(w, 5, 5))
        if sm == 31:
            raise Unsupported("vmov two singles s31")
        if op:
            cx.emit(f"r{rt} = c->s[{sm}]; r{rt2} = c->s[{sm + 1}];")
        else:
            cx.emit(f"c->s[{sm}] = r{rt}; c->s[{sm + 1}] = r{rt2};")



# ---- Advanced SIMD (NEON) ---------------------------------------------------------------------

def nreg_fields(w):
    d = (bits(w, 22, 22) << 4) | bits(w, 15, 12)
    n = (bits(w, 7, 7) << 4) | bits(w, 19, 16)
    m = (bits(w, 5, 5) << 4) | bits(w, 3, 0)
    return d, n, m


def neon_q_check(q, *regs):
    if q and any(r & 1 for r in regs):
        raise Unsupported("neon odd Q register (undefined)")


def neon_dp(cx, w):
    U, q = bits(w, 24, 24), bits(w, 6, 6)
    d, n, m = nreg_fields(w)
    nreg = 2 if q else 1
    if bits(w, 23, 23) == 0:  # three registers of the same length
        A, B, size = bits(w, 11, 8), bits(w, 4, 4), bits(w, 21, 20)
        neon_q_check(q, d, n, m)
        if A == 1 and B == 1:  # logic
            nb = 8 * nreg
            x = [f"c->d[{d} + {i}]" for i in range(nreg)]
            exprs = []
            for i in range(nreg):
                D_, N_, M_ = f"vd{i}", f"vn{i}", f"vm{i}"
                op = {(0, 0): f"{N_} & {M_}", (0, 1): f"{N_} & ~{M_}", (0, 2): f"{N_} | {M_}",
                      (0, 3): f"{N_} | ~{M_}", (1, 0): f"{N_} ^ {M_}", (1, 1): f"({N_} & {D_}) | ({M_} & ~{D_})",
                      (1, 2): f"({N_} & {M_}) | ({D_} & ~{M_})", (1, 3): f"({D_} & {M_}) | ({N_} & ~{M_})"}[(U, size)]
                exprs.append(op)
            loads = " ".join(f"uint64_t vd{i} = c->d[{d + i}], vn{i} = c->d[{n + i}], vm{i} = c->d[{m + i}];"
                             for i in range(nreg))
            stores = " ".join(f"c->d[{d + i}] = {e};" for i, e in enumerate(exprs))
            cx.emit(f"{{ {loads} {stores} }}")
            return
        if A == 8:  # integer VADD/VSUB (B=0), VTST/VCEQ (B=1)
            esize = 8 << size
            op = (0 if not U else 1) if not B else (2 if not U else 3)
            cx.emit(f"n_intop(c, {d}, {n}, {m}, {nreg}, {esize}, {op});")
            return
        if A == 9 and size != 3:  # integer VMLA/VMLS (B=0), VMUL (B=1, U=0)
            esize = 8 << size
            if B and not U:
                cx.emit(f"n_intop(c, {d}, {n}, {m}, {nreg}, {esize}, 4);")
                return
            if not B:
                cx.emit(f"n_intop(c, {d}, {n}, {m}, {nreg}, {esize}, {6 if U else 5});")
                return
            raise Unsupported("neon vmul polynomial")
        if A == 4 and B == 0:  # VSHL (register): Vd = Vm shifted by Vn
            cx.emit(f"n_shl_reg(c, {d}, {m}, {n}, {nreg}, {8 << size}, {U});")
            return
        if A in (13, 14, 15):
            if size & 1:
                raise Unsupported("neon f16 (size<0>=1)")
            hi = size >> 1
            if A == 13 and B == 0:
                if U == 0:
                    cx.emit(f"n_bin32(c, {d}, {n}, {m}, {nreg}, {'nf_sub' if hi else 'nf_add'});")
                elif hi == 0:
                    if q:
                        raise Unsupported("vpadd Q (undefined)")
                    cx.emit(f"n_padd32(c, {d}, {n}, {m});")
                else:
                    cx.emit(f"n_bin32(c, {d}, {n}, {m}, {nreg}, nf_abd);")
                return
            if A == 13 and B == 1:
                if U == 0:
                    cx.emit(f"n_mac32(c, {d}, {n}, {m}, {nreg}, {hi});")
                    return
                if hi == 0:
                    cx.emit(f"n_bin32(c, {d}, {n}, {m}, {nreg}, nf_mul);")
                    return
            if A == 14 and B == 0:
                if U == 0 and hi == 0:
                    cx.emit(f"n_bin32(c, {d}, {n}, {m}, {nreg}, nf_ceq);")
                    return
                if U == 1:
                    cx.emit(f"n_bin32(c, {d}, {n}, {m}, {nreg}, {'nf_cgt' if hi else 'nf_cge'});")
                    return
            if A == 14 and B == 1 and U == 1:
                cx.emit(f"n_bin32(c, {d}, {n}, {m}, {nreg}, {'nf_acgt' if hi else 'nf_acge'});")
                return
            if A == 15 and B == 0 and U == 0:
                cx.emit(f"n_bin32(c, {d}, {n}, {m}, {nreg}, {'nf_min' if hi else 'nf_max'});")
                return
            if A == 15 and B == 1 and U == 0:
                cx.emit(f"n_bin32(c, {d}, {n}, {m}, {nreg}, {'nf_rsqrts' if hi else 'nf_recps'});")
                return
        raise Unsupported(f"neon 3-same A={A} B={B} U={U} size={size}")

    A, C = bits(w, 23, 19), bits(w, 7, 4)
    if (A & 0x17) == 0x10 and (C & 0x9) == 0x1:  # one register and a modified immediate
        cmode, op = bits(w, 11, 8), bits(w, 5, 5)
        imm8 = (U << 7) | (bits(w, 18, 16) << 4) | bits(w, 3, 0)
        neon_q_check(q, d)
        if cmode == 15 and op == 1:
            raise Unsupported("neon modified immediate undefined")
        val = f"n_expand_imm({op}, {cmode}, {imm8})"
        orr_bic = (cmode < 12 and cmode & 1)
        for i in range(nreg):
            if orr_bic:
                cx.emit(f"c->d[{d + i}] {'&= ~' if op else '|= '}{val};")
            elif op and cmode != 14:  # VMVN
                cx.emit(f"c->d[{d + i}] = ~{val};")
            else:
                cx.emit(f"c->d[{d + i}] = {val};")
        return
    if (A & 0x10) and (C & 1):  # two registers and a shift amount
        L, imm6, opc = bits(w, 7, 7), bits(w, 21, 16), bits(w, 11, 8)
        if L:
            esize = 64
        elif imm6 & 0x20:
            esize = 32
        elif imm6 & 0x10:
            esize = 16
        elif imm6 & 0x08:
            esize = 8
        else:
            raise Unsupported("neon shift: bad size")
        if opc == 0:  # VSHR
            shift = (64 - imm6) if esize == 64 else (2 * esize - imm6)
            neon_q_check(q, d, m)
            cx.emit(f"n_shift_imm(c, {d}, {m}, {nreg}, {esize}, {shift}, 1, {U});")
            return
        if opc == 5 and U == 0:  # VSHL immediate
            shift = imm6 if esize == 64 else imm6 - esize
            neon_q_check(q, d, m)
            cx.emit(f"n_shift_imm(c, {d}, {m}, {nreg}, {esize}, {shift}, 0, 0);")
            return
        if opc in (14, 15):  # VCVT between f32 and fixed-point
            if not L and not (imm6 & 0x20):
                raise Unsupported("neon vcvt fixed: imm6 < 32 (undefined)")
            neon_q_check(q, d, m)
            cx.emit(f"n_cvt_fixed(c, {d}, {m}, {nreg}, {64 - imm6}, {U}, {1 if opc == 14 else 0});")
            return
        if opc == 10 and q == 0 and esize != 64:  # VSHLL / VMOVL
            shift = imm6 - esize
            if shift != 0 or d & 1:
                raise Unsupported("vshll with nonzero shift")
            cx.emit(f"n_movl(c, {d}, {m}, {esize}, {U});")
            return
        raise Unsupported(f"neon shift opc={opc} U={U}")
    if (A & 0x10) and ((A >> 1) & 3) != 3 and (C & 0x5) == 0x4:  # two registers and a scalar
        size, opc, F = bits(w, 21, 20), bits(w, 11, 8), bits(w, 8, 8)
        Qs = U  # bit 24 is Q in this group
        nr = 2 if Qs else 1
        if size != 2 or not F:
            raise Unsupported("neon scalar op (non-f32)")
        dm, idx = bits(w, 3, 0), bits(w, 5, 5)
        neon_q_check(Qs, d, n)
        sc = f"c->s[{2 * dm + idx}]"
        if opc in (0, 1):
            cx.emit(f"{{ uint32_t sc_ = {sc}; n_mac32_scalar(c, {d}, {n}, sc_, {nr}, 0); }}")
            return
        if opc in (4, 5):
            cx.emit(f"{{ uint32_t sc_ = {sc}; n_mac32_scalar(c, {d}, {n}, sc_, {nr}, 1); }}")
            return
        if opc in (8, 9):
            cx.emit(f"{{ uint32_t sc_ = {sc}; n_bin32_scalar(c, {d}, {n}, sc_, {nr}, nf_mul); }}")
            return
        raise Unsupported(f"neon scalar opc={opc}")
    if (A & 0x16) == 0x16:
        if U == 0 and not (C & 1):  # VEXT
            imm4 = bits(w, 11, 8)
            if not q and imm4 > 7:
                raise Unsupported("vext imm4 > 7 on D")
            neon_q_check(q, d, n, m)
            cx.emit(f"n_ext(c, {d}, {n}, {m}, {nreg}, {imm4});")
            return
        if U == 1 and bits(w, 11, 10) in (0, 1) and not (C & 1):  # two registers, misc
            size, o1, o2 = bits(w, 19, 18), bits(w, 17, 16), bits(w, 10, 6)
            neon_q_check(q, d, m)
            if o1 == 0 and (o2 >> 1) in (0, 1, 2):
                group = {0: 64, 1: 32, 2: 16}[o2 >> 1]
                esize = 8 << size
                if esize >= group:
                    raise Unsupported("vrev size >= group")
                cx.emit(f"n_rev(c, {d}, {m}, {nreg}, {esize}, {group});")
                return
            if o1 == 2 and (o2 >> 1) in (4, 5):  # VMOVN / VQMOVUN / VQMOVN
                opb = bits(w, 7, 6)
                if m & 1:
                    raise Unsupported("vmovn odd Q")
                mode = {0: 0, 1: 3, 2: 1, 3: 2}[opb]
                cx.emit(f"n_movn(c, {d}, {m}, {8 << size}, {mode});")
                return
            if o1 == 1 and size == 2 and (o2 & 0x10) and ((o2 >> 1) & 7) <= 4:  # VCGT/VCGE/VCEQ/VCLE/VCLT #0 .F32
                fn = ["nf_cgt0", "nf_cge0", "nf_ceq0", "nf_cle0", "nf_clt0"][(o2 >> 1) & 7]
                cx.emit(f"n_un32(c, {d}, {m}, {nreg}, {fn});")
                return
            if o1 == 1 and size == 2 and (o2 & 0xE) in (0xC, 0xE) and (o2 & 0x10):  # VABS/VNEG .F32
                op = "& 0x7fffffffu" if (o2 & 0xE) == 0xC else "^ 0x80000000u"
                loads = " ".join(f"uint32_t t{i}_ = c->s[{2 * m + i}];" for i in range(2 * nreg))
                stores = " ".join(f"c->s[{2 * d + i}] = t{i}_ {op};" for i in range(2 * nreg))
                cx.emit(f"{{ {loads} {stores} }}")
                return
            if o1 == 3 and size == 2 and (o2 >> 3) == 2:  # VRECPE / VRSQRTE: bits 10:9 = 10, F = bit 8, op = bit 7
                if not bits(w, 8, 8):
                    raise Unsupported("vrecpe/vrsqrte integer (u32)")
                fn = "nf_rsqrte" if bits(w, 7, 7) else "nf_recpe"
                cx.emit(f"n_un32(c, {d}, {m}, {nreg}, {fn});")
                return
            if o1 == 3 and size == 2 and (o2 >> 3) == 3:  # VCVT between f32 and int
                op = bits(w, 8, 7)
                fn = {0: "nf_from_s32", 1: "nf_from_u32", 2: "nf_to_s32", 3: "nf_to_u32"}[op]
                cx.emit(f"n_un32(c, {d}, {m}, {nreg}, {fn});")
                return
            raise Unsupported(f"neon 2-misc o1={o1} o2={o2} size={size}")
        if U == 1 and bits(w, 11, 8) == 12 and not (C & 1):  # VDUP (scalar)
            imm4 = bits(w, 19, 16)
            neon_q_check(q, d)
            if imm4 & 1:
                esize, idx = 8, imm4 >> 1
            elif imm4 & 2:
                esize, idx = 16, imm4 >> 2
            elif imm4 & 4:
                esize, idx = 32, imm4 >> 3
            else:
                raise Unsupported("vdup scalar size")
            cx.emit(f"{{ uint64_t x_ = n_lane(&c->d[{m}], {esize}, {idx}); n_dup(c, {d}, {nreg}, {esize}, x_); }}")
            return
        raise Unsupported("neon vtbl/vtbx or other")
    raise Unsupported(f"neon data-processing A={A:#x} C={C:#x}")


def neon_ldst(cx, w):
    A, L = bits(w, 23, 23), bits(w, 21, 21)
    rn, rm = bits(w, 19, 16), bits(w, 3, 0)
    d = (bits(w, 22, 22) << 4) | bits(w, 15, 12)
    if rn == 15:
        raise Unsupported("neon load/store pc base")
    if A == 0:
        typ, size = bits(w, 11, 8), bits(w, 7, 6)
        layouts = {7: (1, 1, 1), 10: (1, 2, 1), 6: (1, 3, 1), 2: (1, 4, 1),
                   0: (4, 4, 1), 1: (4, 4, 2), 8: (2, 2, 1), 9: (2, 2, 2), 4: (3, 3, 1), 5: (3, 3, 2)}
        if typ not in layouts:
            raise Unsupported(f"neon vld/vst multiple type {typ}")
        nstruct, regs, inc = layouts[typ]
        esize = 8 << size
        if nstruct > 1 and size == 3:
            raise Unsupported("vldn size 64")
        last = d + (regs - 1) * (inc if nstruct > 1 else 1)
        if last > 31:
            raise Unsupported("neon register list past d31")
        nbytes = 8 * regs
        cx.emit(f"uint32_t ea_ = r{rn};")
        cx.emit(f"n_ldst_multi(c, ea_, {d}, {regs}, {inc}, {nstruct}, {esize}, {L});")
    else:
        size = bits(w, 11, 10)
        nstruct = bits(w, 9, 8) + 1
        if nstruct != 1:
            raise Unsupported("neon vldn single lane/all lanes n>1")
        if size == 3:  # VLD1 to all lanes
            if not L:
                raise Unsupported("vst1 all lanes (undefined)")
            esize, regs = 8 << bits(w, 7, 6), 1 + bits(w, 5, 5)
            if esize == 64:
                raise Unsupported("vld1 all lanes size 64")
            ld = {8: "ld8", 16: "ld16", 32: "ld32"}[esize]
            cx.emit(f"uint32_t ea_ = r{rn};")
            cx.emit(f"{{ uint64_t x_ = {ld}(ea_); n_dup(c, {d}, {regs}, {esize}, x_); }}")
            nbytes = esize // 8
        else:
            esize = 8 << size
            idx_a = bits(w, 7, 4)
            idx = idx_a >> (1 + size)
            ld = {8: "ld8", 16: "ld16", 32: "ld32"}[esize]
            st = {8: "st8", 16: "st16", 32: "st32"}[esize]
            cx.emit(f"uint32_t ea_ = r{rn};")
            if L:
                cx.emit(f"n_set_lane(&c->d[{d}], {esize}, {idx}, {ld}(ea_));")
            else:
                cx.emit(f"{st}(ea_, (uint32_t)n_lane(&c->d[{d}], {esize}, {idx}));")
            nbytes = esize // 8
    if rm == 13:
        cx.emit(f"r{rn} = ea_ + {nbytes}u;")
    elif rm != 15:
        cx.emit(f"r{rn} = ea_ + r{rm};")


def vdup_core(cx, w):
    b, e, q = bits(w, 22, 22), bits(w, 5, 5), bits(w, 21, 21)
    rt = bits(w, 15, 12)
    d = (bits(w, 7, 7) << 4) | bits(w, 19, 16)
    esize = {(0, 0): 32, (0, 1): 16, (1, 0): 8}.get((b, e))
    if esize is None or rt == 15 or (q and d & 1):
        raise Unsupported("vdup core form")
    cx.emit(f"n_dup(c, {d}, {2 if q else 1}, {esize}, r{rt});")


def vmov_scalar_small(cx, w):
    """VMOV between a core register and an 8/16-bit scalar."""
    op, rt = bits(w, 20, 20), bits(w, 15, 12)
    dn = (bits(w, 7, 7) << 4) | bits(w, 19, 16)
    opc1, opc2, U = bits(w, 22, 21), bits(w, 6, 5), bits(w, 23, 23)
    if rt == 15:
        raise Unsupported("vmov scalar pc")
    if opc1 & 2:
        esize, idx = 8, ((opc1 & 1) << 2) | opc2
    elif opc2 & 1:
        esize, idx = 16, ((opc1 & 1) << 1) | (opc2 >> 1)
    else:
        raise Unsupported("vmov scalar form")
    if op:
        x = f"(uint32_t)n_lane(&c->d[{dn}], {esize}, {idx})"
        if not U:
            x = f"(uint32_t)(int32_t)n_sext({x}, {esize})"
        cx.emit(f"r{rt} = {x};")
    else:
        cx.emit(f"n_set_lane(&c->d[{dn}], {esize}, {idx}, r{rt});")


# ---------------------------------------------------------------------------------------------

def lift_insn(cx):
    w = cx.w
    cond = w >> 28
    if cond == 0xF:
        if bits(w, 27, 24) in (5, 7) and bits(w, 22, 20) == 5 and bits(w, 15, 12) == 0xF:
            cx.emit("/* pld/pli: no-op */")
            return
        if w == 0xF57FF01F:
            cx.emit("clrex_rt();")
            return
        if (w & 0xFFFFFFF0) in (0xF57FF040, 0xF57FF050, 0xF57FF060):
            cx.emit("barrier_rt();")
            return
        if bits(w, 27, 25) == 5:  # BLX imm: call into Thumb
            off = bits(w, 23, 0)
            off = ((off - (1 << 24) if off & (1 << 23) else off) << 2) | (bits(w, 24, 24) << 1)
            cx.call((cx.addr + 8 + off) & 0xFFFFFFFF, thumb=True)
            return
        if bits(w, 27, 25) == 1:
            return neon_dp(cx, w)
        if bits(w, 27, 24) == 4 and bits(w, 20, 20) == 0:
            return neon_ldst(cx, w)
        if bits(w, 27, 24) == 4:
            raise Unsupported("neon unallocated / pld literal")
        raise Unsupported("unconditional-space instruction")
    op1 = bits(w, 27, 25)
    if op1 == 0:
        if bits(w, 7, 4) == 9:
            return (sync if bits(w, 24, 24) else multiply)(cx, w)
        if bits(w, 7, 7) and bits(w, 4, 4):
            return ldst_extra(cx, w)
        if bits(w, 24, 23) == 2 and not bits(w, 20, 20):
            return misc(cx, w)
        return dp(cx, w)
    if op1 == 1:
        if bits(w, 24, 23) == 2 and not bits(w, 20, 20):
            if bits(w, 21, 21) == 0:
                return movw_movt(cx, w)
            if bits(w, 22, 22) == 0 and bits(w, 19, 16) == 0:
                if bits(w, 7, 0) in (0, 1):
                    cx.emit("/* nop/yield */")
                    return
                raise Unsupported("hint")
            raise Unsupported("msr immediate")
        return dp(cx, w)
    if op1 == 2 or (op1 == 3 and not bits(w, 4, 4)):
        return ldst(cx, w)
    if op1 == 3:
        return media(cx, w)
    if op1 == 4:
        return ldm_stm(cx, w)
    if op1 == 5:
        off = bits(w, 23, 0)
        off = (off - (1 << 24) if off & (1 << 23) else off) << 2
        target = (cx.addr + 8 + off) & 0xFFFFFFFF
        if bits(w, 24, 24):
            cx.call(target)
            return
        cx.branch(target)
        cx.falls = cond != 0xE
        return
    if op1 == 7 and bits(w, 24, 24):
        raise Unsupported("svc")
    if bits(w, 11, 9) != 5:
        raise Unsupported("coprocessor (non-VFP)")
    if op1 == 6:
        if bits(w, 24, 21) == 2:  # 1100 010x
            return vfp_xfer64(cx, w)
        return vfp_ldst(cx, w)
    if bits(w, 4, 4) == 0:
        return vfp_dp(cx, w)
    return vfp_xfer(cx, w)


class Function:
    def __init__(self, prog, start, end, name, thumb=False):
        self.prog, self.img = prog, prog.img
        self.start, self.end, self.name, self.thumb = start, end, name, thumb
        self.traps = []


_cs = Cs(CS_ARCH_ARM, CS_MODE_ARM)

PLT_START = IMAGE_BASE + 0x307D70
# M1 gave 0x33e2ee as the end; Thumb code continues to 0x33e364 (two more small functions).
THUMB_CLUSTER = (IMAGE_BASE + 0x33C8A8, IMAGE_BASE + 0x33E364)
TEXT_END = IMAGE_BASE + 0x308CA0 + 0x51C108  # end of .text


def fn_name(addr, mode):
    return f"fn_{addr:08x}" + ("_t" if mode == "T" else "")


class Program:
    """Whole-library view: every code entry (address, mode), function extents, switch tables."""

    def __init__(self):
        import csv
        from elfmap import ElfMap
        self.img = Image()
        m = self.m = ElfMap()
        B = IMAGE_BASE
        self.entries = {}   # (guest addr, "A"|"T") -> source tag
        self.names, self.sizes = {}, {}
        self.pending = []

        def add(a, mode, tag):
            # M1: 0x33c8a8-0x33e2ee (vaddr) is all Thumb (C++ EH support); mode-less sources there are Thumb
            if tag in ("m1_unnamed", "exidx") and THUMB_CLUSTER[0] <= a < THUMB_CLUSTER[1]:
                mode = "T"
            if PLT_START <= a < TEXT_END and (a, mode) not in self.entries:
                if not (mode == "A" and a % 4) and not (mode == "T" and a % 2):
                    self.entries[(a, mode)] = tag

        for r in csv.DictReader(open("analysis/code_pointers_in_data.csv")):
            add(int(r["target"], 16) + B, "T" if r["mode"] == "T32" else "A", "data_ptr")
        thumb_set = set()
        for r in csv.DictReader(open("analysis/thumb_functions.csv")):
            if not r["verdict"].startswith("GHIDRA WRONG"):
                thumb_set.add(int(r["entry"], 16) + B)
                add(int(r["entry"], 16) + B, "T", "thumb_m1")
        for a, (n, size, thumb) in m.funcs.items():
            add(a + B, "T" if thumb else "A", "dynsym")
            self.names[a + B], self.sizes[a + B] = n, size
        for a, n in m.labels.items():
            add(a + B, "A", "label")
            self.names.setdefault(a + B, n)
        for r in csv.DictReader(open("analysis/unnamed_code.csv")):
            a = int(r["start"], 16) + B
            add(a, "T" if r["thumb"] == "1" or (r["thumb"] == "" and a in thumb_set) else "A", "m1_unnamed")
        for a in m.exidx_starts():
            add(a + B, "T" if a + B in thumb_set else "A", "exidx")
        for r in csv.DictReader(open("analysis/pcrel_code_addrs.csv")):
            add(int(r["target"], 16) + B, "T" if r["target_mode_bit"] == "1" else "A", "pcrel")
        # relocated words inside .text that point into code (skinning3_dmr jump table, M3)
        for off, (t, _) in m.relocs.items():
            if t == 23 and off + B < TEXT_END:
                v = self.img.u32(off + B)
                if PLT_START <= v < TEXT_END:
                    add(v & ~1, "T" if v & 1 else "A", "textrel")
        for stub in m.plt:
            add(stub + B, "A", "plt")
            if self.img.u32(stub + B - 4) & 0xFFFF == 0x4778:  # Thumb "bx pc" veneer in front
                add(stub + B - 4, "T", "plt_thumb")
        # switch tables resolved in M1 from the cmp bound
        self.switches = {}
        for r in csv.DictReader(open("analysis/indirect_branches.csv")):
            if r["kind"] == "switch_table":
                # all 394 are `addls pc, pc, rX, lsl #2`: case k jumps to addr + 8 + 4k (M1 counted cases from the cmp bound)
                sa = int(r["addr"], 16) + B
                self.switches[sa] = [sa + 8 + 4 * k for k in range(int(r["n_targets"]))]
        # Seed callback observed in the iOS guest-fatal report. It is valid ARM code,
        # but is only reached through a runtime function pointer and is not found by
        # the static entry-point discovery above.
        add(0x007b949c, "A", "observed_runtime_callback")
        self._starts = None

    def starts(self):
        if self._starts is None:
            self._starts = sorted({a for a, _ in self.entries})
        return self._starts

    def end_of(self, a):
        size = self.sizes.get(a)
        if size:
            return a + size
        import bisect
        st = self.starts()
        i = bisect.bisect_right(st, a)
        return min(st[i] if i < len(st) else TEXT_END, TEXT_END)

    def note_entry(self, a, mode):
        if (a, mode) not in self.entries and PLT_START <= a < TEXT_END:
            self.entries[(a, mode)] = "discovered"
            self.pending.append((a, mode))
            self._starts = None

    NORETURN_IMPORTS = {"abort", "__stack_chk_fail", "__assert2", "_ZSt24__stl_throw_length_errorPKc",
                        "_ZSt24__stl_throw_out_of_rangePKc"}

    def is_noreturn(self, a):
        name = self.m.plt.get(a - IMAGE_BASE)
        return name in self.NORETURN_IMPORTS

    def valid(self, a, mode):
        return PLT_START <= a < TEXT_END and (a % 2 == 0 if mode == "T" else a % 4 == 0)


class _Synthetic:
    """A tail call placed where control falls off the end of a function's extent."""

    def __init__(self, lines):
        self.lines, self.w, self.succ = lines, None, []


def lift_function(prog, start, mode="A"):
    """Returns (c_source, info). Unsupported instructions become guest_trap() calls (recorded)."""
    name = prog.names.get(start, "")
    end = prog.end_of(start)
    fn = Function(prog, start, end, name, thumb=(mode == "T"))
    fname = fn_name(start, mode)
    if mode == "T":
        from lift_t32 import lift_function_t32
        return lift_function_t32(prog, start)
    seen, order, out, targets = set(), [start], {}, set()
    ncalls = 0
    while order:
        a = order.pop()
        if a in seen:
            continue
        seen.add(a)
        if not (fn.start <= a < fn.end):
            if prog.valid(a, "A"):
                prog.note_entry(a, "A")
                out[a] = _Synthetic([f"SYNC_OUT(); fn_{a:08x}(c); return; /* falls into next entry */"])
            else:
                fn.traps.append((a, "falls off the end of .text"))
                out[a] = _Synthetic([f'guest_trap(c, {h(a)}, "falls off the end of .text");'])
            targets.add(a)
            continue
        w = prog.img.u32(a)
        prev = prog.img.u32(a - 4) if a - 4 >= fn.start else None
        cx = Ctx(fn, a, w, prev)
        try:
            lift_insn(cx)
        except Unsupported as e:
            fn.traps.append((a, e.form))
            cx.lines, cx.succ, cx.falls = [f'guest_trap(c, {h(a)}, "{e.form}");'], [], False
        if w >> 28 not in (0xE, 0xF):
            cx.falls = True  # a conditional terminator (bxeq lr, popne {pc}, bne) falls through
        ncalls += len(cx.calls)
        out[a] = cx
        targets.update(cx.succ)
        order.extend(cx.succ)
        if cx.falls:
            order.append(a + 4)
    lines = [f"/* {name} */", f"void {fname}(CPUState* c) {{"]
    lines.append("    uint32_t " + ", ".join(f"r{i} = c->r[{i}]" for i in range(15)) + ";")
    lines.append("    uint32_t n = c->n, z = c->z, cf = c->c, v = c->v, q = c->q, ge = c->ge;")
    for a in sorted(out):
        cx = out[a]
        if a in targets:
            lines.append(f"L_{a:08x}:;")
        if cx.w is None:
            lines.append("    { " + " ".join(cx.lines) + " }")
            continue
        dis = next(_cs.disasm(cx.w.to_bytes(4, "little"), a), None)
        text = f"{dis.mnemonic} {dis.op_str}" if dis else "?"
        lines.append(f"    /* {a:08x}: {cx.w:08x}  {text.replace('*/', '* /')} */")
        cc = COND[cx.w >> 28] if cx.w >> 28 != 0xF else None
        body = " ".join(cx.lines)
        lines.append(f"    if ({cc}) {{ {body} }}" if cc else f"    {{ {body} }}")
    lines.append("L_exit:")
    lines.append("    SYNC_OUT();")
    lines.append("}")
    real = [c for c in out.values() if c.w is not None]
    info = {"insns": len(real), "traps": fn.traps, "calls": ncalls, "end": end,
            "uses_vfp": any(("c->s[" in " ".join(c.lines) or "c->d[" in " ".join(c.lines)) for c in real),
            "loops": any(t <= a for a, c in out.items() for t in c.succ),
            "mem": any(("ld" in " ".join(c.lines) or "st" in " ".join(c.lines)) for c in real)}
    return "\n".join(lines) + "\n", info


def lift_all(prog, log=None):
    """Lift every entry to a fixpoint (newly found call / tail-call targets become entries)."""
    done, results = set(), {}
    queue = sorted(prog.entries)
    while queue or prog.pending:
        if not queue:
            queue, prog.pending = sorted(prog.pending), []
        key = queue.pop()
        if key in done:
            continue
        done.add(key)
        results[key] = lift_function(prog, key[0], key[1])
        if log and len(done) % 5000 == 0:
            log(f"  lifted {len(done)} entries")
    return results


GUEST_LINE = re.compile(r"^ *?/\* ([0-9a-f]{8}): .*\*/$", re.M)


def load_overrides(path=os.path.join(os.path.dirname(__file__), "lift_overrides.txt")):
    """Guest addresses (ARM) of lifted functions the runtime may replace (see lift_overrides.txt)."""
    out = set()
    if os.path.exists(path):
        for line in open(path):
            line = line.split("#")[0].strip()
            if line:
                out.add(int(line.split()[0], 16))
    return out


def override_wrapper(name):
    """fn_X calls the runtime's replacement if one is installed, else the original body fn_X_orig."""
    return (f"void (*override_{name})(CPUState* c) = 0;\n"
            f"void {name}(CPUState* c) {{\n"
            f"    if (override_{name}) override_{name}(c); else {name}_orig(c);\n}}\n")


# The VFP/NEON registers and FPSCR in a local VRegs (runtime/lifted_rt.h; owner, 2026-11-11: the game's CPU cost). Plain text
# rewrite of a function's C: c->s[i] / c->d[i] / c->fpscr -> V.s[i] / V.d[i] / V.fpscr, the NEON helpers get &V; the
# registers the function uses (all 32 if it calls a NEON helper, whose ranges are run-time arguments) are loaded on entry and
# synced with CPUState next to every SYNC_OUT() / SYNC_IN() - every call, return and exit (checked: no exit without one).
_VREG_IDX = re.compile(r"c->([sd])\[(\d+)\]")
_VREG_HELPER = re.compile(r"\b(n_[a-z0-9_]+)\(c,")
VREGS_LOCAL = os.environ.get("VREGS_LOCAL", "1") == "1"  # VREGS_LOCAL=0: off (A/B, equiv)


# per helper: (positions after c of the D registers, how many from each: an int position of the count argument or a constant)
_HELPER_REGS = {
    "n_intop": ([0, 1, 2], 3), "n_shl_reg": ([0, 1, 2], 3), "n_bin32": ([0, 1, 2], 3), "n_mac32": ([0, 1, 2], 3),
    "n_padd32": ([0, 1, 2], "1"), "n_shift_imm": ([0, 1], 2), "n_cvt_fixed": ([0, 1], 2), "n_movl": ([0, 1], "2"),
    "n_mac32_scalar": ([0, 1], 3), "n_bin32_scalar": ([0, 1], 3), "n_ext": ([0, 1, 2], 3), "n_rev": ([0, 1], 2),
    "n_movn": ([0, 1], "2"), "n_un32": ([0, 1], 2), "n_dup": ([0], 1),
}
_HELPER_CALL = re.compile(r"\b(n_[a-z0-9_]+)\(c,([^;]*?)\);")


def _helper_regs(code):
    """The D registers the NEON helper calls in a function touch, or None if a call is not understood."""
    regs = set()
    for name, args in _HELPER_CALL.findall(code):
        a = [x.strip() for x in args.split(",")]
        try:
            if name == "n_ldst_multi":  # (addr, d, regs, inc, n, esize, load): d + k * inc (k < n) or d .. d + regs - 1
                d, nr, inc, n = int(a[1]), int(a[2]), int(a[3]), int(a[4])
                regs |= set(range(d, d + max(nr, (n - 1) * inc + 1)))
                continue
            pos, cnt = _HELPER_REGS[name]
            k = int(cnt) if isinstance(cnt, str) else int(a[cnt])
            for p in pos:
                r = int(a[p])
                regs |= set(range(r, r + k))
        except (KeyError, ValueError, IndexError):
            return None
    if any(r > 31 or r < 0 for r in regs):
        return None
    return regs


def vregs_local(code):
    if not VREGS_LOCAL or ("c->s[" not in code and "c->d[" not in code and "c->fpscr" not in code and not _VREG_HELPER.search(code)):
        return code
    if re.search(r"c->[sd]\[[^\]0-9]", code):  # a non-constant index: left as it is
        return code
    used = {int(i) // 2 if k == "s" else int(i) for k, i in _VREG_IDX.findall(code)}  # (&c->d[i] included)
    helper = _helper_regs(code)  # the NEON helpers' registers from their constant arguments (2026-11-11, the profile: the
    full = helper is None        # whole-file sync made the small SIMD functions slower); None: an unparsed call, all 32
    used = set(range(32)) if full else used | helper
    fp = "c->fpscr" in code or bool(_HELPER_CALL.search(code))  # (n_movn sets FPSCR.QC inside the helper)
    if full:
        vin, vout = "memcpy(V.d, c->d, sizeof V.d);", "memcpy(c->d, V.d, sizeof V.d);"
    else:
        vin = " ".join(f"V.d[{k}] = c->d[{k}];" for k in sorted(used))
        vout = " ".join(f"c->d[{k}] = V.d[{k}];" for k in sorted(used))
    if fp:
        vin += " V.fpscr = c->fpscr;"
        vout += " c->fpscr = V.fpscr;"
    out = code.replace("&c->d[", "&V.d[").replace("&c->s[", "&V.s[")
    out = out.replace("c->s[", "V.s[").replace("c->d[", "V.d[").replace("c->fpscr", "V.fpscr")
    out = _VREG_HELPER.sub(lambda m: m.group(1) + "(&V,", out)
    out = out.replace("SYNC_OUT();", "SYNC_OUT(); " + vout).replace("SYNC_IN();", "SYNC_IN(); " + vin)
    head = "uint32_t n = c->n, z = c->z, cf = c->c, v = c->v, q = c->q, ge = c->ge;"
    if out.count(head) != 1:  # not the usual prologue: left as it is
        return code
    return out.replace(head, head + "\n    VRegs V; " + vin, 1)


def write_output(prog, results, outdir, per_file=400):
    os.makedirs(outdir, exist_ok=True)
    keys = sorted(results)
    overrides = {k for k in keys if k[1] == "A" and k[0] in load_overrides()}
    with open(os.path.join(outdir, "lifted_decls.h"), "w") as f:
        f.write("/* generated by tools/lift.py */\n#pragma once\n#include \"lifted_rt.h\"\n")
        for a, mode in keys:
            f.write(f"void {fn_name(a, mode)}(CPUState* c);\n")
        for a, mode in sorted(overrides):
            n = fn_name(a, mode)
            f.write(f"void {n}_orig(CPUState* c);\nextern void (*override_{n})(CPUState* c);\n")
    files = []
    for i in range(0, len(keys), per_file):
        path = os.path.join(outdir, f"lifted_{i // per_file:03d}.c")
        files.append(path)
        with open(path, "w") as f:
            f.write('/* generated by tools/lift.py */\n' + ('' if VREGS_LOCAL else '#define LIFTED_VREGS_OFF\n') + '#include "lifted_decls.h"\n'
                    '#pragma clang diagnostic ignored "-Wunused-variable"\n'
                    '#pragma clang diagnostic ignored "-Wunused-but-set-variable"\n'
                    '#pragma clang diagnostic ignored "-Wunused-label"\n')
            for k in keys[i:i + per_file]:
                # debug line info = guest address: the C code of each instruction gets `#line <addr> "guest"`,
                # so a host PC maps back to the ARM instruction (crash logs, profilers)
                code = GUEST_LINE.sub(lambda mm: f'{mm.group(0)}\n#line {int(mm.group(1), 16)} "guest"',
                                      vregs_local(results[k][0]))
                if k in overrides:
                    n = fn_name(*k)
                    head = f"void {n}(CPUState* c) {{"
                    assert head in code, n
                    code = code.replace(head, f"void {n}_orig(CPUState* c) {{", 1) + override_wrapper(n)
                f.write(code)
    path = os.path.join(outdir, "lifted_table.c")
    files.append(path)
    with open(path, "w") as f:
        f.write('/* generated by tools/lift.py: guest code address (bit0 = Thumb) -> lifted function */\n'
                '#include "lifted_decls.h"\n#include "guest_dispatch_table.h"\n'
                "const LiftedEntry lifted_fn_table[] = {\n")
        for a, mode in sorted(keys, key=lambda k: k[0] | (k[1] == "T")):
            f.write(f"    {{0x{a | (mode == 'T'):08x}u, {fn_name(a, mode)}}},\n")
        f.write(f"}};\nconst uint32_t lifted_fn_count = {len(keys)};\n")
    return files


def all_functions():
    """(guest addr, size, name, thumb) for every exported function, from ElfMap (M4 compatibility)."""
    from elfmap import ElfMap
    m = ElfMap()
    return [(a + IMAGE_BASE, s, n, t) for a, (n, s, t) in sorted(m.funcs.items())]


def coverage(prog, results):
    by_src = collections.Counter(prog.entries[k] for k in results)
    forms = collections.Counter()
    fns_with = collections.Counter()
    for k, (_, info) in results.items():
        seen = set()
        for _, form in info["traps"]:
            forms[form] += 1
            if form not in seen:
                fns_with[form] += 1
                seen.add(form)
    full = sum(1 for _, info in results.values() if not info["traps"])
    return {"entries": len(results), "fully_lifted": full, "with_traps": len(results) - full,
            "entry_sources": dict(by_src), "trap_sites_by_form": dict(forms.most_common()),
            "functions_by_trap_form": dict(fns_with.most_common()),
            "instructions": sum(info["insns"] for _, info in results.values())}


def main(argv):
    if argv[0] == "all":
        prog = Program()
        results = lift_all(prog, log=print)
        out = argv[1] if len(argv) > 1 else os.path.join("recomp", "generated")
        files = write_output(prog, results, out)
        cov = coverage(prog, results)
        with open(os.path.join("analysis", "lift_coverage.json"), "w") as f:
            json.dump(cov, f, indent=1)
        print(json.dumps({k: v for k, v in cov.items() if k != "trap_sites_by_form"}, indent=1))
        print(f"wrote {len(files)} files to {out}")
    elif argv[0] == "emit":
        prog = Program()
        a = int(argv[1], 16)  # guest address
        print(lift_function(prog, a, argv[2] if len(argv) > 2 else "A")[0])


if __name__ == "__main__":
    main(sys.argv[1:])
