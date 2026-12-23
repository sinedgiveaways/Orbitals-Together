import sys
from pathlib import Path
from types import SimpleNamespace
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"recomp"))
import native_prompts as prompts

class Mod:
    name="main"
    base=0x7000000000
    nso=SimpleNamespace(build_id=prompts.BUILD+"00"*16)
    words=prompts.LOOKUP_WORDS | prompts.ACTION_WORDS
    def in_text(self, a): return a-self.base in self.words
    def word(self, a): return self.words[a-self.base]

def test_both_guards_and_wrapper():
    m=Mod()
    assert prompts.targets(m)=={m.base+prompts.LOOKUP:"rt_native_prompt_lookup", m.base+prompts.ACTION:"rt_native_prompt_action"}
    for entry, helper in prompts.targets(m).items():
        source=[f"void f_{entry:x}(Cpu *c) {{","    c->x[0]=42;","}"]
        out=prompts.wrap(source,entry,helper)
        assert out[-1]==f"void f_{entry:x}(Cpu *c) {{ {helper}(c, native_prompt_body_{entry:x}); }}"
        assert out[0]==f"static void native_prompt_body_{entry:x}(Cpu *c) {{"
    for off in m.words:
        bad=Mod();bad.words=dict(m.words);bad.words[off]^=1
        assert not prompts.targets(bad)
    bad=Mod();bad.nso=SimpleNamespace(build_id="00"*32)
    assert not prompts.targets(bad)
    bad=Mod();bad.name="sdk"
    assert not prompts.targets(bad)
