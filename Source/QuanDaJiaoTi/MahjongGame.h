#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "MahjongCore.h"
#include "MahjongAI.h"
#include <memory>
#include "MahjongGame.generated.h"

class UCanvasPanel;
class UTextBlock;
class UPanelWidget;
class UStaticMeshComponent;
class UMaterialInterface;
class UTexture2D;
class USoundBase;
class UStaticMesh;
class UBorder;
class UGameBoardWidget;
struct FMahjongSearchJob;

UCLASS()
class QUANDAJIAOTI_API UMahjongActionButton : public UButton {
    GENERATED_BODY()
public:
    UPROPERTY() TObjectPtr<UGameBoardWidget> Board;
    FString Command;
    UFUNCTION() void Invoke();
};

UCLASS(Blueprintable)
class QUANDAJIAOTI_API UGameBoardWidget : public UUserWidget {
    GENERATED_BODY()
public:
    UPROPERTY() TObjectPtr<UCanvasPanel> Root;
    void Refresh();
    void Command(const FString& Value);
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeTick(const FGeometry& Geometry,float DeltaSeconds) override;
private:
    UPROPERTY() TObjectPtr<UBorder> MotionPanel;
    UPROPERTY() TObjectPtr<UTextBlock> ThinkingStatus;
    float MotionAge=1;
    UTextBlock* Text(const FString& Value,int Size,FLinearColor Color);
    UMahjongActionButton* Button(const FString& Label,const FString& Cmd,float Width=150,float Height=52,bool Accent=false);
    void Place(UWidget* Widget,float X,float Y,float W,float H,FVector2D Anchor=FVector2D::ZeroVector);
    void Dialog(const FString& Title,const FString& Body,const FString& Mode);
    UBorder* Panel(FLinearColor Fill,float Radius=18);
};

UCLASS()
class QUANDAJIAOTI_API AMahjongGameMode : public AGameModeBase {
    GENERATED_BODY()
public:
    AMahjongGameMode();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    mj::Match Game;
    UPROPERTY() TObjectPtr<UGameBoardWidget> Board;
    UPROPERTY() TArray<TObjectPtr<AActor>> Pieces;
    UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> Materials;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> Faces;
    UPROPERTY() TArray<TObjectPtr<UStaticMesh>> TileMeshes;
    TArray<FVector> PieceTargets;
    int PieceCursor=0;
    std::array<std::vector<int>,3> PreviousMelds;
    UPROPERTY() TObjectPtr<USoundBase> ClickSound;
    bool Playing=false,Settings=false,RulesOpen=false,ConfirmQuit=false,ConfirmReady=false,ResultOpen=true;
    int Selected=-1,SelectedIndex=-1,SeenRevision=-1,HandNumber=0;
    float AiClock=0,Volume=0.65f,AiDelay=0.65f;
    bool Fast=false,TwoClick=true;
    FString Notice;
    FString RulePage=TEXT("guide");
    bool Teaching=true,LessonPaused=false,LessonOpen=false;
    int LessonIndex=-1;
    TArray<FString> Lessons;
    void RecordLesson(int Actor,mj::Action Action,const FString& Body);
    float OpeningAge=20;
    int DiceA=1,DiceB=1,OpeningSide=0,OpeningOffset=0;
    bool IsOpening()const{return Playing&&OpeningAge<8;}
    UPROPERTY() TArray<TObjectPtr<AActor>> DiceActors;
    void Start(bool Reset);
    void Refresh();
    void RebuildPieces();
    void PlayClick();
    void SavePreferences();
    void ExportLog();
    void Execute(mj::Action Action);
    void CancelSearch();
    bool IsThinking() const;
private:
    void ReviewTick(float DeltaSeconds);
    bool ReviewMode=false;
    FString ReviewDir;
    int ReviewCommand=-1,ReviewRevision=-1;
    float ReviewClock=0;
    std::shared_ptr<FMahjongSearchJob> SearchJob;
    uint64 MatchGeneration=0;
    TArray<FString> SearchRecords;
    void BuildScene();
    AActor* Piece(int Tile,FVector Position,FRotator Rotation,bool Back=false,FVector Scale=FVector::OneVector);
    FVector CameraLocation;
    bool Smoke=false;
    bool SmokeLayout=false;
    bool SmokeAsyncChecked=false;
    std::shared_ptr<FMahjongSearchJob> SmokeCancelledJob;
    float SmokeAge=0;
    int SmokeStage=0;
    float SmokeResultAt=0;
    TArray<float> FrameSamples;
};
