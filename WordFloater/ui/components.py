"""自定义显示控件集合

合并自 widgets/scroll_label.py 与原 main_window.py 内的控件类，
统一为单一组件模块，简化项目结构。
"""

import re
from PyQt5.QtWidgets import (
    QWidget, QFrame, QPushButton, QLabel, QHBoxLayout,
    QGraphicsDropShadowEffect, QSizePolicy,
)
from PyQt5.QtCore import Qt, QRect, QSize, QTimer, pyqtSignal
from PyQt5.QtGui import (
    QFont, QColor, QFontMetrics, QPainter, QBrush, QPen, QLinearGradient,
)


# ==================== 主题色 ====================

_THEME = {
    'card_bg': 'rgba(255, 255, 255, 0.88)',
    'primary': '#6366f1',
    'accent': '#8b5cf6',
    'text_primary': '#1f2937',
    'text_secondary': '#6b7280',
    'text_muted': '#9ca3af',
    'border': 'rgba(0, 0, 0, 0.08)',
}


# ==================== 毛玻璃卡片 ====================

class GlassCard(QFrame):
    """毛玻璃卡片：半透明 + 柔和阴影 + 圆角"""

    def __init__(self, parent=None):
        super().__init__(parent)
        self.setObjectName('glassCard')
        self.setStyleSheet(f"""
            QFrame#glassCard {{
                background-color: {_THEME['card_bg']};
                border-radius: 20px;
                border: 1px solid rgba(255, 255, 255, 0.5);
            }}
        """)
        shadow = QGraphicsDropShadowEffect()
        shadow.setBlurRadius(40)
        shadow.setColor(QColor(99, 102, 241, 50))
        shadow.setOffset(0, 8)
        self.setGraphicsEffect(shadow)


# ==================== 侧边栏导航按钮 ====================

class SidebarButton(QPushButton):
    """导航栏按钮：自绘激活指示条，SizePolicy 自适应"""

    def __init__(self, text='', parent=None):
        super().__init__(text, parent)
        self._active = False
        self.setCursor(Qt.PointingHandCursor)
        self.setMinimumHeight(44)
        self.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
        self.setStyleSheet(f"""
            QPushButton {{
                background: transparent;
                color: {_THEME['text_secondary']};
                border: none;
                border-radius: 12px;
                padding: 10px 16px 10px 22px;
                font-family: "Microsoft YaHei";
                font-size: 13px;
                text-align: left;
            }}
        """)

    def set_active(self, active):
        self._active = active
        self.update()

    def sizeHint(self):
        sh = super().sizeHint()
        return QSize(max(sh.width(), 180), 46)

    def paintEvent(self, event):
        painter = QPainter(self)
        painter.setRenderHint(QPainter.Antialiasing)
        rect = self.rect()

        if self._active:
            painter.setPen(Qt.NoPen)
            painter.setBrush(QColor(99, 102, 241, 35))
            painter.drawRoundedRect(rect.adjusted(2, 2, -2, -2), 12, 12)
            bar = QRect(6, 10, 4, rect.height() - 20)
            grad = QLinearGradient(bar.topLeft(), bar.bottomLeft())
            grad.setColorAt(0, QColor(_THEME['primary']))
            grad.setColorAt(1, QColor(_THEME['accent']))
            painter.setBrush(QBrush(grad))
            painter.drawRoundedRect(bar, 2, 2)
        elif self.underMouse():
            painter.setPen(Qt.NoPen)
            painter.setBrush(QColor(99, 102, 241, 18))
            painter.drawRoundedRect(rect.adjusted(2, 2, -2, -2), 12, 12)

        painter.setPen(QColor(_THEME['primary']) if self._active else QColor(_THEME['text_secondary']))
        font = QFont("Microsoft YaHei UI", 11, QFont.Bold if self._active else QFont.DemiBold)
        painter.setFont(font)
        text_rect = rect.adjusted(22, 0, -12, 0)
        painter.drawText(text_rect, Qt.AlignVCenter | Qt.AlignLeft,
                         self.fontMetrics().elidedText(self.text(), Qt.ElideRight, text_rect.width()))


# ==================== 字母格子答题控件 ====================

