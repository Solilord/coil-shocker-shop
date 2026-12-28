#include "coil_shocker_owned.cpp"
#include <sys/mman.h>
#include <string>
#include <vector>
#include <cassert>
static uint8_t*img;static Handler liveC,liveI,liveU;static std::vector<std::string>L;static vise_tick_fn T;
struct S{uint32_t stamp=kImageStamp;bool cap=true;int unavail=0;vise_status_t countErr=VISE_OK;uint32_t root=0;}G;
static uint64_t COILG[2]={1,2},PISTOL[2]={3,4};
static void gGet(Frame*f){auto g=(uint64_t*)f->args[1];auto o=(ItemData*)f->args[2];bool c=g[0]==1,p=g[0]==3;if(c||p){o->guid[0]=g[0];o->guid[1]=g[1];o->item=c?kCoil:0xA0F6D6A7;}f->ret[0]=c||p;}
static void gCount(Frame*f){auto g=(uint64_t*)f->args[1];f->ret[0]=(g[0]==3&&(uint32_t)f->args[2]==0xF9C2DF2E)?1:0;}
static void gItem(Frame*f){auto g=(uint64_t*)f->args[1];bool y=g[0]==3&&(uint32_t)f->args[2]==0xF9C2DF2E;if(y)((ItemData*)f->args[4])->item=0xB4728725;f->ret[0]=y;}
static bool usedPistol=true;
static void gUse(Frame*f){auto g=(uint64_t*)f->args[1];f->ret[0]=g[0]==3&&usedPistol;}
static void gRoot(Frame*f){assert((uint32_t)f->args[0]==kCoil);f->ret[0]=G.root;}
static bool used(uint64_t*g){uint64_t a[2]={9,(uint64_t)g};Frame f{a,a,2};liveU(&f);return a[0]&0xff;}
static vise_status_t hk(void*,const vise_hook_desc_v1*d,vise_handle_t*o){if(G.unavail-->0)return VISE_ERR_UNAVAILABLE;if(memcmp(img+d->target_rva,d->expected,d->expected_len))return VISE_ERR_NOT_FOUND;
 if(d->target_rva==kCountRva){if(G.countErr)return G.countErr;*d->original=(void*)gCount;liveC=(Handler)d->detour;*o={1,1};}else if(d->target_rva==kInUseRva){*d->original=(void*)gUse;liveU=(Handler)d->detour;*o={4,1};}else{assert(d->target_rva==kItemRva);*d->original=(void*)gItem;liveI=(Handler)d->detour;*o={2,1};}return VISE_OK;}
static vise_status_t uhk(void*,vise_handle_t h){if(h.id==1)liveC=gCount;else if(h.id==4)liveU=gUse;else liveI=gItem;return VISE_OK;}
// args and ret share memory, as on the script stack
static uint32_t cnt(uint64_t*g,uint32_t slot){uint64_t a[3]={9,(uint64_t)g,(uint64_t)(int64_t)(int32_t)slot};Frame f{a,a,3};liveC(&f);return(uint32_t)a[0];}
static bool item(uint64_t*g,uint32_t slot,uint32_t i,ItemData&o){uint64_t a[5]={9,(uint64_t)g,slot,i,(uint64_t)&o};Frame f{a,a,5};liveI(&f);return a[0]&0xff;}
// shared func_68B84E for a weapon whose root is `root`
static bool ownedInShop(uint64_t*g,uint32_t root,uint32_t slot){uint32_t n=cnt(g,slot);for(uint32_t i=0;i<n;i++){ItemData d;memset(&d,0xCC,64);if(item(g,slot,i,d)&&d.item==root)return true;}return false;}
static vise_status_t run(){active=false;answered=0;inUseHooked=itemHooked=countHooked=stopped=announced=false;wait=0;L.clear();T=nullptr;getItem=gGet;liveC=gCount;liveI=gItem;liveU=gUse;memcpy(img+kInUseRva,kInUseHead,kHead);
 memcpy(img+kCountRva,kCountHead,kHead);memcpy(img+kItemRva,kItemHead,kHead);memcpy(img+kGetRva,kGetHead,kHead);
 static vise_host_api_v1 H;H={};H.size=sizeof(H);H.abi_major=1;H.abi_minor=10;
 H.log=[](void*,vise_log_level_t,vise_str_view_t m){L.emplace_back(m.data,m.len);};
 H.register_tick=[](void*,vise_tick_fn f,void*,vise_handle_t*o){T=f;*o={3,1};return VISE_OK;};
 H.query_capability=[](void*,vise_str_view_t,int32_t*p){*p=G.cap;return VISE_OK;};
 H.target_image=[](void*,vise_target_image_info_v1*i){i->base_address=(uint64_t)img;i->image_size=kImageSize;i->coff_timestamp=G.stamp;return VISE_OK;};
 H.register_hook=hk;H.unregister_hook=uhk;vise_plugin_info_v1 I{};return vise_plugin_init(&H,&I);}
static void t0();
static void t(double s){for(double x=0;x<s;x+=.05){T(nullptr,.05);t0();}}
static void t0(){if(getRoot)getRoot=gRoot;}
#define C(x) do{if(!(x)){printf("FAIL %d %s\n",__LINE__,#x);for(auto&l:L)puts(l.c_str());return 1;}}while(0)
int main(){img=(uint8_t*)mmap(0,kImageSize,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0);
 G=S{};C(run()==VISE_OK);C(!ownedInShop(COILG,0,kNoSlot));t(2);
 C(ownedInShop(COILG,0,kNoSlot));C(!ownedInShop(PISTOL,0,kNoSlot));C(ownedInShop(PISTOL,0xB4728725,0xF9C2DF2E));
 C(cnt(COILG,0x7A78C04D)==0&&cnt(COILG,0xF9C2DF2E)==0);           // real slots of the Coil untouched
 ItemData d;memset(&d,0xCC,64);C(!item(COILG,kNoSlot,1,d)&&d.item==0xCCCCCCCC); // only index 0
 C(item(COILG,kNoSlot,0,d)&&d.guid[0]&&!d.item&&d.quantity==1&&used(d.guid));
 C(used(PISTOL)&&!used(COILG));usedPistol=false;C(!used(PISTOL));usedPistol=true; // real items keep their answer
 G.root=kCoil;C(ownedInShop(COILG,kCoil,kNoSlot)&&!ownedInShop(COILG,0,kNoSlot));G.root=0; // follows coil-shocker-root
 uint64_t none[2]={0,0};C(cnt(none,kNoSlot)==0);
 t(2);C(announced);for(auto&l:L)puts(l.c_str());
 G=S{};G.unavail=2;run();t(5);C(active&&ownedInShop(COILG,0,kNoSlot));
 G=S{};G.stamp=1;run();t(3);C(stopped&&liveC==gCount&&liveI==gItem&&liveU==gUse);
 G=S{};G.countErr=VISE_ERR_ALREADY_REGISTERED;run();t(3);C(stopped&&!active&&liveI==gItem&&liveC==gCount&&liveU==gUse);
 G=S{};run();img[kGetRva]=0x90;t(3);C(stopped&&!active&&liveC==gCount);
 G=S{};G.cap=false;C(run()==VISE_ERR_NOT_SUPPORTED);
 puts("ALL OK");}
