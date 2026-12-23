#include "MadCrapsRulesWrapper.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
UMadCrapsRulesWrapper::UMadCrapsRulesWrapper() : Stream(1) {}
void UMadCrapsRulesWrapper::Seed(int64 Value){ Stream.Initialize(int32(uint64(Value)^(uint64(Value)>>32))); }
void UMadCrapsRulesWrapper::SetTableConfigFromJSON(const FString& Data)
{
    TSharedPtr<FJsonObject> Root;
    const TSharedPtr<FJsonObject>* Field=nullptr;
    if(!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Data),Root) || !Root.IsValid() ||
       !Root->TryGetObjectField(TEXT("field"),Field) || !Field || !Field->IsValid()) return;
    double A=Two,B=Twelve;
    (*Field)->TryGetNumberField(TEXT("two"),A);
    (*Field)->TryGetNumberField(TEXT("twelve"),B);
    if(A>=0 && A<=1000 && B>=0 && B<=1000){ Two=float(A); Twelve=float(B); }
}
void UMadCrapsRulesWrapper::ResolveRoll(int32 A,int32 B,int32 Point)
{
    if(A==0) A=Stream.RandRange(1,6);
    if(B==0) B=Stream.RandRange(1,6);
    if(A<1 || B<1 || A>6 || B>6) return;
    Total=A+B;
    const bool Natural=Total==7||Total==11;
    const bool Craps=Total==2||Total==3||Total==12;
    PassNet=Point?(Total==Point?1:Total==7?-1:0):(Natural?1:Craps?-1:0);
    NextPoint=Point?((Total==7||Total==Point)?0:Point):((Natural||Craps)?0:Total);
    FieldNet=Total==2?Two:Total==12?Twelve:(Total==3||Total==4||Total==9||Total==10||Total==11)?1.f:-1.f;
}
