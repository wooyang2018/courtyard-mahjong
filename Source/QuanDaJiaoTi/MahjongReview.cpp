#include "MahjongGame.h"
#include "Blueprint/WidgetTree.h"
#include "Components/ScrollBox.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "HAL/FileManager.h"
#include "HighResScreenshot.h"
#include "UnrealClient.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

// Opt-in isolated review driver: feeds the same commands as the on-screen buttons.
// Its receipt contains only the human player's fair observation, never hidden hands.
void AMahjongGameMode::ReviewTick(float Dt){
    if(!ReviewMode)return;
    ReviewClock+=Dt;if(ReviewClock<.15f)return;ReviewClock=0;
    bool Capture=false;FString Status=TEXT("state");FString Payload;
    if(FFileHelper::LoadFileToString(Payload,*(ReviewDir/TEXT("command.json")))){
        TSharedPtr<FJsonObject> Request;auto Reader=TJsonReaderFactory<>::Create(Payload);
        if(FJsonSerializer::Deserialize(Reader,Request)&&Request.IsValid()){
            int Id=Request->GetIntegerField(TEXT("id"));
            if(Id>ReviewCommand){
                ReviewCommand=Id;Capture=true;
                FString Command=Request->GetStringField(TEXT("command"));
                if(Command==TEXT("capture"))Status=TEXT("captured");
                else if(Command==TEXT("exit")){CancelSearch();UE_LOG(LogTemp,Display,TEXT("MJ_REVIEW_EXIT"));FPlatformMisc::RequestExit(false);return;}
                else if(Request->GetIntegerField(TEXT("revision"))!=Game.revision)Status=TEXT("stale; command not applied");
                else if(Command==TEXT("lesson-scroll-end")&&LessonOpen){
                    TArray<UWidget*> Widgets;Board->WidgetTree->GetAllWidgets(Widgets);
                    for(auto* Widget:Widgets)if(auto* Scroll=Cast<UScrollBox>(Widget))Scroll->ScrollToEnd();
                    Status=TEXT("lesson scrolled to end");
                }
                else{int Before=Game.revision;Board->Command(Command);Status=FString::Printf(TEXT("command=%s before=%d after=%d"),*Command,Before,Game.revision);UE_LOG(LogTemp,Display,TEXT("MJ_REVIEW %s"),*Status);}
            }
        }
    }
    if(!Capture&&ReviewRevision==Game.revision)return;
    ReviewRevision=Game.revision;
    auto V=Game.View(0);auto Receipt=MakeShared<FJsonObject>();
    Receipt->SetNumberField(TEXT("commandId"),ReviewCommand);Receipt->SetStringField(TEXT("status"),Status);
    Receipt->SetNumberField(TEXT("revision"),Game.revision);Receipt->SetNumberField(TEXT("phase"),int(Game.phase));
    Receipt->SetBoolField(TEXT("playing"),Playing);Receipt->SetBoolField(TEXT("thinking"),IsThinking());
    Receipt->SetBoolField(TEXT("opening"),IsOpening());Receipt->SetNumberField(TEXT("openingAge"),OpeningAge);Receipt->SetNumberField(TEXT("diceA"),DiceA);Receipt->SetNumberField(TEXT("diceB"),DiceB);Receipt->SetNumberField(TEXT("openingOffset"),OpeningOffset);
    Receipt->SetNumberField(TEXT("current"),Game.current);Receipt->SetNumberField(TEXT("wall"),V.wallRemaining);
    Receipt->SetNumberField(TEXT("selected"),Selected);Receipt->SetNumberField(TEXT("handNumber"),HandNumber);
    TArray<TSharedPtr<FJsonValue>> DiceBottoms;
    for(AActor* Die:DiceActors){auto* Mesh=CastChecked<AStaticMeshActor>(Die)->GetStaticMeshComponent();DiceBottoms.Add(MakeShared<FJsonValueNumber>(Mesh->Bounds.GetBox().Min.Z));}
    Receipt->SetArrayField(TEXT("diceBottoms"),DiceBottoms);Receipt->SetNumberField(TEXT("feltZ"),-.3);
    Receipt->SetBoolField(TEXT("resultOpen"),Playing&&Game.phase==mj::Phase::Finished&&ResultOpen);Receipt->SetBoolField(TEXT("confirmReady"),ConfirmReady);
    Receipt->SetNumberField(TEXT("selectedIndex"),SelectedIndex);Receipt->SetNumberField(TEXT("drawn"),V.own.drawn);
    Receipt->SetBoolField(TEXT("twoClick"),TwoClick);
    Receipt->SetBoolField(TEXT("teaching"),Teaching);Receipt->SetBoolField(TEXT("lessonPaused"),LessonPaused);Receipt->SetBoolField(TEXT("lessonOpen"),LessonOpen);Receipt->SetNumberField(TEXT("lessonCount"),Lessons.Num());Receipt->SetNumberField(TEXT("lessonIndex"),LessonIndex);
    auto Integers=[](const auto& Values){TArray<TSharedPtr<FJsonValue>> Out;for(auto N:Values)Out.Add(MakeShared<FJsonValueNumber>(N));return Out;};
    Receipt->SetArrayField(TEXT("hand"),Integers(V.own.hand));Receipt->SetArrayField(TEXT("scores"),Integers(Game.scores));
    Receipt->SetArrayField(TEXT("delta"),Integers(Game.delta));Receipt->SetArrayField(TEXT("winners"),Integers(Game.winners));
    TArray<TSharedPtr<FJsonValue>> Legal;
    for(auto A:V.legal){auto Item=MakeShared<FJsonObject>();Item->SetNumberField(TEXT("kind"),int(A.kind));Item->SetNumberField(TEXT("tile"),A.tile);Item->SetStringField(TEXT("label"),UTF8_TO_TCHAR(mj::ActionName(A.kind).c_str()));Legal.Add(MakeShared<FJsonValueObject>(Item));}
    Receipt->SetArrayField(TEXT("legal"),Legal);
    std::string Failure;Receipt->SetBoolField(TEXT("invariant"),!Playing||Game.Invariant(&Failure));Receipt->SetStringField(TEXT("invariantError"),UTF8_TO_TCHAR(Failure.c_str()));
    FString Screen=ReviewDir/FString::Printf(TEXT("step-%04d-r%04d.png"),ReviewCommand,Game.revision);
    Receipt->SetStringField(TEXT("screenshot"),Screen);FScreenshotRequest::RequestScreenshot(Screen,true,false);
    FString Json;auto Writer=TJsonWriterFactory<>::Create(&Json);FJsonSerializer::Serialize(Receipt,Writer);
    FFileHelper::SaveStringToFile(Json,*(ReviewDir/TEXT("state.json")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    FFileHelper::SaveStringToFile(Json,*(ReviewDir/FString::Printf(TEXT("step-%04d-r%04d.json"),ReviewCommand,Game.revision)),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
