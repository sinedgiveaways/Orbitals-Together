#define _GNU_SOURCE
#include <sys/mman.h>
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "../../runtime/ui/glyphs/native_prompts.c"
#include "glyph_draw.h"
static unsigned char *arena,*globals,*font;
unsigned cfg_version(void){static unsigned v;return ++v;}
static int kindmode,layoutmode=PAD_LAYOUT_XBOX,last=INPUT_DEVICE_PAD,forced,opt=1;
static InputMap map;
static size_t alloc_at;
static unsigned char *take(size_t n){alloc_at=(alloc_at+15)&~15u;unsigned char *p=arena+alloc_at;alloc_at+=n;assert(alloc_at<1048576);memset(p,0,n);return p;}
static uint64_t ptr(void*p){return (uint64_t)(uintptr_t)p;}
static void p32(void*p,uint32_t v){memcpy(p,&v,4);}
static void p64(void*p,uint64_t v){memcpy(p,&v,8);}
static int contained(uint64_t a,size_t n,uint64_t b,size_t s){return a>=b&&a-b<=s&&n<=s-(a-b);}
static uint64_t pages[16];static unsigned npages;
static int in_pages(uint64_t a,uint64_t n){for(unsigned i=0;i<npages;i++)if(contained(a,n,pages[i],4096))return 1;return 0;}
int plat_mem_readable(uint64_t a,uint64_t n){return contained(a,n,ptr(arena),1048576)||contained(a,n,ptr(globals),4096)||in_pages(a,n);}
static void *page_at(uint64_t a){uint64_t pg=a&~4095ull;for(unsigned i=0;i<npages;i++)if(pages[i]==pg)return (void*)(uintptr_t)a;
    void *m=mmap((void*)(uintptr_t)pg,4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);assert(m!=MAP_FAILED);
    assert(npages<16);pages[npages++]=pg;return (void*)(uintptr_t)a;}
