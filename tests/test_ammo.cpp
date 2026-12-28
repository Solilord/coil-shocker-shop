#include "coil_shocker_ammo.cpp"
#include <sys/mman.h>
#include <vector>
#include <algorithm>
#include <string>
#include <map>
#include <cstdlib>
#include <cassert>
namespace{bool rdraw(uintptr_t p,void*o,size_t n){if(p<0x10000)return false;memcpy(o,(void*)p,n);return true;}
bool wrraw(uintptr_t p,const void*v,size_t n){if(p<0x10000)return false;memcpy((void*)p,v,n);return true;}}
constexpr uint32_t STUN=0x7EE6CAA1;
static uint8_t*img;static std::vector<std::string>L;static vise_tick_fn T;
static void* galloc(uint64_t,uint64_t n){return calloc(1,n);}
template<class R>uintptr_t mk(std::vector<R>v){auto p=(R*)calloc(v.size()+1,sizeof(R));memcpy((void*)p,v.data(),v.size()*sizeof(R));return(uintptr_t)p;}
static Header hd(uintptr_t p,size_t n){return Header{p,(uint16_t)n,(uint16_t)n,0x1234};}
struct G_{uintptr_t pistols=0;uint32_t page=0xF7B7206A;uint64_t itemDb=0;int64_t stock=12;bool readsNew=true;uint32_t ammoType=STUN,cat=0xA9BF2F76;bool has=false;int ammo=0;uint64_t ped=5;bool shopGift=true,label=false;int texts=0,sets=0;uint8_t fl[2]={0,0x0E};uintptr_t menuDb,costDb,node;}G;
static uint64_t mkMenu(bool coil){
 std::vector<SourceRow>s;for(uint32_t i=1;i<=88;i++)s.push_back({i*0x02D00000u+1,0x111});s.push_back({kTemplate,kAmmoNode});if(coil)s.push_back({kCoil,0xF9E83DE3});
 std::sort(s.begin(),s.end(),[](auto a,auto b){return a.key<b.key;});
 auto sets=(uint8_t*)calloc(2,0x18);*(uint32_t*)sets=7;*(uint32_t*)(sets+0x18)=kGunSet;Header sh=hd(mk(s),s.size());memcpy(sets+0x20,&sh,16);
 std::vector<MenuRow>m;for(uint32_t k:{0x743D4F54u,kTemplate,0x6C7D23B8u})m.push_back({k,kItemTag,0,0,0,0});
 auto n=(uint8_t*)calloc(1,0x40),root=(uint8_t*)calloc(1,0x40);*(uint32_t*)n=kAmmoNode;Header mh=hd(mk(m),m.size());memcpy(n+0x28,&mh,16);G.node=(uintptr_t)n;
 auto p=(uint8_t*)calloc(1,0x40);*(uint32_t*)p=0xF9E83DE3;std::vector<MenuRow>w{{0xA0F6D6A7,kItemTag,0,0x782D43DB,0,0xF7B7206A}};if(coil)w.push_back({kCoil,kItemTag,0,0x782D43DB,0,G.page});
 Header ph=hd(mk(w),w.size());memcpy(p+0x28,&ph,16);G.pistols=(uintptr_t)p;
 *(uint32_t*)root=0x4FF88CB6;Header kids=hd(mk(std::vector<uintptr_t>{(uintptr_t)p,(uintptr_t)n}),2);memcpy(root+0x18,&kids,16);
 auto menus=(uint8_t*)calloc(1,0x28);*(uint32_t*)menus=kGunSet;Header rh=hd(mk(std::vector<uintptr_t>{(uintptr_t)root}),1);memcpy(menus+8,&rh,16);
 auto db=(uint8_t*)calloc(1,0x60);Header a=hd((uintptr_t)menus,1),b=hd((uintptr_t)sets,2);memcpy(db+0x10,&a,16);memcpy(db+0x20,&b,16);return(uint64_t)db;}
