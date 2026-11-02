# 测试与验收

这里保留可重复运行的测试源码，`bin/` 是运行时自动创建的编译产物，允许清理。

| 入口 | 检查范围 |
|---|---|
| `Scripts/test-core.cmd 1000 full` | 桌规、账单、合法操作、牌张守恒和 1,000 局完整规则回归 |
| `Scripts/test-ai.cmd 1000` | 公平观察、采样、搜索、取消和快速策略推进 |
| `Scripts/test-teaching.cmd` | 教学数字、公式显示、信息隔离 |
| `Scripts/test-hand-training.cmd` | 72 题、所有听口与拆分的 C++ 规则交叉校验，以及基础小结构 |
| `node Tests/HandTrainingUITest.mjs` | 独立无头 Edge 中完成 72 题，检查重练、随机、牌面和窄屏布局 |
| `python Tests/ReportTests.py` | 对战统计及按种子分组的置信区间 |
| `Scripts/validate-package.ps1` | 当前独立包完整对局、结算、续局和异步任务取消 |
| `Tests/ReviewUITest.py` | 实际 UMG 选牌、过期操作、弹窗 |
| `Tests/TeachingUITest.py` | 实际 UMG 教学暂停、历史浏览、继续及公式截图 |
| `Tests/DiceContactUITest.py` | 骰子在主菜单、翻滚及落定时不穿桌 |

三个 UI Python 脚本接收一个新建的 `-MjReviewDir` 目录，连接明确开启验收模式的离屏实例；不驱动用户桌面。用法见根目录 README。`AIBenchmark.cpp` 与 `ReplaySearch.cpp` 是强度验收和搜索复现工具，不能因为并非普通单元测试就删除。

`Evidence/` 只保留已选定的截图、结构化结果与有意义的历史复现材料。过程中的 `step-*.png`、命令文件、运行日志和未选定的试验输出不作为长期资料保存。旧文档内的日期目录表示历史验收，不表示当前包的位置；详细构建日志已清理，需要时重新运行脚本生成。
