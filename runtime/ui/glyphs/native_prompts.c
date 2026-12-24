// Independent native Unreal icon selection for Orbitals update 1.0.5. Public ABI facts: Liftoff
// docs/BUTTON_LAYOUT.md, runtime/orbitals_buttons.c (a67f963). The codegen guards check the build and
// instruction signatures. No game textures or game code are packaged. Experimental, disabled by default.
#include "cpu.h"
#include "host.h"
#include "cfg.h"
#include "input.h"
#include "input_map.h"
#include "glyphs.h"
#include "platform/platform.h"
#include "dispatch.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

enum { MAX_KEYS = 512, MAX_PLATFORMS = 32 };
#define BASE 0x7000000000ull
#define FNAME (BASE + 0x2547e0ull)
#define EKEY_BOTTOM (BASE + 0x953c028ull)
#define EKEY_RIGHT (BASE + 0x953c040ull)
typedef struct { uint64_t key, icon[4]; } Entry;
typedef struct { Entry e[MAX_KEYS]; unsigned count; } Icons;
typedef struct { int pad, action; const char *name; } PadKey;
// The original Switch key is positional. Map the action through the user's current bindings
// to the actual physical button, then pick that key's native platform texture.
static const PadKey keys[] = {
    {PAD_SOUTH,B_B,"Gamepad_FaceButton_Bottom"}, {PAD_EAST,B_A,"Gamepad_FaceButton_Right"},
    {PAD_WEST,B_Y,"Gamepad_FaceButton_Left"}, {PAD_NORTH,B_X,"Gamepad_FaceButton_Top"},
    {PAD_L,B_L,"Gamepad_LeftShoulder"}, {PAD_R,B_R,"Gamepad_RightShoulder"},
    {PAD_ZL,B_ZL,"Gamepad_LeftTrigger"}, {PAD_ZR,B_ZR,"Gamepad_RightTrigger"},
    {PAD_LSTICK,B_STICK_L,"Gamepad_LeftThumbstick"}, {PAD_RSTICK,B_STICK_R,"Gamepad_RightThumbstick"},
    {PAD_START,B_PLUS,"Gamepad_Special_Right"}, {PAD_BACK,B_MINUS,"Gamepad_Special_Left"},
    {PAD_DPAD_UP,B_UP,"Gamepad_DPad_Up"}, {PAD_DPAD_DOWN,B_DOWN,"Gamepad_DPad_Down"},
    {PAD_DPAD_LEFT,B_LEFT,"Gamepad_DPad_Left"}, {PAD_DPAD_RIGHT,B_RIGHT,"Gamepad_DPad_Right"},
    // Enhanced Input maps the triggers as axes: Sined's 23/12 run kept the Switch ZL/ZR icons with the names above only.
    // After the main names, so a button's own entry is preferred as the replacement.
    {PAD_ZL,B_ZL,"Gamepad_LeftTriggerAxis"}, {PAD_ZR,B_ZR,"Gamepad_RightTriggerAxis"},
    // Stick axes: the same stick on every controller, so the same key's texture for the platform (action -1).
    {PAD_LSTICK,-1,"Gamepad_Left2D"}, {PAD_LSTICK,-1,"Gamepad_LeftX"}, {PAD_LSTICK,-1,"Gamepad_LeftY"},
    {PAD_RSTICK,-1,"Gamepad_Right2D"}, {PAD_RSTICK,-1,"Gamepad_RightX"}, {PAD_RSTICK,-1,"Gamepad_RightY"},
};
#define NKEYS (sizeof keys / sizeof keys[0])
static uint64_t names[NKEYS];
// Menu panels whose prompts all belong to player 1's local player (player 2 has none yet), named in the game's widget
// trees (Sined's 24/12 run, the outer chains log_panel wrote): the panel is the prompt icon's outer's outer. The lobby
// names its two by player; the character choice and the synced cutscene skip by character (character 1 Maki, 2 Omura,
// as EPlayerCharacter): their player is the one who picked it (p1_character), Maki player 1's when that is unknown.
static const struct { const char *name; int player, character; } panels[] = {
    {"PlayerReadyWidget1",0,0}, {"PlayerReadyWidget2",1,0}, {"MakiReady",0,1}, {"OmuraReady",1,2}, {"MakiPrompt",0,1},
    {"OmuraPrompt",1,2},
};
#define NPANELS (sizeof panels / sizeof panels[0])
static uint64_t panel_names[NPANELS];
static int name_state;
static unsigned reports[9];   // 7: menu panels, 8: unknown keys
static int guest_span(uint64_t a,size_t n) {
    return a && a < (1ull << 39) && n <= (1ull << 39) - a;
}
static int readmem(uint64_t a, void *p, size_t n) {
    return guest_span(a,n) && plat_mem_read(a,p,n);
}
static uint32_t u32(const unsigned char *p) { uint32_t x; memcpy(&x,p,4); return x; }
static uint64_t u64(const unsigned char *p) { uint64_t x; memcpy(&x,p,8); return x; }
static int writable(uint64_t a, size_t n) {
    RtMemoryInfo m;
    return a && !(a & 7) && n <= (1ull << 39) && a < (1ull << 39) - n &&
           !mem_query(a, &m) && (m.perm & 3) == 3 && a >= m.base && a-m.base <= m.size &&
           n <= m.size-(a-m.base) && plat_mem_readable(a,n);
}
static void report(unsigned i, const char *s, int platform) {
    if (__atomic_fetch_add(&reports[i],1,__ATOMIC_RELAXED)<12)
        rt_log("native prompts: %s platform=%d",s,platform);
}
static void report_player(unsigned i, const char *s, int platform, int player, const char *key) {
    if (__atomic_fetch_add(&reports[i],1,__ATOMIC_RELAXED)<24)
        rt_log("native prompts: %s platform=%d player=%d key=%s",s,platform,player+1,key?key:"?");
}
// Copy the live-bit words before using a sparse array. Never treat its freed slots as objects.
static int flags(unsigned char *header, unsigned inline_at, unsigned heap_at, unsigned bits_at,
                 unsigned cap_at, unsigned num, unsigned capacity, unsigned free_count, unsigned limit, uint32_t *out) {
    unsigned bits=u32(header+bits_at), cap=u32(header+cap_at);
    if(num>capacity || capacity>limit || free_count>num || bits!=num || cap<bits) return 0;
    uint64_t heap=u64(header+heap_at);
    size_t bytes=((size_t)bits+31)/32 * 4;
    if(heap) { if((heap&3) || !readmem(heap,out,bytes)) return 0; }
    else { if(cap>128) return 0; memcpy(out,header+inline_at,bytes); }
    unsigned live=0;
    for(unsigned i=0;i<bits;i++) live+=(out[i/32]>>(i%32))&1;
    return live==num-free_count;
}
static int live(const uint32_t *bits,unsigned i) { return (bits[i/32]>>(i%32))&1; }
static int scan_icons(uint64_t asset, Icons *out) {
    unsigned char head[0x68];
    uint32_t allocated[MAX_KEYS/32]={0};
    out->count=0;
    if((asset&7)||!readmem(asset,head,sizeof head)) return 0;
    unsigned n=u32(head+0x38), cap=u32(head+0x3c), free_count=u32(head+0x64);
    uint64_t data=u64(head+0x30);
    if(!flags(head,0x40,0x50,0x58,0x5c,n,cap,free_count,MAX_KEYS,allocated)) return 0;
    if(n && ((data&7) || !guest_span(data,n*0x70ull) || !plat_mem_readable(data,n*0x70ull))) return 0;
    for(unsigned i=0;i<n;i++) if(live(allocated,i)) {
        unsigned char elt[0x70];
        if(!readmem(data+i*0x70ull,elt,sizeof elt)) return 0;
        Entry e={.key=u64(elt)};
        if(!e.key) return 0;
        for(unsigned j=0;j<out->count;j++) if(out->e[j].key==e.key) return 0;
        uint32_t inner[1]={0};
        unsigned ni=u32(elt+0x20), ci=u32(elt+0x24), fi=u32(elt+0x4c), seen=0;
        uint64_t di=u64(elt+0x18);
        if(!flags(elt,0x28,0x38,0x40,0x44,ni,ci,fi,MAX_PLATFORMS,inner)) return 0;
        if(ni&&((di&7)||!guest_span(di,ni*0x18ull)||!plat_mem_readable(di,ni*0x18ull))) return 0;
        for(unsigned j=0;j<ni;j++) if(live(inner,j)) {
            unsigned char v[0x18];
            if(!readmem(di+j*0x18ull,v,sizeof v)) return 0;
            unsigned p=v[0];
            if(p>3) continue;
            if(seen&(1u<<p)) return 0;
            seen|=1u<<p;
            uint64_t texture=u64(v+8);
            if(texture && ((texture&7)||!guest_span(texture,8)||!plat_mem_readable(texture,8))) return 0;
            e.icon[p]=texture;
        }
        out->e[out->count++]=e;
    }
    return 1;
}
static const Entry *find(const Icons *a,uint64_t key) {
    if(!key)return NULL;
    for(unsigned i=0;i<a->count;i++) if(a->e[i].key==key)return &a->e[i];
    return NULL;
}
// FName is looked up, never inserted. Verify the two independently known EKeys globals before
// publishing any results. The only guest scratch is below SP, as in the existing checkpoint hook.
static int init_names(Cpu *c) {
    int state=__atomic_load_n(&name_state,__ATOMIC_ACQUIRE);
    if(state==2)return 1;
    if(state!=0||!rt_dispatch_lookup(FNAME))return 0;
    uint64_t bottom,right;
    if(!readmem(EKEY_BOTTOM,&bottom,8)||!readmem(EKEY_RIGHT,&right,8)||!bottom||!right||bottom==right)return 0;
    uint64_t at=(c->sp-0x200)&~15ull, found[NKEYS]={0};
    if(c->sp<0x200||!writable(at,0x100))return 0;
    int expected=0;
    if(!__atomic_compare_exchange_n(&name_state,&expected,1,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return 0;
    Cpu saved=*c;
    for(unsigned i=0;i<NKEYS;i++) {
        uint16_t text[64]={0}; size_t n=strlen(keys[i].name);
        for(size_t j=0;j<n;j++)text[j]=(uint8_t)keys[i].name[j];
        ST64(at,0); memcpy((void*)(uintptr_t)(at+16),text,sizeof text);
        c->sp=at;
        rt_call(c,FNAME,3,at,at+16,(uint64_t)0);
        found[i]=LD64(at); *c=saved;
    }
    uint64_t panel_found[NPANELS]={0};
    for(unsigned i=0;i<NPANELS;i++) {
        uint16_t text[64]={0}; size_t n=strlen(panels[i].name);
        for(size_t j=0;j<n;j++)text[j]=(uint8_t)panels[i].name[j];
        ST64(at,0); memcpy((void*)(uintptr_t)(at+16),text,sizeof text);
        c->sp=at;
        rt_call(c,FNAME,3,at,at+16,(uint64_t)0);
        panel_found[i]=LD64(at); *c=saved;
    }
    for(unsigned i=0;i<NPANELS;i++) for(unsigned j=0;j<i;j++)
        if(panel_found[i]&&panel_found[i]==panel_found[j])panel_found[i]=panel_found[j]=0;   // ambiguous: neither
    memcpy(panel_names,panel_found,sizeof panel_names);
    int ok=found[0]==bottom&&found[1]==right&&found[2]&&found[3];
    for(unsigned i=0;i<NKEYS;i++) for(unsigned j=0;j<i;j++)
        if(found[i]&&found[i]==found[j])ok=0;
    if(ok)memcpy(names,found,sizeof names);
    __atomic_store_n(&name_state,ok?2:-1,__ATOMIC_RELEASE);
    report(0,ok?"native face keys verified":"native key identity mismatch; stock retained",0);
    return ok;
}
// On by default: one atomic load per call while the setting has not changed (these run on the game thread).
static int enabled(void) {
    static unsigned seen = ~0u;
    static int on;
    unsigned v = cfg_version();
    if (__atomic_load_n(&seen, __ATOMIC_ACQUIRE) != v) {
        const char *opt = cfg_get("ORBITALS_NATIVE_PROMPTS");   // on unless 0 (Sined, 24/12/2026)
        __atomic_store_n(&on, !opt || strcmp(opt, "0") != 0, __ATOMIC_RELAXED);
        __atomic_store_n(&seen, v, __ATOMIC_RELEASE);
    }
    return __atomic_load_n(&on, __ATOMIC_RELAXED);
}
// The player a prompt is for, from the widget's owning ULocalPlayer (vtable slot 0x320 is GetOwningLocalPlayer: its
// Blueprint thunk main+0x26cbbb0 calls it; Sined's 23/12 run showed it is not the player controller). Its ControllerId
// is at +0x100, as the game's GetPlayerControllerID reads it (main+0x31f5648); the words are checked by
// recomp/native_prompts.py. -1 when unknown: player 1's icons then.
#define LP_CONTROLLER_ID 0x100ull
static int player_of(uint64_t lp) {
    int32_t id=-1;
    if(!lp||(lp&7)||!readmem(lp+LP_CONTROLLER_ID,&id,4))return -1;
    static uint64_t seen[4];   // logs each new local player once, with its ControllerId (a few per run)
    for(unsigned i=0;i<4;i++){
        uint64_t was=__atomic_load_n(&seen[i],__ATOMIC_RELAXED);
        if(was==lp)break;
        if(!was&&__atomic_compare_exchange_n(&seen[i],&was,lp,0,__ATOMIC_RELAXED,__ATOMIC_RELAXED)){
            rt_log("native prompts: local player %#llx ControllerId %d",(unsigned long long)lp,id);break;
        }
    }
    return id>=0&&id<INPUT_MAX_PLAYERS?id:-1;
}
// The key lookup's widget caller (main+0x4658140) holds the widget in x19 and asks it for its owning local player
// through vtable slot 0x320 just before the call; asked again here the same way. The other caller (a Blueprint thunk)
// has none.
#define KEY_WIDGET_RETURN (BASE + 0x465836cull)
#define WIDGET_OWNING_LOCAL_PLAYER 0x320ull
static uint64_t widget_player(Cpu *c) {
    uint64_t widget=c->x[19], vt=0, fn=0;
    if(c->x[30]!=KEY_WIDGET_RETURN||!widget||(widget&7)||!readmem(widget,&vt,8)||!vt||(vt&7)||
       !readmem(vt+WIDGET_OWNING_LOCAL_PLAYER,&fn,8)||!rt_dispatch_lookup(fn))return 0;
    Cpu saved=*c;
    uint64_t lp=rt_call(c,fn,1,widget);
    *c=saved;
    return lp;
}
// ---- which panel a menu prompt sits in (diagnosis, 23/12/2026)
// In "Partie locale" and the character choice every widget belongs to player 1's local player (player 2 has none yet):
// Sined's third run. The panel a prompt sits in may tell the two apart: its outer chain (UObjectBase: class +0x10,
// name +0x18, outer +0x20, as main+0x3e5fd0 reads the class) is logged once per prompt widget, with the names from the
// game's own FName::ToString (main+0x257070, as Conv_NameToString's thunk main+0x2eeaf50 calls it; FMemory::Free
// main+0xbf040 after). Those words are checked here at run time, so this needs no new setup.
#define ACTION_RET_WIDGET_X19 (BASE + 0x40c7614ull)   // after main+0x40c7610: x19 is the widget
#define ACTION_RET_WIDGET_X21 (BASE + 0x40d64b4ull)   // after main+0x40d64b0: the widget is [x21 + 0xf0]
#define NAME_TO_STRING (BASE + 0x257070ull)
#define MEMORY_FREE (BASE + 0xbf040ull)
static int names_ok;   // 0 unchecked, 1 usable, -1 not
static int name_helpers(void) {
    int st=__atomic_load_n(&names_ok,__ATOMIC_ACQUIRE);
    if(st)return st>0;
    static const struct { uint64_t at; uint32_t word; } w[] = {
        {BASE+0x2eeb0d4ull,0x974dafe7}, {BASE+0x2eeb0ecull,0x97474fd5}, {BASE+0x40d6440ull,0xf9407aa0},
        {BASE+0x40c7610ull,0x94000054}, {BASE+0x40d64b0ull,0x97ffc4ac},
    };
    int ok=rt_dispatch_lookup(NAME_TO_STRING)&&rt_dispatch_lookup(MEMORY_FREE);
    for(unsigned i=0;ok&&i<sizeof w/sizeof w[0];i++){uint32_t v=0;ok=readmem(w[i].at,&v,4)&&v==w[i].word;}
    __atomic_store_n(&names_ok,ok?1:-1,__ATOMIC_RELEASE);
    if(!ok)rt_log("native prompts: name helpers not found, no panel names");
    return ok;
}
// The name of the FName at guest address fname, ASCII (others as '?'), into out; scratch below SP as init_names.
static void fname_text(Cpu *c, uint64_t fname, char *out, size_t n) {
    out[0]=0;
    uint64_t at=(c->sp-0x200)&~15ull, v=0;
    if(!readmem(fname,&v,8)||c->sp<0x200||!writable(at,0x40))return;
    Cpu saved=*c;
    ST64(at,v); ST64(at+16,0); ST64(at+24,0);
    c->x[8]=at+16;
    rt_call(c,NAME_TO_STRING,1,at);
    uint64_t data=LD64(at+16); int32_t len=(int32_t)LD64(at+24);
    size_t k=0;
    if(data&&len>0){
        uint16_t t[64]; size_t m=(size_t)len<64?(size_t)len:64;
        if(readmem(data,t,m*2))for(size_t i=0;i<m&&k+1<n&&t[i];i++)out[k++]=t[i]<128?(char)t[i]:'?';
        rt_call(c,MEMORY_FREE,1,data);
    }
    out[k]=0;
    *c=saved;
}
// The prompt widget, read at the wrapper's entry (the caller's x30, x19, x21).
static uint64_t action_widget(const Cpu *c) {
    uint64_t widget=0;
    if(c->x[30]==ACTION_RET_WIDGET_X19)widget=c->x[19];
    else if(c->x[30]==ACTION_RET_WIDGET_X21&&!readmem(c->x[21]+0xf0,&widget,8))widget=0;
    return widget&7?0:widget;
}
// ---- which character player 1 plays (Sined's 24/12 run: swapping the characters left the panels' icons behind)
// The game's reflection data gives the offsets, checked here at run time against the property tables themselves:
// UPlayer::PlayerController +0x30 (its property params main+0x84f1df8), AController::PlayerState +0x2b0 (main+0x83da4f0),
// AOrbFrontEndPlayerState::PlayerCharacterSelection +0x368 (main+0x88720f0, the character choice) and
// AOrbBasePlayerController::MainCharacterEnum +0x7c0 (main+0x8816748, in a level). The two classes are the cached
// StaticClass globals their getters read (main+0x4451c40, main+0x440ad90). IsA as main+0x3e5fd0 does it: the class's
// base chain (+0x30) at the target's depth (+0x38) is the target's own entry.
#define LP_PLAYER_CONTROLLER 0x30ull
#define PC_PLAYER 0x348ull
#define PC_PLAYER_STATE 0x2b0ull
#define PS_CHARACTER_SELECTION 0x368ull
#define PC_MAIN_CHARACTER 0x7c0ull
#define FRONT_END_PS_CLASS (BASE + 0x9d11730ull)
#define FRONT_END_PS_CLASS_2 (BASE + 0x9d11728ull)   // the class's other getter, main+0x4453d70 (its words checked too)
#define BASE_PC_CLASS (BASE + 0x9d0e570ull)
static int chars_ok;   // 0 unchecked, 1 usable, -1 not
static int character_helpers(void) {
    int st=__atomic_load_n(&chars_ok,__ATOMIC_ACQUIRE);
    if(st)return st>0;
    static const struct { uint64_t at; uint32_t v; int half; } w[] = {
        {BASE+0x84f1df8ull+50,0x30,1}, {BASE+0x83da4f0ull+50,0x2b0,1}, {BASE+0x88720f0ull+50,0x368,1},
        {BASE+0x8816748ull+50,0x7c0,1}, {BASE+0x4451c40ull,0x9002c608,0}, {BASE+0x4451c44ull,0xf9439900,0},
        {BASE+0x440ad90ull,0x9002c828,0}, {BASE+0x440ad94ull,0xf942b900,0}, {BASE+0x31f5610ull,0xf941a408,0},
        {BASE+0x3e5fe8ull,0xb9803829,0}, {BASE+0x3e5fecull,0xb940390a,0}, {BASE+0x3e6000ull,0xf9401908,0},
        {BASE+0x4453d70ull,0xd002c5e8,0}, {BASE+0x4453d74ull,0xf9439500,0},
    };
    int ok=1;
    for(unsigned i=0;ok&&i<sizeof w/sizeof w[0];i++){
        uint32_t v=0;
        ok=readmem(w[i].at,&v,w[i].half?2:4)&&v==w[i].v;
    }
    __atomic_store_n(&chars_ok,ok?1:-1,__ATOMIC_RELEASE);
    if(!ok)rt_log("native prompts: character data not found, Maki's panels stay player 1's");
    return ok;
}
static int is_a(uint64_t obj, uint64_t class_global) {
    uint64_t target=0, cls=0, chain=0, entry=0; int32_t depth=0, have=0;
    if(!readmem(class_global,&target,8)||!target||(target&7)||!readmem(obj+0x10,&cls,8)||!cls||(cls&7))return 0;
    if(!readmem(target+0x38,&depth,4)||!readmem(cls+0x38,&have,4)||depth<0||depth>64||have<depth)return 0;
    return readmem(cls+0x30,&chain,8)&&chain&&!(chain&7)&&readmem(chain+(uint64_t)depth*8,&entry,8)&&entry==target+0x30;
}
// Why p1_character found nothing, once per reason (Sined's 24/12 run of build 6: no line, the panels stayed by name).
static void why_no_character(int stage, uint64_t a, uint64_t b) {
    static unsigned seen;
    if(stage<0||stage>31||(__atomic_fetch_or(&seen,1u<<stage,__ATOMIC_RELAXED)&(1u<<stage)))return;
    static const char *const what[] = {"", "no player controller", "the controller's player is another", "no player state",
        "the player state is no front-end one", "no character chosen", "the controller is no Orbitals one",
        "no character in the level"};
    rt_log("native prompts: player 1's character unknown: %s (%#llx %#llx)",stage<8?what[stage]:"?",(unsigned long long)a,
           (unsigned long long)b);
}
// 1 Maki, 2 Omura, 0 unknown: player 1's choice on the character screen, else its controller's character in a level.
static int p1_character(uint64_t lp) {
    uint64_t pc=0, back=0, ps=0, cls=0, t1=0, t2=0; uint8_t ch=0;
    if(!lp||!character_helpers())return 0;
    // The controller is the pointer whose Player (+0x348) is this local player: UPlayer::PlayerController (+0x30)
    // first, then the other words of the local player's first 0x100 bytes (the offset found is kept, and logged).
    static uint64_t found_at;
    uint64_t at=__atomic_load_n(&found_at,__ATOMIC_RELAXED);
    if(!at)at=LP_PLAYER_CONTROLLER;
    if(!readmem(lp+at,&pc,8)||!pc||(pc&7)||!readmem(pc+PC_PLAYER,&back,8)||back!=lp){
        uint64_t first=pc; pc=0;
        for(uint64_t o=0x28;o<0x100&&!pc;o+=8){
            uint64_t v=0,b=0;
            if(readmem(lp+o,&v,8)&&v&&!(v&7)&&readmem(v+PC_PLAYER,&b,8)&&b==lp){
                pc=v;
                if(__atomic_exchange_n(&found_at,o,__ATOMIC_RELAXED)!=o)
                    rt_log("native prompts: the local player's controller is at +%#llx",(unsigned long long)o);
            }
        }
        if(!pc){why_no_character(first?2:1,lp,first);return 0;}
    }
    if(readmem(pc+PC_PLAYER_STATE,&ps,8)&&ps&&!(ps&7)){
        if(is_a(ps,FRONT_END_PS_CLASS)||is_a(ps,FRONT_END_PS_CLASS_2)){
            if(readmem(ps+PS_CHARACTER_SELECTION,&ch,1)&&(ch==1||ch==2))return ch;
            why_no_character(5,ps,ch);
        }else{
            readmem(ps+0x10,&cls,8); readmem(FRONT_END_PS_CLASS,&t1,8); readmem(FRONT_END_PS_CLASS_2,&t2,8);
            why_no_character(4,cls,t1^t2?t2:t1);
        }
    }else why_no_character(3,pc,ps);
    if(is_a(pc,BASE_PC_CLASS)){
        if(readmem(pc+PC_MAIN_CHARACTER,&ch,1)&&(ch==1||ch==2))return ch;
        why_no_character(7,pc,ch);
    }else why_no_character(6,pc,0);
    return 0;
}
// ---- the character screen's cards (Codex's handoff of 24/12/2026, checked against the 1.0.5 ExeFS)
// UOrbFrontEndCharacterSelectScreen: MakiReady +0x7f8, OmuraReady +0x800 (reflection params main+0x8868fe0,
// main+0x8869020), PlayerOneSelectionCard +0x818, PlayerTwoSelectionCard +0x820 (main+0x88690e0, main+0x8869120). A card
// shows character +0x388 (1 Maki, 2 Omura) in state +0x378 (main+0x463df98/0x463dfac write them: 1 for Maki, 3 for
// Omura; main+0x463c7c0 writes 2 when it is let go). The screen's selection-change callback main+0x463bf00 (bound to the
// player state's delegate at main+0x463a098) updates the cards; the hook below then asks the two "Ready?" icons again.
#define SCREEN_MAKI_READY 0x7f8ull
#define SCREEN_OMURA_READY 0x800ull
#define SCREEN_CARD_1 0x818ull
#define SCREEN_CARD_2 0x820ull
#define CARD_STATE 0x378ull
#define CARD_CHARACTER 0x388ull
#define SELECT_CHANGED (BASE + 0x463bf00ull)
#define ICON_SET_ACTION (BASE + 0x40c7580ull)   // OrbInputIcon's setter: (widget, action), the action kept at +0x398
#define ICON_ACTION 0x398ull
static int maki_player = -1;   // the player on Maki's side (0, 1), -1 unknown; the cutscene skip prompts use it too
static uint64_t ready_icon[2], ready_panel[2], ready_screen;   // Maki's and Omura's "Ready?" icons, as last asked
static int screen_ok;   // 1 the words and offsets below were found at boot
static int card_character(uint64_t card) {
    uint8_t st=0, ch=0;
    if(!card||(card&7)||!readmem(card+CARD_STATE,&st,1)||!readmem(card+CARD_CHARACTER,&ch,1))return 0;
    return (st==1||st==3)&&(ch==1||ch==2)?ch:0;
}
// Maki's player from the screen's two cards; -1 when neither card shows a character, or both the same one (a
// passing state): the last order then holds.
static int cards_maki_player(uint64_t screen) {
    uint64_t c1=0, c2=0;
    if(!screen||!__atomic_load_n(&screen_ok,__ATOMIC_ACQUIRE)||!readmem(screen+SCREEN_CARD_1,&c1,8)||
       !readmem(screen+SCREEN_CARD_2,&c2,8))return -1;
    int a=card_character(c1), b=card_character(c2);
    if(a&&b&&a==b)return -1;
    if(a)return a==1?0:1;
    if(b)return b==1?1:0;
    return -1;
}
static void publish_maki_player(int p) {
    if(p<0)return;
    if(__atomic_exchange_n(&maki_player,p,__ATOMIC_RELAXED)!=p)
        rt_log("native prompts: character select: Maki=J%d Omura=J%d",p+1,2-p);
}
static void log_callback(const char *which, uint64_t screen);
// The player of the menu panel the prompt widget sits in (panels[]), -1 for another widget. lp: player 1's local
// player (the panel's owner), for the character panels when no card says.
static int panel_player(uint64_t widget, uint64_t lp) {
    uint64_t tree=0, panel=0, name=0;
    if(!widget||!readmem(widget+0x20,&tree,8)||!tree||(tree&7)||!readmem(tree+0x20,&panel,8)||!panel||(panel&7)||
       !readmem(panel+0x18,&name,8)||!name)return -1;
    for(unsigned i=0;i<NPANELS;i++)if(panel_names[i]==name){
        if(!panels[i].character)return panels[i].player;
        // a "Ready?" panel on the character screen: its screen (panel < WidgetTree < screen) holds the cards
        uint64_t ptree=0, screen=0, mine=0;
        int ready=i==2||i==3;
        if(ready&&readmem(panel+0x20,&ptree,8)&&ptree&&!(ptree&7)&&readmem(ptree+0x20,&screen,8)&&screen&&!(screen&7)&&
           readmem(screen+(i==2?SCREEN_MAKI_READY:SCREEN_OMURA_READY),&mine,8)&&mine==panel){
            unsigned k=i-2;
            __atomic_store_n(&ready_panel[k],panel,__ATOMIC_RELAXED);
            __atomic_store_n(&ready_icon[k],widget,__ATOMIC_RELAXED);
            __atomic_store_n(&ready_screen,screen,__ATOMIC_RELAXED);
            publish_maki_player(cards_maki_player(screen));
            static unsigned seen_n;
            if(__atomic_fetch_add(&seen_n,1,__ATOMIC_RELAXED)<4)log_callback(i==2?"Maki's Ready icon asked":"Omura's Ready icon asked",screen);
        }
        int maki=__atomic_load_n(&maki_player,__ATOMIC_RELAXED);
        if(maki<0){
            int ch=p1_character(lp);
            if(ch)maki=ch==1?0:1;
        }
        if(maki<0)return panels[i].player;
        return panels[i].character==1?maki:1-maki;
    }
    return -1;
}
// The two "Ready?" icons asked again through the game's own setter, on the game thread (inside the selection-change
// callback), once the order changed. Each icon must still sit in its panel of that screen and not be on its way out
// (ObjectFlags +8: RF_BeginDestroyed 0x8000, RF_FinishDestroyed 0x10000).
static void refresh_ready_icons(Cpu *c, uint64_t screen) {
    int was=__atomic_load_n(&maki_player,__ATOMIC_RELAXED), now=cards_maki_player(screen);
    if(now<0||now==was)return;
    publish_maki_player(now);
    if(__atomic_load_n(&ready_screen,__ATOMIC_RELAXED)!=screen||!rt_dispatch_lookup(ICON_SET_ACTION))return;
    int done=0;
    for(unsigned k=0;k<2;k++){
        uint64_t icon=__atomic_load_n(&ready_icon[k],__ATOMIC_RELAXED), tree=0, up=0, action=0, mine=0;
        uint32_t flags=0;
        if(!icon||!readmem(screen+(k?SCREEN_OMURA_READY:SCREEN_MAKI_READY),&mine,8)||
           mine!=__atomic_load_n(&ready_panel[k],__ATOMIC_RELAXED)||!readmem(icon+0x20,&tree,8)||!tree||(tree&7)||
           !readmem(tree+0x20,&up,8)||up!=mine||!readmem(icon+8,&flags,4)||(flags&0x18000)||
           !readmem(icon+ICON_ACTION,&action,8)||!action||(action&7))continue;
        Cpu saved=*c;
        rt_call(c,ICON_SET_ACTION,2,icon,action);
        *c=saved;
        done++;
    }
    rt_log("native prompts: character select: Maki=J%d Omura=J%d (%d ready prompts refreshed)",now+1,2-now,done);
}
// What a callback saw, the first 16 times (Sined's run of build 8: no "character select" line at all).
static void log_callback(const char *which, uint64_t screen) {
    static unsigned n;
    if(__atomic_fetch_add(&n,1,__ATOMIC_RELAXED)>=32)return;
    uint64_t c1=0,c2=0; uint8_t s1=0,h1=0,s2=0,h2=0;
    readmem(screen+SCREEN_CARD_1,&c1,8); readmem(screen+SCREEN_CARD_2,&c2,8);
    if(c1&&!(c1&7))readmem(c1+CARD_STATE,&s1,1),readmem(c1+CARD_CHARACTER,&h1,1);
    if(c2&&!(c2&7))readmem(c2+CARD_STATE,&s2,1),readmem(c2+CARD_CHARACTER,&h2,1);
    rt_log("native prompts: %s: screen %#llx, card 1 state %u character %u, card 2 state %u character %u, "
           "Ready icons %s, names %s",which,(unsigned long long)screen,s1,h1,s2,h2,
           __atomic_load_n(&ready_screen,__ATOMIC_RELAXED)==screen?"known":"not seen",
           __atomic_load_n(&name_state,__ATOMIC_ACQUIRE)==2?"ready":"not yet");
}
static GuestFn select_changed_original, ready_changed_original;
static void select_changed(Cpu *c) {
    uint64_t screen=c->x[0];
    select_changed_original(c);
    if(!enabled())return;
    log_callback("selection changed",screen);
    if(__atomic_load_n(&name_state,__ATOMIC_ACQUIRE)==2)refresh_ready_icons(c,screen);
}
// The swap reaches the callback through Unreal's reflection, not the native delegate: the UFunction thunks
// execUpdateCharacterSelection (main+0x444cc10, its bl main+0x463bf00 at 0x444cd6c) and execOnPlayerReadyUp
// (main+0x444c810, bl main+0x463c190 at 0x444c8d4) are called through ProcessEvent's function pointer and call the
// callbacks directly (Sined's run of build 9: both callbacks hooked, never seen during the swap). x0 is the screen.
static GuestFn exec_update_original, exec_ready_original;
static void exec_update(Cpu *c) {
    uint64_t screen=c->x[0];
    exec_update_original(c);
    if(!enabled())return;
    log_callback("UpdateCharacterSelection",screen);
    if(__atomic_load_n(&name_state,__ATOMIC_ACQUIRE)==2)refresh_ready_icons(c,screen);
}
static void exec_ready(Cpu *c) {
    uint64_t screen=c->x[0];
    exec_ready_original(c);
    if(!enabled())return;
    log_callback("OnPlayerReadyUp",screen);
    if(__atomic_load_n(&name_state,__ATOMIC_ACQUIRE)==2)refresh_ready_icons(c,screen);
}
// The screen's other player-state callback (bound at main+0x463a0cc to the delegate at +0x460, the ready state).
static void ready_changed(Cpu *c) {
    uint64_t screen=c->x[0];
    ready_changed_original(c);
    if(!enabled())return;
    log_callback("ready changed",screen);
    if(__atomic_load_n(&name_state,__ATOMIC_ACQUIRE)==2)refresh_ready_icons(c,screen);
}
// At boot, before the dispatch table is built: the words above checked in the loaded image, then the hook registered.
void native_prompts_boot(void) {
    static const struct { uint64_t at; uint32_t v; int half; } w[] = {
        {BASE+0x463bf00ull,0xd503237f,0}, {BASE+0x463bf04ull,0xd10183ff,0}, {BASE+0x463bf08ull,0xf9400008,0},
        {BASE+0x463a098ull,0x1000f342,0}, {BASE+0x40c7580ull,0xd503237f,0}, {BASE+0x40c7584ull,0xd101c3ff,0},
        {BASE+0x40c75c4ull,0xf901ce74,0}, {BASE+0x463df98ull,0x390e2293,0}, {BASE+0x463dfacull,0x390de288,0},
        {BASE+0x8868fe0ull+50,0x7f8,1}, {BASE+0x8869020ull+50,0x800,1}, {BASE+0x88690e0ull+50,0x818,1},
        {BASE+0x8869120ull+50,0x820,1}, {BASE+0x463c190ull,0xd503237f,0}, {BASE+0x463c194ull,0xa9bd7bfd,0},
        {BASE+0x463a0ccull,0x10010622,0}, {BASE+0x444cc10ull,0xd503237f,0}, {BASE+0x444cc14ull,0xd10103ff,0},
        {BASE+0x444cd6cull,0x9407bc65,0}, {BASE+0x444c810ull,0xd503237f,0}, {BASE+0x444c814ull,0xd100c3ff,0},
        {BASE+0x444c8d4ull,0x9407be2f,0},
    };
    for(unsigned i=0;i<sizeof w/sizeof w[0];i++){
        uint32_t v=0;
        if(!readmem(w[i].at,&v,w[i].half?2:4)||v!=w[i].v){
            rt_log("native prompts: character screen not recognised (%#llx): its prompts follow player 1's character",
                   (unsigned long long)w[i].at);
            return;
        }
    }
    __atomic_store_n(&screen_ok,1,__ATOMIC_RELEASE);
    rt_register_guest_hook(SELECT_CHANGED,select_changed,&select_changed_original);
    rt_register_guest_hook(BASE+0x463c190ull,ready_changed,&ready_changed_original);
    rt_register_guest_hook(BASE+0x444cc10ull,exec_update,&exec_update_original);
    rt_register_guest_hook(BASE+0x444c810ull,exec_ready,&exec_ready_original);
    rt_log("native prompts: character screen recognised: its callbacks and their UFunction thunks hooked");
}
static void log_panel(Cpu *c, uint64_t widget, int player, int platform) {
    if(!widget||!name_helpers())return;
    static uint64_t seen[48];
    unsigned i=0;
    for(;i<48;i++){
        uint64_t was=__atomic_load_n(&seen[i],__ATOMIC_RELAXED);
        if(was==widget)return;
        if(!was&&__atomic_compare_exchange_n(&seen[i],&was,widget,0,__ATOMIC_RELAXED,__ATOMIC_RELAXED))break;
    }
    if(i==48)return;
    char line[600]; size_t k=(size_t)snprintf(line,sizeof line,"native prompts: widget player=%d platform=%d:",player+1,platform);
    uint64_t o=widget;
    for(int depth=0;depth<7&&o&&!(o&7)&&k<sizeof line-80;depth++){
        uint64_t cls=0,outer=0; char nm[48],cn[48];
        if(!readmem(o+0x10,&cls,8)||!readmem(o+0x20,&outer,8))break;
        fname_text(c,o+0x18,nm,sizeof nm);   // with its number (FName::ToString adds it)
        cn[0]=0; if(cls&&!(cls&7))fname_text(c,cls+0x18,cn,sizeof cn);
        k+=(size_t)snprintf(line+k,sizeof line-k," %s (%s) <",nm,cn);
        o=outer;
    }
    rt_log("%s",line);
}
typedef struct { int platform, layout, player; } Target;
// The icon family and gamepad layout for one player: player 2's own gamepad when it has one and the icons follow the
// controller (ORBITALS_BUTTON_ICONS auto), else what player 1's icons show (glyphs.c glyphs_kind).
static int target(int player, Target *t) {
    if(!enabled())return 0;
    t->player=player;
    int family=player>0?input_player_pad_family(player):PAD_FAMILY_NONE;
    if(family!=PAD_FAMILY_NONE&&!strcmp(cfg_value("ORBITALS_BUTTON_ICONS"),"auto")) {
        t->layout=input_pad_layout_pick(cfg_value("ORBITALS_PAD_LAYOUT"),family==PAD_FAMILY_NINTENDO);
        t->platform=family==PAD_FAMILY_PLAYSTATION?1:family==PAD_FAMILY_NINTENDO&&t->layout!=PAD_LAYOUT_XBOX?3:2;
        return t->layout>=0;
    }
    t->layout=input_pad_layout();
    switch(glyphs_kind()) {
    case GLYPHS_XBOX: t->platform=2; break;
    case GLYPHS_PLAYSTATION: t->platform=1; break;
    // A Nintendo pad played with the Xbox (positional) layout shows Xbox prompts here only; the PicFont
    // path (glyphs.c) is unchanged.
    case GLYPHS_NINTENDO: t->platform=t->layout==PAD_LAYOUT_XBOX?2:3; break;
    default: return 0; // game's separate keyboard output remains unchanged
    }
    return t->layout>=0;
}
static int key_index(uint64_t key) {
    for(unsigned i=0;i<NKEYS;i++)if(names[i]&&names[i]==key)return (int)i;
    return -1;
}
static uint64_t replacement(const Icons *a, const Entry *source,int platform,const InputMap *m,int layout) {
    if(!source||layout<0||layout>=PAD_LAYOUT_COUNT)return 0;
    int k=key_index(source->key);
    if(k<0)return 0; // unfamiliar FKey: preserve the game's choice
    if(keys[k].action<0)return source->icon[platform];   // a stick axis: no binding moves it
    int pad=-1;
    int n=m->npads[layout];
    if(n<0||n>INPUT_PAD_BINDING_MAX)return 0;
    for(int i=0;i<n;i++)if(m->pads[layout][i].action==keys[k].action){
        int next=m->pads[layout][i].pad;
        if(pad!=-1&&pad!=next)return 0; // more than one physical binding, leave alone
        pad=next;
    }
    if(pad<0)return 0;
    // The physical button's entry with a texture for the platform: its own name first, then an alias (an axis).
    for(unsigned i=0;i<NKEYS;i++)if(keys[i].pad==pad){
        const Entry *dst=find(a,names[i]);
        if(dst&&dst->icon[platform])return dst->icon[platform];
    }
    return 0;
}
// The entries showing the Switch texture the game wrote: each known one must give the same replacement. Unknown keys
// sharing the texture are skipped. *key: the first known key's name, for the log; *unknown: the first unknown one's FName.
static uint64_t match_switch(const Icons *a,uint64_t texture,int platform,const InputMap *m,int layout,const char **key,
                             uint64_t *unknown) {
    uint64_t rep=0; int seen=0;
    *key=NULL; *unknown=0;
    if(!texture)return 0;
    for(unsigned i=0;i<a->count;i++)if(a->e[i].icon[3]==texture){
        int k=key_index(a->e[i].key);
        if(k<0){if(!*unknown)*unknown=a->e[i].key;continue;}
        if(!*key)*key=keys[k].name;
        uint64_t n=replacement(a,&a->e[i],platform,m,layout);
        if(!n||(seen&&n!=rep))return 0;
        rep=n;seen=1;
    }
    return rep;
}
void rt_native_prompt_lookup(Cpu *c, GuestFn original) {
    Target t;
    if(!enabled()){original(c);return;}
    uint64_t asset=c->x[0], keyptr=c->x[1], slot=c->x[3], key=0, old=0, rep=0;
    int requested=(int)(uint8_t)c->x[2], k=-1;
    if((requested==3||requested==2)&&writable(slot,8)&&readmem(slot,&old,8)&&readmem(keyptr,&key,8)&&init_names(c)&&
       target(player_of(widget_player(c)),&t)){
        Icons a; InputMap m; input_map_snapshot(&m);
        k=key_index(key);
        if(scan_icons(asset,&a))rep=replacement(&a,find(&a,key),t.platform,&m,t.layout);
        else report(1,"key map rejected",t.platform);
        if(!rep)report_player(6,"key icon kept",t.platform,t.player,k>=0?keys[k].name:NULL);
    }
    original(c);
    // Keep the original result, return value and registers. Only override a non-null icon it actually wrote.
    uint64_t got=0;
    if(rep&&(c->x[0]&1)&&writable(slot,8)&&readmem(slot,&got,8)&&got&&got!=old&&got!=rep){
        ST64(slot,rep); report_player(2,"key icon replaced",t.platform,t.player,keys[k].name);
    }
}
void rt_native_prompt_action(Cpu *c, GuestFn original) {
    Target t;
    if(!enabled()){original(c);return;}
    uint64_t asset=c->x[1], slot=c->x[2], old=0, got=0;
    int ok=0, player=player_of(c->x[6]);   // x6: the widget's owning local player (both callers, words checked)
    uint64_t widget=action_widget(c);
    Icons a; InputMap m;
    // A menu panel's own player when the widget belongs to player 1 (as all of those do); never against player 2's.
    if(player<=0&&init_names(c)){
        int p=panel_player(widget,c->x[6]);
        if(p>=0){
            if(p!=player&&__atomic_fetch_add(&reports[7],1,__ATOMIC_RELAXED)<12)rt_log("native prompts: menu panel of player %d",p+1);
            player=p;
        }
    }
    if(c->x[0]&&target(player,&t)&&writable(slot,8)&&readmem(slot,&old,8)&&init_names(c)){
        input_map_snapshot(&m); ok=scan_icons(asset,&a);
        if(!ok)report(1,"action map rejected",t.platform);
    }
    original(c);
    if(ok)log_panel(c,widget,t.player,t.platform);
    if(ok&&writable(slot,8)&&readmem(slot,&got,8)&&got&&got!=old){
        const char *key; uint64_t unknown;
        uint64_t rep=match_switch(&a,got,t.platform,&m,t.layout,&key,&unknown);
        if(rep&&rep!=got){ST64(slot,rep);report_player(3,"action icon replaced",t.platform,t.player,key);}
        else if(key||!unknown)report_player(5,"action icon kept",t.platform,t.player,key);
        else if(__atomic_fetch_add(&reports[8],1,__ATOMIC_RELAXED)<24)
            rt_log("native prompts: action icon kept platform=%d player=%d unknown key FName %#llx",t.platform,t.player+1,
                   (unsigned long long)unknown);
    }
}
