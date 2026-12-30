"""SM86 -> GLSL: helpers shared by glsl.Builder and its mixins (GLSL helper functions, operand names, tables)."""




# Shared memory past this many words (32 KiB) is more than some GPUs have (Adreno 7xx); such programs index it through
# SMEM_WRAP, a constant with this sentinel value that the runtime always rewrites (vk_spirv_patch.c spirv_clamp_shared,
# SMEM_WRAP_SENTINEL: keep the two equal): to the words kept where the array is cut, else to a power of two.
SMEM_PORTABLE_WORDS = 8192
SMEM_WRAP_SENTINEL = 0x7FFE5A3B


class Alternatives(Exception):
    """tex_key found that a handle register holds a different texture under different guards: alts is [(guard or None, key)],
    the first that holds wins, the last (guard None) is the rest. Builder.insn translates the instruction once per key and
    chains them with if / else. Not an Unsupported: nothing that catches those sees it unless insn lets it through."""

    def __init__(self, alts: list) -> None:
        super().__init__("texture handle chosen by a guard")
        self.alts = alts


class Unsupported(Exception):
    pass


# The console's warps are 32 lanes and the translated shaders keep that in any subgroup size (#244, 29/12/2026): a GPU
# that runs a stage in waves of 64 (the RX 580 and other GCN cards run every stage so, and their driver pins 32 on none)
# runs each wave as two warps. Lane l of the subgroup is lane l & 31 of warp l >> 5: ballots and lane masks are that
# warp's word of the 128-bit ones, a shuffle reads inside the warp, votes and reductions count the warp's lanes only.
# At 32 lanes (every GPU that pins 32, NVIDIA always) gl_SubgroupSize is 32 and each helper is the plain operation.
# Before: subgroupBallot(p).x gave lanes 32-63 the other warp's bits and subgroupShuffle(v, s & 31u) read it, so the
# Unreal culling's counts and compactions came out wrong and the RX 580 drew no world (issue #244, its log of 29/12/2026:
# "subgroup size 64 ... size control 1 (64-64, required stages 0x20)", "subgroup pin 32 on stages 0").
SG32_FN = """#define SG_LANE (gl_SubgroupInvocationID & 31u)
#define SG_WARP (gl_SubgroupInvocationID >> 5u)
#define SG_SRC(s) ((gl_SubgroupInvocationID & ~31u) | ((s) & 31u))
uint sg_word(uvec4 b) { uint w = SG_WARP; return w == 0u ? b.x : w == 1u ? b.y : w == 2u ? b.z : b.w; }
uint sg_ballot(bool p) { return sg_word(subgroupBallot(p)); }
bool sg_all(bool p) { return gl_SubgroupSize <= 32u ? subgroupAll(p) : sg_ballot(!p) == 0u; }
bool sg_any(bool p) { return gl_SubgroupSize <= 32u ? subgroupAny(p) : sg_ballot(p) != 0u; }
uint sg_first() { return SG_SRC(uint(findLSB(sg_ballot(true)))); }
bool sg_alleq(bool v) { return gl_SubgroupSize <= 32u ? subgroupAllEqual(v) : sg_all(subgroupShuffle(v, sg_first()) == v); }
bool sg_alleq(uint v) { return gl_SubgroupSize <= 32u ? subgroupAllEqual(v) : sg_all(subgroupShuffle(v, sg_first()) == v); }
bool sg_alleq(uvec2 v) { return gl_SubgroupSize <= 32u ? subgroupAllEqual(v) : sg_all(subgroupShuffle(v, sg_first()) == v); }"""

# A reduction over one warp's active lanes (REDUX): at 32 lanes the plain one; wider, one reduction per warp of the
# wave, each lane of the other warps giving the operation's identity, and each lane keeps its own warp's (no clustered
# operations: a GPU without them could not build the shader at all).
def sg_redux_fn(name: str, op: str, t: str, ident: str) -> str:
    return (f"{t} {name}({t} v) {{ if (gl_SubgroupSize <= 32u) return {op}(v); {t} r = v;\n"
            f"    for (uint w = 0u; w < gl_SubgroupSize / 32u; w++) {{ {t} x = {op}(SG_WARP == w ? v : {ident}); "
            f"if (SG_WARP == w) r = x; }}\n    return r; }}")


