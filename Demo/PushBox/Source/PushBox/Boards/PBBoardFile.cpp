#include "Boards/PBBoards.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Misc/SecureHash.h"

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

FString FPBBoard::LayoutKey() const
{
    // Only gameplay data invalidates a solution. Map iteration order changes on reload.
    FString Key=Seal ? TEXT("sealed") : TEXT("open");
    TArray<FIntVector> Keys;
    Tiles.GetKeys(Keys);
    Keys.Sort([](FIntVector A,FIntVector B){return A.Z!=B.Z ? A.Z<B.Z : A.X==B.X ? A.Y<B.Y : A.X<B.X;});
    for (FIntVector P:Keys)
    {
        const auto& C=Tiles[P];
        Key+=FString::Printf(TEXT("|%d,%d,%d,%d%d%d%d:%s"),P.X,P.Y,P.Z,C.Start,C.Exit,C.Socket,C.Roll,*C.Surface);
        if (!C.Pickup.IsEmpty()) Key+=TEXT("|pickup:")+C.Pickup;
    }
    for (const auto& M:Modules) Key+=FString::Printf(TEXT("|m%d:%s"),M.Face,*M.Type);
    FTCHARToUTF8 Bytes(*Key);
    return FMD5::HashBytes(reinterpret_cast<const uint8*>(Bytes.Get()),Bytes.Length());
}

namespace
{
    const TCHAR* Operations[]={TEXT("fit"),TEXT("align"),TEXT("fire")};

    bool ReadSolution(const Object& O,const FPBBoard& B,FPBSolution& Out)
    {
        const Values *Inputs=nullptr,*Stages=nullptr;
        if (!O || !O->TryGetStringField(TEXT("layout"),Out.Layout) || Out.Layout!=B.LayoutKey() ||
            !Integer(O,TEXT("finish"),Out.FinishFrame,1,MAX_int32) ||
            !O->TryGetArrayField(TEXT("inputs"),Inputs) || Inputs->IsEmpty() ||
            !O->TryGetArrayField(TEXT("stages"),Stages) || Stages->IsEmpty()) return false;
        int32 ItemCount=B.Modules.Num();
        for (const auto& Cell:B.Tiles) if (!Cell.Value.Pickup.IsEmpty()) ++ItemCount;
        if (O->HasField(TEXT("itemTypes")) && (!O->TryGetStringArrayField(TEXT("itemTypes"),Out.ItemTypes) ||
            Out.ItemTypes.Num()>ItemCount)) return false;
        int32 Previous=0;
        for (const auto& V:*Inputs)
        {
            if (V->Type!=EJson::Object) return false;
            const auto Entry=V->AsObject();
            auto& A=Out.Inputs.AddDefaulted_GetRef();
            FString Op;
            if (!Entry->TryGetStringField(TEXT("op"),Op) ||
                !Integer(Entry,TEXT("frame"),A.Frame,Previous,Out.FinishFrame-1) ||
                !Integer(Entry,TEXT("item"),A.Item,0,ItemCount-1) ||
                !Integer(Entry,TEXT("value"),A.Value,-1,5)) return false;
            if (Op==Operations[0]) A.Op=EPBOperation::Fit;
            else if (Op==Operations[1] && A.Value>=0 && A.Value<4) A.Op=EPBOperation::Align;
            else if (Op==Operations[2]) A.Op=EPBOperation::Fire;
            else return false;
            Previous=A.Frame;
        }
        for (const auto& V:*Stages)
        {
            if (V->Type!=EJson::Object) return false;
            const auto Entry=V->AsObject();
            auto& G=Out.Stages.AddDefaulted_GetRef();
            if (!Entry->TryGetStringField(TEXT("stop"),G.Stop) ||
                !Entry->TryGetStringArrayField(TEXT("faces"),G.Faces) || G.Faces.Num()!=6 ||
                !Entry->TryGetStringArrayField(TEXT("steps"),G.Steps) || G.Steps.IsEmpty()) return false;
        }
        return true;
    }

