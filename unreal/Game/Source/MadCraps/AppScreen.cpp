#include "AppScreen.h"
#include "Engine/Texture2D.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace AppScreen {
// Layout written by `emulator -share-vid`: header, then BGRA pixels.
struct FHeader { uint32 Width, Height, Fps, Frame; uint64 Stamp; };
static const uint8* Map=nullptr; static size_t Size=0;
static TWeakObjectPtr<UTexture2D> Tex;
static uint32 LastFrame=0; static float Stale=0, Retry=0;
static bool Audible=false;

static FString Script(){ return FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("../../tools/betman-tv.sh")); }
static void Run(const FString& Args){
    FProcHandle H=FPlatformProcess::CreateProc(TEXT("/bin/sh"),*FString::Printf(TEXT("\"%s\" %s"),*Script(),*Args),true,true,true,nullptr,0,nullptr,nullptr);
    FPlatformProcess::CloseProc(H);
}
bool Available(){
    return FPaths::FileExists(FString(FPlatformProcess::UserHomeDir())/TEXT("Library/Android/sdk/emulator/emulator")) && FPaths::FileExists(Script());
}
void Start(){
    static bool Started=false; if(Started||!Available()) return; Started=true;
    unlink("/tmp/betman-tv.sound");
    Run(FString::Printf(TEXT("start %u"),FPlatformProcess::GetCurrentProcessId()));
}
UTexture2D* Texture(){ return Tex.Get(); }
void Sound(bool On){ if(On!=Audible){ Audible=On; Run(On?TEXT("sound on"):TEXT("sound off")); } }

void Key(int Code){
    const FString Adb=FString(FPlatformProcess::UserHomeDir())/TEXT("Library/Android/sdk/platform-tools/adb");
    FProcHandle H=FPlatformProcess::CreateProc(*Adb,*FString::Printf(TEXT("-s emulator-5554 shell cmd input keyevent %d"),Code),true,true,true,nullptr,0,nullptr,nullptr);
    FPlatformProcess::CloseProc(H);
    UE_LOG(LogTemp,Display,TEXT("AppScreen key %d"),Code);
}

static void Close(){ if(Map) munmap((void*)Map,Size); Map=nullptr; Size=0; }
static void Open(){
    const int Fd=shm_open("videmulator5554",O_RDONLY,0); if(Fd<0) return;
    struct stat St; 
    if(fstat(Fd,&St)==0 && St.st_size>(off_t)sizeof(FHeader)){
        void* P=mmap(nullptr,St.st_size,PROT_READ,MAP_SHARED,Fd,0);
        if(P!=MAP_FAILED){ Map=(const uint8*)P; Size=St.st_size; }
    }
    close(Fd);
}
void Tick(float Dt){
    if(!Map){ Retry-=Dt; if(Retry>0) return; Retry=1.f; Open(); if(!Map) return; }
    const FHeader H=*(const FHeader*)Map;
    // A restarted emulator makes a new region, so drop a mapping that has gone quiet.
    if(H.Frame==LastFrame){ Stale+=Dt; if(Stale>5.f){ Stale=0; Close(); } return; }
    Stale=0; LastFrame=H.Frame;
    const size_t Bytes=size_t(H.Width)*H.Height*4;
    if(!H.Width||!H.Height||H.Width>4096||H.Height>4096||sizeof(FHeader)+Bytes>Size) return;
    if(!Tex.IsValid()||Tex->GetSizeX()!=int32(H.Width)||Tex->GetSizeY()!=int32(H.Height)){
        UTexture2D* T=UTexture2D::CreateTransient(H.Width,H.Height,PF_B8G8R8A8);
        T->SRGB=true; T->AddToRoot(); T->UpdateResource(); Tex=T;
        UE_LOG(LogTemp,Display,TEXT("AppScreen live %ux%u"),H.Width,H.Height);
    }
    uint8* Copy=(uint8*)FMemory::Malloc(Bytes); FMemory::Memcpy(Copy,Map+sizeof(FHeader),Bytes);
    auto* Region=new FUpdateTextureRegion2D(0,0,0,0,H.Width,H.Height);
    Tex->UpdateTextureRegions(0,1,Region,H.Width*4,4,Copy,[](uint8* Data,const FUpdateTextureRegion2D* R){ FMemory::Free(Data); delete R; });
}
}
