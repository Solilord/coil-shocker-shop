#include "coil_shocker_root.cpp"
#include <sys/mman.h>
#include <string>
#include <vector>
#include <cassert>
struct S{bool unlock=true,has=false,pedOk=true,hookBreaks=false,signext=true;uint32_t coilRoot=0,stamp=kImageStamp;bool shape=true,hooksCap=true;int unavail=0;}G;
static uint8_t* img; static Handler live; static std::vector<std::string> L; static vise_tick_fn T;
static uint64_t se(uint32_t v){return G.signext?(uint64_t)(int64_t)(int32_t)v:v;}
static void gameRoot(Frame*f){uint32_t k=(uint32_t)f->args[0];f->ret[0]=k==kPistol?se(kPistolRoot):k==kW10?se(kW10Root):k==kCoil?se(G.coilRoot):0;}
static vise_status_t inv(void*,uint64_t h,vise_native_ctx_v1*c){
 if(h==kRootNative){Frame f{c->args,c->returns,(int)c->arg_count};live(&f);c->return_count=1;}
 else if(h==kUnlocked){c->returns[0]=(uint32_t)c->args[0]?G.unlock:0;c->return_count=1;}
 else if(h==kPlayerPed){if(!G.pedOk)return VISE_ERR_UNAVAILABLE;c->returns[0]=7;c->returns[1]=9;c->return_count=2;}
 else if(h==kHasWeapon){assert(c->arg_count==5&&c->args[0]==7&&c->args[1]==9&&c->args[2]==kCoil);c->returns[0]=G.has;c->return_count=1;}
 else assert(0);return VISE_OK;}
static vise_status_t hk(void*,const vise_hook_desc_v1*d,vise_handle_t*o){assert(d->target_rva==kRootHandlerRva);if(G.unavail-->0)return VISE_ERR_UNAVAILABLE;*d->original=(void*)gameRoot;live=G.hookBreaks?(Handler)gameRoot:(Handler)d->detour;*o={1,1};return VISE_OK;}
static vise_status_t uhk(void*,vise_handle_t){live=gameRoot;return VISE_OK;}
static uint32_t ask(uint32_t k){uint64_t a[1]={k},r[1]{};Frame f{a,r,1};live(&f);return (uint32_t)r[0];}
static vise_status_t run(){
 // reset plugin state
 active=false;answered=0;hooked=stopped=announced=false;owned=-1;wait=0;original=nullptr;coilCell=kCoil;live=gameRoot;L.clear();T=nullptr;
 memset(img+kRootHandlerRva,0x90,24);uint8_t b[]={0x56,0x57,0x48,0x83,0xEC,0x28,0x83,0x79,0x10,0};if(G.shape)memcpy(img+kRootHandlerRva,b,10);
 static vise_host_api_v1 H;H={};H.size=sizeof(H);H.abi_major=1;H.abi_minor=10;
 H.log=[](void*,vise_log_level_t,vise_str_view_t m){L.emplace_back(m.data,m.len);};
 H.register_tick=[](void*,vise_tick_fn f,void*,vise_handle_t*o){T=f;*o={2,1};return VISE_OK;};
 H.query_capability=[](void*,vise_str_view_t,int32_t*p){*p=G.hooksCap;return VISE_OK;};
 H.target_image=[](void*,vise_target_image_info_v1*i){i->base_address=(uint64_t)img;i->image_size=kImageSize;i->coff_timestamp=G.stamp;return VISE_OK;};
 H.invoke_native=inv;H.register_hook=hk;H.unregister_hook=uhk;
 vise_plugin_info_v1 I{};return vise_plugin_init(&H,&I);}
static void t(double s){for(double x=0;x<s;x+=.05)T(nullptr,.05);}
#define C(x) do{if(!(x)){printf("FAIL %d %s\n",__LINE__,#x);for(auto&l:L)puts(l.c_str());return 1;}}while(0)
int main(){
 img=(uint8_t*)mmap(0,kImageSize,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0);
 for(bool se_:{true,false}){G=S{};G.signext=se_;C(run()==VISE_OK);C(ask(kCoil)==0);t(3);
  C(ask(kCoil)==kCoil);C(ask(kPistol)==kPistolRoot);C(ask(kW10)==kW10Root);C(ask(0)==0);C(ask(0x12345678)==0);
  G.has=true;t(.4);C(ask(kCoil)==0);   // bought
  G.has=false;t(.4);C(ask(kCoil)==kCoil); // other save / other character
  G.pedOk=false;t(.4);C(ask(kCoil)==0);  // loading screen: cannot tell -> original
  G.pedOk=true;t(.4);C(ask(kCoil)==kCoil);
  if(se_)for(auto&l:L)puts(l.c_str());}
 G=S{};G.unlock=false;run();t(5);C(ask(kCoil)==0&&!hooked&&!stopped);G.unlock=true;t(3);C(ask(kCoil)==kCoil);
 G=S{};G.unavail=2;run();t(8);C(ask(kCoil)==kCoil);
 G=S{};G.stamp=1;run();t(5);C(stopped&&!hooked&&ask(kCoil)==0);
 G=S{};G.shape=false;run();t(5);C(stopped&&!hooked&&ask(kCoil)==0);
 G=S{};G.hookBreaks=true;run();t(5);C(stopped&&!hooked&&ask(kCoil)==0);
 G=S{};G.coilRoot=0x2803D9F9;run();t(5);C(stopped&&ask(kCoil)==0x2803D9F9);
 G=S{};G.hooksCap=false;C(run()==VISE_ERR_NOT_SUPPORTED);
 puts("ALL OK");}
