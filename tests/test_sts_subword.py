"""STS of 8 and 16 bits (sm86/translate/glsl/mem.py shared_mem): the GLSL it writes, run by two threads that each store a
half of one 32-bit word, keeps both halves.

No GPU here: the compare-and-swap loop the translator writes is turned into Python line by line (its few forms are the
only GLSL this needs) and run by real threads that yield at random between its steps, so the loop's retry is taken.
"""

import random
import re
import sys
import threading
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "sm86/translate"))
from glsl.mem import MemOps
from glsl.common import Unsupported  # noqa: E402  (after the path)

M32 = 0xFFFFFFFF


class Insn:
    """What shared_mem reads of an instruction: STS.<sz> [R<ra> + offset], R<rb>."""

    op = "STS"

    def __init__(self, sz: str, rb: int = 7, offset: int = 0) -> None:
        self.sz, self.fields = sz, {"Rb": rb, "Ra_offset": offset}

    def sym(self, name: str) -> str:
        return {"sz": self.sz, "stride": ""}.get(name, "")

    def v(self, name: str) -> int:
        return self.fields[name]

    def sv(self, name: str) -> int:
        return self.fields.get(name, 0)

    def has(self, name: str) -> bool:
        return False


class Translator:
    uses_shared = False

    def __init__(self) -> None:
        self.regs: set[int] = set()

    def src_u(self, i: Insn, slot: str) -> str:
        return "r4"


def glsl(sz: str, offset: int = 0) -> str:
    return MemOps.shared_mem(Translator(), Insn(sz, 7, offset))


class Smem:
    """A shared word with an atomicCompSwap that fails when another thread changed the word, and random yields."""

    def __init__(self, word: int) -> None:
        self.word, self.lock, self.retries = word, threading.Lock(), 0

    def at(self) -> int:
        time.sleep(random.choice((0, 0, 0.0001)))
        return self.word

    def cas(self, old: int, new: int) -> int:
        time.sleep(random.choice((0, 0, 0.0001)))
        with self.lock:
            prev = self.word
            if prev == old:
                self.word = new & M32
            else:
                self.retries += 1
            return prev


def to_python(code: str) -> str:
    """The block shared_mem writes for an STS of 8 or 16 bits as Python source: its declarations, the mask arithmetic, the
    read of the word, and the one loop it has, a line each. Anything the translator adds beyond that fails here."""

    def conv(st: str) -> str:
        st = re.sub(r"^uint (\w+) = ", r"\1 = ", st.strip())
        st = re.sub(r"atomicCompSwap\(SMEM\(sts_w\), (\w+), (.+)\)$", r"mem.cas(\1, \2)", st)
        st = re.sub(r"(0x[0-9a-f]+|\b\d+)u\b", r"\1", st)
        st = st.replace("~sts_m", "(~sts_m & 0xffffffff)").replace("SMEM(sts_w)", "mem.at()")
        m = re.fullmatch(r"if \((.+)\) break", st)
        return f"if {m.group(1)}: break" if m else st

    body = code.strip()
    assert body.startswith("{") and body.endswith("}")
    head, loop = body[1:-1].split("for (;;)")
    inner = loop.strip()
    assert inner.startswith("{") and inner.endswith("}")
    lines = [conv(st) for st in head.split(";") if st.strip()]
    lines.append("while True:")
    lines += ["    " + conv(st) for st in inner[1:-1].split(";") if st.strip()]
    return "\n".join(lines)


def run(sz: str, thread_stores: list[tuple[int, int]], start: int = 0x11223344) -> tuple[int, int]:
    """Threads store (byte address, register value) into one word; returns (the word, the CAS retries)."""
    mem = Smem(start)
    src = compile(to_python(glsl(sz)), "<sts>", "exec")

    def store(addr: int, value: int) -> None:
        exec(src, {}, {"r4": addr, "r7": value, "mem": mem})  # noqa: S102  (the translator's own text, as Python)

    threads = [threading.Thread(target=store, args=s) for s in thread_stores]
    for t in threads:
        t.start()
    for t in threads:
        t.join()
    return mem.word, mem.retries


def test_the_loop_is_a_compare_and_swap():
    code = glsl("S16")
    assert "atomicCompSwap(SMEM(sts_w), sts_o," in code
    assert "for (;;)" in code and "break;" in code
    assert "atomicAnd" not in code and "atomicOr" not in code


def test_the_mask_follows_the_size():
    assert "0xffffu << sts_s" in glsl("S16")
    assert "0xffffu << sts_s" in glsl("U16")
    assert "0xffu << sts_s" in glsl("U8")
    assert "0xffu << sts_s" in glsl("S8")


def test_two_threads_each_store_a_half_and_both_halves_stay():
    random.seed(7)
    retried = 0
    for _ in range(400):
        # byte addresses 0 and 2 of the word at 0 (the base register is r4 itself: a store at r4)
        word, retries = run("S16", [(0, 0xAAAA), (2, 0xBBBB)])
        assert word == 0xBBBBAAAA, hex(word)
        retried += retries
    assert retried > 0, "the threads never met: the retry of the loop was not run"


def test_the_high_bits_of_the_register_and_the_sign_do_not_leak():
    word, _ = run("S16", [(0, 0xFFFF8001), (2, 0x12347FFF)])
    assert word == 0x7FFF8001


def test_four_threads_each_store_a_byte():
    random.seed(11)
    for _ in range(200):
        word, _ = run("U8", [(0, 0x1A1), (1, 0x2B2), (2, 0x3C3), (3, 0x4D4)])
        assert word == 0xD4C3B2A1


def test_the_other_half_keeps_its_value_when_one_thread_stores():
    word, _ = run("S16", [(2, 0xBEEF)], start=0x11223344)
    assert word == 0xBEEF3344


def test_a_size_with_no_form_is_still_refused():
    try:
        glsl("F16")
    except Unsupported as e:
        assert "STS.F16" in str(e)
    else:
        raise AssertionError("STS.F16 was taken")
