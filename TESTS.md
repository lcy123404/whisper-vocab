# 1.4.0-rc.1 测试记录

- Linux 用 g++ -std=c++17 -Ithird_party tests/core.cpp -o build/check 编译并运行。断言覆盖六词示例、移除后空库、CSV 导入与 JSON 回读、中文搜索、首错重打、自动重复抑制、错题收录、半词恢复、连击、恢复示例和非法行。通过。
- Linux 交叉编译执行 bash build.sh，产物为 Windows x86-64 GUI，PE 证书表为空。系统依赖在 NOTICE 中说明。
- 隔离 Wine 虚拟桌面启动 Whisper.exe。单击托盘打开设置，按 Ctrl + Alt + 空格唤出，输入 lant，按 Esc 隐藏。移除唯一示例库并确认，看到空列表。打开文件选择器导入 examples/sample.csv，确认两词，命名后点开始学习。再次唤出输入 cl。退出后检查两库分别保留 lant 和 cl，进程退出码 0。README 中的图截自此次运行。
- 未在真实 Windows 10 / 11 执行 PowerShell 脚本、SmartScreen、系统热键竞争、多屏 DPI、语音包和输入法兼容性测试。未进行线上发布或签名验证。