# SHFL as Ryujinx HelperFunctionManager.cs GenerateShuffle* (MIT): c = clamp (bits 0-4) | segment mask (bits 8-12);
# an out-of-range source lane keeps the thread's own value and clears the validity predicate. Lanes of a warp of 32
# (SG32_FN: the back end pins 32 where the driver allows it, else a wider wave holds several warps).
SHFL_FN = """uint shfl(uint v, uint src, uint c, uint mode, out bool ok) {
    uint lane = SG_LANE, seg = (c >> 8) & 31u, lo = lane & seg, hi = (c & 31u & ~seg) | lo;
    uint s;
    if (mode == 0u) { s = (src & ~seg) | lo; ok = s <= hi; }
    else if (mode == 1u) { s = lane - src; ok = int(s) >= int(lo); }
    else if (mode == 2u) { s = lane + src; ok = s <= hi; }
    else { s = lane ^ src; ok = s <= hi; }
    uint r = subgroupShuffle(v, SG_SRC(s));
    return ok ? r : v;
}"""

# The same in a fragment stage: a source lane in the thread's own 2x2 quad is read with the quad operations, the others
# with subgroupShuffle as above. A generic shuffle in a fragment shader may read a helper invocation, which AMD's
# Windows driver keeps active only for quad operations: white lines and speckles on surfaces in Liftoff (Dimi-Sama/
# OrbitalsPCRecomp #49, #57, fixed there the same way), and on Samro2364's RX 6650 XT in 0.6.18 (issue #25,
# 12/12/2026). The three swaps run before any branch, in the quad's uniform control flow.
SHFL_FS_FN = """uint shfl(uint v, uint src, uint c, uint mode, out bool ok) {
    uint lane = SG_LANE, seg = (c >> 8) & 31u, lo = lane & seg, hi = (c & 31u & ~seg) | lo;
    uint s;
    if (mode == 0u) { s = (src & ~seg) | lo; ok = s <= hi; }
    else if (mode == 1u) { s = lane - src; ok = int(s) >= int(lo); }
    else if (mode == 2u) { s = lane + src; ok = s <= hi; }
    else { s = lane ^ src; ok = s <= hi; }
    uint qh = subgroupQuadSwapHorizontal(v), qv = subgroupQuadSwapVertical(v), qd = subgroupQuadSwapDiagonal(v);
    s &= 31u;
    uint r, d = (s ^ lane) & 3u;
    if ((s >> 2) == (lane >> 2)) r = d == 0u ? v : d == 1u ? qh : d == 2u ? qv : qd;
    else r = subgroupShuffle(v, SG_SRC(s));
    return ok ? r : v;
}"""

# LDSM.16.M88 / MT88 as PTX ldmatrix.sync.aligned.m8n8.shared.b16 lays it out (PTX ISA, "Warp-level matrix load
# instruction: ldmatrix"): lanes 8i..8i+7 hold the row addresses of matrix i; lane t receives row t/4, columns
# 2(t%4) and 2(t%4)+1 as one register, or with .trans (MT88) those of the transposed matrix.
LDSM_FN = """uint smem16(uint b) { return (SMEM(b >> 2) >> ((b & 2u) * 8u)) & 0xffffu; }
uint ldsm(uint a, uint i, bool trans) {
    uint lane = SG_LANE, r = lane >> 2, q = lane & 3u;
    uint p = subgroupShuffle(a, SG_SRC(i * 8u + r)), c0 = subgroupShuffle(a, SG_SRC(i * 8u + 2u * q)),
         c1 = subgroupShuffle(a, SG_SRC(i * 8u + 2u * q + 1u));
    return trans ? smem16(c0 + 2u * r) | (smem16(c1 + 2u * r) << 16) : SMEM((p >> 2) + q);
}"""

# MOVM.16.MT88 as PTX movmatrix.sync.aligned.m8n8.trans.b16: lane t holds row t/4, columns 2(t%4) and 2(t%4)+1 of an
# 8x8 matrix of 16-bit elements, and receives the same of its transpose: element (row, col) sits in lane row*4 + col/2.
MOVM_FN = """uint movm(uint v) {
    uint lane = SG_LANE, r = lane >> 2, q = lane & 3u, sh = (r & 1u) * 16u;
    uint lo = subgroupShuffle(v, SG_SRC(2u * q * 4u + (r >> 1))), hi = subgroupShuffle(v, SG_SRC((2u * q + 1u) * 4u + (r >> 1)));
    return ((lo >> sh) & 0xffffu) | (((hi >> sh) & 0xffffu) << 16);
}"""

