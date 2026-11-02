#include "MahjongGame.h"
#include "MahjongTeaching.h"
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
#include "Components/ButtonSlot.h"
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

static const FLinearColor Ink(0.018f,0.027f,0.034f,1),Cream(0.94f,0.90f,0.79f,1),Gold(0.72f,0.51f,0.23f,1),Muted(0.56f,0.63f,0.62f,1);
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
    auto* G=GM(this);if(ThinkingStatus&&G&&!G->LessonPaused&&!G->LessonOpen&&G->IsThinking()&&G->Game.Legal(0,false).empty()){
        int Dots=int(FPlatformTime::Seconds()*2)%4;FString Wait=TEXT("对手思考中");for(int i=0;i<Dots;++i)Wait+=TEXT("·");ThinkingStatus->SetText(FText::FromString(Wait));
    }
    if(MotionPanel && MotionAge<1){MotionAge=FMath::Min(1.f,MotionAge+Dt/0.18f);float Ease=1-FMath::Pow(1-MotionAge,3);MotionPanel->SetRenderOpacity(Ease);MotionPanel->SetRenderScale(FVector2D(0.96f+0.04f*Ease));}
}
UTextBlock* UGameBoardWidget::Text(const FString& V,int Size,FLinearColor Color){
    auto* T=WidgetTree->ConstructWidget<UTextBlock>();T->SetText(FText::FromString(V));T->SetFont(Font(Size));T->SetColorAndOpacity(Color);T->SetShadowColorAndOpacity(FLinearColor(0,0,0,.25f));T->SetShadowOffset(FVector2D(0,1));return T;
}
UBorder* UGameBoardWidget::Panel(FLinearColor Fill,float Radius){
    auto* P=WidgetTree->ConstructWidget<UBorder>();FSlateBrush Brush;Brush.DrawAs=ESlateBrushDrawType::RoundedBox;Brush.TintColor=Fill;
    Brush.OutlineSettings.CornerRadii=FVector4(Radius,Radius,Radius,Radius);Brush.OutlineSettings.RoundingType=ESlateBrushRoundingType::FixedRadius;
    Brush.OutlineSettings.Color=FSlateColor(FLinearColor(.30f,.35f,.34f,.30f));Brush.OutlineSettings.Width=1;
    P->SetBrush(Brush);P->SetPadding(FMargin(0));P->SetVisibility(ESlateVisibility::SelfHitTestInvisible);return P;
}
UMahjongActionButton* UGameBoardWidget::Button(const FString& Label,const FString& Cmd,float W,float H,bool Accent){
    auto* B=WidgetTree->ConstructWidget<UMahjongActionButton>();B->Board=this;B->Command=Cmd;B->OnClicked.AddDynamic(B,&UMahjongActionButton::Invoke);
    FButtonStyle Style;Style.Normal.TintColor=FSlateColor(Accent?Gold:FLinearColor(0.027f,0.045f,0.050f,.94f));
    Style.Hovered.TintColor=FSlateColor(Accent?FLinearColor(0.96f,0.75f,0.36f,1):FLinearColor(0.12f,0.28f,0.22f,1));
    Style.Pressed.TintColor=FSlateColor(FLinearColor(0.38f,0.34f,0.20f,1));
    Style.Normal.DrawAs=Style.Hovered.DrawAs=Style.Pressed.DrawAs=ESlateBrushDrawType::RoundedBox;
    Style.Normal.OutlineSettings.CornerRadii=Style.Hovered.OutlineSettings.CornerRadii=Style.Pressed.OutlineSettings.CornerRadii=FVector4(12,12,12,12);
    Style.Normal.OutlineSettings.RoundingType=Style.Hovered.OutlineSettings.RoundingType=Style.Pressed.OutlineSettings.RoundingType=ESlateBrushRoundingType::FixedRadius;
    Style.Normal.OutlineSettings.Color=FSlateColor(FLinearColor(.40f,.43f,.39f,.35f));Style.Normal.OutlineSettings.Width=1;
    B->SetStyle(Style);B->SetClickMethod(EButtonClickMethod::DownAndUp);
    auto* Box=WidgetTree->ConstructWidget<USizeBox>();Box->SetWidthOverride(W);Box->SetHeightOverride(H);auto* ContentSlot=Cast<UButtonSlot>(B->AddChild(Box));ContentSlot->SetPadding(FMargin(0));
    auto* T=Text(Label,20,Accent?Ink:Cream);T->SetJustification(ETextJustify::Center);auto* LabelSlot=Cast<USizeBoxSlot>(Box->AddChild(T));LabelSlot->SetVerticalAlignment(VAlign_Center);return B;
}
void UGameBoardWidget::Place(UWidget* W,float X,float Y,float Width,float Height,FVector2D Anchor){
    auto* CanvasSlot=Root->AddChildToCanvas(W);CanvasSlot->SetAnchors(FAnchors(Anchor.X,Anchor.Y));CanvasSlot->SetPosition({X,Y});CanvasSlot->SetSize({Width,Height});
}
void UGameBoardWidget::Dialog(const FString& Title,const FString& Body,const FString& Mode){
    auto* Shade=WidgetTree->ConstructWidget<UBorder>();Shade->SetBrushColor(FLinearColor(0,0.025f,0.02f,0.88f));
    auto* SS=Root->AddChildToCanvas(Shade);SS->SetAnchors(FAnchors(0,0,1,1));SS->SetOffsets(FMargin(0));
    auto* Card=Panel(Ink,24);Card->SetPadding(FMargin(36));Place(Card,-450,-340,900,680,{0.5f,0.5f});
    MotionPanel=Card;MotionAge=0;Card->SetRenderTransformPivot(FVector2D(0.5f));Card->SetRenderOpacity(0);Card->SetRenderScale(FVector2D(0.96f));
    auto* V=WidgetTree->ConstructWidget<UVerticalBox>();Card->AddChild(V);
    V->AddChildToVerticalBox(Text(Title,34,Gold))->SetPadding(FMargin(0,0,0,18));
    auto* Scroll=WidgetTree->ConstructWidget<UScrollBox>();auto* VS=V->AddChildToVerticalBox(Scroll);VS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    auto* T=Text(Body,Mode=="lesson"?17:21,Cream);T->SetAutoWrapText(true);T->SetWrapTextAt(810);Scroll->AddChild(T);
    auto* H=WidgetTree->ConstructWidget<UHorizontalBox>();V->AddChildToVerticalBox(H)->SetPadding(FMargin(0,20,0,0));
    if(Mode=="quit"){H->AddChildToHorizontalBox(Button(TEXT("结束并返回"),"leave",210,54,true));H->AddChildToHorizontalBox(Button(TEXT("继续对局"),"close",180));}
    else if(Mode=="ready"){H->AddChildToHorizontalBox(Button(TEXT("确认亮倒"),"confirmready",210,54,true));H->AddChildToHorizontalBox(Button(TEXT("再想一想"),"close",180));}
    else if(Mode=="settings"){
        H->AddChildToHorizontalBox(Button(TEXT("音量 -"),"vol-",120));H->AddChildToHorizontalBox(Button(TEXT("音量 +"),"vol+",120));
        H->AddChildToHorizontalBox(Button(TEXT("切换节奏"),"speed",140));H->AddChildToHorizontalBox(Button(TEXT("出牌确认"),"twoclick",140));H->AddChildToHorizontalBox(Button(TEXT("画质"),"quality",110));H->AddChildToHorizontalBox(Button(TEXT("关闭"),"close",110,52,true));
    } else if(Mode=="rules"){
        H->AddChildToHorizontalBox(Button(TEXT("完整桌规"),"rules",160,54));H->AddChildToHorizontalBox(Button(TEXT("杠钱详解"),"rules-kong",160,54));H->AddChildToHorizontalBox(Button(TEXT("亮倒包胡"),"rules-pay",160,54));H->AddChildToHorizontalBox(Button(TEXT("开门发牌"),"rules-opening",160,54));H->AddChildToHorizontalBox(Button(TEXT("关闭"),"close",120,54,true));
    } else if(Mode=="lesson"){
        H->AddChildToHorizontalBox(Button(TEXT("上一决策"),"lesson-prev",160,54));H->AddChildToHorizontalBox(Button(TEXT("下一决策"),"lesson-next",160,54));H->AddChildToHorizontalBox(Button(TEXT("继续对局"),"lesson-resume",200,54,true));H->AddChildToHorizontalBox(Button(TEXT("关闭教学"),"teaching",160,54));
    } else if(Mode=="result"){
        H->AddChildToHorizontalBox(Button(TEXT("返回牌桌"),"close",200,54));
        H->AddChildToHorizontalBox(Button(TEXT("继续下一局  →"),"next",250,54,true))->SetPadding(FMargin(20,0,0,0));
    } else H->AddChildToHorizontalBox(Button(TEXT("返回牌桌"),"close",200,54,true));
}
void UGameBoardWidget::Refresh(){
    auto* G=GM(this);if(!G || !Root)return;MotionPanel=nullptr;ThinkingStatus=nullptr;Root->ClearChildren();
    // Main chrome stays at the edges; the playable table remains unobstructed.
    Place(Panel(FLinearColor(.014f,.024f,.029f,.90f)),28,24,320,78);
    Place(Text(TEXT("拳 打 脚 踢"),28,Cream),49,31,288,40);
    Place(Text(TEXT("孝感 · 随州  /  三人麻将"),14,Muted),51,74,276,25);
    Place(Button(TEXT("桌规"),"rules",90,42),-330,36,90,42,{1,0});Place(Button(TEXT("设置"),"settings",90,42),-230,36,90,42,{1,0});
    Place(Button(G->Playing?TEXT("返回"):TEXT("退出"),"quit",90,42),-130,36,90,42,{1,0});
    Place(Button(G->Teaching?TEXT("教学：开"):TEXT("教学：关"),"teaching",110,42),44,237,110,42);
    Place(Button(TEXT("决策回放"),"lesson",120,42),162,237,120,42);
    if(!G->Playing){
        auto* P=Panel(FLinearColor(.015f,.027f,.032f,.96f),26);P->SetPadding(FMargin(38));Place(P,76,-260,525,570,{0,0.5f});
        auto* V=WidgetTree->ConstructWidget<UVerticalBox>();P->AddChild(V);
        V->AddChildToVerticalBox(Text(TEXT("入 席"),18,Gold))->SetPadding(FMargin(0,0,0,18));
        V->AddChildToVerticalBox(Text(TEXT("一桌三人"),53,Cream));V->AddChildToVerticalBox(Text(TEXT("一局好牌"),53,Gold))->SetPadding(FMargin(0,0,0,24));
        auto* Intro=Text(TEXT("筒、条、中发白，碰杠见真章。\n与竹影、松风来一局地方麻将。"),20,Muted);V->AddChildToVerticalBox(Intro)->SetPadding(FMargin(0,0,0,32));
        V->AddChildToVerticalBox(Button(TEXT("开始对局  →"),"start",440,64,true))->SetPadding(FMargin(0,0,0,20));
        V->AddChildToVerticalBox(Text(TEXT("离线单机  ·  默认桌规  ·  鼠标操作"),15,Muted));
    } else {
        auto& M=G->Game;
        Place(Panel(FLinearColor(.014f,.024f,.029f,.90f),16),-250,30,500,65,{.5f,0});
        auto* Round=Text(FString::Printf(TEXT("第 %02d 局    ·    余牌 %d    ·    庄家 %s"),G->HandNumber,G->IsOpening()?84-FMath::Clamp(int((G->OpeningAge-3)/.32f),0,10)*4:int(M.wall.size()),*Who(M.dealer)),18,Cream);Round->SetJustification(ETextJustify::Center);Place(Round,-240,48,480,32,{.5f,0});
        for(int a=1;a<3;++a){float x=a==1?44:-290;FVector2D anchor=a==1?FVector2D(0,0):FVector2D(1,0);
            Place(Panel(FLinearColor(.014f,.024f,.029f,.92f),16),x,137,246,84,anchor);
            Place(Text(Who(a),18,Cream),x+16,146,214,29,anchor);
            FString Score=FString::Printf(TEXT("累计 %+d 分"),M.scores[a]);if(M.players[a].ready)Score+=TEXT(" · 亮倒");if(M.current==a && M.phase==mj::Phase::Turn)Score+=TEXT("  ●");
            Place(Text(Score,16,M.players[a].ready?Gold:Muted),x+16,182,214,28,anchor);
        }
        Place(Panel(FLinearColor(.014f,.024f,.029f,.94f),24),-650,-205,1300,183,{.5f,1});
        Place(Panel(FLinearColor(.014f,.024f,.029f,.94f),18),42,-112,256,84,{0,1});
        Place(Text(FString::Printf(TEXT("你    %+d 分%s"),M.scores[0],M.players[0].ready?TEXT(" · 亮倒"):TEXT("")),20,Gold),60,-90,222,44,{0,1});
        FString Hint=M.phase==mj::Phase::Turn?(M.current==0?(G->TwoClick?TEXT("轮到你 · 单击选牌，再次点击出牌"):TEXT("轮到你 · 单击出牌，Shift+点击选牌可亮倒")):TEXT("对手正在思考…")):TEXT("等待碰、杠、胡响应");
        auto legal=M.Legal(0);if(G->IsOpening())legal.clear();
        if(!G->Notice.IsEmpty())Hint=G->Notice;
        if(M.phase==mj::Phase::Responses&&!legal.empty())Hint=TEXT("有可响应的牌 · 请选择碰、杠、胡或过");
        if(M.phase==mj::Phase::Finished)Hint=TEXT("本局已结束 · 查看结算或继续下一局");
        if(G->IsOpening())Hint=TEXT("开局中 · 请等待掷骰和发牌完成");
        if(G->LessonPaused)Hint=TEXT("教学暂停 · 阅读讲解后点击继续对局");
        ThinkingStatus=Text(Hint,17,Muted);ThinkingStatus->SetJustification(ETextJustify::Center);Place(ThinkingStatus,-550,-195,1100,30,{.5f,1});
        auto* Hand=WidgetTree->ConstructWidget<UHorizontalBox>();
        auto tiles=M.players[0].hand;if(G->IsOpening())tiles.clear();
        // Keep the drawn tile separate. All other tiles are sorted by suit.
        int drawn=M.players[0].drawn;bool HasDrawn=false;if(drawn>=0){auto it=std::find(tiles.begin(),tiles.end(),drawn);if(it!=tiles.end()){tiles.erase(it);HasDrawn=true;}}std::sort(tiles.begin(),tiles.end());if(HasDrawn)tiles.push_back(drawn);
        float total=float(tiles.size())*75+(HasDrawn?16:0);Place(Hand,-total/2,-151,total,108,{0.5f,1});
        bool SelectedShown=false;
        for(size_t i=0;i<tiles.size();++i){int t=tiles[i];bool IsSelected=t==G->Selected&&(G->SelectedIndex>=0?G->SelectedIndex==int(i):!SelectedShown);if(IsSelected)SelectedShown=true;
            auto* B=Button(S(mj::TileName(t)),FString::Printf(TEXT("tile:%d:%d"),t,int(i)),72,100);
            auto style=B->GetStyle();style.Normal.TintColor=FSlateColor(IsSelected?Gold:FLinearColor(.025f,.04f,.045f,0));style.Normal.OutlineSettings.Width=IsSelected?2:0;style.Hovered.TintColor=FSlateColor(Gold);B->SetStyle(style);
            bool CanDiscard=M.phase==mj::Phase::Turn&&M.current==0&&std::find(legal.begin(),legal.end(),mj::Action{mj::Kind::Discard,t})!=legal.end();B->SetVisibility(CanDiscard?ESlateVisibility::Visible:ESlateVisibility::HitTestInvisible);
            auto* Box=Cast<USizeBox>(B->GetContent());
            if(Box && G->Faces.IsValidIndex(t) && G->Faces[t]){Box->ClearChildren();auto* Face=WidgetTree->ConstructWidget<UImage>();Face->SetBrushFromTexture(G->Faces[t]);Box->AddChild(Face);}
            else if(Box){auto* T=Cast<UTextBlock>(Box->GetContent());if(T){T->SetColorAndOpacity(t>=18?FLinearColor(0.60f,0.06f,0.04f):t<9?FLinearColor(0.03f,0.17f,0.34f):FLinearColor(0.015f,0.28f,0.14f));T->SetFont(Font(23));}}
            auto* HandSlot=Hand->AddChildToHorizontalBox(B);HandSlot->SetPadding(FMargin(i==tiles.size()-1 && drawn>=0?16:0,IsSelected?-14:0,3,0));
        }
        auto* Actions=WidgetTree->ConstructWidget<UHorizontalBox>();Place(Actions,-420,-276,840,56,{0.5f,1});
        Actions->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USpacer>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        bool ready=false;
        for(auto a:legal)if(a.kind!=mj::Kind::Discard){
            if(a.kind==mj::Kind::Ready){if(ready)continue;ready=true;auto* B=Button(TEXT("亮倒"),"ready",140,52,true);B->SetIsEnabled(G->Selected>=0 && std::find(legal.begin(),legal.end(),mj::Action{mj::Kind::Ready,G->Selected})!=legal.end());Actions->AddChildToHorizontalBox(B)->SetPadding(FMargin(4,0));continue;}
            FString label=S(mj::ActionName(a.kind));if(a.kind!=mj::Kind::Hu && a.tile>=0)label+=TEXT(" ")+S(mj::TileName(a.tile));
            Actions->AddChildToHorizontalBox(Button(label,FString::Printf(TEXT("act:%d:%d"),int(a.kind),a.tile),150,52,a.kind==mj::Kind::Hu))->SetPadding(FMargin(4,0));
        }
        if(M.phase==mj::Phase::Finished){Actions->AddChildToHorizontalBox(Button(TEXT("查看结算"),"result",180));Actions->AddChildToHorizontalBox(Button(TEXT("下一局"),"next",180,52,true));}
        Actions->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USpacer>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        auto* Foot=Text(TEXT("胡牌封顶 8 倍    ·    亮倒另计 ×2    ·    杠分独立结算"),13,Muted);Foot->SetJustification(ETextJustify::Center);Place(Foot,-420,-43,840,23,{0.5f,1});
        // Compact center turn marker.
        if(M.phase==mj::Phase::Finished && G->ResultOpen){
            FString Body=M.winners.empty()?TEXT("荒庄，已结杠分保留。\n"):TEXT("");
            for(int a:M.winners){const auto& W=M.winningHands[a];Body+=Who(a)+TEXT(" 胡牌\n");for(auto p:W.patterns)Body+=S(p.name)+FString::Printf(TEXT(" ×%d   "),p.multiplier);Body+=FString::Printf(TEXT("\n牌型 %d 倍 → 封顶后 %d 倍；亮倒按支付双方另计。\n\n"),W.raw,W.capped);}
            for(auto pay:M.payments)Body+=Who(pay.from)+TEXT(" → ")+Who(pay.to)+FString::Printf(TEXT("：%d 分  "),pay.amount)+S(pay.reason)+TEXT("\n");
            for(int a=0;a<3;++a)Body+=Who(a)+FString::Printf(TEXT("  本局 %+d  /  累计 %+d\n"),M.delta[a],M.scores[a]);
            Dialog(M.winners.empty()?TEXT("流局 · 下局再战"):TEXT("这一局，有来有往"),Body,"result");
        }
    }
    if(G->IsOpening()){
        FString Stage=G->OpeningAge<2?TEXT("掷骰 · 决定开门位置"):G->OpeningAge<3?TEXT("开门 · 从断牌处开始取牌"):TEXT("发牌 · 每次两墩四张，最后各一张，庄家再摸一张");
        FString Detail=FString::Printf(TEXT("骰子 %d + %d = %d\n以庄家为 1，按座次计数：%s 门前开门\n从该边起端跳过 %d 墩，下一墩开始取牌"),G->DiceA,G->DiceB,G->DiceA+G->DiceB,*Who(G->OpeningSide),G->DiceA+G->DiceB);
        Place(Panel(Ink,20),-360,-100,720,190,{.5f,.5f});auto* T=Text(Stage,21,Gold);T->SetJustification(ETextJustify::Center);Place(T,-345,-85,690,34,{.5f,.5f});
        auto* D=Text(Detail,18,Cream);D->SetJustification(ETextJustify::Center);Place(D,-345,-40,690,125,{.5f,.5f});
    }
    if(G->LessonOpen){FString Body=G->Lessons.IsValidIndex(G->LessonIndex)?G->Lessons[G->LessonIndex]:TEXT("尚无电脑决策。开始对局后，每次电脑出牌会记录讲解。教学默认开启；讲解使用电脑自身手牌信息。");Dialog(FString::Printf(TEXT("AI 决策课堂 · %d / %d"),G->LessonIndex+1,G->Lessons.Num()),Body,"lesson");}
    if(G->RulesOpen){FString Guide;if(!FFileHelper::LoadFileToString(Guide,*(FPaths::ProjectContentDir()/TEXT("Rules/")+G->RulePage+TEXT(".txt"))))Guide=TEXT("桌规文件未能读取，请检查游戏安装是否完整。");Dialog(TEXT("拳打脚踢 · 完整桌规与账单"),Guide,"rules");}
    if(G->Settings){int Quality=GEngine->GetGameUserSettings()->GetOverallScalabilityLevel();Dialog(TEXT("牌桌设置"),FString::Printf(TEXT("音量：%d%%\n\n对手节奏：%s\n\n出牌方式：%s\n\n画质：%s\n\n设置自动保存，游戏完全离线。\n窗口可通过 Alt+Enter 切换全屏。"),FMath::RoundToInt(G->Volume*100),G->Fast?TEXT("快速"):TEXT("从容"),G->TwoClick?TEXT("点击选牌，再次点击确认"):TEXT("单击直接出牌"),Quality<0?TEXT("自定义"):Quality<=1?TEXT("流畅"):TEXT("精致")),"settings");}
    if(G->ConfirmQuit)Dialog(TEXT("结束当前对局？"),TEXT("未完成的牌局不会保存。已结束牌局的操作记录保存在本地 Saved/Records。"),"quit");
    if(G->ConfirmReady)Dialog(TEXT("亮倒确认"),TEXT("打出 ")+S(mj::TileName(G->Selected))+TEXT(" 后亮倒。\n\n手牌将公开并锁定，此后只能摸打或做不改变听口的杠。涉及你的胡牌支付另乘2。"),"ready");
}
void UGameBoardWidget::Command(const FString& C){
    auto* G=GM(this);if(!G)return;G->PlayClick();
    if(C=="start"){G->Start(true);return;}if(C=="next"){G->Start(false);return;}
    if((G->LessonPaused||G->LessonOpen)&&(C.StartsWith("tile:")||C.StartsWith("act:")||C=="ready"||C=="confirmready"))return;
    if(G->IsOpening()&&(C.StartsWith("tile:")||C.StartsWith("act:")||C=="ready"||C=="confirmready"))return;
    if(C=="teaching"){G->Teaching=!G->Teaching;if(!G->Teaching){G->LessonOpen=G->LessonPaused=false;}}
    else if(C=="lesson"){G->LessonOpen=true;G->LessonIndex=G->Lessons.Num()-1;}
    else if(C=="lesson-prev"){G->LessonIndex=FMath::Max(0,G->LessonIndex-1);}
    else if(C=="lesson-next"){G->LessonIndex=FMath::Min(G->Lessons.Num()-1,G->LessonIndex+1);}
    else if(C=="lesson-resume"){G->LessonOpen=G->LessonPaused=false;}
    else if(C=="rules"||C=="rules-kong"||C=="rules-pay"||C=="rules-opening"){G->RulesOpen=true;G->RulePage=C=="rules-kong"?TEXT("guide-kong"):C=="rules-pay"?TEXT("guide-pay"):C=="rules-opening"?TEXT("guide-opening"):TEXT("guide");}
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
    else if(C.StartsWith("tile:")){TArray<FString> Parts;C.ParseIntoArray(Parts,TEXT(":"));if(Parts.Num()<2||Parts.Num()>3)return;int t=FCString::Atoi(*Parts[1]);int Index=Parts.Num()>2?FCString::Atoi(*Parts[2]):-1;
        if(!G->Game.IsLegal(0,{mj::Kind::Discard,t}))return;
        if(Index>=0){auto Tiles=G->Game.players[0].hand;int Drawn=G->Game.players[0].drawn;auto Draw=std::find(Tiles.begin(),Tiles.end(),Drawn);bool HasDraw=Drawn>=0&&Draw!=Tiles.end();if(HasDraw)Tiles.erase(Draw);std::sort(Tiles.begin(),Tiles.end());if(HasDraw)Tiles.push_back(Drawn);if(Index>=int(Tiles.size())||Tiles[Index]!=t)return;}
        bool SelectOnly=GetOwningPlayer()->IsInputKeyDown(EKeys::LeftShift);if(!SelectOnly && ((G->Selected==t&&G->SelectedIndex==Index) || !G->TwoClick)){G->Execute({mj::Kind::Discard,t});return;}G->Selected=t;G->SelectedIndex=Index;}
    else if(C.StartsWith("act:")){TArray<FString> Parts;C.ParseIntoArray(Parts,TEXT(":"));if(Parts.Num()==3){G->Execute({mj::Kind(FCString::Atoi(*Parts[1])),FCString::Atoi(*Parts[2])});return;}}
    Refresh();
}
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
    CameraLocation=FVector(0,-210,175);auto* Camera=GetWorld()->SpawnActor<ACameraActor>(CameraLocation,UKismetMathLibrary::FindLookAtRotation(CameraLocation,FVector(0,-10,0)));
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
            auto A=mj::Decide(V);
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
                if(Game.Submit(Job->Actor,Action)){RecordLesson(Job->Actor,Action,Job->LessonReady.load(std::memory_order_acquire)?S(Job->FastLesson):TEXT("实时预算已到，采用合法行动回退；工作线程尚未提供候选计算，因此本步不提供未完成的数字。"));Notice.Empty();AiClock=0;Refresh();}return;
            }return;
        }
        if(AiClock<(Fast?0.12f:AiDelay))return;
        auto Job=SearchJob;SearchJob.reset();
        FString Record=FString::Printf(TEXT("generation=%llu revision=%d actor=%d "),Job->Generation,Job->Revision,Job->Actor)+S(mj::DescribeSearch(Job->Result));SearchRecords.Add(Record);UE_LOG(LogTemp,Display,TEXT("MJ_AI %s"),*Record);
        if(Job->Result.cancelled)return;
        Notice.Empty();if(Game.Submit(Job->Actor,Job->Result.action)){RecordLesson(Job->Actor,Job->Result.action,S(Job->FullLesson));PlayClick();AiClock=0;Refresh();}else{Notice=TEXT("电脑操作已过期，正在重新计算。");Board->Refresh();}return;
    }
    for(int a=1;a<3;++a){auto V=Game.View(a);if(V.legal.empty())continue;
        // An unambiguous legal move needs presentation pacing, not Monte Carlo work.
        // The search implementation and its benchmark remain unchanged.
        if(V.legal.size()==1){if(AiClock<(Fast?.12f:AiDelay))return;auto A=V.legal.front();if(Game.Submit(a,A)){RecordLesson(a,A,S(mj::ExplainDecision(V,A)));SearchRecords.Add(FString::Printf(TEXT("forced actor=%d kind=%d tile=%d search=not_needed"),a,int(A.kind),A.tile));UE_LOG(LogTemp,Display,TEXT("MJ_AI_FORCED actor=%d kind=%d tile=%d"),a,int(A.kind),A.tile);AiClock=0;Refresh();}return;}
        auto Job=std::make_shared<FMahjongSearchJob>();Job->View=std::move(V);Job->Actor=a;Job->Revision=Game.revision;Job->Generation=MatchGeneration;
        std::random_device Random;Job->Seed=(uint64(Random())<<32)^uint64(Random());Job->Started=FPlatformTime::Seconds();SearchJob=Job;Notice=TEXT("电脑思考中……");Board->Refresh();
        if(Smoke&&!SmokeAsyncChecked)FScreenshotRequest::RequestScreenshot(TEXT("Thinking.png"),true,false);
        FString ReceiptDir=FPaths::ProjectSavedDir()/TEXT("Records/AI");IFileManager::Get().MakeDirectory(*ReceiptDir,true);
        FString ReceiptPath=FPaths::ConvertRelativePathToFull(ReceiptDir/FString::Printf(TEXT("%llu-%d-%d-%llu.txt"),MatchGeneration,Job->Revision,a,Job->Seed));Job->ReceiptPath=TCHAR_TO_UTF8(*ReceiptPath);
        FString Replay=FString::Printf(TEXT("rules=%d,%d,%d,%d,%d,%d,%d\nReplay prefix:\n"),Game.rules.version,Game.rules.base,Game.rules.cap,Game.rules.readyMultiplier,Game.rules.directKong,Game.rules.addedKong,Game.rules.concealedKong);
        for(const auto& Line:Game.log)Replay+=S(Line)+TEXT("\n");Replay+=TEXT("Search receipt:\n");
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
    FString Header=Who(Actor)+TEXT(" · ")+S(mj::ActionName(Action.kind));if(Action.tile>=0)Header+=TEXT(" ")+S(mj::TileName(Action.tile));
    Lessons.Add(Header+TEXT("\n\n")+Body);LessonIndex=Lessons.Num()-1;
    FString Dir=FPaths::ProjectSavedDir()/TEXT("Records/Lessons");IFileManager::Get().MakeDirectory(*Dir,true);
    FFileHelper::SaveStringToFile(Lessons.Last(),*(Dir/FString::Printf(TEXT("%u-%d-%d.txt"),Game.seed,HandNumber,Game.revision)),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    UE_LOG(LogTemp,Display,TEXT("MJ_LESSON actor=%d revision=%d kind=%d"),Actor,Game.revision,int(Action.kind));
    if(Teaching&&!Smoke&&(Action.kind==mj::Kind::Discard||Action.kind==mj::Kind::Ready)){LessonPaused=LessonOpen=true;}
}