class LetterBoxWidget(QWidget):
    """字母格子答题控件：直接在下划线上键入字母

    - 每个字母对应一个方格，未填写显示下划线
    - 已揭示的字母作为提示，锁定不可编辑
    - 键入字母自动填入当前格并跳到下一可编辑格
    - Backspace 清除当前格并回退；←→移动光标；Enter 提交
    - 填满所有格子后按 Enter 发出 submitted 信号
    """

    submitted = pyqtSignal()

    def __init__(self, parent=None):
        super().__init__(parent)
        self.setFocusPolicy(Qt.StrongFocus)
        self.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
        self.setMinimumHeight(90)
        self._word = ''
        self._inputs = []
        self._locked = set()
        self._active = 0
        self._box = 56
        self._gap = 12

    def set_word(self, word):
        self._word = word or ''
        self._inputs = ['' for _ in self._word]
        self._locked = set()
        self._active = self._first_editable(0)
        self.setEnabled(True)
        self.update()
        if self.isEnabled():
            self.setFocus()

    def reveal_letter(self, pos):
        if 0 <= pos < len(self._word):
            self._inputs[pos] = self._word[pos].upper()
            self._locked.add(pos)
            if self._active == pos:
                self._active = self._first_editable(pos + 1)
            self.update()

    def reveal_all(self):
        for i in range(len(self._word)):
            self._inputs[i] = self._word[i].upper()
            self._locked.add(i)
        self._active = -1
        self.update()

    def clear_inputs(self):
        self._inputs = ['' for _ in self._word]
        self._locked.clear()
        self._active = self._first_editable(0)
        self.update()

    def clear_unlocked(self):
        for i in range(len(self._word)):
            if i not in self._locked:
                self._inputs[i] = ''
        self._active = self._first_editable(0)
        self.update()
        self.setFocus()

    def reset_empty(self):
        self._word = ''
        self._inputs = []
        self._locked = set()
        self._active = -1
        self.update()

    def get_text(self):
        return ''.join(self._inputs).lower()

    def is_complete(self):
        return all(self._inputs[i] for i in range(len(self._word))) if self._word else False

    def _first_editable(self, start):
        for i in range(max(start, 0), len(self._word)):
            if i not in self._locked:
                return i
        return max(0, len(self._word) - 1) if self._word else -1

    def keyPressEvent(self, event):
        if not self._word or not self.isEnabled():
            super().keyPressEvent(event)
            return
        key = event.key()
        text = event.text()

        if key in (Qt.Key_Return, Qt.Key_Enter):
            if self.is_complete():
                self.submitted.emit()
            return
        if key == Qt.Key_Backspace:
            if self._active in self._locked or self._active < 0:
                return
            if self._inputs[self._active]:
                self._inputs[self._active] = ''
            else:
                prev = self._active - 1
                while prev >= 0 and prev in self._locked:
                    prev -= 1
                if prev >= 0:
                    self._active = prev
                    self._inputs[self._active] = ''
            self.update()
            return
        if key == Qt.Key_Left:
            prev = self._active - 1
            while prev >= 0 and prev in self._locked:
                prev -= 1
            if prev >= 0:
                self._active = prev
                self.update()
            return
        if key == Qt.Key_Right:
            nxt = self._active + 1
            while nxt < len(self._word) and nxt in self._locked:
                nxt += 1
            if nxt < len(self._word):
                self._active = nxt
                self.update()
            return
        if text and text.isalpha() and len(text) == 1:
            if 0 <= self._active < len(self._word) and self._active not in self._locked:
                self._inputs[self._active] = text.upper()
                nxt = self._first_editable(self._active + 1)
                self._active = nxt
                self.update()
                if self.is_complete():
                    self.submitted.emit()
            return
        super().keyPressEvent(event)

    def mousePressEvent(self, event):
        if not self._word:
            return
        idx = self._index_at(event.pos())
        if idx >= 0 and idx not in self._locked:
            self._active = idx
            self.setFocus()
            self.update()

    def _layout_metrics(self):
        """根据当前宽度自适应格子尺寸：长单词时自动缩小，避免溢出遮挡"""
        n = len(self._word) if self._word else 1
        box = self._box
        gap = self._gap
        total = n * box + (n - 1) * gap
        avail = self.width() - 16
        if avail > 0 and total > avail:
            box = max(24, int((avail - (n - 1) * gap) / n))
            total = n * box + (n - 1) * gap
        start_x = (self.width() - total) // 2
        y = (self.height() - box) // 2
        font_size = max(14, int(box * 0.46))
        return box, total, start_x, y, font_size

    def _index_at(self, pos):
        if not self._word:
            return -1
        box, _, start_x, _, _ = self._layout_metrics()
        for i in range(len(self._word)):
            x = start_x + i * (box + self._gap)
            if x <= pos.x() <= x + box:
                return i
        return -1

    def sizeHint(self):
        n = max(len(self._word), 1)
        w = n * self._box + (n - 1) * self._gap
        return QSize(max(w, 200), self._box + 20)

    def paintEvent(self, event):
        painter = QPainter(self)
        painter.setRenderHint(QPainter.Antialiasing)
        if not self._word:
            painter.end()
            return

        box, _, start_x, y, font_size = self._layout_metrics()
        n = len(self._word)
        radius = max(6, box // 5)
        font = QFont("Consolas", font_size, QFont.Bold)
        painter.setFont(font)

        for i in range(n):
            x = start_x + i * (box + self._gap)
            rect = QRect(x, y, box, box)
            locked = i in self._locked
            active = (i == self._active and self.isEnabled() and not locked)
            val = self._inputs[i]

            if locked:
                painter.setBrush(QColor(99, 102, 241, 40))
            elif active:
                painter.setBrush(QColor(255, 255, 255, 230))
            else:
                painter.setBrush(QColor(255, 255, 255, 180))

            if active:
                painter.setPen(QPen(QColor(_THEME['primary']), 2.5))
            elif locked:
                painter.setPen(QPen(QColor(_THEME['accent']), 1.5))
            else:
                painter.setPen(QPen(QColor(_THEME['border']), 1.5))
            painter.drawRoundedRect(rect, radius, radius)

            if val:
                painter.setPen(QColor(_THEME['primary']) if locked else QColor(_THEME['text_primary']))
                painter.drawText(rect, Qt.AlignCenter, val)
            else:
                painter.setPen(QColor(_THEME['text_muted']))
                painter.drawText(rect, Qt.AlignCenter, "_")

        painter.end()


# ==================== 自绘标题栏 ====================

class TitleBar(QWidget):
    """自绘无边框窗口标题栏：可拖动 + 最小化/最大化/关闭按钮"""

    _BTN_W = 46
    _HEIGHT = 38

    def __init__(self, parent=None):
        super().__init__(parent)
        self.setFixedHeight(self._HEIGHT)
        self.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
        self._drag_pos = None
        self._parent = parent

        layout = QHBoxLayout(self)
        layout.setContentsMargins(14, 0, 0, 0)
        layout.setSpacing(0)

        self.title_label = QLabel("WordFloater")
        self.title_label.setFont(QFont("Segoe UI Semibold", 11))
        self.title_label.setStyleSheet(
            f"color: rgba(255,255,255,0.98); background: transparent;"
        )
        self.title_label.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Preferred)
        layout.addWidget(self.title_label)

        self.btn_min = self._make_btn("—")
        self.btn_min.clicked.connect(self._minimize)
        layout.addWidget(self.btn_min)

        self.btn_max = self._make_btn("▢")
        self.btn_max.clicked.connect(self._toggle_max)
        layout.addWidget(self.btn_max)

        self.btn_close = self._make_btn("✕", danger=True)
        self.btn_close.clicked.connect(self._close)
        layout.addWidget(self.btn_close)

    def _make_btn(self, text, danger=False):
        b = QPushButton(text)
        b.setFixedSize(self._BTN_W, self._HEIGHT)
        b.setCursor(Qt.PointingHandCursor)
        b.setFocusPolicy(Qt.NoFocus)
        hover_bg = "#e81123" if danger else "rgba(255,255,255,0.18)"
        b.setStyleSheet(f"""
            QPushButton {{
                background: transparent; border: none;
                color: rgba(255,255,255,0.9);
                font-size: 13px; font-family: "Segoe UI";
            }}
            QPushButton:hover {{ background: {hover_bg}; }}
        """)
        return b

    def _minimize(self):
        if self._parent:
            self._parent.showMinimized()

    def _toggle_max(self):
        if not self._parent:
            return
        if self._parent.isMaximized():
            self._parent.showNormal()
        else:
            self._parent.showMaximized()

    def _close(self):
        if self._parent:
            self._parent.close()

    def mousePressEvent(self, event):
        if event.button() == Qt.LeftButton:
            w = self.childAt(event.pos())
            if isinstance(w, QPushButton):
                return
            if self._parent and self._parent.isMaximized():
                return
            self._drag_pos = event.globalPos() - self._parent.frameGeometry().topLeft()
            event.accept()

    def mouseMoveEvent(self, event):
        if self._drag_pos is not None and event.buttons() & Qt.LeftButton:
            if self._parent:
                self._parent.move(event.globalPos() - self._drag_pos)
            event.accept()

    def mouseReleaseEvent(self, event):
        self._drag_pos = None

    def mouseDoubleClickEvent(self, event):
        if self._parent:
            self._toggle_max()


