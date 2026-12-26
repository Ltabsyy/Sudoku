# 数独 · Sudoku

使用 **C++17 + EGE (Easy Graphics Engine)** 编写的完整数独游戏。题目随机生成，挖空时检查唯一解；界面支持鼠标与键盘操作。

![游戏预览](preview.png)

## 功能

- **随机题目**：随机生成完整终盘，再按难度挖空并保证唯一解
- **四档难度**：简单（36 空格）、中等（45）、困难（52）、专家（56）
- **完整对局**：计时、错误统计、进度条、提示次数、本次最佳成绩
- **候选数笔记**：在格内记录 1–9 的候选数字，填入正确答案后自动清理同行、同列、同宫的候选数
- **辅助操作**：撤销、擦除、提示、重新开始、暂停
- **视觉反馈**：选中格、同行/列/宫、同值数字、错误格高亮；提示格闪烁
- **完整界面**：难度选择、玩法说明、暂停、通关结算
- **键盘/鼠标双操作**，窗口居中，适配高 DPI

## 运行

直接双击 `Sudoku.exe`。程序使用静态链接，不需要额外 DLL（EGE 已静态链接进 exe）。

## 编译

环境：MinGW-w64（GCC 15.3 测试通过）+ EGE 25.11（RedPanda-Cpp 自带）。

双击 `build.bat`，或在命令行运行：

```bat
build.bat
```

脚本会自动查找 `g++`，编译图标资源并生成 `Sudoku.exe`。默认优先使用 PATH 中的 `g++`，找不到时尝试：

```text
C:\Program Files\RedPanda-Cpp\mingw64153\bin\g++.exe
C:\Program Files\RedPanda-Cpp\mingw32153\bin\g++.exe
```

直接编译源码（不包含自定义图标）的命令行：

```bat
g++ -std=c++17 -O2 -Wall -Wextra -finput-charset=UTF-8 -mwindows ^
    Sudoku.cpp -o Sudoku.exe ^
    -lgraphics -luuid -lmsimg32 -lgdi32 -limm32 -lole32 -loleaut32 ^
    -lwinmm -lgdiplus -static -s
```

`-s` 会去掉可执行文件中的符号表，静态链接下可将体积从约 1093 KB 降到约 509 KB。

## 操作

| 操作 | 鼠标 | 键盘 |
| --- | --- | --- |
| 选择格子 | 左键点击 | 方向键 / WASD |
| 填入数字 | 点击右侧数字键 | `1`–`9`（含小键盘） |
| 擦除 | 点击“擦除” | `0` / `Delete` / `Backspace` / `E` |
| 笔记模式 | 点击“笔记” | `N` / `空格` |
| 提示 | 点击“提示” | `H` |
| 撤销 | 点击“撤销” | `Ctrl+Z` / `U` |
| 暂停 | 顶部暂停按钮 | `P` / `Esc` |
| 帮助 | 顶部“帮助” | `F1` |

难度选择界面也可以直接按 `1`–`4` 选择。

## 实现说明

- **终盘生成**：使用随机化回溯，按行优先填充，候选数字每次打乱。
- **唯一解校验**：使用位掩码 + MRV（最少候选数优先）的回溯求解器，最多数到 2 个解即停止。
- **挖空**：随机顺序尝试删除提示数，只有删除后仍保持唯一解时才保留；若一轮后还能继续删除，则重新打乱顺序再挖，直到达到目标空格数。
- **专家难度**：偶尔一次挖空会停在 55 个空格，生成器会重试并取空格最多的一次，确保达到 56 个。
- **棋盘数据**：81 格一维数组，索引为 `row * 9 + col`；笔记使用 16 位位掩码，第 1–9 位对应数字 1–9。
- **撤销**：保存棋盘值、笔记、提示标记、错误数和提示数的快照。

## 文件

| 文件 | 说明 |
| --- | --- |
| `Sudoku.cpp` | 完整游戏源码 |
| `Sudoku.exe` | 已编译的游戏 |
| `build.bat` | 一键编译脚本 |
| `sudoku.ico` | 程序图标 |
| `sudoku.rc` | 图标资源描述 |
| `sudoku_icon_256.png` | 图标预览 |
| `preview.png` | 游戏截图 |

## XEGE Native 构建（macOS / Linux）

使用已解压的 XEGE 26.12 Native SDK（含原生绘制性能及 Unicode 格式化修复）、CMake 3.20+ 与 C++17 编译器。
macOS 使用 AppleClang（Intel / Apple Silicon）；Linux 使用 GCC 或 Clang、Cairo 与 X11 开发库（Debian/Ubuntu：`libcairo2-dev libx11-dev pkg-config`）。
Linux 需原生 X11 或 XWayland 图形会话；无需 Wine、MinGW 交叉工具链。

```sh
cmake -S . -B build -DEGE_SDK_DIR=/path/to/ege-26.12.0 -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/Sudoku
```

原 Windows 的 `build.bat`、图标资源和 Windows 初始化路径保留。Native 版已能完成基本数独交互，但绘制速度随设备而异，较旧 Intel Mac 上可能有明显延迟，暂不保证与 Windows 版本同等流畅。
