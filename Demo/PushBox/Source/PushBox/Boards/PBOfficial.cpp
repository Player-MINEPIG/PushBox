#include "Boards/PBBoards.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Engine/World.h"

namespace
{

    const TCHAR* Variant(bool Hard) { return Hard ? TEXT("hard") : TEXT("normal"); }

    void NamePair(FPBChapter& Pair)
    {
        for (bool Hard:{false,true})
            Pair.Name[Hard]=Pair.Override[Hard] ? Pair.Override[Hard]->Title : Pair.Caption;
    }

    bool DecodeCampaign(const FString& Text,TArray<FPBChapter>& Floors)
    {
        TSharedPtr<FJsonObject> Root;
        const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;
        int32 Version;
        if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Root) ||
            !Root->TryGetNumberField(TEXT("version"),Version) || Version!=1 ||
            !Root->TryGetArrayField(TEXT("floors"),Rows)) return false;
        if (Rows->IsEmpty()) return true;
        TArray<FPBChapter> Ordered;
        TSet<FName> Seen;
        for (const auto& Row:*Rows)
        {
            FString Key;
            if (Row->Type!=EJson::Object || !Row->AsObject()->TryGetStringField(TEXT("id"),Key) ||
                Key.IsEmpty() || Key.Len()>128 || Seen.Contains(FName(*Key))) return false;
            const FName Id(*Key);
            Seen.Add(Id);
            const auto* Base=Floors.FindByPredicate([Id](const FPBChapter& F){return F.FloorId==Id;});
            auto& Pair=Ordered.AddDefaulted_GetRef();
            if (Base) Pair=*Base;
            Pair.FloorId=Id;
            for (bool Hard:{false,true})
            {
                Pair.Available[Hard]=Base!=nullptr;
                if (!Row->AsObject()->HasField(Variant(Hard))) continue;
                const TSharedPtr<FJsonObject>* Data=nullptr;
                auto Board=MakeShared<FPBBoard>();
                if (!Row->AsObject()->TryGetObjectField(Variant(Hard),Data) || !Board->FromJson(*Data)) return false;
                Pair.Override[Hard]=Board;
                Pair.Available[Hard]=true;
            }
            if (!Pair.Available[0] && !Pair.Available[1]) return false;
            NamePair(Pair);
        }
        for (const auto& Base:Floors) if (!Seen.Contains(Base.FloorId)) Ordered.Add(Base);
        Floors=MoveTemp(Ordered);
        return true;
    }
}

FString UPBBoards::ManifestPath() const
{
#if WITH_DEV_AUTOMATION_TESTS
    if (!TestManifest.IsEmpty()) return TestManifest;
#endif
    return FPaths::ProjectDir()/TEXT("Design/OfficialCampaign.json");
}

UPBCampaign* UPBBoards::CampaignFor(UPBCampaign* Base)
{
    if (RuntimeCampaign || !Base) return RuntimeCampaign;
    RuntimeCampaign=NewObject<UPBCampaign>(this);
    RuntimeCampaign->SurfaceLibrary=Base->SurfaceLibrary;
    RuntimeCampaign->Floors=Base->Floors;
    if (!Base->Floors.IsEmpty()) RuntimeCampaign->StartingLibrary=Base->Floors[0].ArrivalGrants;
    for (auto& Pair:RuntimeCampaign->Floors) NamePair(Pair);
    ManifestValid=FFileHelper::LoadFileToString(ManifestText,*ManifestPath()) &&
        DecodeCampaign(ManifestText,RuntimeCampaign->Floors);
    if (!ManifestValid) UE_LOG(LogTemp,Warning,TEXT("Invalid OfficialCampaign.json, using base campaign read-only"));
    return RuntimeCampaign;
}

bool UPBBoards::ReadFloor(const FPBChapter& Floor,bool Hard,FPBBoard& Board)
{
    if (!Floor.Available[Hard]) return false;
    if (Floor.Override[Hard]) Board=*Floor.Override[Hard];
    else
    {
        if (!Board.Read(Official(Floor.FloorId,Hard))) return false;
        // Legacy board titles carry their original ordinal.
        int32 Space;
        if (Board.Title.FindChar(' ',Space) && Board.Title.Left(Space).IsNumeric())
            Board.Title=Board.Title.Mid(Space).TrimStart();
    }
    return true;
}

bool UPBBoards::CanEditOfficial() const
{
#if WITH_EDITOR
    return GetWorld() && GetWorld()->WorldType==EWorldType::PIE;
#else
    return false;
#endif
}

bool UPBBoards::WriteOfficial(int32 Source,int32 Position,bool Hard,bool MoveOnly)
{
#if WITH_EDITOR
    if (!CanEditOfficial() || !RuntimeCampaign) return false;
    auto Ordered=RuntimeCampaign->Floors;
    const bool Insert=Source==INDEX_NONE;
    if ((!Insert && !Ordered.IsValidIndex(Source)) || (Insert && MoveOnly) ||
        Position<0 || Position>=Ordered.Num()+int32(Insert))
    {
        Notice=TEXT("关号超出范围");
        return false;
    }
    FPBChapter Pair;
    if (Insert)
    {
        Pair.FloorId=FName(*FGuid::NewGuid().ToString());
        Pair.Available[0]=Pair.Available[1]=false;
    }
    else
    {
        Pair=Ordered[Source];
        Ordered.RemoveAt(Source);
    }
    if (!MoveOnly)
    {
        Notice=Validate(Draft);
        if (!Notice.IsEmpty()) return false;
        Pair.Override[Hard]=MakeShared<FPBBoard>(Draft);
        Pair.Available[Hard]=true;
        NamePair(Pair);
    }
    Ordered.Insert(Pair,Position);
    auto Root=MakeShared<FJsonObject>();
    Root->SetNumberField(TEXT("version"),1);
    TArray<TSharedPtr<FJsonValue>> Rows;
    for (const auto& F:Ordered)
    {
        auto Row=MakeShared<FJsonObject>();
        Row->SetStringField(TEXT("id"),F.FloorId.ToString());
        for (bool H:{false,true})
            if (F.Override[H]) Row->SetObjectField(Variant(H),F.Override[H]->ToJson());
        Rows.Add(MakeShared<FJsonValueObject>(Row));
    }
    Root->SetArrayField(TEXT("floors"),Rows);
    const FString Path=ManifestPath(),Temp=Path+TEXT(".tmp");
    FString Current,Text;
    if (!ManifestValid || !FFileHelper::LoadFileToString(Current,*Path) || Current!=ManifestText)
    {
        Notice=TEXT("官方清单无效或已被修改，请先保存本机草稿并重新进入 PIE");
        return false;
    }
    if (!FJsonSerializer::Serialize(Root,TJsonWriterFactory<>::Create(&Text)) ||
        !FFileHelper::SaveStringToFile(Text,*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM) ||
        !IFileManager::Get().Move(*Path,*Temp,true,false,false,true))
    {
        Notice=TEXT("写入失败，请检查官方清单的写入权限");
        return false;
    }
    ManifestText=MoveTemp(Text);
    RuntimeCampaign->Floors=MoveTemp(Ordered);
    if (!MoveOnly) Dirty=false;
    Notice=FString::Printf(TEXT("已写入官方战役 · 第 %d 关"),Position+1);
    return true;
#else
    return false;
#endif
}