static uint64_t mkCost(){Currency c{kCash,32};Variant v[2]{};v[0].id=kCostFree;v[1].id=kCostShop;v[0].pack=v[1].pack=50;v[0].kind=v[1].kind=0x537EE473;v[1].currencies=hd(mk(std::vector<Currency>{c}),1);
 std::vector<Cost>r;for(uint32_t i=1;i<30000;i++){uint32_t k=i*0x20001u;if(k<kTemplate&&k+0x20001u>=kTemplate){r.push_back({k,0,1,2,hd(0x20000,1)});r.push_back({kTemplate,0,9,9,hd(mk(std::vector<Variant>{v[0],v[1]}),2)});}else r.push_back({k,0,1,2,hd(0x20000,1)});}
 auto db=(uint8_t*)calloc(1,0x60);Header h=hd(mk(r),r.size());memcpy(db+0x30,&h,16);return(uint64_t)db;}
static Cost* cost(uint32_t k,int*idx=nullptr){Header h;memcpy(&h,(void*)(G.costDb+0x30),16);auto r=(Cost*)h.ptr;for(int i=0;i<h.count;i++)if(r[i].key==k){if(idx)*idx=i;return r+i;}return nullptr;}
static int64_t lim(uint32_t);
static vise_status_t inv(void*,uint64_t h,vise_native_ctx_v1*c){auto a=c->args;c->return_count=1;uint32_t k=a[0];
 if(h==N_AMMO_OF)c->returns[0]=(uint64_t)(int64_t)(int32_t)G.ammoType;
 else if(h==N_INFO){auto o=(uint32_t*)a[1];o[0]=k;o[1]=k==STUN?G.cat:0xA9BF2F76;o[2]=0xABC;c->returns[0]=1;}
 else if(h==N_COSTS){auto r=cost(k);c->returns[0]=r?r->variants.count:0;}
 else if(h==N_VISIBLE||h==N_UNLOCKED||h==N_FORSALE)c->returns[0]=k==STUN?(G.fl[0]&0xE)==0xE:1;
 else if(h==N_LISTED){assert(c->arg_count==5);uint8_t*db=(uint8_t*)G.menuDb;Header s;memcpy(&s,db+0x20,16);Header l;memcpy(&l,(void*)(s.ptr+0x18+8),16);auto r=(SourceRow*)l.ptr;for(int i=0;i<l.count;i++){if(i)assert(r[i-1].key<=r[i].key);if(r[i].key==k&&r[i].node==a[3])c->returns[0]=1;}}
 else if(h==N_LABEL)c->returns[0]=G.label;
 else if(h==N_TEXT_SET){G.texts++;assert(strlen((char*)a[1])>3);c->returns[0]=1;}
 else if(h==N_PED){c->returns[0]=G.ped;c->returns[1]=1;c->return_count=2;}
 else if(h==N_SLOT_MAX){assert(c->arg_count==3&&k==STUN&&a[1]==kAmmoSlot);c->returns[0]=G.readsNew?lim(STUN):12;}
 else if(h==N_MAX_AMMO){assert(c->arg_count==4&&a[3]==STUN);*(int32_t*)a[2]=(int32_t)lim(STUN);c->returns[0]=1;}
 else if(h==N_CLIP){assert(c->arg_count==3&&a[2]==kCoil);c->returns[0]=12;}
 else if(h==N_HAS)c->returns[0]=G.has;
 else if(h==N_AMMO){assert(a[2]==STUN);c->returns[0]=G.ammo;}
 else assert(0);return VISE_OK;}
