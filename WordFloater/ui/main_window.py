"""主窗口：显示部分（UI 构建）

与 main.py 中的 MainWindowLogic（业务逻辑 Mixin）配合：
- 本文件负责窗口外观、布局、控件构建、无边框/圆角/阴影
- MainWindowLogic 负责出题、判定、生词本、悬浮窗等业务逻辑
"""

import ctypes
from ctypes import wintypes
from PyQt5.QtWidgets import (
    QMainWindow, QWidget, QVBoxLayout, QHBoxLayout, QGridLayout,
    QLabel, QPushButton, QGraphicsDropShadowEffect,
    QFileDialog, QStackedWidget, QFrame, QApplication,
    QSizePolicy, QSplitter,
)
from PyQt5.QtCore import Qt, QPoint, QRect, QSize
from PyQt5.QtGui import (
    QFont, QColor, QDragEnterEvent, QDropEvent,
    QPainter, QBrush, QPen, QLinearGradient,
)

from ..config import BASE_DIR
from ..word_data import WordData
from ..main import MainWindowLogic
from .components import GlassCard, SidebarButton, LetterBoxWidget, TitleBar


_THEME = {
    'sidebar_bg': 'rgba(255, 255, 255, 0.78)',
    'primary': '#6366f1',
    'primary_dark': '#4f46e5',
    'accent': '#8b5cf6',
    'success': '#10b981',
    'danger': '#ef4444',
    'warning': '#f59e0b',
    'text_primary': '#1f2937',
    'text_secondary': '#6b7280',
    'text_muted': '#9ca3af',
    'border': 'rgba(0, 0, 0, 0.08)',
    'gradient_1': '#667eea',
    'gradient_2': '#764ba2',
    'gradient_3': '#f093fb',
}