# HMMA.16816.F16 as PTX mma.sync.aligned.m16n8k16.row.col.f16.f16.f16.f16 lays out its fragments (PTX ISA, "Matrix
# Fragments for mma.m16n8k16 with floating point type"): group g = lane/4, t = lane%4; A a0 (row g, k 2t..2t+1), a1
# (row g+8), a2 (row g, k 2t+8..), a3 (row g+8, k 2t+8..); B b0 (k 2t..2t+1, column g), b1 (k 2t+8..); C and D c0 (row
# g, columns 2t..2t+1), c1 (row g+8). Products summed in fp32 and rounded to fp16 once, at the end.
HMMA_FN = """void hmma(uint a0, uint a1, uint a2, uint a3, uint b0, uint b1, uint c0, uint c1, out uint d0, out uint d1) {
    uint lane = SG_LANE, g = lane >> 2, t = lane & 3u;
    vec2 lo = unpackHalf2x16(c0), hi = unpackHalf2x16(c1);
    for (uint s = 0u; s < 4u; s++) {
        uint from = SG_SRC(g * 4u + s);
        vec2 ar0 = unpackHalf2x16(subgroupShuffle(a0, from)), ar1 = unpackHalf2x16(subgroupShuffle(a1, from));
        vec2 ar2 = unpackHalf2x16(subgroupShuffle(a2, from)), ar3 = unpackHalf2x16(subgroupShuffle(a3, from));
        for (uint j = 0u; j < 2u; j++) {
            uint col = SG_SRC((2u * t + j) * 4u + s);
            vec2 bk0 = unpackHalf2x16(subgroupShuffle(b0, col)), bk1 = unpackHalf2x16(subgroupShuffle(b1, col));
            lo[j] += dot(ar0, bk0) + dot(ar2, bk1);
            hi[j] += dot(ar1, bk0) + dot(ar3, bk1);
        }
    }
    d0 = packHalf2x16(lo);
    d1 = packHalf2x16(hi);
}"""

# FMNMX returns the other operand when one is NaN and .SAT turns NaN into 0; GLSL's min, max and clamp leave NaN
# undefined (RADV propagates it). GLSL.std.450 NMin, NMax and NClamp say exactly that and lower to one min or max:
# SavageWindRecomp (MIT) runtime/nvn/maxwell/translate.c, -18.5 % ACO instructions there.
NMINMAX_FN = """spirv_instruction(set = "GLSL.std.450", id = 79) float nmin(float a, float b);
spirv_instruction(set = "GLSL.std.450", id = 80) float nmax(float a, float b);
spirv_instruction(set = "GLSL.std.450", id = 81) float nclamp(float x, float lo, float hi);
spirv_instruction(set = "GLSL.std.450", id = 81) vec2 nclamp(vec2 x, vec2 lo, vec2 hi);"""

# PRMT (IDX mode), as PTX prmt.b32 d, a, b, sel: the bytes {b, a} (a = bytes 0-3, b = 4-7); output byte k takes the
# byte named by selector nibble k (bits 0-2); bit 3 replicates that byte's sign bit.
PRMT_FN = """uint prmt(uint a, uint sel, uint b) {
    uint r = 0u;
    for (int k = 0; k < 4; k++) {
        uint n = (sel >> (4 * k)) & 15u, src = (n & 4u) != 0u ? b : a;
        uint byte = (src >> (8u * (n & 3u))) & 255u;
        if ((n & 8u) != 0u) byte = (byte & 128u) != 0u ? 255u : 0u;
        r |= byte << (8 * k);
    }
    return r;
}"""

# LOP3's 8-bit truth table: bit (a << 2 | b << 1 | c) of lut is the result for those input bits.
LOP3_FN = """uint lop3(uint a, uint b, uint c, uint l) {
    uint r = 0u;
    if ((l & 1u) != 0u) r |= ~a & ~b & ~c;
    if ((l & 2u) != 0u) r |= ~a & ~b & c;
    if ((l & 4u) != 0u) r |= ~a & b & ~c;
    if ((l & 8u) != 0u) r |= ~a & b & c;
    if ((l & 16u) != 0u) r |= a & ~b & ~c;
    if ((l & 32u) != 0u) r |= a & ~b & c;
    if ((l & 64u) != 0u) r |= a & b & ~c;
    if ((l & 128u) != 0u) r |= a & b & c;
    return r;
}"""