static uint8_t* idef(uint32_t k){auto h=*(Header*)(G.itemDb+0x58);for(int i=0;i<h.count;i++){auto p=(uint8_t*)h.ptr+i*0x68;if(*(uint32_t*)p==k)return p+8;}return nullptr;}
static int64_t lim(uint32_t k){auto d=idef(k);auto h=(Header*)(d+0x40);auto l=(SlotLimit*)h->ptr;for(int i=0;i<h->count;i++)if(l[i].slot==kAmmoSlot)return l[i].max;return -1;}
static SlotLimit* sharedList;
static uint64_t mkItems(){std::vector<uint32_t>k{5,0x30000000,kTemplate,STUN,0x7EE9F937,kCoil};auto t=(uint8_t*)calloc(k.size(),0x68);sharedList=(SlotLimit*)calloc(2,16);sharedList[0]={G.stock,kAmmoSlot,0};sharedList[1]={0,0xD7E2D44A,0};
 for(size_t i=0;i<k.size();i++){auto p=t+i*0x68;*(uint32_t*)p=k[i];*(uint32_t*)(p+16)=k[i];Header h=hd((uintptr_t)sharedList,2);memcpy(p+8+0x40,&h,16);}
 auto db=(uint8_t*)calloc(1,0x100);Header h=hd((uintptr_t)t,k.size());memcpy(db+0x58,&h,16);return(uint64_t)db;}
static void setdb(uintptr_t r,uint64_t v){memcpy(img+r,&v,8);}
static void start(bool coil=true){
 base=0;ammo=0;stopped=textDone=waitLogged=false;costDoneDb=menuDoneDb=limitDoneDb=pageDoneDb=0;limitOff=false;wait=0;owned=lastAmmo=-1;lastPed[0]=lastPed[1]=0;L.clear();
 uint8_t j[]={0x48,0x89,0xC8,0x48,0x89,0xD1,0x48,0x89,0xC2,0xE9};memcpy(img+kAlloc,j,10);
 int64_t rel=(int64_t)(img+kAlloc+0x40)-(int64_t)(img+kAlloc+14);int32_t r32=(int32_t)rel;memcpy(img+kAlloc+10,&r32,4);
 // thunk above swapped the args (rcx/rdx) in Windows convention; for Linux jump straight to galloc
 uint8_t k[]={0x48,0xB8,0,0,0,0,0,0,0,0,0xFF,0xE0};void*f=(void*)galloc;memcpy(k+2,&f,8);memcpy(img+kAlloc+0x40,k,12);
 G.menuDb=mkMenu(coil);G.costDb=mkCost();G.itemDb=mkItems();setdb(kItemDb,G.itemDb);setdb(kMenuDb,G.menuDb);setdb(kCostDb,G.costDb);
 auto rows=(UnlockRow*)calloc(16,16);uint32_t i=STUN&15;rows[i]={STUN^16,0,(uintptr_t)&G.fl[1]};rows[(i+1)&15]={STUN,0,(uintptr_t)&G.fl[0]};
 auto t=(UnlockTable*)calloc(1,16);*t={16,2,(uintptr_t)rows};setdb(kUnlockDb,(uint64_t)t);
 static vise_host_api_v1 H;H={};H.size=sizeof(H);H.abi_major=1;H.abi_minor=10;
 H.log=[](void*,vise_log_level_t,vise_str_view_t m){L.emplace_back(m.data,m.len);};
 H.register_tick=[](void*,vise_tick_fn f,void*,vise_handle_t*o){T=f;*o={2,1};return VISE_OK;};
 H.target_image=[](void*,vise_target_image_info_v1*i){i->base_address=(uint64_t)img;i->image_size=kImageSize;i->coff_timestamp=kImageStamp;return VISE_OK;};
 H.invoke_native=inv;vise_plugin_info_v1 I{};assert(vise_plugin_init(&H,&I)==VISE_OK);}
