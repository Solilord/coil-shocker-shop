#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cstdio>
#include "vise.h"
namespace {
constexpr uint32_t item=0xF591E1D5, pistol=0xA0F6D6A7;
constexpr uint64_t slot=0xA922F90, buildSize=184995840;
constexpr uint8_t mask=0x0E;
const vise_host_api_v1* api=nullptr;
vise_handle_t tickHandle{};
uint64_t last=0;
bool priceSet=false, reported=false, stopped=false;
uintptr_t lastDb=0;
uint32_t price=450;
vise_str_view_t sv(const char* x) { return {x, static_cast<uint32_t>(std::strlen(x))}; }
void log(const char* s, vise_log_level_t level=VISE_LOG_INFO){api->log(api->ctx,level,sv(s));}
template<class T> bool read(uintptr_t x,T& out){SIZE_T got=0;return x>=0x10000 && x<0x7FFFFFFFFFFFull && ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(x),&out,sizeof(T),&got) && got==sizeof(T);}
struct Row { uint32_t key,pad; uintptr_t value;};
struct Table { uint32_t slots,count; uintptr_t rows;};
bool look(const Table& t,uint32_t k,uintptr_t& p){
 if(!t.slots || t.slots>1048576 || (t.slots&(t.slots-1)) || !t.count || t.count>t.slots || !t.rows)return false;
 uint32_t i=k&(t.slots-1);
 for(unsigned j=0;j<512;j++,i=(i+1)&(t.slots-1)){
  Row row{};if(!read(t.rows+sizeof(Row)*i,row)||!row.key)return false;
  if(row.key==k){p=row.value;return p>=0x10000;}
 }
 return false;
}
bool native(uint64_t h,uint64_t a,uint64_t b,uint64_t c,unsigned count,uint64_t& r){
 vise_native_ctx_v1 ctx{};ctx.size=sizeof(ctx);ctx.arg_count=count;ctx.args[0]=a;ctx.args[1]=b;ctx.args[2]=c;
 if(api->invoke_native(api->ctx,h,&ctx)!=VISE_OK || ctx.return_count==0)return false;
 r=ctx.returns[0];return true;
}
bool state(uint64_t h,uint32_t k,bool& out){uint64_t r=0;if(!native(h,k,0,0,2,r))return false;out=(r&0xff)!=0;return true;}
struct MenuRow { uint32_t key,tag,flags,presentation,other,group; };
struct SourceRow { uint32_t key,node; };
constexpr uintptr_t menuDbSlot=0x0ABB8E50;
constexpr uint32_t gunSet=0x15812A9B, pistolNode=0xF9E83DE3;
constexpr uint32_t knownRules[]={0x05E05225,0x0C97E318,0x0D99DF84,0x1B137A77,0x27AA8F35,0x32722B4C,0x3E2F40BE,0x45FFD5EB,0x53457076,0x5D0879F0,0x6E9E1D1B,0x831B4615,0x95EE6BBB,0xA95096F3,0xAAB71F5C,0xAB0895E3,0xB721B831,0xBC65B89D,0xBC85BD5D,0xC52AD443,0xD3A0712E,0xE17C8CE2,0xF03424B9,0xF0DB2B9F,0xF5A8B1B6,0xFEE647B5};
uintptr_t menuDoneDb=0;
unsigned menuAttempts=0;
bool menuWarn=false;
struct ArrayHeader { uintptr_t ptr; uint16_t count,cap; uint32_t reserved; };
static_assert(sizeof(ArrayHeader)==16);
template<class T> bool write(uintptr_t p,const T& v){SIZE_T n=0;return WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(p),&v,sizeof(v),&n)&&n==sizeof(v);}
void* allocate_game(uintptr_t base,size_t bytes){
 const unsigned char expected[10]={0x48,0x89,0xC8,0x48,0x89,0xD1,0x48,0x89,0xC2,0xE9};unsigned char got[10]{};
 if(!read(base+0x04D9C140,got)||memcmp(expected,got,sizeof(got)))return nullptr;
 using Fn=void*(*)(uint64_t,uint64_t);
 __try{return reinterpret_cast<Fn>(base+0x04D9C140)(16,bytes);}__except(EXCEPTION_EXECUTE_HANDLER){return nullptr;}
}
bool publish(uintptr_t base,uintptr_t db,uintptr_t field,const ArrayHeader& old,uintptr_t ptr,uint16_t n){
 uintptr_t current=0;ArrayHeader check{};
 if(!read(base+menuDbSlot,current)||current!=db||!read(field,check)||memcmp(&check,&old,sizeof(old)))return false;
 ArrayHeader next{ptr,n,n,old.reserved};
 if(!write(field,next))return false;
 return read(field,check)&&check.ptr==ptr&&check.count==n&&check.cap==n;
}
bool member(uint32_t key,uint32_t rules,bool& yes){
 vise_native_ctx_v1 ctx{};ctx.size=sizeof(ctx);ctx.arg_count=5;ctx.args[0]=key;ctx.args[1]=gunSet;ctx.args[2]=rules;ctx.args[3]=0;ctx.args[4]=0;
 if(api->invoke_native(api->ctx,0xD790C2F4B1F419C5ull,&ctx)!=VISE_OK||!ctx.return_count)return false;
 yes=(ctx.returns[0]&0xff)!=0;return true;
}
bool patch_source(uintptr_t base,uintptr_t db){
 uintptr_t list=0;uint16_t size=0;if(!read(db+0x20,list)||!read(db+0x28,size)||!size||size>4096)return false;
 for(unsigned i=0;i<size;i++){
  const uintptr_t rec=list+i*0x18;uint32_t key=0;if(!read(rec,key)||key!=gunSet)continue;
  ArrayHeader h{};if(!read(rec+8,h)||h.count<1||h.count>256||h.cap<h.count)return false;
  SourceRow entries[257]{};unsigned controls=0;bool found=false;
  for(unsigned j=0;j<h.count;j++){
   if(!read(h.ptr+j*sizeof(SourceRow),entries[j]))return false;
   if(entries[j].key==item){if(entries[j].node!=pistolNode)return false;found=true;}
   if(entries[j].key==pistol&&entries[j].node==pistolNode)++controls;
  }
  if(controls!=1)return false;
  bool ref=false;if(!member(pistol,0,ref)||!ref)return false;
  if(!found){
   if(h.count!=91)return false;
   unsigned pos=0;while(pos<h.count&&entries[pos].key<item)++pos;
   for(unsigned j=1;j<h.count;j++)if(entries[j-1].key>entries[j].key)return false;
   memmove(entries+pos+1,entries+pos,(h.count-pos)*sizeof(SourceRow));entries[pos]={item,pistolNode};
   void* fresh=allocate_game(base,(h.count+1)*sizeof(SourceRow));if(!fresh)return false;
   SIZE_T written=0;const SIZE_T bytes=(h.count+1)*sizeof(SourceRow);
   if(!WriteProcessMemory(GetCurrentProcess(),fresh,entries,bytes,&written)||written!=bytes||!publish(base,db,rec+8,h,reinterpret_cast<uintptr_t>(fresh),static_cast<uint16_t>(h.count+1)))return false;
   log("[CoilShockerNative] actual source list 15812A9B: 91 -> 92 entries");
  }
  unsigned passed=0;for(auto rule:knownRules){bool yes=false;if(member(item,rule,yes)&&yes)++passed;}
  char msg[160]{};snprintf(msg,sizeof(msg),"[CoilShockerNative] actual gun store source membership: %u/%zu rules accepted",passed,sizeof(knownRules)/sizeof(knownRules[0]));log(msg);
  return passed==sizeof(knownRules)/sizeof(knownRules[0]);
 }
 return false;
}
bool patch_menu_node(uintptr_t node,unsigned depth,unsigned& budget,uintptr_t base,uintptr_t db){
 if(!node||depth>8||!budget)return false;
 --budget;
 uint32_t key=0;uint16_t kids=0;uintptr_t childList=0;
 if(!read(node,key)||!read(node+0x20,kids)||!read(node+0x18,childList))return false;
 if(key==pistolNode){
  ArrayHeader h{};if(!read(node+0x28,h)||h.count<8||h.count>9||h.cap<h.count)return false;
  MenuRow rows[9]{};unsigned controls=0;bool pistolFound=false,found=false;
  for(unsigned i=0;i<h.count;i++){
   if(!read(h.ptr+i*sizeof(MenuRow),rows[i]))return false;
   auto r=rows[i];
   if(r.key==item){if(found||r.tag!=0xD3B360C4||r.flags||r.other)return false;found=true;}
   else if(r.tag==0xD3B360C4&&r.flags==0&&r.presentation==0x782D43DB&&r.other==0&&r.group==0xF7B7206A){++controls;if(r.key==pistol)pistolFound=true;}
  }
  if(controls!=8||!pistolFound)return false;
  if(found){log("[CoilShockerNative] real pistol menu already includes item");return true;}
  if(h.count!=8)return false;
  rows[8]={item,0xD3B360C4,0,0x782D43DB,0,0xF7B7206A};
  void* fresh=allocate_game(base,sizeof(rows));if(!fresh)return false;
  if(!write(reinterpret_cast<uintptr_t>(fresh),rows)||!publish(base,db,node+0x28,h,reinterpret_cast<uintptr_t>(fresh),9))return false;
  log("[CoilShockerNative] actual pistol menu 15812A9B: 8 -> 9 entries");
  return true;
 }
 if(kids>128)return false;
 for(unsigned i=0;i<kids;i++){uintptr_t child=0;if(read(childList+i*sizeof(uintptr_t),child)&&patch_menu_node(child,depth+1,budget,base,db))return true;}
 return false;
}
void patch_menu(uintptr_t base){
 uintptr_t db=0,recs=0;uint16_t count=0;
 if(!read(base+menuDbSlot,db)||!db||db==menuDoneDb||!read(db+0x10,recs)||!read(db+0x18,count)||!count||count>4096)return;
 if(menuAttempts>=5)return;
 ++menuAttempts;
 for(unsigned i=0;i<count;i++){
  const uintptr_t rec=recs+i*0x28;uint32_t key=0;
  if(!read(rec,key)||key!=gunSet)continue;
  uintptr_t roots=0;uint16_t n=0;if(!read(rec+8,roots)||!read(rec+0x10,n)||!n||n>128)break;
  if(!patch_source(base,db))break;
  unsigned budget=256;
  for(unsigned j=0;j<n;j++){uintptr_t root=0;if(read(roots+j*sizeof(uintptr_t),root)&&patch_menu_node(root,0,budget,base,db)){menuDoneDb=db;menuAttempts=0;return;}}
  break;
 }
 if(menuAttempts>=5&&!menuWarn){log("[CoilShockerNative] actual pistol/source list validation incomplete",VISE_LOG_WARN);menuWarn=true;}
}
void VISE_CALL tick(void*,double){
 if(stopped)return;
 const uint64_t now=GetTickCount64();if(now-last<2000)return;last=now;
 vise_target_image_info_v1 info{};info.size=sizeof(info);
 if(api->target_image(api->ctx,&info)!=VISE_OK)return;
 if(info.image_size!=buildSize || info.coff_timestamp!=0x6AF783D4 || !info.base_address){log("[CoilShockerNative] unsupported game image; no changes",VISE_LOG_WARN);stopped=true;return;}
 uintptr_t db=0;if(!read(static_cast<uintptr_t>(info.base_address)+slot,db)||!db)return;
 // Check known stock key and unlock record before doing any write.
 Table t{};if(!read(db,t))return;
 uintptr_t target=0,control=0; if(!look(t,item,target)||!look(t,pistol,control)||target==control)return;
 uint8_t old=0,ref=0;if(!read(target,old)||!read(control,ref)|| (ref&mask)!=mask)return;
 if(db!=lastDb){priceSet=false;reported=false;lastDb=db;}
 patch_menu(static_cast<uintptr_t>(info.base_address));
 if(priceSet && (old&mask)==mask && reported)return;
 bool valid=false,controlVisible=false,controlUnlocked=false;
 if(!state(0x77CCC02E92A2AE4Eull,item,valid)||!valid||!state(0x8A50F6947A775EB4ull,pistol,controlVisible)||!controlVisible||!state(0x49FBF18A3B499F38ull,pistol,controlUnlocked)||!controlUnlocked)return;
 if(!priceSet){uint64_t r=0;if(!native(0x5649534549435354ull,item,price,item,3,r)||static_cast<int32_t>(r)!=1)return;priceSet=true;}
 Table same{};uintptr_t check=0;uint8_t current=0; uintptr_t sameDb=0;
 if(!read(static_cast<uintptr_t>(info.base_address)+slot,sameDb)||sameDb!=db||!read(db,same)||same.rows!=t.rows||!look(same,item,check)||check!=target||!read(target,current)||current!=old)return;
 const uint8_t desired=static_cast<uint8_t>(old|mask);
 if(desired!=old){
  SIZE_T written=0;if(!WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(target),&desired,1,&written)||written!=1){log("[CoilShockerNative] flag update refused",VISE_LOG_WARN);return;}
 }
 bool v=false,u=false,f=false;
 if(!state(0x8A50F6947A775EB4ull,item,v)||!state(0x49FBF18A3B499F38ull,item,u)||!state(0xF79734D90E203BC7ull,item,f)||!v||!u||!f){
  // Revert only our byte, provided the same table and address are still current.
  uintptr_t d=0,p=0;Table h{};uint8_t b=0;SIZE_T wrote=0;
  if(desired!=old&&read(static_cast<uintptr_t>(info.base_address)+slot,d)&&d==db&&read(d,h)&&h.rows==t.rows&&look(h,item,p)&&p==target&&read(target,b)&&b==desired)WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(target),&old,1,&wrote);
  log("[CoilShockerNative] native validation failed; reverted flags",VISE_LOG_WARN);stopped=true;return;
 }
 if(!reported || desired!=old){char msg[180]{};std::snprintf(msg,sizeof(msg),"[CoilShockerNative] native flags %02X -> %02X; visible=1 unlocked=1 sale=1; price=$%u",old,desired,price);log(msg);reported=true;}
}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info){
 if(!host||!info||host->abi_major!=1||host->abi_minor<2||host->size<offsetof(vise_host_api_v1,target_image)+sizeof(host->target_image)||!host->target_image||!host->invoke_native||!host->register_tick)return VISE_ERR_ABI_MISMATCH;
 api=host; info->size=sizeof(*info);info->abi_major=1;info->abi_minor=2;info->name=sv("Coil Shocker Native Shop");info->version=sv("0.3.0");info->author=sv("Local mod");
 HMODULE self=nullptr;wchar_t path[MAX_PATH]{};
 if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&tick),&self)&&GetModuleFileNameW(self,path,MAX_PATH)){
  if(auto* slash=wcsrchr(path,L'\\')){wcscpy_s(slash+1,MAX_PATH-static_cast<size_t>(slash+1-path),L"coil-shocker-native.ini");UINT p=GetPrivateProfileIntW(L"shop",L"price",450,path);if(p>=1&&p<=10000000)price=p;}
 }
 log("[CoilShockerNative] loaded v0.3.0; actual gun store set 15812A9B; no hooks or RPF overrides");
 return host->register_tick(host->ctx,tick,nullptr,&tickHandle);
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host){if(tickHandle.id&&host->unregister_tick)host->unregister_tick(host->ctx,tickHandle);}



