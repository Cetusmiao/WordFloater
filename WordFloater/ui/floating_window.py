"""悬浮窗：仅包含随机背单词（刷词）模式

复用 WordData（存储/判断）与 ScrollLabel 组件。
书本切换、导入辞书、打开设置均委托给主窗口 MainWindow 处理，保证数据与状态一致。
"""

import os
from PyQt5.QtWidgets import (
    QMainWindow, QWidget, QVBoxLayout, QHBoxLayout,
    QLabel, QPushButton, QGraphicsDropShadowEffect,
    QMenu, QAction, QApplication,
)
from PyQt5.QtCore import QTimer, Qt, QPoint
from PyQt5.QtGui import QFont, QColor, QDragEnterEvent, QDropEvent

from ..config import COLORS
from .components import ScrollLabel


class FloatingWindow(QMainWindow):
    """半透明置顶悬浮单词窗口（仅刷词模式）"""

    def __init__(self, main_window):
        super().__init__()
        self.main = main_window
        self.word_data = main_window.word_data
        self.settings = main_window.settings  # 共享 settings dict
        self.opacity = main_window.opacity

        self.setWindowFlags(Qt.WindowStaysOnTopHint | Qt.FramelessWindowHint)
        self.setAttribute(Qt.WA_TranslucentBackground)
        self.setAcceptDrops(True)
        self.timer_interval = self.settings['refresh_interval'] * 1000
        self.resize(520, 480)
        self.setMinimumSize(400, 350)
        self._center()
        self.init_ui()
        self.start_timer()
        self.refresh_content()

    def _center(self):
        s = QApplication.desktop().screenGeometry()
        self.move((s.width() - self.width()) // 2, (s.height() - self.height()) // 3)

    def init_ui(self):
        cw = QWidget()
        self.setCentralWidget(cw)
        ml = QVBoxLayout(cw)
        ml.setContentsMargins(0, 0, 0, 0)
        ml.setSpacing(0)

        # ---- 顶栏（仅标题 + 关闭按钮，不含设置） ----
        top_bar = QWidget()
        top_bar.setFixedHeight(40)
        top_bar.setStyleSheet("background: rgba(45,55,72,0.7);")
        tl = QHBoxLayout(top_bar)
        tl.setContentsMargins(15, 5, 10, 5)

        title = QLabel("📖 随机背单词")
        title.setFont(QFont("Microsoft YaHei", 11, QFont.Bold))
        title.setStyleSheet("color:white;background:transparent;")

        close_s = ("QPushButton{background:#fc8181;color:white;border:none;border-radius:14px;}"
                   "QPushButton:hover{background:#e53e3e;}")

        close_btn = QPushButton("✕")
        close_btn.setFixedSize(30, 28)
        close_btn.setFont(QFont("Arial", 12))
        close_btn.setStyleSheet(close_s)
        close_btn.clicked.connect(self._on_close)

        tl.addWidget(title)
        tl.addStretch()
        tl.addWidget(close_btn)

        # ---- 单词区域 ----
        self.word_container = QWidget()
        self._apply_bubble_bg()
        self.word_container.setObjectName("wordBubble")
        shadow = QGraphicsDropShadowEffect()
        shadow.setBlurRadius(25)
        shadow.setColor(QColor(0, 0, 0, 60))
        shadow.setOffset(0, 4)
        self.word_container.setGraphicsEffect(shadow)

        self.word_layout = QVBoxLayout(self.word_container)
        self.word_layout.setSpacing(6)
        self.word_layout.setContentsMargins(20, 18, 20, 18)
        self.word_widgets = []
        self.current_display_words = []
        self._init_word_widgets()

        # ---- 底栏 ----
        bottom_bar = QWidget()
        bottom_bar.setStyleSheet("background: rgba(45,55,72,0.7);")
        bl = QHBoxLayout(bottom_bar)
        bl.setContentsMargins(15, 8, 15, 8)

        self.countdown_label = QLabel("⏱️ 5秒后刷新")
        self.countdown_label.setFont(QFont("Arial", 10))
        self.countdown_label.setStyleSheet("color:rgba(255,255,255,0.8);background:transparent;")

        self.book_btn = QPushButton(f"📚 {self.word_data.get_active_book_name()}")
        self.book_btn.setFont(QFont("Microsoft YaHei", 10))
        self.book_btn.setCursor(Qt.PointingHandCursor)
        self.book_btn.setStyleSheet(
            "QPushButton{color:rgba(255,255,255,0.9);background:rgba(255,255,255,0.15);"
            "border:none;border-radius:12px;padding:3px 12px;}"
            "QPushButton:hover{background:rgba(255,255,255,0.25);}"
        )
        self.book_btn.setToolTip("点击切换单词本")
        self.book_btn.clicked.connect(self._show_book_menu)

        bl.addWidget(self.countdown_label)
        bl.addStretch()
        bl.addWidget(self.book_btn)

        ml.addWidget(top_bar)
        ml.addWidget(self.word_container, 1)
        ml.addWidget(bottom_bar)
        self.setWindowOpacity(self.opacity)

    def _apply_bubble_bg(self):
        self.word_container.setStyleSheet(
            f"QWidget#wordBubble{{background:rgba(255,255,255,{int(self.opacity*220)});border-radius:18px;}}"
        )

    def _on_close(self):
        self.hide()
        self.main._on_floating_hidden()

    # ---- 底部弹出菜单 ----

    def _show_book_menu(self):
        menu = QMenu(self)
        menu.setFont(QFont("Microsoft YaHei", 13))
        menu.setStyleSheet("""
            QMenu {
                background: #2d3748; color: white;
                border: 1px solid #4a5568; border-radius: 8px;
                padding: 5px; font-size: 14px;
            }
            QMenu::item { padding: 10px 24px; border-radius: 4px; }
            QMenu::item:selected { background: #4a5568; }
            QMenu::separator { height: 1px; background: #4a5568; margin: 4px 8px; }
        """)

        wb_act = QAction(f"📚 内置单词本 ({len(self.word_data.builtin_wb)} 词)", self)
        wb_act.triggered.connect(lambda: self.main._switch_source('builtin'))
        menu.addAction(wb_act)

        vocab_act = QAction(f"📝 生词本 ({len(self.word_data.vocab)} 词)", self)
        vocab_act.triggered.connect(lambda: self.main._switch_source('vocab'))
        menu.addAction(vocab_act)

        ext_books = self.word_data.config.get('word_books', [])
        if ext_books:
            menu.addSeparator()
            for path in ext_books:
                abs_path = os.path.abspath(path)
                name = os.path.splitext(os.path.basename(path))[0]
                count = len(self.word_data.books.get(abs_path, []))
                act = QAction(f"📖 {name} ({count} 词)", self)
                act.triggered.connect(lambda checked, p=abs_path: self.main._switch_source(p))
                menu.addAction(act)

        menu.addSeparator()
        add_act = QAction("➕ 导入辞书...", self)
        add_act.triggered.connect(self.main._import_book_dialog)
        menu.addAction(add_act)

        btn_pos = self.book_btn.mapToGlobal(QPoint(0, 0))
        menu.exec_(QPoint(btn_pos.x(), btn_pos.y() - menu.sizeHint().height()))

    def _init_word_widgets(self):
        while self.word_layout.count():
            item = self.word_layout.takeAt(0)
            if item.widget():
                item.widget().deleteLater()
        self.word_widgets.clear()

        count = self.settings['words_per_page']
        fs = self.settings['font_size']

        for i in range(count):
            rw = QWidget()
            rw.setStyleSheet("background:transparent;")
            rw.setCursor(Qt.ArrowCursor)
            rw.mousePressEvent = lambda e, idx=i: self._on_row_click(idx)
            rl = QHBoxLayout(rw)
            rl.setContentsMargins(8, 4, 8, 4)
            rl.setSpacing(12)

            ml = ScrollLabel()
            ml.setFont(QFont("Arial", fs, QFont.Bold))
            ml.setStyleSheet(f"color:{COLORS['primary']};background:transparent;")

            sl = ScrollLabel()
            sl.setFont(QFont("Microsoft YaHei", max(fs - 4, 10)))
            sl.setStyleSheet(f"color:{COLORS['text_secondary']};background:transparent;")

            rl.addWidget(ml, 1)
            rl.addWidget(sl, 2)
            self.word_widgets.append((ml, sl, rw))

            self.word_layout.addWidget(rw)
            if i < count - 1:
                sep = QWidget()
                sep.setFixedHeight(1)
                sep.setStyleSheet("background:rgba(0,0,0,0.08);")
                self.word_layout.addWidget(sep)

    def _on_row_click(self, index):
        # 刷词模式：点击加入生词本
        if index < len(self.current_display_words):
            w, m = self.current_display_words[index]
            if self.word_data.active_source != 'vocab':
                self.word_data.add_vocab(w, m)
                self.main._refresh_vocab_count()

    # ---- 定时器 ----

    def start_timer(self):
        self.timer = QTimer()
        self.timer.timeout.connect(self.refresh_content)
        self.timer.start(self.timer_interval)
        self.seconds = self.timer_interval // 1000
        self.countdown = QTimer()
        self.countdown.timeout.connect(self._tick)
        self.countdown.start(1000)

    def _tick(self):
        self.seconds -= 1
        if self.seconds <= 0:
            self.seconds = self.timer_interval // 1000
        self.countdown_label.setText(f"⏱️ {self.seconds}秒后刷新")

    # ---- 刷词 ----

    def refresh_content(self):
        self.seconds = self.timer_interval // 1000
        words = self.word_data.get_random_words(self.settings['words_per_page'])
        self.current_display_words = words
        for i, (ml, sl, rw) in enumerate(self.word_widgets):
            ml.setStyleSheet(f"color:{COLORS['primary']};background:transparent;")
            sl.setStyleSheet(f"color:{COLORS['text_secondary']};background:transparent;")
            if i < len(words):
                ml.setText(words[i][0])
                sl.setText(words[i][1])
                ml.setToolTip(words[i][0])
                sl.setToolTip(words[i][1])
            else:
                ml.setText("")
                sl.setText("")
                ml.setToolTip("")
                sl.setToolTip("")

    # ---- 应用设置（由 SettingsDialog 调用） ----

    def apply_settings(self):
        self.timer_interval = self.settings['refresh_interval'] * 1000
        self.timer.setInterval(self.timer_interval)
        self.seconds = self.timer_interval // 1000
        self.opacity = self.main.opacity
        self.setWindowOpacity(self.opacity)
        self._apply_bubble_bg()
        self._init_word_widgets()
        self.refresh_content()
        self._update_book_label()

    def _update_book_label(self):
        self.book_btn.setText(f"📚 {self.word_data.get_active_book_name()}")

    def on_source_changed(self):
        self._update_book_label()
        self.refresh_content()

    # ---- 拖拽窗口 ----

    def mousePressEvent(self, event):
        if event.button() == Qt.LeftButton:
            self.dragPos = event.globalPos() - self.frameGeometry().topLeft()
            event.accept()

    def mouseMoveEvent(self, event):
        if event.buttons() & Qt.LeftButton:
            self.move(event.globalPos() - self.dragPos)
            event.accept()

    # ---- 拖拽 CSV 导入辞书 ----

    def dragEnterEvent(self, event: QDragEnterEvent):
        if event.mimeData().hasUrls():
            for url in event.mimeData().urls():
                if url.toLocalFile().lower().endswith('.csv'):
                    event.acceptProposedAction()
                    return
        event.ignore()

    def dropEvent(self, event: QDropEvent):
        for url in event.mimeData().urls():
            filepath = url.toLocalFile()
            if not filepath.lower().endswith('.csv'):
                continue
            self.main._import_book_path(filepath)
        event.acceptProposedAction()