static void t(double s){for(double x=0;x<s;x+=.05)T(nullptr,.05);}
static uint32_t page(int i){Header h;memcpy(&h,(void*)(G.pistols+0x28),16);return((MenuRow*)h.ptr)[i].group;}
static Header list(){Header h;memcpy(&h,(void*)(G.node+0x28),16);return h;}
#define C(x) do{if(!(x)){printf("FAIL %d %s\n",__LINE__,#x);for(auto&l:L)puts(l.c_str());return 1;}}while(0)
int main(){
 img=(uint8_t*)mmap(0,kImageSize,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0);
 G=G_{};start();Header before;memcpy(&before,(void*)(G.costDb+0x30),16);t(2);
 int at=0;Cost*c=cost(STUN,&at);C(c&&c->variants.count==2);auto v=(Variant*)c->variants.ptr;
 C(v[0].id==kCostFree&&v[0].pack==4&&!v[0].currencies.count&&v[1].id==kCostShop&&v[1].pack==4&&v[1].kind==0x537EE473);
 auto cu=(Currency*)v[1].currencies.ptr;C(cu->id==kCash&&cu->amount==20);
 Header h;memcpy(&h,(void*)(G.costDb+0x30),16);C(h.count==before.count+1&&h.rest==0x1234);auto r=(Cost*)h.ptr,o=(Cost*)before.ptr;
 for(int i=0;i<before.count;i++)C(!memcmp(o+i,r+i+(i>=at),sizeof(Cost)));for(int i=1;i<h.count;i++)C(r[i-1].key<r[i].key);
 auto tv=(Variant*)cost(kTemplate)->variants.ptr;C(tv[1].pack==50&&((Currency*)tv[1].currencies.ptr)->amount==32); // revolver ammo untouched
 C(list().count==4&&((MenuRow*)list().ptr)[3].key==STUN&&((MenuRow*)list().ptr)[3].tag==kItemTag);C(G.fl[0]==0x0E&&G.fl[1]==0x0E&&G.texts==1);
 // carry limit: only this item, neighbours that share the list keep 12
 C(lim(STUN)==36&&lim(0x7EE9F937)==12&&lim(kTemplate)==12&&sharedList[0].max==12&&((SlotLimit*)((Header*)(idef(STUN)+0x40))->ptr)[1].slot==0xD7E2D44A);
 {G.itemDb=mkItems();setdb(kItemDb,G.itemDb);C(lim(STUN)==12);t(1);C(lim(STUN)==36);}
 // customization page: gone for the Coil only
 C(page(0)==0xF7B7206A&&page(1)==0);
 // purchase, shop gives 12
 G.has=true;G.ammo=12;t(5);G.ammo=3;t(1);G.ammo=7;t(1);
 for(auto&l:L)puts(l.c_str());
 // catalog reload
 G.menuDb=mkMenu(true);setdb(kMenuDb,G.menuDb);G.costDb=mkCost();setdb(kCostDb,G.costDb);t(2);C(cost(STUN)&&list().count==4&&page(1)==0&&page(0)==0xF7B7206A);
 // never gives ammo, any unknown native call asserts: loaded save with 0 (ped is there before the weapon), put away, other character
 G=G_{};start();t(2);G.has=true;t(10);C(G.ammo==0);G.has=false;t(3);G.has=true;t(10);C(G.ammo==0);G.ped=6;t(10);C(G.ammo==0);
 // weapon plugin not done yet: wait
 G=G_{};start(false);t(5);C(list().count==3&&!stopped&&cost(STUN));G.menuDb=mkMenu(true);setdb(kMenuDb,G.menuDb);t(2);C(list().count==4);
 // refusals
 G=G_{};G.cat=1;start();t(2);C(stopped&&!cost(STUN)&&list().count==3);
 G=G_{};G.ammoType=0;start();t(2);C(stopped&&!cost(STUN));
 G=G_{};G.label=true;start();t(2);C(G.texts==0);
 // limit surprises switch off the limit only
 G=G_{};G.stock=20;start();t(2);C(lim(STUN)==20&&limitOff&&!stopped&&cost(STUN)&&list().count==4);
 G=G_{};G.readsNew=false;start();t(2);C(lim(STUN)==12&&limitOff&&!stopped&&cost(STUN));
 G=G_{};maxAmmo=12;start();t(2);C(lim(STUN)==12&&!limitOff&&cost(STUN));maxAmmo=36;
 G=G_{};G.page=0x1234;start();t(2);C(page(1)==0x1234&&!stopped&&list().count==4&&lim(STUN)==36);
 puts("ALL OK");}
