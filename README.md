# 拳打脚踢

UE 5.8.1 三人地方麻将：Windows 离线单机，你与竹影、松风两名电脑玩家对局。
采用已确认的“拳打脚踢·默认桌规 v1”，不是对所有孝感、随州牌桌规则的统一声明。

## 运行

双击根目录 `开始游戏.cmd`，或运行 `Builds/Current/Windows/QuanDaJiaoTi.exe`。
**拷贝给另一台电脑时带上整个 `Builds/Current/Windows` 文件夹，不要只复制 exe。**
不需要 UE 编辑器、Blender、账号或联网。缺少 VC++ 运行库时，可运行包内
`Prerequisites/VC_redist.x64.exe`。它来自本机 Visual Studio 的官方可再发行组件，
只随包提供，不会被游戏自动安装。
也可从 [Microsoft 官方说明](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist/)
获取对应的 x64 运行库。

## 操作

- 单击选择手牌，再次点击确认出牌；摸进的牌单独摆在右侧。
- 到你响应时，按“碰 / 杠 / 胡 / 过”。系统只提供合法操作。
- 选中能让手牌听牌的弃牌后，按“亮倒”，阅读确认再执行；亮倒后不能换手牌。
- 设置可保存音量、电脑节奏、出牌确认方式和画质。
- 若切换为单击出牌，按住 Shift 点击可只选牌，用于亮倒。
- 结算支持滚动查看账单，按“继续下一局”保留累计分数。
- 返回主菜单会放弃当前未完成牌局；退出时不保存中途牌局。
- Alt+Enter 切换全屏。建议使用 16:9，支持 720p / 1080p / 1440p。
- 开局先掷骰、确定开门并分批取牌，约八秒后开始打牌；开场期间不能出牌。桌规按钮可直接切到杠钱、亮倒包胡、开门发牌章节。
- 实时 AI 使用较小搜索预算，约 1.5 秒超时则取消并采用快速合法策略。原不限时强度验收不代表这一版策略的强度结论。
- 教学默认开启：电脑弃牌后显示候选动作计算并暂停，点击“继续对局”；“关闭教学”可连续正常打牌。左侧“决策回放”浏览本局历史，不会撤销或重复执行动作。讲解含电脑自身手牌信息，是教学视角。
- 向听、进张张数上限、公开威胁、实际快速弃牌分 Q、采样净收益分别标示；没有完成采样时不会编造数字。公式及误差说明可在讲解面板向下滚动查看。详见 `docs/教学决策与桌面布局.md`。

## 从 GitHub 继续开发