int plat_mem_read(uint64_t a,void*out,size_t n){if(!plat_mem_readable(a,n))return 0;memcpy(out,(void*)(uintptr_t)a,n);return 1;}
uint32_t mem_query(uint64_t a,RtMemoryInfo*m){if(!contained(a,1,ptr(arena),1048576))return 1;*m=(RtMemoryInfo){.base=ptr(arena),.size=1048576,.perm=3};return 0;}
void rt_log(const char *fmt,...){}
static void nothing(Cpu*c){}
void rt_register_guest_hook(uint64_t a,GuestFn h,GuestFn*o){(void)a;(void)h;*o=NULL;}
GuestFn rt_dispatch_lookup(uint64_t pc){return pc==FNAME?nothing:NULL;}
uint64_t rt_call(Cpu*c,uint64_t fn,int n,...){
    assert(fn==FNAME&&n==3);va_list va;va_start(va,n);uint64_t out=va_arg(va,uint64_t),st=va_arg(va,uint64_t),fl=va_arg(va,uint64_t);va_end(va);assert(fl==0);
    uint16_t *t=(uint16_t*)(uintptr_t)st;char txt[64]={0};for(unsigned i=0;i<63&&t[i];i++)txt[i]=(char)t[i];
    for(unsigned i=0;i<NKEYS;i++)if(!strcmp(txt,keys[i].name)){ST64(out,1000+i);c->x[0]=out;return out;}
    for(unsigned i=0;i<NPANELS;i++)if(!strcmp(txt,panels[i].name)){ST64(out,2000+i);c->x[0]=out;return out;}
    ST64(out,0);return out;
}
const char* cfg_get(const char *n){if(!strcmp(n,"ORBITALS_NATIVE_PROMPTS"))return opt?"1":"0";return NULL;}
const char* cfg_value(const char *n){
    if(!strcmp(n,"ORBITALS_BUTTON_ICONS"))return forced?forced==1?"nintendo":forced==2?"xbox":"playstation":"auto";
    if(!strcmp(n,"ORBITALS_PAD_LAYOUT"))return layoutmode==PAD_LAYOUT_XBOX?"xbox":"nintendo";
    return "";
}
int input_last_device(void){return last;}
int input_pad_layout(void){return layoutmode;}
int input_pad_label(int p){
    if(kindmode==1)return p==PAD_SOUTH?PAD_LABEL_CROSS:PAD_LABEL_CIRCLE;
    if(kindmode==3)return p==PAD_EAST?PAD_LABEL_A:PAD_LABEL_B;
    return p==PAD_SOUTH?PAD_LABEL_A:PAD_LABEL_B;
}
void input_map_snapshot(InputMap*m){*m=map;}
static int p2family=PAD_FAMILY_NONE;
int input_player_pad_family(int player){return player==1?p2family:PAD_FAMILY_NONE;}
int input_pad_layout_pick(const char*set,int east_a){(void)set;return east_a?PAD_LAYOUT_NINTENDO:PAD_LAYOUT_XBOX;}
uint32_t input_key_char(int k){return 0;}
const unsigned char*menu_look_font_data(void){return font;}
static unsigned char *asset,*outer,*inners[NKEYS];
static uint64_t textures[NKEYS][4];
static uint64_t *slot,*keyboard,*label;
static int chosen,call_count;
static void original_action(Cpu*c){*slot=textures[chosen][3];*keyboard=0x1234;*label=0x5678;c->x[0]=1;c->x[8]=0x123456;call_count++;}
static void original_key(Cpu*c){*slot=textures[chosen][(uint8_t)c->x[2]];c->x[0]=1;c->x[8]=0x123456;call_count++;}
static void fixtures(void){
    asset=take(0x80);outer=take(NKEYS*0x70);p64(asset+0x30,ptr(outer));p32(asset+0x38,NKEYS);p32(asset+0x3c,NKEYS);p32(asset+0x40,(1u<<NKEYS)-1);p32(asset+0x58,NKEYS);p32(asset+0x5c,32);
    for(unsigned i=0;i<NKEYS;i++){unsigned char *e=outer+0x70*i; p64(e,1000+i);inners[i]=take(0x18*4);p64(e+0x18,ptr(inners[i]));p32(e+0x20,4);p32(e+0x24,4);p32(e+0x28,15);p32(e+0x40,4);p32(e+0x44,32);
        for(unsigned j=0;j<4;j++){textures[i][j]=ptr(take(16));p32(inners[i]+0x18*j,j);p64(inners[i]+0x18*j+8,textures[i][j]);}
    }
    slot=(uint64_t*)take(8);keyboard=(uint64_t*)take(8);label=(uint64_t*)take(8);
    for(int l=0;l<2;l++)for(unsigned i=0;i<NKEYS;i++){int a=keys[i].action;if(l==PAD_LAYOUT_XBOX&&i<4)a=(int[]){B_A,B_B,B_X,B_Y}[i];map.pads[l][i]=(PadBinding){keys[i].pad,a};map.npads[l]=NKEYS;}
    map.keys[0]=(Binding){KEY_SPACE,B_A};map.keys[1]=(Binding){KEY_LSHIFT,B_B};map.keys[2]=(Binding){KEY_V,B_X};map.keys[3]=(Binding){KEY_MOUSE_L,B_Y};map.nkeys=4;
}
static Cpu setup(int i,int is_action){
    chosen=i;*slot=0;*keyboard=0;*label=0;
    Cpu c={0}; c.sp=ptr(arena)+0xF0000;
    if(is_action){c.x[0]=1;c.x[1]=ptr(asset);c.x[2]=ptr(slot);c.x[3]=ptr(keyboard);c.x[4]=ptr(label);}
    else{c.x[0]=ptr(asset);c.x[1]=ptr(outer+i*0x70);c.x[2]=3;c.x[3]=ptr(slot);}
    return c;
}
static uint64_t test(int i,int is_action,uint64_t expected){
    Cpu c=setup(i,is_action);int before=call_count;
    if(is_action)rt_native_prompt_action(&c,original_action);else rt_native_prompt_lookup(&c,original_key);
    assert(*slot==expected&&call_count==before+1&&c.x[0]==1&&c.x[8]==0x123456);
    if(is_action)assert(*keyboard==0x1234&&*label==0x5678);
    return *slot;
}
static void draw_result(FILE *f,uint64_t tex){
    int i=-1,p=-1;for(unsigned r=0;r<NKEYS;r++)for(int s=0;s<4;s++)if(textures[r][s]==tex)i=r,p=s;
    assert(i>=0&&p>=1);
    GlyphCanvas c={.size=104};GlyphBox b={52,52,84,84};GlyphLook l={{245,245,245},{120,120,120},{0,0,0},.3,4};unsigned char rgba[104*104*4];
    if(i<4){if(p==1)glyph_ps_face(&c,b,(int[]){GLYPH_PS_CROSS,GLYPH_PS_CIRCLE,GLYPH_PS_SQUARE,GLYPH_PS_TRIANGLE}[i]);else glyph_round(&c,b,p==2? (const char*[]){"A","B","X","Y"}[i]:(const char*[]){"B","A","Y","X"}[i]);}
    else if(i<8)glyph_tab(&c,b,p==1?(const char*[]){"L1","R1","L2","R2"}[i-4]:p==2?(const char*[]){"LB","RB","LT","RT"}[i-4]:(const char*[]){"L","R","ZL","ZR"}[i-4]);
    else glyph_round(&c,b,"?");
    glyph_compose(&c,rgba,104*4,&l);assert(fwrite(rgba,1,sizeof rgba,f)==sizeof rgba);
}
int main(int argc,char**argv){
    assert(argc==3);
    arena=mmap((void*)0x30000000,1048576,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);assert(arena!=MAP_FAILED);
    globals=mmap((void*)(uintptr_t)(EKEY_BOTTOM&~4095ull),4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);assert(globals!=MAP_FAILED);
    p64((void*)(uintptr_t)EKEY_BOTTOM,1000);p64((void*)(uintptr_t)EKEY_RIGHT,1001);
    FILE *ff=fopen(argv[1],"rb");assert(ff);fseek(ff,0,SEEK_END);long n=ftell(ff);rewind(ff);font=malloc(n);assert(fread(font,1,n,ff)==(size_t)n);fclose(ff);glyph_font_set(font);
    fixtures();FILE *f=fopen(argv[2],"wb");assert(f);
    unsigned count=0;
    for(int family=1;family<=3;family++){kindmode=family;for(int l=0;l<2;l++){layoutmode=l;int want=(family==3&&l==1)?2:family;for(unsigned a=0;a<NKEYS;a++){
        int dest=-1;for(unsigned b=0;b<NKEYS;b++)if(map.pads[l][b].action==keys[a].action){dest=b;break;}
        if(keys[a].action<0)dest=a;
        assert(dest>=0);for(int mode=0;mode<2;mode++){uint64_t t=test(a,mode,textures[dest][want]);count++;if(mode==1&&a<8&&((family==3&&l==0)||(family!=3&&l==1)))draw_result(f,t);}
    }}}
    // Player 2 on an Xbox pad while player 1 holds a PlayStation one: the owning local player's ControllerId picks its pad.
    {
        unsigned char *lp=take(0x200);p32(lp+0x100,1);
        kindmode=1;layoutmode=PAD_LAYOUT_XBOX;p2family=PAD_FAMILY_XBOX;
        for(unsigned a=0;a<NKEYS;a++){
            int dest=-1;for(unsigned b=0;b<NKEYS;b++)if(map.pads[PAD_LAYOUT_XBOX][b].action==keys[a].action){dest=b;break;}
            if(keys[a].action<0)dest=a;
            Cpu c=setup(a,1);c.x[6]=ptr(lp);rt_native_prompt_action(&c,original_action);assert(*slot==textures[dest][2]);count++;
            c=setup(a,1);rt_native_prompt_action(&c,original_action);assert(*slot==textures[dest][1]);count++;   // no player: player 1's
        }
        p32(lp+0x100,0);{Cpu c=setup(0,1);c.x[6]=ptr(lp);rt_native_prompt_action(&c,original_action);}
        assert(*slot!=textures[0][2]);count++;   // ControllerId 0: player 1's PlayStation icons
        // A lobby or character panel named for player 2, its widget owned by player 1: player 2's Xbox icons.
        unsigned char *w=take(0x40),*tree=take(0x40),*panel=take(0x40);p64(w+0x20,ptr(tree));p64(tree+0x20,ptr(panel));
        for(unsigned k=0;k<NPANELS;k++){
            p64(panel+0x18,2000+k);
            Cpu c=setup(0,1);c.x[6]=ptr(lp);c.x[30]=ACTION_RET_WIDGET_X19;c.x[19]=ptr(w);rt_native_prompt_action(&c,original_action);
            int dest=-1;for(unsigned b=0;b<NKEYS;b++)if(map.pads[PAD_LAYOUT_XBOX][b].action==keys[0].action){dest=b;break;}
            assert(*slot==textures[dest][panels[k].player?2:1]);count++;
        }
        // Characters swapped: player 1 picked Omura on the character screen, so Maki's panel is player 2's.
        {
            static const struct { uint64_t at; uint32_t v; int half; } ws[] = {
                {BASE+0x84f1df8ull+50,0x30,1}, {BASE+0x83da4f0ull+50,0x2b0,1}, {BASE+0x88720f0ull+50,0x368,1},
                {BASE+0x8816748ull+50,0x7c0,1}, {BASE+0x4451c40ull,0x9002c608,0}, {BASE+0x4451c44ull,0xf9439900,0},
                {BASE+0x440ad90ull,0x9002c828,0}, {BASE+0x440ad94ull,0xf942b900,0}, {BASE+0x31f5610ull,0xf941a408,0},
                {BASE+0x3e5fe8ull,0xb9803829,0}, {BASE+0x3e5fecull,0xb940390a,0}, {BASE+0x3e6000ull,0xf9401908,0},
                {BASE+0x4453d70ull,0xd002c5e8,0}, {BASE+0x4453d74ull,0xf9439500,0},
            };
            for(unsigned i=0;i<sizeof ws/sizeof ws[0];i++){void *q=page_at(ws[i].at);if(ws[i].half){uint16_t v=(uint16_t)ws[i].v;memcpy(q,&v,2);}else p32(q,ws[i].v);}
            chars_ok=0;   // the earlier cases found no tables: check again
            unsigned char *pc=take(0x800),*ps=take(0x400),*pscls=take(0x40),*target=take(0x40),*chain=take(0x40);
            p64(page_at(FRONT_END_PS_CLASS),ptr(target));p64(page_at(FRONT_END_PS_CLASS_2),ptr(target));p64(page_at(BASE_PC_CLASS),0);
            p32(target+0x38,2);p32(pscls+0x38,3);p64(pscls+0x30,ptr(chain));p64(chain+2*8,ptr(target)+0x30);
            p64(lp+0x30,ptr(pc));p64(pc+0x348,ptr(lp));p64(pc+0x2b0,ptr(ps));p64(ps+0x10,ptr(pscls));
            int dest=-1;for(unsigned b=0;b<NKEYS;b++)if(map.pads[PAD_LAYOUT_XBOX][b].action==keys[0].action){dest=b;break;}
            for(int ch=1;ch<=2;ch++)for(unsigned k=2;k<NPANELS;k++){
                ps[0x368]=(unsigned char)ch;p64(panel+0x18,2000+k);
                Cpu c=setup(0,1);c.x[6]=ptr(lp);c.x[30]=ACTION_RET_WIDGET_X19;c.x[19]=ptr(w);rt_native_prompt_action(&c,original_action);
                int mine=panels[k].character==ch;   // player 1's character: player 1's PlayStation icons
                assert(*slot==textures[dest][mine?1:2]);count++;
            }
            p64(lp+0x30,0);
        }
        // The character screen's cards: the panel's screen says who is on Maki (player 2 on Maki after a swap).
        {
            unsigned char *ptree=take(0x40),*screen=take(0x900),*card1=take(0x400),*card2=take(0x400);
            p64(panel+0x20,ptr(ptree));p64(ptree+0x20,ptr(screen));p64(screen+0x818,ptr(card1));p64(screen+0x820,ptr(card2));
            screen_ok=1;
            int dest=-1;for(unsigned b=0;b<NKEYS;b++)if(map.pads[PAD_LAYOUT_XBOX][b].action==keys[0].action){dest=b;break;}
            static const struct { int c1, s1, c2, s2, maki; } cases[] = {
                {1,1,2,3,0}, {2,3,1,1,1}, {0,2,1,1,1}, {2,3,0,0,1}, {1,1,1,1,1},   // the last: both Maki, the order before holds
            };
            for(unsigned t=0;t<sizeof cases/sizeof cases[0];t++)for(unsigned k=2;k<4;k++){
                card1[0x388]=(unsigned char)cases[t].c1;card1[0x378]=(unsigned char)cases[t].s1;
                card2[0x388]=(unsigned char)cases[t].c2;card2[0x378]=(unsigned char)cases[t].s2;
                p64(panel+0x18,2000+k);p64(screen+(k==2?0x7f8:0x800),ptr(panel));
                Cpu c=setup(0,1);c.x[6]=ptr(lp);c.x[30]=ACTION_RET_WIDGET_X19;c.x[19]=ptr(w);rt_native_prompt_action(&c,original_action);
                int player=panels[k].character==1?cases[t].maki:1-cases[t].maki;
                assert(*slot==textures[dest][player?2:1]);count++;
                assert(maki_player==cases[t].maki);
            }
            // The cutscene's skip prompts keep the order the character screen left.
            for(unsigned k=4;k<6;k++){
                p64(panel+0x18,2000+k);p64(panel+0x20,0);
                Cpu c=setup(0,1);c.x[6]=ptr(lp);c.x[30]=ACTION_RET_WIDGET_X19;c.x[19]=ptr(w);rt_native_prompt_action(&c,original_action);
                assert(*slot==textures[dest][(panels[k].character==1?1:0)?2:1]);count++;
                p64(panel+0x20,ptr(ptree));
            }
            maki_player=-1;screen_ok=0;p64(panel+0x20,0);
        }
        p64(panel+0x18,0x77);{Cpu c=setup(0,1);c.x[6]=ptr(lp);c.x[30]=ACTION_RET_WIDGET_X19;c.x[19]=ptr(w);rt_native_prompt_action(&c,original_action);}
        assert(*slot!=textures[0][2]);count++;   // another panel: the owner's (player 1's)
        p2family=PAD_FAMILY_NONE;
    }
    // Binding swap, missing replacement, duplicate native texture, malformed sparse array, disabled/keyboard.
    kindmode=2;layoutmode=PAD_LAYOUT_XBOX;int a=map.pads[1][0].action;map.pads[1][0].action=map.pads[1][1].action;map.pads[1][1].action=a;
    test(0,1,textures[0][2]);count++;
    p64(inners[0]+2*0x18+8,0);test(0,1,textures[0][3]);count++;p64(inners[0]+2*0x18+8,textures[0][2]);
    p64(inners[1]+3*0x18+8,textures[0][3]);test(0,1,textures[0][3]);count++;p64(inners[1]+3*0x18+8,textures[1][3]);
    p32(asset+0x40,0);test(0,1,textures[0][3]);count++;p32(asset+0x40,(1u<<NKEYS)-1);
    opt=0;test(0,1,textures[0][3]);count++;opt=1;last=INPUT_DEVICE_KEYBOARD;test(0,1,textures[0][3]);count++;
    // The local renderer's keyboard icons are generated separately (native keyboard slot stays untouched).
    GlyphCanvas c;GlyphBox b={52,52,84,84};GlyphLook gl={{245,245,245},{120,120,120},{0,0,0},.3,4};unsigned char rgba[104*104*4];
    for(int j=0;j<8;j++){memset(&c,0,sizeof c);c.size=104;if(j==2)glyph_mouse(&c,b,1);else glyph_keycap(&c,b,(const char*[]){"Shift","Space","","V", "Q","R","Z","F"}[j],0);glyph_compose(&c,rgba,104*4,&gl);fwrite(rgba,1,sizeof rgba,f);}
    fclose(f);printf("PASS %u native-wrapper cases, both entry points, 3 controller families, 2 layouts, remap/fallback; renderer exported 32 icons. Synthetic assets only.\n",count);
}