    Values Strings(const TArray<FString>& Text)
    {
        Values Result;
        for (const auto& S:Text) Result.Add(MakeShared<FJsonValueString>(S));
        return Result;
    }

    Object WriteSolution(const FPBSolution& Solution)
    {
        auto O=MakeShared<FJsonObject>();
        O->SetStringField(TEXT("layout"),Solution.Layout);
        O->SetNumberField(TEXT("finish"),Solution.FinishFrame);
        O->SetArrayField(TEXT("itemTypes"),Strings(Solution.ItemTypes));
        Values Inputs,Stages;
        for (const auto& A:Solution.Inputs)
        {
            auto Entry=MakeShared<FJsonObject>();
            Entry->SetNumberField(TEXT("frame"),A.Frame);
            Entry->SetStringField(TEXT("op"),Operations[int32(A.Op)]);
            Entry->SetNumberField(TEXT("item"),A.Item);
            Entry->SetNumberField(TEXT("value"),A.Value);
            Inputs.Add(MakeShared<FJsonValueObject>(Entry));
        }
        for (const auto& G:Solution.Stages)
        {
            auto Entry=MakeShared<FJsonObject>();
            Entry->SetStringField(TEXT("stop"),G.Stop);
            Entry->SetArrayField(TEXT("faces"),Strings(G.Faces));
            Entry->SetArrayField(TEXT("steps"),Strings(G.Steps));
            Stages.Add(MakeShared<FJsonValueObject>(Entry));
        }
        O->SetArrayField(TEXT("inputs"),Inputs);
        O->SetArrayField(TEXT("stages"),Stages);
        return O;
    }
}

bool FPBBoard::Read(const FString& Path)
{
    FString Text;
    Object Root;
    return IFileManager::Get().FileSize(*Path)<=4194304 && FFileHelper::LoadFileToString(Text,*Path) &&
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Root) && FromJson(Root);
}

bool FPBBoard::FromJson(const TSharedPtr<FJsonObject>& Root)
{
    FPBBoard B;
    const Values *Cells=nullptr,*Parts=nullptr;
    int32 Version;
    if (!Root ||
        !Integer(Root,TEXT("version"),Version,1,2) || !Root->TryGetStringField(TEXT("title"),B.Title) ||
        !Flag(Root,TEXT("sealGyro"),B.Seal) || !Root->TryGetArrayField(TEXT("tiles"),Cells) ||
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
        if (O->HasField(TEXT("pickup")) && !O->TryGetStringField(TEXT("pickup"),C.Pickup)) return false;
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
    const Object* Saved=nullptr;
    FPBSolution Parsed;
    if (Root->TryGetObjectField(TEXT("solution"),Saved) && ReadSolution(*Saved,B,Parsed))
        B.Solution=MoveTemp(Parsed);
    *this=MoveTemp(B);
    return true;
}

TSharedRef<FJsonObject> FPBBoard::ToJson() const
{
    auto Root=MakeShared<FJsonObject>();
    Root->SetNumberField(TEXT("version"),2);
    Root->SetStringField(TEXT("title"),Title);
    Root->SetStringField(TEXT("hint"),Hint);
    Root->SetBoolField(TEXT("sealGyro"),Seal);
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
        if (!C.Pickup.IsEmpty()) O->SetStringField(TEXT("pickup"),C.Pickup);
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
    if (Published() && Solution.Layout==LayoutKey()) Root->SetObjectField(TEXT("solution"),WriteSolution(Solution));
    return Root;
}

bool FPBBoard::Write(const FString& Path) const
{
    const auto Root=ToJson();
    FString Text;
    auto& FS=IFileManager::Get();
    const FString Temp=Path+TEXT(".tmp");
    if (!FS.MakeDirectory(*FPaths::GetPath(Path),true) ||
        !FJsonSerializer::Serialize(Root,TJsonWriterFactory<>::Create(&Text)) ||
        FTCHARToUTF8(*Text).Length()>4194304 ||
        !FFileHelper::SaveStringToFile(Text,*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return false;
    return FS.Move(*Path,*Temp,true,false,false,true);
}
