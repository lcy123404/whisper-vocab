# v1.5.0-rc.1 公开候选版验证

本次基于 1.5 私人试用版的程序逻辑，恢复旧公开 Git 仓库的独立示例与数据隔离，未带入私用词表、来源映射或学习记录。公开候选版与旧版共用核心逻辑，但属于本次单独编译的新 EXE，不继承旧版的实际运行测试结论。

## 本轮实际完成

- Linux 本机 C++17 核心回归：九组测试（见下方原始输出）。
- 重新编译 Windows x64 PE GUI 可执行文件（MinGW-w64 GCC 14.2.0）。
- 大词库测试使用 12,000 个独立构造的测试条目，仅模拟搜索/分页规模，不是公开词库，也没有随安装包附带这些合成词。
- 通过包内两条 CSV 示例与六个内置样例确认单词、句子模式可建立数据、切换及继续学习。
- Windows 实机、真实托盘/全局热键、SAPI 发音、DPI 与多显示器、输入法行为仍待验证。未签名，正式发布前应在真实 Windows 系统试用。

## 测试输出

PASS quoted CSV/BOM/TXT/TSV/Anki/Qwerty/invalid rows/templates
PASS six original demo words and sentences, CSV import in both modes
PASS full 1500 pages, bilingual search, preview purity, fallback/empty/recovery and standalone notes
PASS 3 -> 0 -> correction 0 -> 1, pause/restart, skip, repeat, dedup and fixed notice lifetime
PASS two correction policies, switch, auto-repeat, 5 / 3 thresholds, pause/restart, two books and removal
PASS 5+1 interleave, due vs early, limits, whole deck, dates, shared keys, example filter, per-deck resume
PASS isolated public profile preferences, validated hotkeys, RGB, 6-zone bounds and persistence
PASS variable width, tracking, 96 letters, long auxiliary text through every page
PASS sentence follow-along / punctuation / backspace / reset / mode switch / separate memory / persistence / notebook JSON / empty sentence bank