class MainWindow(QMainWindow, MainWindowLogic):
    """主窗口：WebView-like 单词复习应用（显示层 + 逻辑 Mixin）"""

    def __init__(self):
        super().__init__()
        self.word_data = WordData()
        cfg = self.word_data.config
        self.settings = {
            'font_size': cfg.get('font_size', 16),
            'words_per_page': cfg.get('words_per_page', 5),
            'refresh_interval': cfg.get('refresh_interval', 5),
        }
        self.opacity = cfg.get('opacity', 0.85)
        self.floating = None

        self.mode = 'spelling'
        self.spelling_word = None
        self.spelling_revealed = set()
        self.spelling_attempts = 0
        self.spelling_finished = False
        self.quiz_answer = None
        self.quiz_answer_word = ''
        self.quiz_answer_meaning = ''
        self.quiz_options = []
        self.quiz_answered = False
        self.stat_correct = 0
        self.stat_wrong = 0

        self.setWindowTitle("WordFloater")
        # 无边框 + 透明背景：实现窗口圆角与外阴影
        self.setWindowFlags(Qt.FramelessWindowHint | Qt.Window)
        self.setAttribute(Qt.WA_TranslucentBackground)
        self.resize(1120, 760)
        self.setMinimumSize(940, 640)
        self.setAcceptDrops(True)
        self._center()
        self.init_ui()
        self._start_current_mode()

    def _center(self):
        s = QApplication.desktop().screenGeometry()
        self.move((s.width() - self.width()) // 2, (s.height() - self.height()) // 2)

    def init_ui(self):
        # 外层透明，内层圆角容器承载渐变背景与外阴影
        cw = QWidget()
        self.setCentralWidget(cw)
        cw.setAttribute(Qt.WA_TranslucentBackground)
        outer = QVBoxLayout(cw)
        outer.setContentsMargins(12, 12, 12, 12)
        outer.setSpacing(0)

        self._frame = QFrame()
        self._frame.setObjectName('appFrame')
        self._frame.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Expanding)
        self._frame.setStyleSheet(f"""
            QFrame#appFrame {{
                background: qlineargradient(x1:0, y1:0, x2:1, y2:1,
                    stop:0 {_THEME['gradient_1']},
                    stop:0.5 {_THEME['gradient_2']},
                    stop:1 {_THEME['gradient_3']});
                border-radius: 16px;
                border: 1px solid rgba(255, 255, 255, 0.25);
            }}
        """)
        shadow = QGraphicsDropShadowEffect()
        shadow.setBlurRadius(36)
        shadow.setColor(QColor(76, 29, 149, 110))
        shadow.setOffset(0, 10)
        self._frame.setGraphicsEffect(shadow)
        outer.addWidget(self._frame)

        root = QVBoxLayout(self._frame)
        root.setContentsMargins(0, 0, 0, 0)
        root.setSpacing(0)

        self.title_bar = TitleBar(self)
        root.addWidget(self.title_bar)

        splitter = QSplitter(Qt.Horizontal)
        splitter.setHandleWidth(6)
        splitter.setChildrenCollapsible(False)
        splitter.setStyleSheet("""
            QSplitter::handle { background: rgba(255,255,255,0.12); }
            QSplitter::handle:hover { background: rgba(255,255,255,0.3); }
        """)
        splitter.addWidget(self._build_sidebar())
        splitter.addWidget(self._build_main_content())
        splitter.setStretchFactor(0, 0)
        splitter.setStretchFactor(1, 1)
        splitter.setSizes([300, 820])
        self._splitter = splitter
        root.addWidget(splitter, 1)

    def changeEvent(self, event):
        if event.type() == 4:  # WindowStateChange
            if self.isMaximized():
                self._frame.setStyleSheet(self._frame.styleSheet().replace('border-radius: 16px;', 'border-radius: 0px;'))
            else:
                ss = self._frame.styleSheet()
                if 'border-radius: 0px;' in ss:
                    self._frame.setStyleSheet(ss.replace('border-radius: 0px;', 'border-radius: 16px;'))
        super().changeEvent(event)

    _RESIZE_BORDER = 6

    def nativeEvent(self, eventType, message):
        if eventType == b"windows_generic_MSG":
            try:
                msg = wintypes.MSG.from_address(int(message))
            except Exception:
                return super().nativeEvent(eventType, message)
            if msg.message == 0x0084:  # WM_NCHITTEST
                x = ctypes.c_short(msg.lParam & 0xFFFF).value
                y = ctypes.c_short((msg.lParam >> 16) & 0xFFFF).value
                g = self.geometry()
                b = self._RESIZE_BORDER
                on_left = x < g.left() + b
                on_right = x > g.right() - b
                on_top = y < g.top() + b
                on_bottom = y > g.bottom() - b
                if on_top and on_left:
                    return True, 13
                if on_top and on_right:
                    return True, 14
                if on_bottom and on_left:
                    return True, 16
                if on_bottom and on_right:
                    return True, 17
                if on_left:
                    return True, 10
                if on_right:
                    return True, 11
                if on_top:
                    return True, 12
                if on_bottom:
                    return True, 15
        return super().nativeEvent(eventType, message)

    # ==================== 侧边栏 ====================

    def _build_sidebar(self):
        sidebar = QFrame()
        sidebar.setObjectName('sidebar')
        sidebar.setMinimumWidth(220)
        sidebar.setMaximumWidth(520)
        sidebar.setSizePolicy(QSizePolicy.Preferred, QSizePolicy.Expanding)
        sidebar.setStyleSheet(f"""
            QFrame#sidebar {{
                background: {_THEME['sidebar_bg']};
                border-right: 1px solid rgba(255, 255, 255, 0.3);
                border-top-left-radius: 0px;
                border-top-right-radius: 16px;
            }}
        """)
        shadow = QGraphicsDropShadowEffect()
        shadow.setBlurRadius(30)
        shadow.setColor(QColor(0, 0, 0, 25))
        shadow.setOffset(4, 0)
        sidebar.setGraphicsEffect(shadow)

        root = QVBoxLayout(sidebar)
        root.setContentsMargins(14, 18, 14, 18)
        root.setSpacing(6)

        root.addLayout(self._build_sidebar_header())
        root.addWidget(self._make_separator())

        mid_container = QWidget()
        mid_container.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Expanding)
        mid_layout = QVBoxLayout(mid_container)
        mid_layout.setContentsMargins(0, 0, 0, 0)
        mid_layout.setSpacing(6)

        mid_layout.addWidget(self._make_section_label("学习模式"))
        self.nav_spelling = SidebarButton("✏️  拼写复习")
        self.nav_spelling.clicked.connect(lambda: self._switch_mode('spelling'))
        mid_layout.addWidget(self.nav_spelling)

        self.nav_quiz = SidebarButton("📋  选择做题")
        self.nav_quiz.clicked.connect(lambda: self._switch_mode('quiz'))
        mid_layout.addWidget(self.nav_quiz)

        mid_layout.addWidget(self._make_separator())

        mid_layout.addWidget(self._make_section_label("词库"))
        self.book_btn = SidebarButton(f"📚  {self.word_data.get_active_book_name()}")
        self.book_btn.clicked.connect(self._show_book_menu)
        mid_layout.addWidget(self.book_btn)

        self.vocab_btn = SidebarButton(f"📝  生词本 {len(self.word_data.vocab)}")
        self.vocab_btn.clicked.connect(lambda: self._switch_source('vocab'))
        mid_layout.addWidget(self.vocab_btn)

        mid_layout.addStretch(1)
        root.addWidget(mid_container, 1)

        root.addWidget(self._build_stats_card())
        root.addSpacing(4)
        root.addLayout(self._build_sidebar_footer())

        self._update_nav_active()
        return sidebar

    def _build_sidebar_header(self):
        header = QHBoxLayout()
        header.setContentsMargins(4, 0, 4, 4)
        header.setSpacing(10)

        logo_icon = QLabel("📚")
        logo_icon.setFont(QFont("Segoe UI Emoji", 24))
        logo_icon.setAlignment(Qt.AlignCenter)
        logo_icon.setFixedSize(44, 44)
        logo_icon.setSizePolicy(QSizePolicy.Fixed, QSizePolicy.Fixed)
        logo_icon.setStyleSheet(
            f"background: qlineargradient(x1:0,y1:0,x2:1,y2:1,"
            f"stop:0 {_THEME['primary']}, stop:1 {_THEME['accent']});"
            f"border-radius: 14px;"
        )

        title = QLabel("WordFloater")
        title.setFont(QFont("Segoe UI Semibold", 16))
        title.setStyleSheet(f"color: {_THEME['text_primary']}; background: transparent;")
        title.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Preferred)

        header.addWidget(logo_icon)
        header.addWidget(title)
        return header

    def _make_section_label(self, text):
        lbl = QLabel(text)
        lbl.setFont(QFont("Microsoft YaHei UI", 9, QFont.DemiBold))
        lbl.setStyleSheet(
            f"color: {_THEME['text_muted']}; padding: 10px 8px 4px 8px; background: transparent;"
        )
        lbl.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
        return lbl

    def _make_separator(self):
        sep = QFrame()
        sep.setFrameShape(QFrame.HLine)
        sep.setFixedHeight(1)
        sep.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
        sep.setStyleSheet(f"background: {_THEME['border']}; border: none;")
        return sep

    def _build_stats_card(self):
        card = QFrame()
        card.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
        card.setStyleSheet(f"""
            QFrame {{
                background: rgba(99, 102, 241, 0.08);
                border-radius: 12px;
                border: 1px solid rgba(99, 102, 241, 0.15);
            }}
        """)
        layout = QVBoxLayout(card)
        layout.setContentsMargins(14, 10, 14, 10)
        layout.setSpacing(8)

        title = QLabel("今日统计")
        title.setFont(QFont("Microsoft YaHei UI", 10, QFont.Bold))
        title.setStyleSheet(f"color: {_THEME['primary']}; background: transparent;")
        title.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
        layout.addWidget(title)

        grid = QGridLayout()
        grid.setSpacing(8)
        grid.setContentsMargins(0, 0, 0, 0)

        correct_badge = self._make_stat_badge("✅", "0", _THEME['success'], 'correct')
        wrong_badge = self._make_stat_badge("❌", "0", _THEME['danger'], 'wrong')
        grid.addWidget(correct_badge, 0, 0)
        grid.addWidget(wrong_badge, 0, 1)
        grid.setColumnStretch(0, 1)
        grid.setColumnStretch(1, 1)
        layout.addLayout(grid)
        return card

    def _make_stat_badge(self, icon, value, color, kind):
        badge = QFrame()
        badge.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
        badge.setStyleSheet(
            f"QFrame {{ background: rgba(255,255,255,0.7); border-radius: 8px; }}"
        )
        layout = QHBoxLayout(badge)
        layout.setContentsMargins(6, 4, 6, 4)
        layout.setSpacing(4)

        icon_lbl = QLabel(icon)
        icon_lbl.setFont(QFont("Segoe UI Emoji", 14))
        icon_lbl.setStyleSheet("background: transparent;")
        icon_lbl.setSizePolicy(QSizePolicy.Fixed, QSizePolicy.Preferred)

        val_lbl = QLabel(value)
        val_lbl.setFont(QFont("Segoe UI Semibold", 18))
        val_lbl.setStyleSheet(f"color: {color}; background: transparent;")
        val_lbl.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Preferred)
        val_lbl.setAlignment(Qt.AlignLeft | Qt.AlignVCenter)

        if kind == 'correct':
            self._stat_correct_label = val_lbl
        else:
            self._stat_wrong_label = val_lbl

        layout.addWidget(icon_lbl)
        layout.addWidget(val_lbl)
        return badge

    def _build_sidebar_footer(self):
        footer = QHBoxLayout()
        footer.setSpacing(8)
        footer.setContentsMargins(0, 0, 0, 0)

        self.floating_btn = self._make_icon_button("🪟", _THEME['primary'])
        self.floating_btn.setToolTip("显示/隐藏悬浮窗")
        self.floating_btn.clicked.connect(self._toggle_floating)

        settings_btn = self._make_icon_button("⚙️", _THEME['text_secondary'])
        settings_btn.setToolTip("设置")
        settings_btn.clicked.connect(self.open_settings)

        footer.addWidget(self.floating_btn, 1)
        footer.addWidget(settings_btn, 1)
        return footer

    def _make_icon_button(self, icon, color):
        btn = QPushButton(icon)
        btn.setCursor(Qt.PointingHandCursor)
        btn.setMinimumHeight(40)
        btn.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
        btn.setStyleSheet(f"""
            QPushButton {{
                background: rgba(255, 255, 255, 0.6);
                color: {color};
                border: 1px solid {_THEME['border']};
                border-radius: 10px;
                font-size: 16px;
            }}
            QPushButton:hover {{
                background: {_THEME['primary']};
                color: white;
                border-color: {_THEME['primary']};
            }}
        """)
        return btn

    def _update_nav_active(self):
        self.nav_spelling.set_active(self.mode == 'spelling')
        self.nav_quiz.set_active(self.mode == 'quiz')

    def _update_stats(self):
        self._stat_correct_label.setText(str(self.stat_correct))
        self._stat_wrong_label.setText(str(self.stat_wrong))

    # ==================== 主内容区 ====================

    def _build_main_content(self):
        content = QWidget()
        content.setObjectName('mainContent')
        content.setStyleSheet("QWidget#mainContent { background: transparent; }")

        layout = QVBoxLayout(content)
        layout.setContentsMargins(24, 24, 24, 24)
        layout.setSpacing(16)

        self._build_top_bar(layout)

        self.stack = QStackedWidget()
        self.stack.setStyleSheet("background: transparent;")
        self.stack.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Expanding)
        self.stack.addWidget(self._build_spelling_panel())
        self.stack.addWidget(self._build_quiz_panel())

        layout.addWidget(self.stack, 1)
        return content

    def _build_top_bar(self, parent_layout):
        top_bar = QWidget()
        top_bar.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
        top_bar.setStyleSheet("background: transparent;")

        layout = QHBoxLayout(top_bar)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(12)

        self.page_title = QLabel("拼写复习")
        self.page_title.setFont(QFont("Segoe UI Semibold", 26))
        self.page_title.setStyleSheet("color: white; background: transparent;")
        self.page_title.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Preferred)

        self.hint_label = QLabel("💡 看中文打英文，首错给字母提示，再错计入生词本")
        self.hint_label.setFont(QFont("Microsoft YaHei UI", 10))
        self.hint_label.setStyleSheet(
            "color: rgba(255, 255, 255, 0.95); background: rgba(255,255,255,0.2);"
            "padding: 8px 16px; border-radius: 20px;"
        )
        self.hint_label.setSizePolicy(QSizePolicy.Maximum, QSizePolicy.Preferred)
        self.hint_label.setWordWrap(False)
        self.hint_label.setMaximumWidth(420)

        layout.addWidget(self.page_title)
        layout.addWidget(self.hint_label)

        parent_layout.addWidget(top_bar)

    def _update_source_hint(self):
        if self.mode == 'spelling':
            self.page_title.setText("拼写复习")
            self.hint_label.setText("💡 看中文打英文，首错给字母提示，再错计入生词本")
        else:
            self.page_title.setText("选择做题")
            self.hint_label.setText("💡 点击选项作答，答错自动计入生词本")

    # ==================== 拼写面板 ====================

    def _build_spelling_panel(self):
        card = GlassCard()
        card.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Expanding)
        lo = QVBoxLayout(card)
        lo.setContentsMargins(48, 36, 48, 36)
        lo.setSpacing(16)

        lo.addStretch(1)

        cap = QLabel("请根据释义拼写单词")
        cap.setFont(QFont("Microsoft YaHei UI", 12))
        cap.setAlignment(Qt.AlignCenter)
        cap.setStyleSheet(f"color: {_THEME['text_muted']}; background: transparent;")
        cap.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
        lo.addWidget(cap)

        self.spell_meaning_label = QLabel("")
        self.spell_meaning_label.setFont(QFont("Microsoft YaHei UI", 30, QFont.Bold))
        self.spell_meaning_label.setAlignment(Qt.AlignCenter)
        self.spell_meaning_label.setWordWrap(True)
        self.spell_meaning_label.setStyleSheet(
            f"color: {_THEME['primary']}; background: transparent; padding: 12px;"
        )
        self.spell_meaning_label.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
        self.spell_meaning_label.setMaximumHeight(110)
        lo.addWidget(self.spell_meaning_label)

        # 字母格子答题区（直接在下划线上答题，无输入框）
        self.spell_letter_box = LetterBoxWidget()
        self.spell_letter_box.submitted.connect(self._on_spell_submit)
        lo.addWidget(self.spell_letter_box)

        action_row = QHBoxLayout()
        action_row.setSpacing(12)

        self.spell_forgot_btn = QPushButton("🤔 忘记了")
        self.spell_forgot_btn.setFont(QFont("Microsoft YaHei UI", 12, QFont.DemiBold))
        self.spell_forgot_btn.setCursor(Qt.PointingHandCursor)
        self.spell_forgot_btn.setMinimumHeight(46)
        self.spell_forgot_btn.setSizePolicy(QSizePolicy.Fixed, QSizePolicy.Fixed)
        self.spell_forgot_btn.setStyleSheet(f"""
            QPushButton {{
                background: rgba(245, 158, 11, 0.12);
                color: {_THEME['warning']};
                border: 1px solid rgba(245, 158, 11, 0.3);
                border-radius: 12px; padding: 8px 24px;
            }}
            QPushButton:hover {{ background: rgba(245, 158, 11, 0.2); }}
        """)
        self.spell_forgot_btn.clicked.connect(self._on_spell_forgot)

        self.spell_next_btn = QPushButton("下一个 ➡️")
        self.spell_next_btn.setFont(QFont("Microsoft YaHei UI", 13, QFont.DemiBold))
        self.spell_next_btn.setCursor(Qt.PointingHandCursor)
        self.spell_next_btn.setDefault(True)
        self.spell_next_btn.setMinimumHeight(46)
        self.spell_next_btn.setSizePolicy(QSizePolicy.Fixed, QSizePolicy.Fixed)
        self.spell_next_btn.setStyleSheet(f"""
            QPushButton {{
                background: qlineargradient(x1:0,y1:0,x2:1,y2:0,
                    stop:0 {_THEME['success']}, stop:1 #059669);
                color: white; border: none; border-radius: 12px; padding: 8px 28px;
            }}
            QPushButton:hover {{
                background: qlineargradient(x1:0,y1:0,x2:1,y2:0,
                    stop:0 #059669, stop:1 {_THEME['success']});
            }}
        """)
        self.spell_next_btn.clicked.connect(self._on_spell_next)
        self.spell_next_btn.hide()

        action_row.addStretch(1)
        action_row.addWidget(self.spell_forgot_btn)
        action_row.addWidget(self.spell_next_btn)
        action_row.addStretch(1)
        lo.addLayout(action_row)

        self.spell_feedback = QLabel("")
        self.spell_feedback.setFont(QFont("Microsoft YaHei UI", 14, QFont.DemiBold))
        self.spell_feedback.setAlignment(Qt.AlignCenter)
        self.spell_feedback.setStyleSheet(f"color: {_THEME['text_secondary']}; background: transparent;")
        self.spell_feedback.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
        lo.addWidget(self.spell_feedback)

        lo.addStretch(1)
        return card

    # ==================== 选择题面板 ====================

    def _build_quiz_panel(self):
        card = GlassCard()
        card.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Expanding)
        lo = QVBoxLayout(card)
        lo.setContentsMargins(48, 36, 48, 36)
        lo.setSpacing(14)

        lo.addStretch(1)

        self.quiz_question_label = QLabel("")
        self.quiz_question_label.setFont(QFont("Microsoft YaHei UI", 30, QFont.Bold))
        self.quiz_question_label.setAlignment(Qt.AlignCenter)
        self.quiz_question_label.setWordWrap(True)
        self.quiz_question_label.setStyleSheet(
            f"color: {_THEME['primary']}; background: transparent; padding: 12px;"
        )
        self.quiz_question_label.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
        lo.addWidget(self.quiz_question_label)

        lo.addSpacing(8)

        self.quiz_option_btns = []
        for i in range(4):
            b = QPushButton()
            b.setFont(QFont("Microsoft YaHei UI", 15))
            b.setCursor(Qt.PointingHandCursor)
            b.setMinimumHeight(56)
            b.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
            b.setStyleSheet(self._quiz_opt_style())
            b.clicked.connect(lambda _=False, idx=i: self._on_quiz_click(idx))
            self.quiz_option_btns.append(b)
            lo.addWidget(b)

        self.quiz_feedback = QLabel("")
        self.quiz_feedback.setFont(QFont("Microsoft YaHei UI", 14, QFont.DemiBold))
        self.quiz_feedback.setAlignment(Qt.AlignCenter)
        self.quiz_feedback.setStyleSheet(f"color: {_THEME['text_secondary']}; background: transparent;")
        self.quiz_feedback.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
        lo.addWidget(self.quiz_feedback)

        next_row = QHBoxLayout()
        next_row.addStretch()
        self.quiz_next_btn = QPushButton("下一题 ➡️")
        self.quiz_next_btn.setFont(QFont("Microsoft YaHei UI", 13, QFont.DemiBold))
        self.quiz_next_btn.setCursor(Qt.PointingHandCursor)
        self.quiz_next_btn.setDefault(True)
        self.quiz_next_btn.setMinimumHeight(46)
        self.quiz_next_btn.setSizePolicy(QSizePolicy.Fixed, QSizePolicy.Fixed)
        self.quiz_next_btn.setStyleSheet(f"""
            QPushButton {{
                background: qlineargradient(x1:0,y1:0,x2:1,y2:0,
                    stop:0 {_THEME['success']}, stop:1 #059669);
                color: white; border: none; border-radius: 12px; padding: 8px 28px;
            }}
            QPushButton:hover {{
                background: qlineargradient(x1:0,y1:0,x2:1,y2:0,
                    stop:0 #059669, stop:1 {_THEME['success']});
            }}
        """)
        self.quiz_next_btn.clicked.connect(self._start_quiz)
        self.quiz_next_btn.hide()
        next_row.addWidget(self.quiz_next_btn)
        next_row.addStretch()
        lo.addLayout(next_row)

        lo.addStretch(1)
        return card

    def _quiz_opt_style(self):
        return f"""
            QPushButton {{
                text-align: left;
                color: {_THEME['text_primary']};
                background: white;
                border: 2px solid {_THEME['border']};
                border-radius: 14px;
                padding: 14px 20px;
                font-size: 15px;
            }}
            QPushButton:hover {{
                border-color: {_THEME['primary']};
                background: rgba(99, 102, 241, 0.04);
            }}
            QPushButton:disabled {{
                color: {_THEME['text_muted']};
                background: #f9fafb;
            }}
        """
