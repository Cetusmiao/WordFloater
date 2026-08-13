# WordFloater_CPP — C++/WinUI 3 重构版

WordFloater（悬浮窗背单词工具）的 C++/WinUI 3 桌面重构实现，移植自原 Python/PyQt5 版本（`v2`/`main` 分支）。

> 本分支为孤儿分支 `cpp`，仅包含 C++ 实现，不含原 Python 代码。

## 技术栈

- **WinUI 3**（Windows App SDK 1.6，桌面）
- **C++/WinRT**（C++20）
- **非打包（unpackaged）** 应用：`WindowsPackageType=None` + `WindowsAppSDKSelfContained=true`，直接生成 exe，无需 MSIX 打包

## 前置环境

1. Visual Studio 2022（17.x），勾选以下工作负载/组件：
   - **使用 C++ 的桌面开发**
   - **Windows 应用程序开发**（Windows App SDK C++ 模板）
   - 单个组件：**Windows App SDK 1.x C++ 模板**、**WinUI 3** 库
2. Windows 10 1809+ / Windows 11
3. NuGet 包还原（首次打开解决方案时自动还原）：
   - `Microsoft.WindowsAppSDK` 1.6.250108002
   - `Microsoft.Windows.CppWinRT` 2.0.240111.5

## 构建

1. 用 VS 2022 打开 `WordFloater.sln`。
2. 选择配置 `Debug | x64`（推荐）或 `x86`。
3. 生成解决方案（Ctrl+Shift+B）。
4. 运行：`WordFloater_CPP\$(Platform)\$(Configuration)\WordFloater.exe`。

首次运行会在 exe 同级目录生成 `config.json`；`builtin.csv` 已随项目部署到输出目录。

## 项目结构

```
WordFloater_CPP/
├── WordFloater.sln
└── WordFloater/
    ├── WordFloater.vcxproj / .filters
    ├── pch.h / pch.cpp                  # 预编译头（WinUI/WinRT 头集合）
    ├── app.manifest                     # PerMonitorV2 / UTF-8 / 运行时依赖
    ├── App.xaml / .idl / .xaml.h/.cpp   # 应用入口
    ├── Models/Word.h                    # WordPair / VocabWord
    ├── Data/                            # 数据层（纯 C++）
    │   ├── Config.h/.cpp               # config.json + 路径（exe 同级）
    │   ├── CsvManager.h/.cpp            # CSV 解析 + 编码自动检测(UTF-8/GBK/GB18030)
    │   ├── WordData.h/.cpp              # 词库/生词本/熟练度系统
    │   └── builtin.csv                  # 5 列内置数据
    ├── Controls/LetterBox.h/.cpp        # 字母格子答题控件（程序式自绘）
    └── Views/
        ├── MainWindow.xaml / .idl / .xaml.h/.cpp   # 主窗口：侧边栏/拼写/选择题
        ├── FloatingWindow.h/.cpp         # 刷词悬浮窗（程序式 Window）
        └── SettingsDialog.h/.cpp         # 设置弹窗（程序式 ContentDialog）
```

## 功能对照（与 Python 版一致）

- **拼写复习**：字母格子键入、首错揭示一字母、再错计入生词本、熟练度 +1/-1
- **选择题（ABCD）**：中↔英双向、即时判定、答错计入生词本
- **悬浮窗**：置顶刷词、定时刷新、点击词条加入生词本、CSV 拖拽/菜单导入
- **单词本系统**：内置/生词/外部 CSV 辞书统一管理，5 列 builtin.csv 自动挪位补齐
- **设置**：刷新间隔/字体/每页数/不透明度 + 内置/生词本增删

## 已知差异与说明

- 主窗口使用 WinUI 3 自定义标题栏（`ExtendsContentIntoTitleBar`）+ 系统 caption 按钮；未完全复刻原版的无边框圆角+外阴影（WinUI 原生不支持，需 P/Invoke `dwm`，已留作后续增强）。
- 悬浮窗标题/滚动文字使用 `TextTrimming` 省略号，未实现原版 60fps 滚动跑马灯。
- CSV 导入使用 Win32 `GetOpenFileNameW`（避免 WinUI 在非打包场景下的 picker HWND 互操作限制）。
- 字母格子为程序式构建（非 XAML UserControl），更贴近原 QPainter 自绘。

## 运行时数据位置

`config.json` 与 `builtin.csv` 均放在 **exe 所在目录**（与 Python 版行为一致）。外部导入的 CSV 会被复制到该目录后加载。