# ==================== 滚动标签 ====================
# 合并自 widgets/scroll_label.py，移除边缘渐隐效果，文字硬切边。

_SCROLL_INTERVAL_MS = 16          # ~60fps 平滑滚动
_LOOP_GAP = 60                    # 两份文本之间的循环间隔
_PAUSE_MS = 800                    # 循环首尾停顿时长


class ScrollLabel(QWidget):
    """文字超出宽度时自动水平无缝循环滚动的标签（无边缘渐隐）"""

    def __init__(self, text="", parent=None):
        super().__init__(parent)
        self._text = text or ""
        self._offset = 0.0
        self._speed = 1.0
        self._timer = QTimer(self)
        self._timer.setTimerType(Qt.PreciseTimer)
        self._timer.timeout.connect(self._tick)
        self._color = QColor("#667eea")
        self._font = QFont("Arial", 14)
        self._need_scroll = False
        self._pause_ms = 0
        self.setMinimumHeight(24)

    def setText(self, text):
        self._text = text or ""
        self._offset = 0.0
        self._pause_ms = 0
        self._timer.stop()
        self._need_scroll = False
        self.update()
        QTimer.singleShot(50, self._check_scroll)

    def text(self):
        return self._text

    def setFont(self, font):
        self._font = font
        self.update()
        QTimer.singleShot(50, self._check_scroll)

    def setStyleSheet(self, style):
        super().setStyleSheet(style)
        cm = re.search(r'color:\s*([^;]+)', style or '')
        if cm:
            try:
                self._color = QColor(cm.group(1).strip())
            except Exception:
                pass

    def setAlignment(self, a):
        pass

    def setWordWrap(self, b):
        pass

    def setTextInteractionFlags(self, f):
        pass

    def _check_scroll(self):
        if not self._text:
            self._need_scroll = False
            self._timer.stop()
            self._offset = 0.0
            self.update()
            return
        if not self.isVisible():
            self._timer.stop()
            self._need_scroll = False
            return

        fm = QFontMetrics(self._font)
        tw = fm.horizontalAdvance(self._text)
        if tw > self.width() + 2:
            self._need_scroll = True
            distance = tw + _LOOP_GAP
            target_secs = max(4.0, min(8.0, distance / 100.0))
            ticks_per_sec = 1000.0 / _SCROLL_INTERVAL_MS
            self._speed = min(3.0, distance / (target_secs * ticks_per_sec))
            if not self._timer.isActive():
                self._offset = 0.0
                self._pause_ms = _PAUSE_MS
                self._timer.start(_SCROLL_INTERVAL_MS)
        else:
            self._need_scroll = False
            self._timer.stop()
            self._offset = 0.0
            self.update()

    def _tick(self):
        if not self._text:
            return
        if self._pause_ms > 0:
            self._pause_ms -= _SCROLL_INTERVAL_MS
            self.update()
            return

        fm = QFontMetrics(self._font)
        tw = fm.horizontalAdvance(self._text)
        total = tw + _LOOP_GAP
        self._offset += self._speed
        if self._offset >= total:
            self._offset = 0.0
            self._pause_ms = _PAUSE_MS
        self.update()

    def paintEvent(self, event):
        painter = QPainter(self)
        painter.setFont(self._font)
        painter.setPen(self._color)
        fm = QFontMetrics(self._font)
        tw = fm.horizontalAdvance(self._text)
        y = (self.height() + fm.ascent() - fm.descent()) // 2

        if not self._need_scroll or tw <= self.width():
            painter.drawText(4, y, self._text)
            painter.end()
            return

        x = -int(self._offset)
        painter.drawText(x, y, self._text)
        painter.drawText(x + tw + _LOOP_GAP, y, self._text)
        painter.end()

    def resizeEvent(self, event):
        super().resizeEvent(event)
        self._check_scroll()

    def showEvent(self, event):
        super().showEvent(event)
        QTimer.singleShot(20, self._check_scroll)

    def hideEvent(self, event):
        super().hideEvent(event)
        self._timer.stop()

    def minimumSizeHint(self):
        return QSize(0, QFontMetrics(self._font).height() + 4)
