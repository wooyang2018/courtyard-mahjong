#include "MahjongGame.h"
#include "Async/Async.h"
#include <random>
#include <fstream>
#include <filesystem>

// Worker owns only ordinary C++ values. It never captures a UObject or the live Match.
struct FMahjongSearchJob {
    mj::Observation View;
    mj::SearchResult Result;
    std::atomic<bool> Cancel=false,Done=false;
    uint64 Generation=0,Seed=0;
    int Revision=0,Actor=0;
    std::string ReceiptPath;
};
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/Spacer.h"
#include "Components/Image.h"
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
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/PlatformFileManager.h"
#include "HighResScreenshot.h"
#include "UnrealClient.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include <algorithm>

static const FLinearColor Ink(0.025f,0.075f,0.065f,1),Cream(0.94f,0.91f,0.82f,1),Gold(0.78f,0.58f,0.24f,1),Muted(0.57f,0.69f,0.64f,1);
static FString S(const std::string& Value){return UTF8_TO_TCHAR(Value.c_str());}
static FString Who(int P){return P==0?TEXT("你"):P==1?TEXT("左席 · 竹影"):TEXT("右席 · 松风");}
static AMahjongGameMode* GM(const UUserWidget* W){return Cast<AMahjongGameMode>(UGameplayStatics::GetGameMode(W));}
static FSlateFontInfo Font(int Size){
    static TSharedPtr<FCompositeFont> Family;
    if(!Family){Family=MakeShared<FCompositeFont>();FTypefaceEntry Face;Face.Name=TEXT("Regular");Face.Font=FFontData(FPaths::ProjectContentDir()/TEXT("Fonts/DroidSansFallback.ttf"),EFontHinting::Default,EFontLoadingPolicy::LazyLoad);Family->DefaultTypeface.Fonts.Add(Face);}
    return FSlateFontInfo(Family,float(Size));
}
void UMahjongActionButton::Invoke(){if(Board)Board->Command(Command);}
TSharedRef<SWidget> UGameBoardWidget::RebuildWidget(){
    Root=WidgetTree->ConstructWidget<UCanvasPanel>();WidgetTree->RootWidget=Root;
    return Super::RebuildWidget();
}
void UGameBoardWidget::NativeTick(const FGeometry& Geometry,float Dt){
    Super::NativeTick(Geometry,Dt);
    if(MotionPanel && MotionAge<1){MotionAge=FMath::Min(1.f,MotionAge+Dt/0.18f);float Ease=1-FMath::Pow(1-MotionAge,3);MotionPanel->SetRenderOpacity(Ease);MotionPanel->SetRenderScale(FVector2D(0.96f+0.04f*Ease));}
}
UTextBlock* UGameBoardWidget::Text(const FString& V,int Size,FLinearColor Color){
    auto* T=WidgetTree->ConstructWidget<UTextBlock>();T->SetText(FText::FromString(V));T->SetFont(Font(Size));T->SetColorAndOpacity(Color);return T;
}
UMahjongActionButton* UGameBoardWidget::Button(const FString& Label,const FString& Cmd,float W,float H,bool Accent){
    auto* B=WidgetTree->ConstructWidget<UMahjongActionButton>();B->Board=this;B->Command=Cmd;B->OnClicked.AddDynamic(B,&UMahjongActionButton::Invoke);
    FButtonStyle Style;Style.Normal.TintColor=FSlateColor(Accent?Gold:FLinearColor(0.055f,0.15f,0.12f,1));
    Style.Hovered.TintColor=FSlateColor(Accent?FLinearColor(0.96f,0.75f,0.36f,1):FLinearColor(0.12f,0.28f,0.22f,1));
    Style.Pressed.TintColor=FSlateColor(FLinearColor(0.38f,0.34f,0.20f,1));
    Style.Normal.DrawAs=Style.Hovered.DrawAs=Style.Pressed.DrawAs=ESlateBrushDrawType::RoundedBox;
    Style.Normal.OutlineSettings.CornerRadii=Style.Hovered.OutlineSettings.CornerRadii=Style.Pressed.OutlineSettings.CornerRadii=FVector4(9,9,9,9);
    Style.Normal.OutlineSettings.RoundingType=Style.Hovered.OutlineSettings.RoundingType=Style.Pressed.OutlineSettings.RoundingType=ESlateBrushRoundingType::FixedRadius;
    B->SetStyle(Style);B->SetClickMethod(EButtonClickMethod::DownAndUp);
    auto* Box=WidgetTree->ConstructWidget<USizeBox>();Box->SetWidthOverride(W);Box->SetHeightOverride(H);B->AddChild(Box);
    auto* T=Text(Label,20,Accent?Ink:Cream);T->SetJustification(ETextJustify::Center);auto* LabelSlot=Cast<USizeBoxSlot>(Box->AddChild(T));LabelSlot->SetVerticalAlignment(VAlign_Center);return B;
}
void UGameBoardWidget::Place(UWidget* W,float X,float Y,float Width,float Height,FVector2D Anchor){
    auto* CanvasSlot=Root->AddChildToCanvas(W);CanvasSlot->SetAnchors(FAnchors(Anchor.X,Anchor.Y));CanvasSlot->SetPosition({X,Y});CanvasSlot->SetSize({Width,Height});
}
void UGameBoardWidget::Dialog(const FString& Title,const FString& Body,const FString& Mode){
    auto* Shade=WidgetTree->ConstructWidget<UBorder>();Shade->SetBrushColor(FLinearColor(0,0.025f,0.02f,0.88f));
    auto* SS=Root->AddChildToCanvas(Shade);SS->SetAnchors(FAnchors(0,0,1,1));SS->SetOffsets(FMargin(0));
    auto* Panel=WidgetTree->ConstructWidget<UBorder>();Panel->SetBrushColor(Ink);Panel->SetPadding(FMargin(36));Place(Panel,-450,-340,900,680,{0.5f,0.5f});
    MotionPanel=Panel;MotionAge=0;Panel->SetRenderTransformPivot(FVector2D(0.5f));Panel->SetRenderOpacity(0);Panel->SetRenderScale(FVector2D(0.96f));
    auto* V=WidgetTree->ConstructWidget<UVerticalBox>();Panel->AddChild(V);
    V->AddChildToVerticalBox(Text(Title,34,Gold))->SetPadding(FMargin(0,0,0,18));
    auto* Scroll=WidgetTree->ConstructWidget<UScrollBox>();auto* VS=V->AddChildToVerticalBox(Scroll);VS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    auto* T=Text(Body,21,Cream);T->SetAutoWrapText(true);T->SetWrapTextAt(810);Scroll->AddChild(T);
    auto* H=WidgetTree->ConstructWidget<UHorizontalBox>();V->AddChildToVerticalBox(H)->SetPadding(FMargin(0,20,0,0));
    if(Mode=="quit"){H->AddChildToHorizontalBox(Button(TEXT("结束并返回"),"leave",210,54,true));H->AddChildToHorizontalBox(Button(TEXT("继续对局"),"close",180));}
    else if(Mode=="ready"){H->AddChildToHorizontalBox(Button(TEXT("确认亮倒"),"confirmready",210,54,true));H->AddChildToHorizontalBox(Button(TEXT("再想一想"),"close",180));}
    else if(Mode=="settings"){
        H->AddChildToHorizontalBox(Button(TEXT("音量 -"),"vol-",120));H->AddChildToHorizontalBox(Button(TEXT("音量 +"),"vol+",120));
        H->AddChildToHorizontalBox(Button(TEXT("切换节奏"),"speed",140));H->AddChildToHorizontalBox(Button(TEXT("出牌确认"),"twoclick",140));H->AddChildToHorizontalBox(Button(TEXT("画质"),"quality",110));H->AddChildToHorizontalBox(Button(TEXT("关闭"),"close",110,52,true));
    } else H->AddChildToHorizontalBox(Button(TEXT("返回牌桌"),"close",200,54,true));
}
void UGameBoardWidget::Refresh(){
    auto* G=GM(this);if(!G || !Root)return;MotionPanel=nullptr;Root->ClearChildren();
    // Main chrome stays at the edges; the playable table remains unobstructed.
    auto* Header=WidgetTree->ConstructWidget<UBorder>();Header->SetBrushColor(FLinearColor(0.015f,0.04f,0.035f,0.93f));
    auto* HS=Root->AddChildToCanvas(Header);HS->SetAnchors(FAnchors(0,0,1,0));HS->SetOffsets(FMargin(0,0,0,90));
    Place(Text(TEXT("拳 打 脚 踢"),29,Cream),46,19,330,48);
    Place(Text(TEXT("孝感 · 随州  /  三人麻将"),15,Muted),340,33,380,28);
    Place(Button(TEXT("桌规"),"rules",98,44),-366,23,98,44,{1,0});Place(Button(TEXT("设置"),"settings",98,44),-254,23,98,44,{1,0});
    Place(Button(G->Playing?TEXT("返回"):TEXT("退出"),"quit",98,44),-142,23,98,44,{1,0});
    if(!G->Playing){
        auto* P=WidgetTree->ConstructWidget<UBorder>();P->SetBrushColor(FLinearColor(0.015f,0.055f,0.045f,0.94f));P->SetPadding(FMargin(42));Place(P,90,-260,620,570,{0,0.5f});
        auto* V=WidgetTree->ConstructWidget<UVerticalBox>();P->AddChild(V);
        V->AddChildToVerticalBox(Text(TEXT("一桌好牌"),57,Cream));V->AddChildToVerticalBox(Text(TEXT("三人过招"),57,Gold))->SetPadding(FMargin(0,0,0,22));
        auto* Intro=Text(TEXT("筒条中发白，碰杠见真章。\n与竹影、松风一起，来一局拳打脚踢。"),22,Muted);V->AddChildToVerticalBox(Intro)->SetPadding(FMargin(0,0,0,28));
        V->AddChildToVerticalBox(Button(TEXT("开始对局  →"),"start",510,68,true))->SetPadding(FMargin(0,0,0,14));
        V->AddChildToVerticalBox(Text(TEXT("离线单机  ·  默认桌规 v1  ·  鼠标操作"),17,Muted));
        Place(Text(TEXT("玉色牌身  /  竹青牌背  /  原创桌面"),17,Muted),90,-70,800,30,{0,1});
    } else {
        auto& M=G->Game;
        Place(Text(FString::Printf(TEXT("第 %02d 局  ·  余牌 %d  ·  庄家 %s"),G->HandNumber,int(M.wall.size()),*Who(M.dealer)),20,Cream),44,107,950,34);
        for(int a=1;a<3;++a){float x=a==1?46:-316;FVector2D anchor=a==1?FVector2D(0,0):FVector2D(1,0);
            FString Name=Who(a)+FString::Printf(TEXT("   %+d 分"),M.scores[a]);if(M.players[a].ready)Name+=TEXT("  亮倒");if(M.current==a && M.phase==mj::Phase::Turn)Name+=TEXT("  ●");
            Place(Text(Name,21,M.players[a].ready?Gold:Cream),x,162,310,68,anchor);
        }
        auto* Bottom=WidgetTree->ConstructWidget<UBorder>();Bottom->SetBrushColor(FLinearColor(0.015f,0.05f,0.04f,0.94f));auto* BS=Root->AddChildToCanvas(Bottom);BS->SetAnchors(FAnchors(0,1,1,1));BS->SetOffsets(FMargin(0,-238,0,238));
        Place(Text(FString::Printf(TEXT("你   %+d 分%s"),M.scores[0],M.players[0].ready?TEXT("  /  已亮倒"):TEXT("")),22,Gold),44,-223,400,36,{0,1});
        FString Hint=M.phase==mj::Phase::Turn?(M.current==0?(G->TwoClick?TEXT("轮到你 · 单击选牌，再次点击出牌"):TEXT("轮到你 · 单击出牌，Shift+点击选牌可亮倒")):TEXT("对手正在思考…")):TEXT("等待碰、杠、胡响应");
        if(!G->Notice.IsEmpty())Hint=G->Notice;
        Place(Text(Hint,18,Muted),400,-217,1100,32,{0,1});
        auto* Hand=WidgetTree->ConstructWidget<UHorizontalBox>();
        auto tiles=M.players[0].hand;
        // Keep the drawn tile separate. All other tiles are sorted by suit.
        int drawn=M.players[0].drawn;bool HasDrawn=false;if(drawn>=0){auto it=std::find(tiles.begin(),tiles.end(),drawn);if(it!=tiles.end()){tiles.erase(it);HasDrawn=true;}}std::sort(tiles.begin(),tiles.end());if(HasDrawn)tiles.push_back(drawn);
        float total=float(tiles.size())*71;Place(Hand,-total/2,-168,total+25,108,{0.5f,1});
        for(size_t i=0;i<tiles.size();++i){int t=tiles[i];auto* B=Button(S(mj::TileName(t)),FString::Printf(TEXT("tile:%d"),t),64,96);
            auto style=B->GetStyle();style.Normal.TintColor=FSlateColor(t==G->Selected?Gold:Cream);style.Hovered.TintColor=FSlateColor(FLinearColor(1,0.97f,0.84f));B->SetStyle(style);
            auto* Box=Cast<USizeBox>(B->GetContent());
            if(Box && G->Faces.IsValidIndex(t) && G->Faces[t]){Box->ClearChildren();auto* Face=WidgetTree->ConstructWidget<UImage>();Face->SetBrushFromTexture(G->Faces[t]);Box->AddChild(Face);}
            else if(Box){auto* T=Cast<UTextBlock>(Box->GetContent());if(T){T->SetColorAndOpacity(t>=18?FLinearColor(0.60f,0.06f,0.04f):t<9?FLinearColor(0.03f,0.17f,0.34f):FLinearColor(0.015f,0.28f,0.14f));T->SetFont(Font(23));}}
            auto* HandSlot=Hand->AddChildToHorizontalBox(B);HandSlot->SetPadding(FMargin(i==tiles.size()-1 && drawn>=0?16:0,t==G->Selected?-12:0,7,0));
        }
        auto* Actions=WidgetTree->ConstructWidget<UHorizontalBox>();Place(Actions,-420,-305,840,56,{0.5f,1});
        const auto legal=M.Legal(0);bool ready=false;
        for(auto a:legal)if(a.kind!=mj::Kind::Discard){
            if(a.kind==mj::Kind::Ready){if(ready)continue;ready=true;auto* B=Button(TEXT("亮倒"),"ready",140,52,true);B->SetIsEnabled(G->Selected>=0 && std::find(legal.begin(),legal.end(),mj::Action{mj::Kind::Ready,G->Selected})!=legal.end());Actions->AddChildToHorizontalBox(B)->SetPadding(FMargin(4,0));continue;}
            FString label=S(mj::ActionName(a.kind));if(a.kind!=mj::Kind::Hu && a.tile>=0)label+=TEXT(" ")+S(mj::TileName(a.tile));
            Actions->AddChildToHorizontalBox(Button(label,FString::Printf(TEXT("act:%d:%d"),int(a.kind),a.tile),150,52,a.kind==mj::Kind::Hu))->SetPadding(FMargin(4,0));
        }
        if(M.phase==mj::Phase::Finished){Actions->AddChildToHorizontalBox(Button(TEXT("查看结算"),"result",180));Actions->AddChildToHorizontalBox(Button(TEXT("下一局"),"next",180,52,true));}
        Place(Text(TEXT("胡牌封顶 8 倍  ·  亮倒另计 ×2  ·  杠分独立结算"),16,Muted),-325,-42,800,26,{0.5f,1});
        // Compact center turn marker.
        if(M.phase!=mj::Phase::Finished){FString Center=FString::Printf(TEXT("余牌 %d\n%s"),int(M.wall.size()),M.phase==mj::Phase::Turn?*Who(M.current):TEXT("响应中"));auto* T=Text(Center,19,Gold);T->SetJustification(ETextJustify::Center);Place(T,-90,-55,180,100,{0.5f,0.45f});}
        if(M.phase==mj::Phase::Finished && G->ResultOpen){
            FString Body=M.winners.empty()?TEXT("荒庄，已结杠分保留。\n"):TEXT("");
            for(int a:M.winners){const auto& W=M.winningHands[a];Body+=Who(a)+TEXT(" 胡牌\n");for(auto p:W.patterns)Body+=S(p.name)+FString::Printf(TEXT(" ×%d   "),p.multiplier);Body+=FString::Printf(TEXT("\n牌型 %d 倍 → 封顶后 %d 倍；亮倒按支付双方另计。\n\n"),W.raw,W.capped);}
            for(auto pay:M.payments)Body+=Who(pay.from)+TEXT(" → ")+Who(pay.to)+FString::Printf(TEXT("：%d 分  "),pay.amount)+S(pay.reason)+TEXT("\n");
            for(int a=0;a<3;++a)Body+=Who(a)+FString::Printf(TEXT("  本局 %+d  /  累计 %+d\n"),M.delta[a],M.scores[a]);
            Dialog(M.winners.empty()?TEXT("流局 · 下局再战"):TEXT("这一局，有来有往"),Body,"result");
            Place(Button(TEXT("继续下一局  →"),"next",250,54,true),-125,270,250,54,{0.5f,0.5f});
        }
    }
    if(G->RulesOpen)Dialog(TEXT("拳打脚踢 · 默认桌规 v1"),TEXT("三人，84张：筒、条、中发白。可碰、杠、胡，不吃牌。\n任意对子作将，支持普通胡、七对。平胡可自摸，点炮至少2倍。\n\n×2：碰碰胡、卡五星、明四归、手抓一、杠开、杠上炮、抢补杠。\n×4：暗四归、七对、清一色、小三元。\n×8：龙七对、大三元。\n牌型相乘、封顶8倍。龙七对不重复计算七对和四归。\n\n亮倒后公开并锁定手牌，可做不改变听口的杠。涉及亮倒者的胡牌支付另乘2，双方亮倒只乘一次。未亮倒者点炮给亮倒者，承担两家胡牌支付。\n\n直杠：点杠者付2分；补杠：另两家各付1分；暗杠：另两家各付2分。连续杠逐次翻倍，杠分不封顶。\n\n支持一炮双响，过胡后至自己下次摸牌解除，仅补杠可抢。荒庄保留杠分、不换庄。胡者坐庄，双响放炮者坐庄。\n最后一张摸完仍可出牌和胡，不再碰杠。\n\n本桌不含买马、漂分和荒庄查叫。"),"rules");
    if(G->Settings){int Quality=GEngine->GetGameUserSettings()->GetOverallScalabilityLevel();Dialog(TEXT("牌桌设置"),FString::Printf(TEXT("音量：%d%%\n\n对手节奏：%s\n\n出牌方式：%s\n\n画质：%s\n\n设置自动保存，游戏完全离线。\n窗口可通过 Alt+Enter 切换全屏。"),FMath::RoundToInt(G->Volume*100),G->Fast?TEXT("快速"):TEXT("从容"),G->TwoClick?TEXT("点击选牌，再次点击确认"):TEXT("单击直接出牌"),Quality<0?TEXT("自定义"):Quality<=1?TEXT("流畅"):TEXT("精致")),"settings");}
    if(G->ConfirmQuit)Dialog(TEXT("结束当前对局？"),TEXT("未完成的牌局不会保存。已结束牌局的操作记录保存在本地 Saved/Records。"),"quit");
    if(G->ConfirmReady)Dialog(TEXT("亮倒确认"),TEXT("打出 ")+S(mj::TileName(G->Selected))+TEXT(" 后亮倒。\n\n手牌将公开并锁定，此后只能摸打或做不改变听口的杠。涉及你的胡牌支付另乘2。"),"ready");
}
void UGameBoardWidget::Command(const FString& C){
    auto* G=GM(this);if(!G)return;G->PlayClick();
    if(C=="start"){G->Start(true);return;}if(C=="next"){G->Start(false);return;}
    if(C=="rules")G->RulesOpen=true;
    else if(C=="settings")G->Settings=true;
    else if(C=="close"){G->RulesOpen=G->Settings=G->ConfirmQuit=G->ConfirmReady=false;if(G->Game.phase==mj::Phase::Finished)G->ResultOpen=false;}
    else if(C=="result"){G->ResultOpen=true;}
    else if(C=="quit"){if(G->Playing && G->Game.phase==mj::Phase::Finished){G->Playing=false;G->RebuildPieces();}else if(G->Playing)G->ConfirmQuit=true;else UKismetSystemLibrary::QuitGame(this,GetOwningPlayer(),EQuitPreference::Quit,false);}
    else if(C=="leave"){G->CancelSearch();G->Playing=false;G->ConfirmQuit=false;G->RebuildPieces();}
    else if(C=="vol-"){G->Volume=FMath::Max(0.f,G->Volume-0.1f);G->SavePreferences();}
    else if(C=="vol+"){G->Volume=FMath::Min(1.f,G->Volume+0.1f);G->SavePreferences();}
    else if(C=="speed"){G->Fast=!G->Fast;G->SavePreferences();}
    else if(C=="twoclick"){G->TwoClick=!G->TwoClick;G->SavePreferences();}
    else if(C=="quality"){auto* U=GEngine->GetGameUserSettings();U->SetOverallScalabilityLevel(U->GetOverallScalabilityLevel()<=1?3:1);U->ApplySettings(false);U->SaveSettings();}
    else if(C=="ready"){G->ConfirmReady=true;}
    else if(C=="confirmready"){G->ConfirmReady=false;G->Execute({mj::Kind::Ready,G->Selected});return;}
    else if(C.StartsWith("tile:")){int t=FCString::Atoi(*C.Mid(5));bool SelectOnly=GetOwningPlayer()->IsInputKeyDown(EKeys::LeftShift);if(!SelectOnly && (G->Selected==t || !G->TwoClick)){G->Execute({mj::Kind::Discard,t});return;}G->Selected=t;}
    else if(C.StartsWith("act:")){TArray<FString> Parts;C.ParseIntoArray(Parts,TEXT(":"));if(Parts.Num()==3){G->Execute({mj::Kind(FCString::Atoi(*Parts[1])),FCString::Atoi(*Parts[2])});return;}}
    Refresh();
}
AMahjongGameMode::AMahjongGameMode(){PrimaryActorTick.bCanEverTick=true;DefaultPawnClass=nullptr;}
void AMahjongGameMode::BeginPlay(){
    Super::BeginPlay();Smoke=FParse::Param(FCommandLine::Get(),TEXT("MjSmoke"));
    SmokeLayout=FParse::Param(FCommandLine::Get(),TEXT("MjSmokeLayout"));
    GConfig->GetFloat(TEXT("Mahjong"),TEXT("Volume"),Volume,GGameUserSettingsIni);GConfig->GetBool(TEXT("Mahjong"),TEXT("Fast"),Fast,GGameUserSettingsIni);
    GConfig->GetBool(TEXT("Mahjong"),TEXT("TwoClick"),TwoClick,GGameUserSettingsIni);
    FString RulesText;if(FFileHelper::LoadFileToString(RulesText,*(FPaths::ProjectContentDir()/TEXT("Rules/default-v1.json")))){TSharedPtr<FJsonObject> R;auto Reader=TJsonReaderFactory<>::Create(RulesText);if(FJsonSerializer::Deserialize(Reader,R) && R.IsValid()){
        Game.rules.version=R->GetIntegerField(TEXT("version"));Game.rules.base=R->GetIntegerField(TEXT("base"));Game.rules.cap=R->GetIntegerField(TEXT("cap"));Game.rules.readyMultiplier=R->GetIntegerField(TEXT("readyMultiplier"));Game.rules.directKong=R->GetIntegerField(TEXT("directKong"));Game.rules.addedKong=R->GetIntegerField(TEXT("addedKong"));Game.rules.concealedKong=R->GetIntegerField(TEXT("concealedKong"));}}
    for(int t=0;t<21;++t)Materials.Add(nullptr);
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
void AMahjongGameMode::BuildScene(){
    auto* Table=GetWorld()->SpawnActor<AStaticMeshActor>();auto* C=Table->GetStaticMeshComponent();C->SetMobility(EComponentMobility::Movable);
    C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Mahjong/Meshes/Table.Table")));Table->SetActorLocation({0,0,-5});
    auto* DiceMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Mahjong/Meshes/Dice.Dice"));
    for(int i=0;i<2;++i){auto* Dice=GetWorld()->SpawnActor<AStaticMeshActor>();auto* DC=Dice->GetStaticMeshComponent();DC->SetMobility(EComponentMobility::Movable);DC->SetStaticMesh(DiceMesh);Dice->SetActorLocationAndRotation(FVector(28+i*7,22,0),FRotator(i==0?0:90,25+i*35,0));}
    auto* Light=GetWorld()->SpawnActor<ADirectionalLight>(FVector(0,0,180),FRotator(-55,-35,0));Light->GetLightComponent()->SetIntensity(1.5f);Light->GetLightComponent()->SetLightColor(FLinearColor(1,0.91f,0.74f));
    auto* Fill=GetWorld()->SpawnActor<APointLight>(FVector(0,-65,120),FRotator::ZeroRotator);Fill->PointLightComponent->SetIntensity(1600);Fill->PointLightComponent->SetAttenuationRadius(500);Fill->PointLightComponent->SetLightColor(FLinearColor(0.73f,0.87f,1));
    CameraLocation=FVector(0,-145,175);auto* Camera=GetWorld()->SpawnActor<ACameraActor>(CameraLocation,UKismetMathLibrary::FindLookAtRotation(CameraLocation,FVector(0,3,0)));
    Camera->GetCameraComponent()->SetProjectionMode(ECameraProjectionMode::Orthographic);Camera->GetCameraComponent()->OrthoWidth=145;Camera->GetCameraComponent()->bConstrainAspectRatio=false;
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
    if(!Playing){for(int i=0;i<9;++i)Piece(i,FVector(-32+(i%3)*11,-14+(i/3)*14,0),FRotator(0,-18,0),false,FVector(2.3f));HideUnused();return;}
    // Only the count is rendered. Wall faces are never exposed by the presentation layer.
    for(size_t i=0;i<Game.wall.size();++i)Piece(0,FVector(-46+float(i/2)*4.4f,43,float(i%2)*1.9f),FRotator::ZeroRotator,true);
    for(int p=0;p<3;++p){
        const auto& P=Game.players[p];
        if(p>0){bool DrawHidden=false;for(size_t i=0;i<P.hand.size();++i){bool hiddenDraw=P.ready&&!DrawHidden&&P.drawn>=0&&P.hand[i]==P.drawn;if(hiddenDraw)DrawHidden=true;bool visible=(P.ready&&!hiddenDraw) || Game.phase==mj::Phase::Finished;float x=p==1?58:-58;float y=-33+float(i)*5.0f;Piece(visible?P.hand[i]:0,FVector(x,y,0),FRotator(0,p==1?90:-90,0),!visible);}}
        for(size_t i=0;i<P.river.size();++i){FVector Pos;FRotator Rot=FRotator::ZeroRotator;int col=int(i)%7,row=int(i)/7;
            if(p==0)Pos=FVector(-14+col*4.3f,-33+row*6,0);
            else if(p==1){Pos=FVector(44-row*5.4f,-18+col*5.5f,0);Rot.Yaw=90;}
            else{Pos=FVector(-44+row*5.4f,-18+col*5.5f,0);Rot.Yaw=-90;}
            auto* A=Piece(P.river[i],Pos,Rot);
            if(p==Game.source && i==P.river.size()-1 && Game.phase==mj::Phase::Responses)A->SetActorLocation(Pos+FVector(0,0,8));
        }
        int index=0;std::vector<int> MeldCodes;
        for(auto meld:P.melds){int Code=meld.tile*16+int(meld.kind);bool NewMeld=index>=int(PreviousMelds[p].size()) || PreviousMelds[p][index]!=Code;MeldCodes.push_back(Code);int count=meld.kind==mj::Kind::Pong?3:4;
            for(int n=0;n<count;++n){FVector Pos=p==0?FVector(-48+(index*4+n)*3.8f,-40,0):FVector((p==1?1:-1)*float(66+index*5),-33+n*4.8f,0);auto* A=Piece(meld.tile,Pos,FRotator(0,p==0?0:p==1?90:-90,0),meld.kind==mj::Kind::KongClosed && p!=0 && !P.ready && Game.phase!=mj::Phase::Finished);if(NewMeld)A->SetActorLocation(Pos+FVector(0,0,6));}++index;}
        PreviousMelds[p]=MeldCodes;
    }
    HideUnused();
}
void AMahjongGameMode::Start(bool Reset){
    CancelSearch();++MatchGeneration;SearchRecords.Empty();
    Playing=true;Selected=-1;Notice.Empty();RulesOpen=Settings=ConfirmQuit=ConfirmReady=false;ResultOpen=true;
    PreviousMelds={};
    uint32 Seed=uint32(FDateTime::UtcNow().GetTicks());FParse::Value(FCommandLine::Get(),TEXT("MjSeed="),Seed);
    int Dealer=Reset?int(Seed%3):Game.nextDealer;Game.Start(Seed+uint32(HandNumber)*7919,Dealer,Reset);HandNumber=Reset?1:HandNumber+1;AiClock=0;Refresh();
}
void AMahjongGameMode::Execute(mj::Action A){
    if(Game.Submit(0,A)){CancelSearch();Selected=-1;Notice.Empty();PlayClick();AiClock=0;Refresh();}
    else{Notice=TEXT("当前不能执行此操作，请选择允许的牌。 ");Board->Refresh();}
}
void AMahjongGameMode::Refresh(){RebuildPieces();SeenRevision=Game.revision;if(Board)Board->Refresh();if(Playing && Game.phase==mj::Phase::Finished)ExportLog();}
void AMahjongGameMode::PlayClick(){if(ClickSound)UGameplayStatics::PlaySound2D(this,ClickSound,Volume);}
void AMahjongGameMode::SavePreferences(){GConfig->SetFloat(TEXT("Mahjong"),TEXT("Volume"),Volume,GGameUserSettingsIni);GConfig->SetBool(TEXT("Mahjong"),TEXT("Fast"),Fast,GGameUserSettingsIni);GConfig->SetBool(TEXT("Mahjong"),TEXT("TwoClick"),TwoClick,GGameUserSettingsIni);GConfig->Flush(false,GGameUserSettingsIni);}
void AMahjongGameMode::ExportLog(){
    FString Out=TEXT("rules=default-v1\n");for(auto Line:Game.log)Out+=S(Line)+TEXT("\n");
    Out+=TEXT("\nAI searches:\n");for(const auto& Record:SearchRecords)Out+=Record+TEXT("\n");
    Out+=TEXT("\nPayments:\n");for(auto Pay:Game.payments)Out+=FString::Printf(TEXT("%d -> %d : %d "),Pay.from,Pay.to,Pay.amount)+S(Pay.reason)+TEXT("\n");
    FString Dir=FPaths::ProjectSavedDir()/TEXT("Records");IFileManager::Get().MakeDirectory(*Dir,true);FFileHelper::SaveStringToFile(Out,*(Dir/FString::Printf(TEXT("hand-%u-%d.txt"),Game.seed,HandNumber)),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
void AMahjongGameMode::CancelSearch(){
    if(SearchJob){SearchJob->Cancel.store(true);SearchRecords.Add(FString::Printf(TEXT("cancel generation=%llu revision=%d actor=%d seed=%llu"),SearchJob->Generation,SearchJob->Revision,SearchJob->Actor,SearchJob->Seed));SearchJob.reset();}
}
void AMahjongGameMode::EndPlay(const EEndPlayReason::Type Reason){CancelSearch();Super::EndPlay(Reason);}
void AMahjongGameMode::Tick(float Dt){
    Super::Tick(Dt);SmokeAge+=Dt;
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
            auto A=mj::Decide(V);
            if(A.kind==mj::Kind::Discard){Selected=-1;Board->Command(FString::Printf(TEXT("tile:%d"),A.tile));if(TwoClick)Board->Command(FString::Printf(TEXT("tile:%d"),A.tile));}
            else if(A.kind==mj::Kind::Ready){Selected=A.tile;Board->Command(TEXT("ready"));Board->Command(TEXT("confirmready"));}
            else Board->Command(FString::Printf(TEXT("act:%d:%d"),int(A.kind),A.tile));
        }}
        if(SmokeStage==0 && Playing && Game.phase==mj::Phase::Finished && SmokeAge>10){FScreenshotRequest::RequestScreenshot(TEXT("Result.png"),true,false);SmokeStage=1;SmokeResultAt=SmokeAge;}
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
    if(!Playing || Game.phase==mj::Phase::Finished || Settings || RulesOpen || ConfirmQuit || ConfirmReady)return;
    AiClock+=Dt;
    if(SearchJob){
        if(SearchJob->Generation!=MatchGeneration||SearchJob->Revision!=Game.revision){CancelSearch();return;}
        if(!SearchJob->Done.load(std::memory_order_acquire))return;
        if(AiClock<(Fast?0.12f:AiDelay))return;
        auto Job=SearchJob;SearchJob.reset();
        FString Record=FString::Printf(TEXT("generation=%llu revision=%d actor=%d "),Job->Generation,Job->Revision,Job->Actor)+S(mj::DescribeSearch(Job->Result));SearchRecords.Add(Record);UE_LOG(LogTemp,Display,TEXT("MJ_AI %s"),*Record);
        if(Job->Result.cancelled)return;
        Notice.Empty();if(Game.Submit(Job->Actor,Job->Result.action)){PlayClick();AiClock=0;Refresh();}else{Notice=TEXT("电脑操作已过期，正在重新计算。");Board->Refresh();}return;
    }
    for(int a=1;a<3;++a){auto V=Game.View(a);if(V.legal.empty())continue;
        auto Job=std::make_shared<FMahjongSearchJob>();Job->View=std::move(V);Job->Actor=a;Job->Revision=Game.revision;Job->Generation=MatchGeneration;
        std::random_device Random;Job->Seed=(uint64(Random())<<32)^uint64(Random());SearchJob=Job;Notice=TEXT("电脑思考中……");Board->Refresh();
        if(Smoke&&!SmokeAsyncChecked)FScreenshotRequest::RequestScreenshot(TEXT("Thinking.png"),true,false);
        FString ReceiptDir=FPaths::ProjectSavedDir()/TEXT("Records/AI");IFileManager::Get().MakeDirectory(*ReceiptDir,true);
        FString ReceiptPath=FPaths::ConvertRelativePathToFull(ReceiptDir/FString::Printf(TEXT("%llu-%d-%d-%llu.txt"),MatchGeneration,Job->Revision,a,Job->Seed));Job->ReceiptPath=TCHAR_TO_UTF8(*ReceiptPath);
        FString Replay=FString::Printf(TEXT("rules=%d,%d,%d,%d,%d,%d,%d\nReplay prefix:\n"),Game.rules.version,Game.rules.base,Game.rules.cap,Game.rules.readyMultiplier,Game.rules.directKong,Game.rules.addedKong,Game.rules.concealedKong);
        for(const auto& Line:Game.log)Replay+=S(Line)+TEXT("\n");Replay+=TEXT("Search receipt:\n");
        FFileHelper::SaveStringToFile(Replay,*ReceiptPath,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        Async(EAsyncExecution::ThreadPool,[Job](){
            try{Job->Result=mj::DecideSearch(Job->View,Job->Seed,{},&Job->Cancel);}
            catch(const std::exception& Error){Job->Result.seed=Job->Seed;Job->Result.action=mj::DecideFast(Job->View);Job->Result.fallback=true;Job->Result.reason=Error.what();}
            std::ofstream Receipt(std::filesystem::u8path(Job->ReceiptPath),std::ios::app);Receipt<<"generation="<<Job->Generation<<" revision="<<Job->Revision<<" actor="<<Job->Actor<<"\n"<<mj::DescribeSearch(Job->Result);
            Job->Done.store(true,std::memory_order_release);
        });break;
    }
}