RZ, PT, URZ = 255, 7, 63
MUFU = {"COS": "cos({})", "SIN": "sin({})", "EX2": "exp2({})", "LG2": "log2({})", "RCP": "(1.0 / {})",
        "RSQ": "inversesqrt({})", "SQRT": "sqrt({})"}  # fmt: skip
# SM70+ MUFU.SIN/COS take turns: sin(2*pi*x) (eden-nx2 NX2_NOTES.md row 95)
TURNS = {"COS", "SIN"}
# FMUL .Dn/.Mn: the product times 1/n or n (a power of two: exact, so a multiply by the constant)
FMUL_SCALE = {"D2": " * 0.5", "D4": " * 0.25", "D8": " * 0.125", "M2": " * 2.0", "M4": " * 4.0", "M8": " * 8.0"}
# Float compares: glslc makes < <= > >= == ordered (false with a NaN) and != unordered (OpFUnordNotEqual); SM86's ..U
# forms are true with a NaN and NE is ordered, as PTX setp.ltu / setp.ne. Read as the plain operator, GEU/GTU/LEU (45 %
# of the first game's FSETP) were false with a NaN.
FCMP = {"LT": "({a} < {b})", "EQ": "({a} == {b})", "LE": "({a} <= {b})", "GT": "({a} > {b})", "GE": "({a} >= {b})",
        "NE": "({a} < {b} || {a} > {b})", "NEU": "({a} != {b})", "LTU": "!({a} >= {b})", "LEU": "!({a} > {b})",
        "GTU": "!({a} <= {b})", "GEU": "!({a} < {b})", "EQU": "!({a} < {b} || {a} > {b})"}  # fmt: skip


def fcmp(op: str, a: str, b: str) -> str | None:
    """The bool GLSL of float compare op on a and b (operand expressions, braces-free), None if op is unknown."""
    t = FCMP.get(op)
    return t.replace("{a}", f"({a})").replace("{b}", f"({b})") if t else None
ICMP = {"LT": "<", "EQ": "==", "LE": "<=", "GT": ">", "NE": "!=", "GE": ">="}
BOP = {"AND": "&&", "OR": "||", "XOR": "!="}


def lop3_forms() -> dict[int, str]:
    """LOP3 lookup table -> the shortest expression of a, b, c with ~ & | ^ that has it (breadth first over up to three
    operators, operands possibly negated): masks a = 0xF0, b = 0xCC, c = 0xAA as Ryujinx's LOP3 decoding."""
    leaves = {0xF0: "{a}", 0xCC: "{b}", 0xAA: "{c}", 0x0F: "~{a}", 0x33: "~{b}", 0x55: "~{c}", 0x00: "0u",
              0xFF: "0xffffffffu"}  # fmt: skip
    forms = dict(leaves)
    for _ in range(3):
        found = {}
        for m1, e1 in list(forms.items()):
            for m2, e2 in leaves.items():
                for m, op in ((m1 & m2, "&"), (m1 | m2, "|"), (m1 ^ m2, "^")):
                    if m not in forms and m not in found:
                        found[m] = f"({e1} {op} {e2})"
        forms.update(found)
    return forms


LOP3_FORMS = lop3_forms()


def reg(n: int) -> str:
    return "0u" if n == RZ else f"r{n}"


def multi_load(loads: list[tuple[int, str]]) -> str:
    """Several destination registers from several reads: every word is read before any is written, because the address
    may sit in a destination (`LDG.E.128 R16, [R16.64]` read three words from the first one's value: kart and track
    FS lit by garbage, a black race, 31/10/2026)."""
    if len(loads) < 2:
        return " ".join(f"r{n} = {w};" for n, w in loads)
    tmp = ", ".join(f"lw{k} = {w}" for k, (_, w) in enumerate(loads))
    return f"{{ uint {tmp}; {' '.join(f'r{n} = lw{k};' for k, (n, _) in enumerate(loads))} }}"


def pred(n: int, neg: int = 0, u: bool = False) -> str:
    p = "true" if n == PT else f"{'up' if u else 'p'}{n}"
    return f"!{p}" if neg else p


def fbits(x: int) -> str:
    """A float immediate given as its bit pattern, as an exact GLSL float."""
    return f"uintBitsToFloat({x:#x}u)"
