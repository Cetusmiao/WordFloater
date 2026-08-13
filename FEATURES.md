# 新分支改动与新特性

本分支（`v2`）相对旧 `main` 分支的全面重构与特性变化说明。

## 一、相对旧版的改动

### 项目结构简化
- **删除** `WordFloater/widgets/` 目录，合并进 `ui/components.py`，减少模块层级
- **删除** `WordFloater/__main__.py` 与 `WordFloater/README.md`（过时重复）
- **删除** 多余的根目录 `config.json`（开发环境统一用 `WordFloater/config.json`，已 gitignore）
- **新增** `WordFloater/config.example.json` 作为默认配置模板
- `main_logic.py`（原独立逻辑文件）**合并回** `main.py`，`MainWindowLogic` 作为 Mixin 与入口同处一文件

### 启动方式重构
- 旧版：`run.py → main.main() → MainWindow`
- 新版：`run.py` 直接实例化 `MainWindow` 运行，去掉中间 `main()` 壳
- `main.py` 现为纯主逻辑模块（`MainWindowLogic`），被 `ui/main_window.py` 导入，不再反向导入 UI，无循环依赖

### 悬浮窗精简
- 移除悬浮窗顶栏的设置按钮，设置统一通过主窗口侧边栏访问
- 悬浮窗仅保留「随机刷词」功能

## 二、新特性

### 1. 拼写复习模式（核心新增）
看中文释义，直接在字母格子上敲键盘答题：
- `LetterBoxWidget` 自绘字母格子，未填显示下划线，下划线数量即单词长度
- 键盘直接输入：字母自动填入激活格并跳下一格；Backspace 清除回退；←→ 移动光标；点击格子直接激活；填满自动提交
- **首次错误 / 点击「忘记了」**：揭示随机位置一个字母作为提示，清空其余非锁定格子让用户基于提示重填
- **再次错误**：显示完整单词并计入生词本（生词本源走熟练度 -1）
- **答对**：高亮显示完整单词（生词本源走熟练度 +1）
- 修复：首错后清空非锁定格子，避免 `is_complete()` 残留为 True 导致每次输入都自动提交误判

### 2. WebView-like 现代主界面
- **无边框自绘窗口**：移除 Win32 系统标题栏，自绘 `TitleBar`（拖动移动、双击最大化/还原、最小化/最大化/关闭按钮）
- **边缘可拉伸**：`WM_NCHITTEST` 处理窗口四边/四角 resize
- **圆角 + 外阴影**：透明背景 + 圆角容器（`border-radius: 16px`）+ `QGraphicsDropShadowEffect` 紫色外阴影；最大化时自动去圆角
- **侧滑导航栏**：自绘 `SidebarButton` 激活指示条 + 文字省略截断（`elidedText`），`QSplitter` 实现侧边栏宽度可拖拽动态调整
- **毛玻璃卡片** `GlassCard`：半透明 + 柔和阴影 + 圆角
- **渐变背景**：紫蓝 → 紫 → 粉对角渐变
- 控件统一使用 `SizePolicy`，随窗口大小响应式排版，不再硬编码尺寸或用文本框定位文字

### 3. 字体美化
- 字重从 `Bold` 改为 `Semibold/DemiBold`，更柔和现代
- 字号整体上调（页面标题 26pt、释义/题目 30pt、统计数字 18pt、字母格子 26pt/56×56）
- 中文统一 `Microsoft YaHei UI`，英文标题 `Segoe UI Semibold`，等宽 `Consolas`

### 4. ScrollLabel 优化
- 自适应速度（单次循环 4~8 秒，上限 3px/帧）
- 60fps 平滑动画（`PreciseTimer` + 亚像素位移）
- 不可见时暂停计时器节省 CPU
- **移除边缘渐隐**，文字硬切边

## 三、保留的原有功能
- 刷词（悬浮窗）、ABCD 选择做题、中↔英双向出题
- 内置/生词/外部 CSV 单词本统一管理
- 熟练度系统（新词 3，答对 -1，答错 +1，降为 0 自动删除）
- CSV 拖拽导入、UTF-8/GBK 多编码支持
- 设置弹窗（刷新间隔/字体/每页数/不透明度/单词本管理）
- 主窗口与悬浮窗共享同一 `WordData` 实例，状态一致

## 四、当前项目结构

```
WordFloater-main/
├── run.py                          # 启动入口
├── build.py                        # PyInstaller 打包脚本
├── README.md / FEATURES.md / LICENSE
└── WordFloater/
    ├── main.py                     # 主逻辑（MainWindowLogic Mixin）
    ├── config.py / config.example.json
    ├── csv_manager.py / word_data.py / builtin.csv
    └── ui/
        ├── components.py           # 控件集合（GlassCard/SidebarButton/LetterBox/TitleBar/ScrollLabel）
        ├── main_window.py          # 显示层
        ├── floating_window.py      # 悬浮窗（仅刷词）
        └── settings_dialog.py      # 设置弹窗
```

## 五、运行
```bash
pip install PyQt5
python run.py
```
