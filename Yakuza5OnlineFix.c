/* Yakuza 5 Remastered - Online launch compatibility fix v0.2-test.
 * Single-file Windows x64 DirectInput proxy, no CRT or external dependencies.
 * Only repairs the exact verified cross-page string read, with a readable NUL.
 * No Steam/DRM/achievement modifications. Build with MS-compatible x64 compiler.
 */
typedef unsigned char U8;
typedef unsigned short U16;
typedef unsigned int U32;
typedef unsigned long long U64;
typedef long long I64;
typedef int I32;
typedef void *HANDLE;
typedef const U16 *LPCWSTR;
#define IMP __declspec(dllimport)
#define API __stdcall
#define EXPORT __declspec(dllexport)
#define NULL ((void*)0)
#define INVALID_HANDLE ((HANDLE)(I64)-1)
#define RVA 0x012567B0ULL
#define RANGE_RVA 0x0161B400ULL
#define PAGE 4096ULL
#define CONTINUE_SEARCH 0
#define CONTINUE_EXECUTION (-1)
#define ACCESS_VIOLATION 0xC0000005U

typedef struct EX_RECORD {
    U32 code, flags;
    struct EX_RECORD *record;
    void *address;
    U32 number, pad;
    U64 info[15];
} EX_RECORD;
/* AMD64 Windows CONTEXT prefix, per winnt.h; no floating-point data modified. */
typedef struct CTX {
    U64 homes[6]; U32 flags, mxcsr;
    U16 segments[6]; U32 eflags;
    U64 dr[6];
    U64 rax, rcx, rdx, rbx, rsp, rbp, rsi, rdi;
    U64 r8,r9,r10,r11,r12,r13,r14,r15,rip;
} CTX;
typedef struct EX_POINTERS { EX_RECORD *record; CTX *context; } EX_POINTERS;
_Static_assert(__builtin_offsetof(CTX,rax)==120,"AMD64 context layout");
_Static_assert(__builtin_offsetof(CTX,rsi)==168,"AMD64 context layout");
_Static_assert(__builtin_offsetof(CTX,rip)==248,"AMD64 context layout");
_Static_assert(__builtin_offsetof(EX_RECORD,info)==32,"exception record layout");

static const U8 signature[]={0xC5,0xFA,0x6F,0x0D,0x59,0x4C,0x3C,0x00,0x48,0x8D,0x46,0xF0,0x0F,0x1F,0x44,0x00,0x00,0xC5,0xFA,0x6F,0x40,0x10,0x48,0x83,0xC0,0x10,0xC4,0xE3,0x79,0x63,0xC8,0x14,0x75,0xEF,0x2B,0xC6,0x49,0x8B,0xFE,0x03,0xC8};
static const U8 range[]={1,255,0,0,1,255,0,0,1,255,0,0,1,255,0,0};
static int same(const U8 *a,const U8 *b,U32 n){for(U32 i=0;i<n;++i)if(a[i]!=b[i])return 0;return 1;}
/* Pure arithmetic: do not handle other access violations or guess string data. */
static int window(U64 rax,U64 rsi,U64 fault,U64 *start,U32 *count){
    if(rax>0x00007FFFFFFFFFEFULL)return 0;
    U64 a=rax+16, left=PAGE-(a&(PAGE-1));
    if(left>=16 || fault!=a+left || a<rsi || a-rsi>0x7ffffff0ULL || ((a-rsi)&15))return 0;
    *start=a;*count=(U32)left;return 1;
}
static int final_index(const U8 *b,U32 n){for(U32 i=0;i<n;++i)if(!b[i])return (int)i;return -1;}

#ifndef UNIT_TEST
IMP HANDLE API GetModuleHandleW(LPCWSTR);
IMP U32 API GetSystemDirectoryW(U16*,U32);
IMP HANDLE API LoadLibraryExW(LPCWSTR,HANDLE,U32);
IMP void *API GetProcAddress(HANDLE,const char*);
IMP HANDLE API AddVectoredExceptionHandler(U32,I32(API*)(EX_POINTERS*));
IMP U32 API RemoveVectoredExceptionHandler(HANDLE);
IMP I32 API ReadProcessMemory(HANDLE,const void*,void*,U64,U64*);
IMP U32 API GetTempPathW(U32,U16*);
IMP HANDLE API CreateFileW(LPCWSTR,U32,U32,void*,U32,U32,HANDLE);
IMP I32 API WriteFile(HANDLE,const void*,U32,U32*,void*);
IMP I32 API CloseHandle(HANDLE);
IMP I32 API DisableThreadLibraryCalls(HANDLE);

