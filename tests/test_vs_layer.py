"""A vertex program that writes the layer or viewport index (sm86/translate/glsl/mem.py attr_word 0x64/0x68).

Why: efeb1e1df9b1 (the setup's dump, 08/12/2026) is a vertex program that stores the layer in a[0x64], as the
geometry programs do (geom.py gs_attr writes gl_Layer from the same address); attr_word refused it. A vertex stage
needs Vulkan 1.2's shaderOutputLayer/shaderOutputViewportIndex features (vk_device.c enables them where supported,
vk_pipeline.c refuses the module without them); a task or mesh program writes neither, and a fragment one is still
refused. No game data: the instructions are made up, with the fields the translator reads.
"""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "sm86/translate"))
from glsl.common import RZ, Unsupported  # noqa: E402
from glsl.core import Builder  # noqa: E402
from glsl.head import declarations  # noqa: E402


class Slot:
    width = 16


class Item:
    def __init__(self, value: int = 0, symbols: list[str] | None = None, slot_values: list | None = None) -> None:
        self.value, self.symbols, self.slot_values = value, symbols or [], slot_values or []


class Insn:
    """An instruction as the translator reads it: op, class, fields (Insn of sm86/translate/program.py)."""

    def __init__(self, op: str, cls: str = "x", sym: dict | None = None, **v) -> None:
        self.op, self.cls, self.pc = op, cls, 0
        self.f = {k: Item(x) for k, x in v.items()}
        for k, s in (sym or {}).items():
            self.f[k] = Item(0, [s])

    def v(self, name: str, default: int | None = None) -> int:
        if name in self.f:
            return self.f[name].value
        if default is None:
            raise KeyError(name)
        return default

    def sv(self, name: str) -> int:
        return self.v(name)

    def sym(self, name: str) -> str:
        it = self.f.get(name)
        return it.symbols[0] if it is not None and it.symbols else ""

    def has(self, name: str) -> bool:
        return name in self.f


def ast(addr: int, rb: int = 10) -> Insn:
    return Insn("AST", "ast__s", sym={"sz": "32"}, Ra=RZ, Ra_offset=addr, Rb=rb)


def test_vertex_ast_of_the_layer_writes_gl_layer():
    b = Builder(None, "vs")
    assert b.attr_mem(ast(0x64)) == "gl_Layer = int(r10);"


def test_vertex_ast_of_the_viewport_index_writes_gl_viewportindex():
    b = Builder(None, "vs")
    assert b.attr_mem(ast(0x68)) == "gl_ViewportIndex = int(r10);"


def test_fragment_ast_of_the_layer_stays_refused():
    b = Builder(None, "ps")
    with pytest.raises(Unsupported):
        b.attr_mem(ast(0x64))


def test_a_task_program_stays_refused():
    b = Builder(None, "vs")
    b.task = True
    with pytest.raises(Unsupported):
        b.attr_mem(ast(0x64))


def test_the_layer_write_asks_for_the_glsl_extension():
    # glslang refuses gl_Layer in a vertex shader without GL_ARB_shader_viewport_layer_array (checked 08/12/2026)
    b = Builder(None, "vs")
    assert "#extension GL_ARB_shader_viewport_layer_array : require" not in declarations(b, "vs", None)
    b.attr_mem(ast(0x64))
    assert b.uses_vs_layer
    assert "#extension GL_ARB_shader_viewport_layer_array : require" in declarations(b, "vs", None)
