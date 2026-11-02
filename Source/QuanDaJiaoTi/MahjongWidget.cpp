#include "MahjongGame.h"
#include "MahjongText.h"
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
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/Texture2D.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include <algorithm>

static const FLinearColor Ink(0.018f,0.027f,0.034f,1),Cream(0.94f,0.90f,0.79f,1),Gold(0.72f,0.51f,0.23f,1),Muted(0.56f,0.63f,0.62f,1);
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
        auto* Round=Text(FString::Printf(TEXT("第 %02d 局    ·    余牌 %d    ·    庄家 %s"),G->HandNumber,G->IsOpening()?84-FMath::Clamp(int((G->OpeningAge-3)/.32f),0,10)*4:int(M.wall.size()),*PlayerLabel(M.dealer)),18,Cream);Round->SetJustification(ETextJustify::Center);Place(Round,-240,48,480,32,{.5f,0});
        for(int a=1;a<3;++a){float x=a==1?44:-290;FVector2D anchor=a==1?FVector2D(0,0):FVector2D(1,0);
            Place(Panel(FLinearColor(.014f,.024f,.029f,.92f),16),x,137,246,84,anchor);
            Place(Text(PlayerLabel(a),18,Cream),x+16,146,214,29,anchor);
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
            auto* B=Button(ToDisplayText(mj::TileName(t)),FString::Printf(TEXT("tile:%d:%d"),t,int(i)),72,100);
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
            FString label=ToDisplayText(mj::ActionName(a.kind));if(a.kind!=mj::Kind::Hu && a.tile>=0)label+=TEXT(" ")+ToDisplayText(mj::TileName(a.tile));
            Actions->AddChildToHorizontalBox(Button(label,FString::Printf(TEXT("act:%d:%d"),int(a.kind),a.tile),150,52,a.kind==mj::Kind::Hu))->SetPadding(FMargin(4,0));
        }
        if(M.phase==mj::Phase::Finished){Actions->AddChildToHorizontalBox(Button(TEXT("查看结算"),"result",180));Actions->AddChildToHorizontalBox(Button(TEXT("下一局"),"next",180,52,true));}
        Actions->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USpacer>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        auto* Foot=Text(TEXT("胡牌封顶 8 倍    ·    亮倒另计 ×2    ·    杠分独立结算"),13,Muted);Foot->SetJustification(ETextJustify::Center);Place(Foot,-420,-43,840,23,{0.5f,1});
        // Compact center turn marker.
        if(M.phase==mj::Phase::Finished && G->ResultOpen){
            FString Body=M.winners.empty()?TEXT("荒庄，已结杠分保留。\n"):TEXT("");
            for(int a:M.winners){const auto& W=M.winningHands[a];Body+=PlayerLabel(a)+TEXT(" 胡牌\n");for(auto p:W.patterns)Body+=ToDisplayText(p.name)+FString::Printf(TEXT(" ×%d   "),p.multiplier);Body+=FString::Printf(TEXT("\n牌型 %d 倍 → 封顶后 %d 倍；亮倒按支付双方另计。\n\n"),W.raw,W.capped);}
            for(auto pay:M.payments)Body+=PlayerLabel(pay.from)+TEXT(" → ")+PlayerLabel(pay.to)+FString::Printf(TEXT("：%d 分  "),pay.amount)+ToDisplayText(pay.reason)+TEXT("\n");
            for(int a=0;a<3;++a)Body+=PlayerLabel(a)+FString::Printf(TEXT("  本局 %+d  /  累计 %+d\n"),M.delta[a],M.scores[a]);
            Dialog(M.winners.empty()?TEXT("流局 · 下局再战"):TEXT("这一局，有来有往"),Body,"result");
        }
    }
    if(G->IsOpening()){
        FString Stage=G->OpeningAge<2?TEXT("掷骰 · 决定开门位置"):G->OpeningAge<3?TEXT("开门 · 从断牌处开始取牌"):TEXT("发牌 · 每次两墩四张，最后各一张，庄家再摸一张");
        FString Detail=FString::Printf(TEXT("骰子 %d + %d = %d\n以庄家为 1，按座次计数：%s 门前开门\n从该边起端跳过 %d 墩，下一墩开始取牌"),G->DiceA,G->DiceB,G->DiceA+G->DiceB,*PlayerLabel(G->OpeningSide),G->DiceA+G->DiceB);
        Place(Panel(Ink,20),-360,-100,720,190,{.5f,.5f});auto* T=Text(Stage,21,Gold);T->SetJustification(ETextJustify::Center);Place(T,-345,-85,690,34,{.5f,.5f});
        auto* D=Text(Detail,18,Cream);D->SetJustification(ETextJustify::Center);Place(D,-345,-40,690,125,{.5f,.5f});
    }
    if(G->LessonOpen){FString Body=G->Lessons.IsValidIndex(G->LessonIndex)?G->Lessons[G->LessonIndex]:TEXT("尚无电脑决策。开始对局后，每次电脑出牌会记录讲解。教学默认开启；讲解使用电脑自身手牌信息。");Dialog(FString::Printf(TEXT("AI 决策课堂 · %d / %d"),G->LessonIndex+1,G->Lessons.Num()),Body,"lesson");}
    if(G->RulesOpen){FString Guide;if(!FFileHelper::LoadFileToString(Guide,*(FPaths::ProjectContentDir()/TEXT("Rules/")+G->RulePage+TEXT(".txt"))))Guide=TEXT("桌规文件未能读取，请检查游戏安装是否完整。");Dialog(TEXT("拳打脚踢 · 完整桌规与账单"),Guide,"rules");}
    if(G->Settings){int Quality=GEngine->GetGameUserSettings()->GetOverallScalabilityLevel();Dialog(TEXT("牌桌设置"),FString::Printf(TEXT("音量：%d%%\n\n对手节奏：%s\n\n出牌方式：%s\n\n画质：%s\n\n设置自动保存，游戏完全离线。\n窗口可通过 Alt+Enter 切换全屏。"),FMath::RoundToInt(G->Volume*100),G->Fast?TEXT("快速"):TEXT("从容"),G->TwoClick?TEXT("点击选牌，再次点击确认"):TEXT("单击直接出牌"),Quality<0?TEXT("自定义"):Quality<=1?TEXT("流畅"):TEXT("精致")),"settings");}
    if(G->ConfirmQuit)Dialog(TEXT("结束当前对局？"),TEXT("未完成的牌局不会保存。已结束牌局的操作记录保存在本地 Saved/Records。"),"quit");
    if(G->ConfirmReady)Dialog(TEXT("亮倒确认"),TEXT("打出 ")+ToDisplayText(mj::TileName(G->Selected))+TEXT(" 后亮倒。\n\n手牌将公开并锁定，此后只能摸打或做不改变听口的杠。涉及你的胡牌支付另乘2。"),"ready");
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
