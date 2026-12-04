#include "Boards/PBBoards.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"

namespace
{
    using Object=TSharedPtr<FJsonObject>;
    using Values=TArray<TSharedPtr<FJsonValue>>;
    bool Flag(const Object& O,const TCHAR* Key,bool& Out)
    {
        return !O->HasField(Key) || O->TryGetBoolField(Key,Out);
    }
    bool Integer(const Object& O,const TCHAR* Key,int32& Out,int32 Min,int32 Max)
    {
        double V;
        if (!O->TryGetNumberField(Key,V) || !(V>=Min && V<=Max) || V!=int32(V)) return false;
        Out=int32(V);
        return true;
    }
}

bool FPBBoard::Read(const FString& Path)
{
    FString Text;
    Object Root;
    FPBBoard B;
    const Values *Cells=nullptr,*Parts=nullptr;
    int32 Version;
    if (IFileManager::Get().FileSize(*Path)>4194304 || !FFileHelper::LoadFileToString(Text,*Path) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Root) || !Root ||
        !Integer(Root,TEXT("version"),Version,1,2) || !Root->TryGetStringField(TEXT("title"),B.Title) ||
        !Flag(Root,TEXT("fixedKit"),B.FixedKit) || !Flag(Root,TEXT("sealGyro"),B.Seal) || !Root->TryGetArrayField(TEXT("tiles"),Cells) ||
        !Root->TryGetArrayField(TEXT("modules"),Parts) || Cells->Num()>4096 || Parts->Num()>128) return false;
    Root->TryGetStringField(TEXT("hint"),B.Hint);
    for (const auto& V:*Cells)
    {
        if (V->Type!=EJson::Object) return false;
        const auto O=V->AsObject();
        FIntVector P(0,0,0);
        FPBCell C;
        if (!Integer(O,TEXT("x"),P.X,-512,512) || !Integer(O,TEXT("y"),P.Y,-512,512) ||
            (O->HasField(TEXT("z")) && !Integer(O,TEXT("z"),P.Z,0,16)) || B.Tiles.Contains(P) || !O->TryGetStringField(TEXT("surface"),C.Surface) ||
            !Flag(O,TEXT("start"),C.Start) || !Flag(O,TEXT("exit"),C.Exit) ||
            !Flag(O,TEXT("socket"),C.Socket) || !Flag(O,TEXT("roll"),C.Roll)) return false;
        B.Tiles.Add(P,C);
    }
    for (const auto& V:*Parts)
    {
        if (V->Type!=EJson::Object) return false;
        const auto O=V->AsObject();
        FPBPart M;
        if (!O->TryGetStringField(TEXT("type"),M.Type) ||
            (O->HasField(TEXT("face")) && !Integer(O,TEXT("face"),M.Face,-1,5))) return false;
        B.Modules.Add(M);
    }
    *this=MoveTemp(B);
    return true;
}

bool FPBBoard::Write(const FString& Path) const
{
    auto Root=MakeShared<FJsonObject>();
    Root->SetNumberField(TEXT("version"),2);
    Root->SetStringField(TEXT("title"),Title);
    Root->SetStringField(TEXT("hint"),Hint);
    Root->SetBoolField(TEXT("sealGyro"),Seal);
    Root->SetBoolField(TEXT("fixedKit"),FixedKit);
    Values Cells,Parts;
    TArray<FIntVector> Keys;
    Tiles.GetKeys(Keys);
    Keys.Sort([](FIntVector A,FIntVector B){return A.Z!=B.Z ? A.Z<B.Z : A.X==B.X ? A.Y<B.Y : A.X<B.X;});
    for (FIntVector P:Keys)
    {
        const auto& C=Tiles[P];
        auto O=MakeShared<FJsonObject>();
        O->SetNumberField(TEXT("x"),P.X);
        O->SetNumberField(TEXT("y"),P.Y);
        O->SetNumberField(TEXT("z"),P.Z);
        O->SetStringField(TEXT("surface"),C.Surface);
        O->SetBoolField(TEXT("start"),C.Start);
        O->SetBoolField(TEXT("exit"),C.Exit);
        O->SetBoolField(TEXT("socket"),C.Socket);
        O->SetBoolField(TEXT("roll"),C.Roll);
        Cells.Add(MakeShared<FJsonValueObject>(O));
    }
    for (const auto& M:Modules)
    {
        auto O=MakeShared<FJsonObject>();
        O->SetStringField(TEXT("type"),M.Type);
        O->SetNumberField(TEXT("face"),M.Face);
        Parts.Add(MakeShared<FJsonValueObject>(O));
    }
    Root->SetArrayField(TEXT("tiles"),Cells);
    Root->SetArrayField(TEXT("modules"),Parts);
    FString Text;
    auto& FS=IFileManager::Get();
    const FString Temp=Path+TEXT(".tmp");
    if (!FS.MakeDirectory(*FPaths::GetPath(Path),true) ||
        !FJsonSerializer::Serialize(Root,TJsonWriterFactory<>::Create(&Text)) ||
        !FFileHelper::SaveStringToFile(Text,*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return false;
    return FS.Move(*Path,*Temp,true,false,false,true);
}
