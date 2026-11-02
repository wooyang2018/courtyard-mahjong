#include "MahjongGame.h"
#include "MahjongTeaching.h"
#include "MahjongText.h"
#include "Async/Async.h"
#include <random>
#include <fstream>
#include <filesystem>

// Worker owns only ordinary C++ values. It never captures a UObject or the live Match.
struct FMahjongSearchJob {
    mj::Observation View;
    mj::SearchResult Result;
    std::atomic<bool> Cancel=false,Done=false;
    std::atomic<bool> FastReady=false;
    std::atomic<bool> LessonReady=false;
    std::string FastLesson,FullLesson;
    mj::Action FastAction;
    double Started=0;
    uint64 Generation=0,Seed=0;
    int Revision=0,Actor=0;
    std::string ReceiptPath;
};
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HighResScreenshot.h"
#include "UnrealClient.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include <algorithm>

AMahjongGameMode::AMahjongGameMode(){PrimaryActorTick.bCanEverTick=true;DefaultPawnClass=nullptr;}
void AMahjongGameMode::BeginPlay(){
    Super::BeginPlay();Smoke=FParse::Param(FCommandLine::Get(),TEXT("MjSmoke"));
    SmokeLayout=FParse::Param(FCommandLine::Get(),TEXT("MjSmokeLayout"));
    ReviewMode=FParse::Param(FCommandLine::Get(),TEXT("MjReview"));
    if(ReviewMode){FParse::Value(FCommandLine::Get(),TEXT("MjReviewDir="),ReviewDir);if(ReviewDir.IsEmpty())ReviewDir=FPaths::ProjectSavedDir()/TEXT("Review");ReviewDir=FPaths::ConvertRelativePathToFull(ReviewDir);IFileManager::Get().MakeDirectory(*ReviewDir,true);}
    GConfig->GetFloat(TEXT("Mahjong"),TEXT("Volume"),Volume,GGameUserSettingsIni);GConfig->GetBool(TEXT("Mahjong"),TEXT("Fast"),Fast,GGameUserSettingsIni);
    GConfig->GetBool(TEXT("Mahjong"),TEXT("TwoClick"),TwoClick,GGameUserSettingsIni);
    FString RulesText;if(FFileHelper::LoadFileToString(RulesText,*(FPaths::ProjectContentDir()/TEXT("Rules/default-v1.json")))){TSharedPtr<FJsonObject> R;auto Reader=TJsonReaderFactory<>::Create(RulesText);if(FJsonSerializer::Deserialize(Reader,R) && R.IsValid()){
        Game.rules.version=R->GetIntegerField(TEXT("version"));Game.rules.base=R->GetIntegerField(TEXT("base"));Game.rules.cap=R->GetIntegerField(TEXT("cap"));Game.rules.readyMultiplier=R->GetIntegerField(TEXT("readyMultiplier"));Game.rules.directKong=R->GetIntegerField(TEXT("directKong"));Game.rules.addedKong=R->GetIntegerField(TEXT("addedKong"));Game.rules.concealedKong=R->GetIntegerField(TEXT("concealedKong"));}}
    for(int t=0;t<21;++t)Faces.Add(LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Mahjong/Faces/Face%02d.Face%02d"),t,t)));
    for(int t=0;t<21;++t)TileMeshes.Add(LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Mahjong/Meshes/Tile%02d.Tile%02d"),t,t)));
    TileMeshes.Add(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Mahjong/Meshes/TileBack.TileBack")));
    ClickSound=LoadObject<USoundBase>(nullptr,TEXT("/Game/Mahjong/Audio/TileClick.TileClick"));
    BuildScene();
    auto* PC=UGameplayStatics::GetPlayerController(this,0);PC->bShowMouseCursor=true;FInputModeUIOnly Mode;PC->SetInputMode(Mode);
    UClass* WidgetClass=LoadClass<UGameBoardWidget>(nullptr,TEXT("/Game/Mahjong/UI/WBP_Table.WBP_Table_C"));if(!WidgetClass)WidgetClass=UGameBoardWidget::StaticClass();
    Board=CreateWidget<UGameBoardWidget>(PC,WidgetClass);Board->AddToViewport();Refresh();
    GEngine->Exec(GetWorld(),TEXT("t.MaxFPS 60"));
}
// The exported die pivot is on its original bottom face, not at its centre.
// Anchor the rotated/scaled bounds to the felt so every orientation stays above it.
static void PlaceDie(AActor* Actor,int Index,const FRotator& Rotation,float Lift=0){
    auto* Die=CastChecked<AStaticMeshActor>(Actor);
    UStaticMesh* Mesh=Die->GetStaticMeshComponent()->GetStaticMesh();if(!Mesh)return;
    const FBox Bounds=Mesh->GetBoundingBox().TransformBy(FTransform(Rotation,FVector::ZeroVector,Die->GetActorScale3D()));
    const FVector Centre=Bounds.GetCenter();
    constexpr float FeltZ=-.3f,ContactClearance=.03f;
    Die->SetActorLocationAndRotation(FVector(28+Index*7-Centre.X,22-Centre.Y,FeltZ+ContactClearance-Bounds.Min.Z+Lift),Rotation);
}
void AMahjongGameMode::BuildScene(){
    auto* Table=GetWorld()->SpawnActor<AStaticMeshActor>();auto* C=Table->GetStaticMeshComponent();C->SetMobility(EComponentMobility::Movable);
    auto* Desk=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Mahjong/Meshes/SalonTable.SalonTable"));if(!Desk)Desk=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Mahjong/Meshes/Table.Table"));C->SetStaticMesh(Desk);Table->SetActorLocation({0,0,-5});
    if(auto* RoomMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Mahjong/Meshes/SalonRoom.SalonRoom"))){auto* Room=GetWorld()->SpawnActor<AStaticMeshActor>();Room->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);Room->GetStaticMeshComponent()->SetStaticMesh(RoomMesh);Room->SetActorRotation(FRotator(0,180,0));}
    auto* DiceMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Mahjong/Meshes/Dice.Dice"));
    for(int i=0;i<2;++i){auto* Dice=GetWorld()->SpawnActor<AStaticMeshActor>();auto* DC=Dice->GetStaticMeshComponent();DC->SetMobility(EComponentMobility::Movable);DC->SetStaticMesh(DiceMesh);Dice->SetActorScale3D(FVector(1.6f));DiceActors.Add(Dice);PlaceDie(Dice,i,FRotator(i==0?0:90,25+i*35,0));}
    auto* Light=GetWorld()->SpawnActor<ADirectionalLight>(FVector(0,0,180),FRotator(-62,-28,0));Light->GetLightComponent()->SetIntensity(1.8f);Light->GetLightComponent()->SetLightColor(FLinearColor(1,.86f,.66f));
    auto* Fill=GetWorld()->SpawnActor<APointLight>(FVector(-70,-55,135),FRotator::ZeroRotator);Fill->PointLightComponent->SetIntensity(2600);Fill->PointLightComponent->SetAttenuationRadius(520);Fill->PointLightComponent->SetLightColor(FLinearColor(.69f,.83f,1));
    auto* Warm=GetWorld()->SpawnActor<APointLight>(FVector(92,68,65),FRotator::ZeroRotator);Warm->PointLightComponent->SetIntensity(1000);Warm->PointLightComponent->SetAttenuationRadius(230);Warm->PointLightComponent->SetLightColor(FLinearColor(1,.62f,.28f));
    const FVector CameraLocation(0,-210,175);auto* Camera=GetWorld()->SpawnActor<ACameraActor>(CameraLocation,UKismetMathLibrary::FindLookAtRotation(CameraLocation,FVector(0,-10,0)));
    auto* View=Camera->GetCameraComponent();View->SetProjectionMode(ECameraProjectionMode::Orthographic);View->OrthoWidth=116;View->bConstrainAspectRatio=false;
    View->PostProcessSettings.bOverride_VignetteIntensity=true;View->PostProcessSettings.VignetteIntensity=.28f;
    View->PostProcessSettings.bOverride_AmbientOcclusionIntensity=true;View->PostProcessSettings.AmbientOcclusionIntensity=.65f;
    UGameplayStatics::GetPlayerController(this,0)->SetViewTarget(Camera);
    RebuildPieces();
}
AActor* AMahjongGameMode::Piece(int T,FVector Pos,FRotator Rot,bool Back,FVector Scale){
    AStaticMeshActor* A;
    if(PieceCursor<Pieces.Num())A=CastChecked<AStaticMeshActor>(Pieces[PieceCursor]);
    else{A=GetWorld()->SpawnActor<AStaticMeshActor>();A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);A->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);Pieces.Add(A);PieceTargets.Add(Pos);}
    auto* C=A->GetStaticMeshComponent();if(C->GetStaticMesh()!=TileMeshes[Back?21:T])C->SetStaticMesh(TileMeshes[Back?21:T]);
    A->SetActorHiddenInGame(false);A->SetActorLocationAndRotation(Pos,Rot);A->SetActorScale3D(Scale);PieceTargets[PieceCursor++]=Pos;return A;
}
void AMahjongGameMode::RebuildPieces(){
    PieceCursor=0;
    auto HideUnused=[this](){for(int i=PieceCursor;i<Pieces.Num();++i)Pieces[i]->SetActorHiddenInGame(true);};
    if(!Playing){for(int i=0;i<7;++i)Piece(std::array<int,7>{0,3,4,9,12,18,19}[i],FVector(-14-i*6,6-FMath::Abs(i-3)*2,0),FRotator(0,180+(i-3)*-7,0),false,FVector(2.4f));HideUnused();return;}
    // Three walls, 14 two-tile stacks each. The break offset drives both dealing and presentation.
    int Dealt=IsOpening()?FMath::Clamp(int((OpeningAge-3)/.32f),0,10)*4:40;
    int Remaining=IsOpening()?84-FMath::Min(40,Dealt):int(Game.wall.size());
    for(int i=0;i<Remaining;++i){int slot=(OpeningOffset+84-Remaining+i)%84,side=slot/28,col=(slot%28)/2;FVector P=side==0?FVector(21.125f-col*3.25f,-47,0):FVector(side==1?53:-53,-21.125f+col*3.25f,0);P.Z=(1-slot%2)*2.1f;auto* WallTile=Piece(0,P,FRotator(0,side==0?0:90,0),true);if(IsOpening()&&OpeningAge>=2&&slot/2==OpeningOffset/2)WallTile->SetActorLocation(P+FVector(0,0,6));}
    if(IsOpening()){
        int Taken=FMath::Min(40,Dealt);for(int n=0;n<Taken;++n){int batch=n/12,seat=(n%12)/4,p=(Game.dealer+seat)%3,index=batch*4+n%4;if(n>=36){p=(Game.dealer+n-36)%3;index=12+(n==39?1:0);}
            Piece(0,p==0?FVector(21.125f-index*3.25f,-40,0):FVector(p==1?62:-62,-21.125f+index*3.25f,0),FRotator(0,p==0?180:90,0),true);}
        HideUnused();return;
    }
    for(int p=0;p<3;++p){
        const auto& P=Game.players[p];
        if(p>0){bool DrawHidden=false;for(size_t i=0;i<P.hand.size();++i){bool hiddenDraw=P.ready&&!DrawHidden&&P.drawn>=0&&P.hand[i]==P.drawn;if(hiddenDraw)DrawHidden=true;bool visible=(P.ready&&!hiddenDraw) || Game.phase==mj::Phase::Finished;float x=p==1?62:-62;float y=-float(P.hand.size()-1)*2.025f+float(i)*4.05f;Piece(visible?P.hand[i]:0,FVector(x,y,visible?0:2.41f),FRotator(0,p==1?90:-90,visible?0:-65),!visible,FVector(1.25f));}}
        for(size_t i=0;i<P.river.size();++i){FVector Pos;FRotator Rot=FRotator::ZeroRotator;int col=int(i)%7,row=int(i)/7;
            if(p==0){Pos=FVector(13.5f-col*4.5f,-23+row*6.1f,0);Rot.Yaw=180;}
            else if(p==1){Pos=FVector(34-row*6.0f,-13.5f+col*4.5f,0);Rot.Yaw=90;}
            else{Pos=FVector(-34+row*6.0f,-13.5f+col*4.5f,0);Rot.Yaw=-90;}
            auto* A=Piece(P.river[i],Pos,Rot,false,FVector(1.35f));
            if(p==Game.source && i==P.river.size()-1 && Game.phase==mj::Phase::Responses)A->SetActorLocation(Pos+FVector(0,0,8));
        }
        int index=0;std::vector<int> MeldCodes;
        for(auto meld:P.melds){int Code=meld.tile*16+int(meld.kind);bool NewMeld=index>=int(PreviousMelds[p].size()) || PreviousMelds[p][index]!=Code;MeldCodes.push_back(Code);int count=meld.kind==mj::Kind::Pong?3:4;
            for(int n=0;n<count;++n){FVector Pos=p==0?FVector(40-(index*4+n)*4.0f,-39,0):FVector((p==1?1:-1)*44.f,34-index*18.f-n*4.1f,0);auto* A=Piece(meld.tile,Pos,FRotator(0,p==0?180:p==1?90:-90,0),meld.kind==mj::Kind::KongClosed && p!=0 && !P.ready && Game.phase!=mj::Phase::Finished,FVector(1.25f));if(NewMeld)A->SetActorLocation(Pos+FVector(0,0,6));}++index;}
        PreviousMelds[p]=MeldCodes;
    }
    HideUnused();
}
void AMahjongGameMode::Start(bool Reset){
    CancelSearch();++MatchGeneration;SearchRecords.Empty();LessonOpen=LessonPaused=false;Lessons.Empty();LessonIndex=-1;
    Playing=true;Selected=SelectedIndex=-1;Notice.Empty();RulesOpen=Settings=ConfirmQuit=ConfirmReady=false;ResultOpen=true;
    PreviousMelds={};
    uint32 Seed=uint32(FDateTime::UtcNow().GetTicks());FParse::Value(FCommandLine::Get(),TEXT("MjSeed="),Seed);
    int Dealer=Reset?int(Seed%3):Game.nextDealer;
    std::mt19937 OpeningRng(Seed^uint32(HandNumber)*7919u);DiceA=int(OpeningRng()%6)+1;DiceB=int(OpeningRng()%6)+1;OpeningSide=(Dealer+DiceA+DiceB-1)%3;OpeningOffset=(OpeningSide*28+(DiceA+DiceB)*2)%84;
    Game.Start(Seed+uint32(HandNumber)*7919,Dealer,Reset,OpeningOffset);HandNumber=Reset?1:HandNumber+1;AiClock=0;OpeningAge=0;Refresh();
}
void AMahjongGameMode::Execute(mj::Action A){
    if(IsOpening())return;
    if(Game.Submit(0,A)){CancelSearch();Selected=SelectedIndex=-1;Notice.Empty();PlayClick();AiClock=0;Refresh();}
    else{Notice=TEXT("当前不能执行此操作，请选择允许的牌。 ");Board->Refresh();}
}
void AMahjongGameMode::Refresh(){RebuildPieces();if(Board)Board->Refresh();if(Playing && Game.phase==mj::Phase::Finished)ExportLog();}
void AMahjongGameMode::PlayClick(){if(ClickSound)UGameplayStatics::PlaySound2D(this,ClickSound,Volume);}
void AMahjongGameMode::SavePreferences(){GConfig->SetFloat(TEXT("Mahjong"),TEXT("Volume"),Volume,GGameUserSettingsIni);GConfig->SetBool(TEXT("Mahjong"),TEXT("Fast"),Fast,GGameUserSettingsIni);GConfig->SetBool(TEXT("Mahjong"),TEXT("TwoClick"),TwoClick,GGameUserSettingsIni);GConfig->Flush(false,GGameUserSettingsIni);}
void AMahjongGameMode::ExportLog(){
    FString Out=TEXT("rules=default-v1\n");for(auto Line:Game.log)Out+=ToDisplayText(Line)+TEXT("\n");
    Out+=TEXT("\nAI searches:\n");for(const auto& Record:SearchRecords)Out+=Record+TEXT("\n");
    Out+=TEXT("\nPayments:\n");for(auto Pay:Game.payments)Out+=FString::Printf(TEXT("%d -> %d : %d "),Pay.from,Pay.to,Pay.amount)+ToDisplayText(Pay.reason)+TEXT("\n");
    FString Dir=FPaths::ProjectSavedDir()/TEXT("Records");IFileManager::Get().MakeDirectory(*Dir,true);FFileHelper::SaveStringToFile(Out,*(Dir/FString::Printf(TEXT("hand-%u-%d.txt"),Game.seed,HandNumber)),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
void AMahjongGameMode::CancelSearch(){
    if(SearchJob){SearchJob->Cancel.store(true);SearchRecords.Add(FString::Printf(TEXT("cancel generation=%llu revision=%d actor=%d seed=%llu"),SearchJob->Generation,SearchJob->Revision,SearchJob->Actor,SearchJob->Seed));SearchJob.reset();}
}
bool AMahjongGameMode::IsThinking()const{return bool(SearchJob);}
void AMahjongGameMode::EndPlay(const EEndPlayReason::Type Reason){CancelSearch();Super::EndPlay(Reason);}
void AMahjongGameMode::Tick(float Dt){
    Super::Tick(Dt);SmokeAge+=Dt;
    ReviewTick(Dt);
    if(IsOpening()&&!Settings&&!RulesOpen&&!ConfirmQuit&&!LessonOpen){float Before=OpeningAge;OpeningAge+=Dt;
        for(int i=0;i<DiceActors.Num();++i){int Value=i==0?DiceA:DiceB;FRotator R=Value==1?FRotator::ZeroRotator:Value==6?FRotator(180,0,0):Value==2?FRotator(0,0,90):Value==5?FRotator(0,0,-90):Value==3?FRotator(90,0,0):FRotator(-90,0,0);
            if(OpeningAge<2)R=FRotator(OpeningAge*720+i*93,OpeningAge*480,OpeningAge*630);
            PlaceDie(DiceActors[i],i,R,OpeningAge<2?FMath::Abs(FMath::Sin(OpeningAge*12))*9:0);}
        RebuildPieces();if(Board&&int(Before*3)!=int(OpeningAge*3))Board->Refresh();if(OpeningAge>=8)Refresh();}
    for(int i=0;i<PieceCursor;++i)if(Pieces[i])Pieces[i]->SetActorLocation(FMath::VInterpTo(Pieces[i]->GetActorLocation(),PieceTargets[i],Dt,14));
    if(Smoke){
        if(!SmokeAsyncChecked&&SearchJob&&!SearchJob->Done.load(std::memory_order_acquire)){
            SmokeCancelledJob=SearchJob;auto OldGeneration=MatchGeneration;
            Board->Command(TEXT("quit"));Board->Command(TEXT("leave"));Board->Command(TEXT("start"));SmokeAsyncChecked=true;
            if(!SmokeCancelledJob->Cancel.load()||SearchJob||MatchGeneration==OldGeneration){UE_LOG(LogTemp,Error,TEXT("MJ_SMOKE_CANCEL_FAILED"));}
            else{UE_LOG(LogTemp,Display,TEXT("MJ_SMOKE_CANCEL_PASSED"));}
        }
        if(SmokeCancelledJob&&SmokeCancelledJob->Done.load(std::memory_order_acquire)){
            if(SmokeCancelledJob->Result.cancelled&&SmokeCancelledJob->Generation!=MatchGeneration){UE_LOG(LogTemp,Display,TEXT("MJ_SMOKE_STALE_PASSED"));}
            else{UE_LOG(LogTemp,Error,TEXT("MJ_SMOKE_STALE_FAILED"));}SmokeCancelledJob.reset();
        }
        if(SmokeAge>5)FrameSamples.Add(Dt);
        if(SmokeAge>2 && SmokeAge-Dt<=2)FScreenshotRequest::RequestScreenshot(TEXT("Menu.png"),true,false);
        if(SmokeAge>3 && SmokeAge-Dt<=3)Board->Command(TEXT("settings"));
        if(SmokeAge>3.3f && SmokeAge-Dt<=3.3f)FScreenshotRequest::RequestScreenshot(TEXT("Settings.png"),true,false);
        if(SmokeAge>3.6f && SmokeAge-Dt<=3.6f)Board->Command(TEXT("close"));
        if(SmokeAge>4 && !Playing)Board->Command(TEXT("start"));
        if(SmokeAge>6 && SmokeAge-Dt<=6)FScreenshotRequest::RequestScreenshot(TEXT("Table.png"),true,false);
        if(SmokeAge>8.8f && SmokeAge-Dt<=8.8f)FScreenshotRequest::RequestScreenshot(TEXT("Midgame.png"),true,false);
        if(SmokeLayout&&SmokeAge>12&&SmokeAsyncChecked&&!SmokeCancelledJob){CancelSearch();UE_LOG(LogTemp,Display,TEXT("MJ_LAYOUT_COMPLETE"));FPlatformMisc::RequestExit(false);return;}
        if(SmokeStage==0 && SmokeAge>8 && AiClock>=0.10f && Playing && Game.phase!=mj::Phase::Finished){auto V=Game.View(0);if(!V.legal.empty()){
            auto A=mj::DecideLegacy(V);
            if(A.kind==mj::Kind::Discard){Selected=-1;Board->Command(FString::Printf(TEXT("tile:%d"),A.tile));if(TwoClick)Board->Command(FString::Printf(TEXT("tile:%d"),A.tile));}
            else if(A.kind==mj::Kind::Ready){Selected=A.tile;Board->Command(TEXT("ready"));Board->Command(TEXT("confirmready"));}
            else Board->Command(FString::Printf(TEXT("act:%d:%d"),int(A.kind),A.tile));
        }}
        if(SmokeStage==0 && Playing && Game.phase==mj::Phase::Finished && SmokeAge>10){SmokeStage=1;SmokeResultAt=SmokeAge;}
        // Capture the settled dialog, rather than its first translucent animation frame.
        if(SmokeStage==1 && SmokeAge>SmokeResultAt+.35f && SmokeAge-Dt<=SmokeResultAt+.35f)FScreenshotRequest::RequestScreenshot(TEXT("Result.png"),true,false);
        if(SmokeStage==1 && SmokeAge>SmokeResultAt+1){
            Board->Command(TEXT("close"));
            if(ResultOpen || !Playing || Game.phase!=mj::Phase::Finished){UE_LOG(LogTemp,Error,TEXT("MJ_SMOKE_RESULT_FAILED"));}
            else {UE_LOG(LogTemp,Display,TEXT("MJ_SMOKE_RESULT_PASSED"));}
            Board->Command(TEXT("result"));
            auto Previous=Game.scores;int ExpectedDealer=Game.nextDealer;Board->Command(TEXT("next"));
            if(Game.scores!=Previous || Game.dealer!=ExpectedDealer || HandNumber!=2){UE_LOG(LogTemp,Error,TEXT("MJ_SMOKE_NEXT_FAILED"));}
            else UE_LOG(LogTemp,Display,TEXT("MJ_SMOKE_NEXT_PASSED"));
            if(!FrameSamples.IsEmpty()){float Sum=0;for(float V:FrameSamples)Sum+=V;FrameSamples.Sort();UE_LOG(LogTemp,Display,TEXT("MJ_PERF avg_fps=%.2f p95_ms=%.2f samples=%d"),FrameSamples.Num()/Sum,FrameSamples[FMath::Min(FrameSamples.Num()-1,int(FrameSamples.Num()*.95f))]*1000,FrameSamples.Num());}
            Smoke=false;SmokeAge=-2;
        }
        if(SmokeAge>7200){UE_LOG(LogTemp,Error,TEXT("MJ_SMOKE_TIMEOUT"));FPlatformMisc::RequestExit(false);}
    }
    if(!Smoke && SmokeAge<0){if(SmokeAge+Dt>=0){UE_LOG(LogTemp,Display,TEXT("MJ_SMOKE_COMPLETE"));FPlatformMisc::RequestExit(false);}return;}
    if(!Playing || IsOpening() || Game.phase==mj::Phase::Finished || Settings || RulesOpen || ConfirmQuit || ConfirmReady || LessonOpen || LessonPaused)return;
    AiClock+=Dt;
    if(SearchJob){
        if(SearchJob->Generation!=MatchGeneration||SearchJob->Revision!=Game.revision){CancelSearch();return;}
        if(!SearchJob->Done.load(std::memory_order_acquire)){
            if(FPlatformTime::Seconds()-SearchJob->Started>=1.5){
                auto Job=SearchJob;Job->Cancel.store(true);SearchJob.reset();SearchRecords.Add(TEXT("realtime deadline: fast policy used"));UE_LOG(LogTemp,Display,TEXT("MJ_AI_DEADLINE revision=%d elapsed=%.3f"),Game.revision,FPlatformTime::Seconds()-Job->Started);
                auto Action=Job->View.legal.front();if(Job->FastReady.load(std::memory_order_acquire))Action=Job->FastAction;else for(auto A:Job->View.legal)if(A.kind==mj::Kind::Hu){Action=A;break;}
                if(Game.Submit(Job->Actor,Action)){RecordLesson(Job->Actor,Action,Job->LessonReady.load(std::memory_order_acquire)?ToDisplayText(Job->FastLesson):TEXT("实时预算已到，采用合法行动回退；工作线程尚未提供候选计算，因此本步不提供未完成的数字。"));Notice.Empty();AiClock=0;Refresh();}return;
            }return;
        }
        if(AiClock<(Fast?0.12f:AiDelay))return;
        auto Job=SearchJob;SearchJob.reset();
        FString Record=FString::Printf(TEXT("generation=%llu revision=%d actor=%d "),Job->Generation,Job->Revision,Job->Actor)+ToDisplayText(mj::DescribeSearch(Job->Result));SearchRecords.Add(Record);UE_LOG(LogTemp,Display,TEXT("MJ_AI %s"),*Record);
        if(Job->Result.cancelled)return;
        Notice.Empty();if(Game.Submit(Job->Actor,Job->Result.action)){RecordLesson(Job->Actor,Job->Result.action,ToDisplayText(Job->FullLesson));PlayClick();AiClock=0;Refresh();}else{Notice=TEXT("电脑操作已过期，正在重新计算。");Board->Refresh();}return;
    }
    for(int a=1;a<3;++a){auto V=Game.View(a);if(V.legal.empty())continue;
        // An unambiguous legal move needs presentation pacing, not Monte Carlo work.
        // The search implementation and its benchmark remain unchanged.
        if(V.legal.size()==1){if(AiClock<(Fast?.12f:AiDelay))return;auto A=V.legal.front();if(Game.Submit(a,A)){RecordLesson(a,A,ToDisplayText(mj::ExplainDecision(V,A)));SearchRecords.Add(FString::Printf(TEXT("forced actor=%d kind=%d tile=%d search=not_needed"),a,int(A.kind),A.tile));UE_LOG(LogTemp,Display,TEXT("MJ_AI_FORCED actor=%d kind=%d tile=%d"),a,int(A.kind),A.tile);AiClock=0;Refresh();}return;}
        auto Job=std::make_shared<FMahjongSearchJob>();Job->View=std::move(V);Job->Actor=a;Job->Revision=Game.revision;Job->Generation=MatchGeneration;
        std::random_device Random;Job->Seed=(uint64(Random())<<32)^uint64(Random());Job->Started=FPlatformTime::Seconds();SearchJob=Job;Notice=TEXT("电脑思考中……");Board->Refresh();
        if(Smoke&&!SmokeAsyncChecked)FScreenshotRequest::RequestScreenshot(TEXT("Thinking.png"),true,false);
        FString ReceiptDir=FPaths::ProjectSavedDir()/TEXT("Records/AI");IFileManager::Get().MakeDirectory(*ReceiptDir,true);
        FString ReceiptPath=FPaths::ConvertRelativePathToFull(ReceiptDir/FString::Printf(TEXT("%llu-%d-%d-%llu.txt"),MatchGeneration,Job->Revision,a,Job->Seed));Job->ReceiptPath=TCHAR_TO_UTF8(*ReceiptPath);
        FString Replay=FString::Printf(TEXT("rules=%d,%d,%d,%d,%d,%d,%d\nReplay prefix:\n"),Game.rules.version,Game.rules.base,Game.rules.cap,Game.rules.readyMultiplier,Game.rules.directKong,Game.rules.addedKong,Game.rules.concealedKong);
        for(const auto& Line:Game.log)Replay+=ToDisplayText(Line)+TEXT("\n");Replay+=TEXT("Search receipt:\n");
        FFileHelper::SaveStringToFile(Replay,*ReceiptPath,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        Async(EAsyncExecution::ThreadPool,[Job](){
            Job->FastAction=mj::DecideFast(Job->View);Job->FastReady.store(true,std::memory_order_release);Job->FastLesson=mj::ExplainDecision(Job->View,Job->FastAction);Job->LessonReady.store(true,std::memory_order_release);
            mj::SearchOptions Budget;Budget.minSimulations=128;Budget.maxSimulations=2048;Budget.workers=2;
            try{Job->Result=mj::DecideSearch(Job->View,Job->Seed,Budget,&Job->Cancel);}
            catch(const std::exception& Error){Job->Result.seed=Job->Seed;Job->Result.action=mj::DecideFast(Job->View);Job->Result.fallback=true;Job->Result.reason=Error.what();}
            if(!Job->Cancel.load())Job->FullLesson=mj::ExplainDecision(Job->View,Job->Result.action,&Job->Result);
            std::ofstream Receipt(std::filesystem::u8path(Job->ReceiptPath),std::ios::app);Receipt<<"budget=128,2048,16,2\ngeneration="<<Job->Generation<<" revision="<<Job->Revision<<" actor="<<Job->Actor<<"\n"<<mj::DescribeSearch(Job->Result);
            Job->Done.store(true,std::memory_order_release);
        });break;
    }
}

void AMahjongGameMode::RecordLesson(int Actor,mj::Action Action,const FString& Body){
    FString Header=PlayerLabel(Actor)+TEXT(" · ")+ToDisplayText(mj::ActionName(Action.kind));if(Action.tile>=0)Header+=TEXT(" ")+ToDisplayText(mj::TileName(Action.tile));
    Lessons.Add(Header+TEXT("\n\n")+Body);LessonIndex=Lessons.Num()-1;
    FString Dir=FPaths::ProjectSavedDir()/TEXT("Records/Lessons");IFileManager::Get().MakeDirectory(*Dir,true);
    FFileHelper::SaveStringToFile(Lessons.Last(),*(Dir/FString::Printf(TEXT("%u-%d-%d.txt"),Game.seed,HandNumber,Game.revision)),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp,Display,TEXT("MJ_LESSON actor=%d revision=%d kind=%d"),Actor,Game.revision,int(Action.kind));
    if(Teaching&&!Smoke&&(Action.kind==mj::Kind::Discard||Action.kind==mj::Kind::Ready)){LessonPaused=LessonOpen=true;}
}