static U64 base;
static HANDLE veh;
static HANDLE log_file=INVALID_HANDLE;
static HANDLE real_dinput;
static int readmem(U64 address,void *buf,U32 n){U64 got=0;return ReadProcessMemory(INVALID_HANDLE,(void*)address,buf,n,&got)&&got==n;}
static void logline(const char *s){if(log_file!=INVALID_HANDLE){U32 n=0,w=0;while(s[n])++n;WriteFile(log_file,s,n,&w,NULL);}}
static void openlog(void){
    U16 path[512];static const U16 name[]={'Y','a','k','u','z','a','5','O','n','l','i','n','e','F','i','x','.','l','o','g',0};
    U32 n=GetTempPathW(512,path);if(!n||n+sizeof(name)/2>=512)return;
    for(U32 i=0;i<sizeof(name)/2;++i)path[n+i]=name[i];
    log_file=CreateFileW(path,0x40000000U,3,NULL,2,0x80,NULL);
}
static I32 API handler(EX_POINTERS *p){
    if(!p||!p->record||!p->context)return CONTINUE_SEARCH;
    EX_RECORD *e=p->record;CTX *c=p->context;
    if(e->code!=ACCESS_VIOLATION || e->number!=2 || e->info[0]!=0 || (U64)e->address!=base+RVA || c->rip!=base+RVA || (e->flags&1))return CONTINUE_SEARCH;
    U8 sig[sizeof(signature)],rg[sizeof(range)],tail[16];U64 start;U32 count;
    if(!readmem(c->rip-17,sig,sizeof(sig))||!same(sig,signature,sizeof(sig))||!readmem(base+RANGE_RVA,rg,sizeof(rg))||!same(rg,range,sizeof(rg))){logline("Target AV: signature/range mismatch; no repair.\r\n");return CONTINUE_SEARCH;}
    if(!window(c->rax,c->rsi,e->info[1],&start,&count)||!readmem(start,tail,count)){logline("Target AV: unexpected address/read; no repair.\r\n");return CONTINUE_SEARCH;}
    int i=final_index(tail,count);
    if(i<0){logline("Target AV: no readable NUL; no repair.\r\n");return CONTINUE_SEARCH;}
    /* Original loop would set RAX to the final block, ECX to the NUL index.
     * At RIP+17: SUB EAX,ESI; ADD ECX,EAX; bounded copy. SUB resets flags.
     * No XMM result is consumed on this path. Preserve all other registers. */
    c->rax=start;c->rcx=(U32)i;c->rip+=17;
    logline("FIX APPLIED: RVA 0x12567B0; readable NUL; resumed.\r\n");
    return CONTINUE_EXECUTION;
}
static int supported_build(void){
    U16 mz=0;U32 pe=0,sig=0,timestamp=0,image_size=0;
    if(!base||!readmem(base,&mz,2)||mz!=0x5a4d||!readmem(base+0x3c,&pe,4)||pe>0x100000)return 0;
    return readmem(base+pe,&sig,4)&&sig==0x4550&&readmem(base+pe+8,&timestamp,4)&&timestamp==0x60501688&&readmem(base+pe+24+56,&image_size,4)&&image_size==0x4984000;
}
I32 API DllMain(HANDLE instance,U32 reason,void *reserved){
    if(reason==1){
        DisableThreadLibraryCalls(instance);
        base=(U64)GetModuleHandleW(NULL);
        if(supported_build()){
            openlog();logline("Yakuza 5 Online Fix v0.2-test; matching PE build.\r\n");
            veh=AddVectoredExceptionHandler(1,handler);
            logline(veh?"Exception handler registered.\r\n":"Handler registration failed.\r\n");
        }
    }else if(reason==0 && !reserved){
        if(veh)RemoveVectoredExceptionHandler(veh);
        if(log_file!=INVALID_HANDLE)CloseHandle(log_file);
    }
    return 1;
}
/* Normal DirectInput export: pass through to the original System32 DLL.
 * Do not load other libraries in DllMain. Use absolute path, not search order. */
EXPORT I32 API DirectInput8Create(HANDLE instance,U32 version,const void *iid,void **out,HANDLE outer){
    if(!real_dinput){
        U16 path[512];static const U16 suffix[]={'\\','d','i','n','p','u','t','8','.','d','l','l',0};
        U32 n=GetSystemDirectoryW(path,512);if(!n||n+sizeof(suffix)/2>=512)return (I32)0x80004005U;
        for(U32 i=0;i<sizeof(suffix)/2;++i)path[n+i]=suffix[i];
        real_dinput=LoadLibraryExW(path,NULL,0x800U);
    }
    if(!real_dinput)return (I32)0x80004005U;
    typedef I32(API *FN)(HANDLE,U32,const void*,void**,HANDLE);
    FN f=(FN)GetProcAddress(real_dinput,"DirectInput8Create");
    return f?f(instance,version,iid,out,outer):(I32)0x80004005U;
}
#else
#include <assert.h>
#include <stdio.h>
int main(void){
    U64 start;U32 count;
    assert(window(0x5490fe2,0x5490fe2,0x5491000,&start,&count)&&start==0x5490ff2&&count==14);
    assert(!window(0x5490fe2,0x5490fe2,0x5491001,&start,&count));
    assert(!window(0x5490f00,0x5490f00,0x5491000,&start,&count));
    assert(!window(0x5490fe2,0x5490fe3,0x5491000,&start,&count));
    assert(!window(~0ULL,0,0,&start,&count));
    U8 a[16];for(U32 i=0;i<16;++i)a[i]=65;
    assert(final_index(a,14)==-1);a[13]=0;assert(final_index(a,14)==13);a[0]=0;assert(final_index(a,14)==0);
    for(U32 n=1;n<16;++n){U64 at=0x1000-n;assert(window(at-16,at,0x1000,&start,&count)&&count==n);for(U32 j=0;j<n;++j){for(U32 k=0;k<n;++k)a[k]=65;a[j]=0;assert(final_index(a,n)==(int)j);}}
    assert(same(signature,signature,sizeof(signature)));assert(same(range,range,sizeof(range)));
    puts("PASS: cross-page arithmetic, rejection cases, every readable NUL position.");return 0;
}
#endif
