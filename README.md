# WordFloater - 单词悬浮窗 🪟📖

> 让背单词像看歌词一样自然。

## 项目简介

WordFloater 是一款悬浮歌词风格的桌面单词背诵工具。它安静地浮在桌面最上层，不抢注意力，却能在你瞟一眼屏幕的瞬间完成一次单词记忆。刷腻了还能切到做题模式，用选择题检验成果，答错的单词自动归入生词本，通过熟练度系统反复巩固，直到真正掌握。

本版本采用 **WebView-like** 现代界面：无边框圆角窗口、自绘标题栏、侧滑导航栏、毛玻璃卡片，并新增了「拼写复习」模式——看中文释义直接在字母格子上敲键盘答题。

---

## 功能特性

### 拼写复习（新增）
- 看中文释义，在字母格子上直接键盘答题，下划线提示单词长度
- 键盘输入自动填格并跳格，Backspace 清除回退，←→ 移动光标，填满自动提交
- **首次错误**：揭示随机位置一个字母作为提示，清空其余格子重填
- **再次错误**：显示完整单词并计入生词本
- 生词本源走熟练度 +1/-1

### 选择做题（ABCD）
- 中↔英双向随机出题
- 点击即时判定，正确绿、错误红高亮，答错计入生词本

### 悬浮窗（仅刷词）
- 半透明置顶，定时刷新随机单词
- 点击词条加入生词本，支持 CSV 拖拽导入
- 设置统一通过主窗口侧边栏访问，悬浮窗不再显示设置按钮

### 单词本系统
- **内置单词本** / **生词本** / **外部 CSV 辞书** 三类统一管理
- 生词本带熟练度系统：新词熟练度 3，答对 -1，答错 +1，降为 0 自动删除
- 主窗口与悬浮窗共享同一数据实例，状态一致

---

## 快速开始

### 直接运行
```bash
pip install PyQt5
python run.py
```

### 打包为便携式 exe
```bash
pip install PyQt5 pyinstaller
python build.py
```
打包产物在 `dist/WordFloater.exe`，可单独拷贝运行。

---

## 项目结构

```
WordFloater-main/
├── run.py                          # 启动入口（直接实例化 MainWindow 运行）
├── build.py                        # PyInstaller 打包脚本
├── README.md                       # 项目说明
├── FEATURES.md                     # 新分支改动与新特性说明
├── LICENSE
└── WordFloater/                    # 源码包
    ├── __init__.py
    ├── main.py                     # 主逻辑（MainWindowLogic Mixin）
    ├── config.py                   # 配置与路径管理（兼容 PyInstaller）
    ├── config.example.json         # 默认配置模板
    ├── csv_manager.py              # CSV 解析（UTF-8 / GBK 自动检测）
    ├── word_data.py                # 数据层（词库管理、随机抽题、熟练度）
    ├── builtin.csv                 # 内置单词本 + 生词本数据
    └── ui/
        ├── components.py           # 自定义控件（GlassCard/SidebarButton/LetterBox/TitleBar/ScrollLabel）
        ├── main_window.py          # 主窗口显示层（UI 构建、无边框圆角阴影）
        ├── floating_window.py      # 悬浮窗（仅刷词）
        └── settings_dialog.py      # 设置弹窗
```

> 首次运行自动生成 `WordFloater/config.json`（默认配置见 `config.example.json`）。

---

## 架构说明

- **主逻辑** `WordFloater/main.py` 的 `MainWindowLogic`（Mixin）承载所有业务逻辑：出题、判定、生词本、悬浮窗管理
- **显示层** `ui/main_window.py` 的 `MainWindow` 继承 `QMainWindow` + `MainWindowLogic`，负责外观与布局
- **启动入口** `run.py` 直接实例化 `MainWindow` 运行，不再经由中间 `main()` 壳调用

---

## 外部辞书格式

CSV 文件，每两列为一组（单词 + 释义），一行可有多组：

```csv
abandon,放弃,abstract,抽象的
academic,学术的,accelerate,加速
```

支持编码：UTF-8、GBK、GB2312、GB18030。

---

## 内置数据格式 (builtin.csv)

5 列结构：

| 列 | 说明 |
|---|---|
| 第1列 | 内置单词本 - 单词 |
| 第2列 | 内置单词本 - 释义 |
| 第3列 | 生词本 - 单词 |
| 第4列 | 生词本 - 释义 |
| 第5列 | 生词本 - 熟练度（数字） |

删除任意一行后自动挪位补齐，不留空行。

---

## 依赖

- Python 3.7+
- PyQt5
- PyInstaller（仅打包时需要）