公开仓库：[wooyang2018/courtyard-mahjong](https://github.com/wooyang2018/courtyard-mahjong)。游戏标题仍是「拳打脚踢」，工程文件仍是 `QuanDaJiaoTi.uproject`。

```powershell
git clone https://github.com/wooyang2018/courtyard-mahjong.git
```

clone 后需要本机安装 Unreal Engine 5.8。仓库不包含 `Binaries/`、`Intermediate/`、`DerivedDataCache/`、`Saved/` 和 `Builds/`，这些目录会在编译或打包时重新生成。先按本机安装位置修改 `Scripts/` 里的引擎路径（本仓库脚本默认 `D:/Software/UE_5.8`），再运行 `Scripts/build-editor.ps1` 编译编辑器模块。需要可直接双击运行的包时，再运行 `Scripts/package.ps1`。

## 开发与复现

目录维护见 [工程目录与维护](docs/工程目录与维护.md)，测试入口见 [Tests/README](Tests/README.md)。`Scripts/clean-generated.ps1` 预览可清理产物，加 `-Apply` 执行；运行测试或基准期间不要清理 `Tests/bin`。

- 工程：`QuanDaJiaoTi.uproject`；UE 安装路径：`D:/Software/UE_5.8`。
- `Scripts/build-editor.ps1` 编译编辑器模块。
- `Scripts/test-core.cmd 1000 full` 用 VS C++ 编译规则测试并完成 1,000 局旧策略回归对局。
- `Scripts/test-ai.cmd 1000` 验证增强策略的信息边界、终局搜索、取消及 1,000 局快速推进。
- `Scripts/replay-ai.cmd <搜索记录.txt>` 重放本局操作并核对已完成搜索的全部候选统计。
- 强策略的算法、6,000 局验收命令和当前进度见 [强策略 AI](docs/强策略AI.md)。
- `Scripts/start-ai-acceptance.ps1` 独立后台接续冻结版本的验收，重复启动不创建第二个写入者；`Scripts/ai-acceptance-status.ps1` 查询真实进度。
- `Scripts/package.ps1` 编译、烘焙、打包到 `Builds/Current/Windows`。
- `Scripts/create_art.py` 用 Blender 后台生成 `.blend` / FBX 原创源资产。
- `Scripts/render_faces.py` 从同一份 Blender 源模型渲染透明手牌图。
- `Scripts/import_art.py` 在 UE Python 中导入资产、生成材质、UMG 子蓝图和初始地图。
- `Scripts/create_salon.py` 与 `Scripts/import_salon.py` 生成、导入新版深色牌室和桌面材质。
- 当前牌型使用 `Scripts/create_classic_tiles.py` 生成的 `SourceArt/ClassicTiles.blend`：21 种牌面、牌背和透明手牌图。随后在 UE 中运行 `Scripts/import_classic_tiles.py` 更新模型、材质与手牌图；该脚本不改牌室、地图或规则。
- `Scripts/render_faces.py` 优先从 `ClassicTiles.blend` 重新渲染手牌，保留其中的摄影棚和色彩设置。完整重建时先运行旧版基础资产脚本，再运行新版牌室和经典牌型脚本，避免旧脚本覆盖新牌型。
- `Scripts/validate-package.ps1` 验证独立包菜单、设置、完整对局、结算、续局及截图。
- `Scripts/review-command.py <证据目录> <命令>` 操作以 `-RenderOffscreen -MjReview -MjReviewDir=<绝对目录>` 启动的独立验收实例；经同一 UI 命令入口操作并保存截图，不占用桌面鼠标。
- 每次离屏验收使用新的证据目录，避免执行上次遗留命令。种子 42 的实例可运行 `Tests/ReviewUITest.py <证据目录>` 检查选牌槽位、过期命令及弹窗；该脚本完成后退出自己的实例。

构建脚本中的工具路径对应本机安装位置，换机器时修改脚本开头的路径即可。
游戏运行本身不依赖这些路径。

## 文件与设计

- `Source/QuanDaJiaoTi/MahjongCore.*`：不依赖 UE 的 C++ 规则、状态机与固定旧策略。
- `Source/QuanDaJiaoTi/MahjongAI.*`：公平观察下的牌理、未知牌采样与期望净得分搜索。
- `Source/QuanDaJiaoTi/MahjongGame.*`：UE 运行时、3D 表现和后台决策任务。
- `Source/QuanDaJiaoTi/MahjongWidget.cpp`：UMG 布局、弹窗、按钮和输入命令。
- `Source/QuanDaJiaoTi/MahjongText.h`：共享中文显示转换及座位名称。
- `Content/Mahjong/UI/WBP_Table` 与 `BP_MahjongGame`：可在 UE 中继续扩展的子蓝图。
- `Content/Rules/default-v1.json`：版本、底分、封顶、亮倒与杠分参数。
- `SourceArt/Mahjong.blend`：原创建模源文件，含牌体、21 种牌面、牌背、桌面、骰子。
- `SourceArt/Salon.blend`：新版牌桌、椅子、灯、绿植和材质源文件。
- `SourceArt/ClassicTiles.blend`：当前使用的原创牌体、筒圈、竹节、鸟形一条、楷书字牌和绿色牌背。
- `docs/规则说明.md`：准确的计分及边界定义。
- [AI 策略与麻将入门教程](docs/AI策略与麻将入门教程.md)：从向听、进张到快速评分和蒙特卡洛搜索，包含完整手牌算例、攻守技巧及 12 道带答案练习。
- [胡牌识别训练](docs/胡牌识别训练.md)：72 道成胡、摸牌和听口练习，配独立答案册；[离线牌面练习](docs/胡牌识别练习.html)支持先作答后看拆分、随机顺序及本次错题重练。21 种牌面已内嵌，可单独复制 HTML，用浏览器直接打开。
- `docs/画面与实战验收.md`：新版画面、交互修复及截图验收方式。
- `Tests/Evidence`：测试输出、导入尺寸报告和实际游戏截图。

已结束牌局的种子、庄家、操作序列、支付账单在本地 `Saved/Records/`。
打包版的 Saved 目录可能由 UE 重定向到 `%LOCALAPPDATA%/QuanDaJiaoTi/Saved/`。
设置同样保存在 UE 的本地用户配置中。

## 资产与依赖

模型、牌面、UI 排版及音效均为本工程原创。Blender 使用系统字体生成“中 / 發”的
轮廓网格，不分发系统字体。游戏中文字体为 UE 随附的 Droid Sans Fallback，
随包保留其 Apache 许可文本。UE 本身适用 Epic 的许可。

首版没有联机、买马、漂分、荒庄查叫、付费服务和排行榜。
