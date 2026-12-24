"""Checked Orbitals 1.0.5 native prompt entries. Public ABI observations: Liftoff docs/BUTTON_LAYOUT.md
and runtime/orbitals_buttons.c, a67f963. Independently generated wrappers, no game assets or code distributed.
"""
BUILD = "d6efcc0a51c1c792e1a83d986077ce97"
LOOKUP, ACTION = 0x40c8420, 0x40c7760
# Public entry, argument, element-stride, platform and store signatures; fail closed on a different image.
LOOKUP_WORDS = {
    LOOKUP: 0xd503237f, LOOKUP+4: 0xa9bc7bfd,
    0x40c84b8: 0x52800e0c, 0x40c8524: 0x5280030a, 0x40c852c: 0x3940016c,
    0x40c8550: 0xf9400568, 0x40b3f34: 0x9400513b, 0x4658368: 0x97e9c02e,
    # The widget caller: x19 is the widget, its owning local player from vtable slot 0x320 (ldr x8, [x19]; ldr x8, [x8, #0x320]).
    0x4658318: 0xf9400268, 0x4658320: 0xf9419108,
}
ACTION_WORDS = {
    ACTION: 0xd503237f, ACTION+4: 0xd10243ff, 0x40c77a0: 0xaa0203f4,
    0x40c77c8: 0xf90007f4, 0x40c77c4: 0x52800e1a, 0x40c7824: 0xb9403b08,
    0x40c7828: 0xb9406709, 0x40c7860: 0xf9401b09, 0x40c7874: 0xb9406908,
    0x40c7904: 0xb9402109, 0x40c7908: 0xb9404d0a, 0x40c7914: 0xf9402d0a,
    0x40c7918: 0x91014109, 0x40c7924: 0xb940610a, 0x40c792c: 0x1200054a,
    0x40c793c: 0xf9400d09, 0x40c7940: 0x52800308, 0x40c7948: 0x39400148,
    0x40c794c: 0x71000d1f, 0x40c7954: 0xb940114a, 0x40c79d0: 0xf9400548,
    0x40c79d4: 0xf94007e9, 0x40c79d8: 0xf9000128, 0x40c7610: 0x94000054,
    0x40d64b0: 0x97ffc4ac,
    # x6 is the widget's owning local player at both calls (vtable slot 0x320; mov x6, x0 / mov x6, x23), passed on (mov x1, x6).
    0x40c75ec: 0xf9419108, 0x40c75f4: 0xaa0003e6, 0x40d6470: 0xf9419108, 0x40d64ac: 0xaa1703e6, 0x40c77a4: 0xaa0603e1,
    # GetPlayerControllerID: ULocalPlayer::ControllerId at +0x100 (runtime/ui/glyphs/native_prompts.c); slot 0x320 is
    # GetOwningLocalPlayer (its Blueprint thunk: ldr x8, [x8, #0x320]).
    0x31f5648: 0xb9410100, 0x26cbbd8: 0xf9419108,
}

def targets(mod):
    if mod.name != "main" or not getattr(getattr(mod, "nso", None), "build_id", "").startswith(BUILD):
        return {}
    if not all(mod.in_text(mod.base + off) and mod.word(mod.base + off) == word
               for off, word in (LOOKUP_WORDS | ACTION_WORDS).items()):
        return {}
    return {mod.base + LOOKUP: "rt_native_prompt_lookup", mod.base + ACTION: "rt_native_prompt_action"}

def wrap(lines, entry, helper):
    public = f"f_{entry:x}"
    private = f"native_prompt_body_{entry:x}"
    decl = f"void {public}(Cpu *c) {{"
    assert lines.count(decl) == 1
    lines[lines.index(decl)] = f"static void {private}(Cpu *c) {{"
    return lines + [f"void {public}(Cpu *c) {{ {helper}(c, {private}); }}"]
