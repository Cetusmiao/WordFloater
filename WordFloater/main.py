"""主逻辑模块（事实上的主入口内容）

包含 MainWindowLogic（主窗口业务逻辑 Mixin），由 ui/main_window.py 的 MainWindow 继承。
启动入口在 run.py，直接实例化 MainWindow 运行，不再经由中间 main() 壳调用。
"""

import os
import random

from PyQt5.QtWidgets import (
    QMenu, QAction, QFileDialog, QMessageBox, QPushButton,
)
from PyQt5.QtCore import QPoint
from PyQt5.QtGui import QFont, QDragEnterEvent, QDropEvent

from .config import BASE_DIR
from .ui.settings_dialog import SettingsDialog
from .ui.floating_window import FloatingWindow


_THEME = {
    'primary': '#6366f1',
    'success': '#10b981',
    'danger': '#ef4444',
    'warning': '#f59e0b',
    'text_primary': '#1f2937',
    'text_secondary': '#6b7280',
    'text_muted': '#9ca3af',
    'border': 'rgba(0, 0, 0, 0.08)',
    'hover': 'rgba(99, 102, 241, 0.08)',
}


class MainWindowLogic:
    """MainWindow 业务逻辑 Mixin

    由 MainWindow 继承，方法通过 self 访问 UI 控件与状态变量。
    """

    # ---- 模式切换 ----

    def _switch_mode(self, mode):
        if self.mode == mode:
            return
        self.mode = mode
        self._update_nav_active()
        self._update_source_hint()
        self._start_current_mode()

    def _start_current_mode(self):
        if self.mode == 'spelling':
            self.stack.setCurrentIndex(0)
            self._start_spelling()
        else:
            self.stack.setCurrentIndex(1)
            self._start_quiz()

    # ==================== 拼写复习逻辑 ====================

    def _start_spelling(self):
        words = self.word_data.get_random_words(1)
        if not words:
            self.spelling_word = None
            self.spell_meaning_label.setText("📭 单词本为空")
            self.spell_meaning_label.setStyleSheet(
                f"color: {_THEME['text_muted']}; background: transparent; padding: 12px;"
            )
            self.spell_letter_box.reset_empty()
            self.spell_letter_box.setEnabled(False)
            self.spell_forgot_btn.setEnabled(False)
            self.spell_forgot_btn.show()
            self.spell_next_btn.hide()
            self.spell_feedback.setText("请在左侧选择或导入单词本")
            self.spell_feedback.setStyleSheet(f"color: {_THEME['text_muted']}; background: transparent;")
            return

        self.spelling_word = words[0]
        self.spelling_revealed = set()
        self.spelling_attempts = 0
        self.spelling_finished = False
        word, meaning = self.spelling_word

        self.spell_meaning_label.setText(meaning)
        self.spell_meaning_label.setStyleSheet(
            f"color: {_THEME['primary']}; background: transparent; padding: 12px;"
        )
        self.spell_letter_box.set_word(word)
        self.spell_forgot_btn.setEnabled(True)
        self.spell_forgot_btn.show()
        self.spell_next_btn.hide()
        self.spell_feedback.setText("")
        self.spell_feedback.setStyleSheet(f"color: {_THEME['text_secondary']}; background: transparent;")

    def _on_spell_submit(self):
        if self.spelling_finished or not self.spelling_word:
            return
        word = self.spelling_word[0]
        text = self.spell_letter_box.get_text()
        if not text:
            return
        if text.lower() == word.lower():
            self._on_spell_correct()
        else:
            self._on_spell_wrong()

    def _on_spell_correct(self):
        word = self.spelling_word[0]
        self.spelling_finished = True
        self.stat_correct += 1
        self._update_stats()
        self.spell_letter_box.reveal_all()
        self.spell_feedback.setText(f"✅ 回答正确！  {word}")
        self.spell_feedback.setStyleSheet(f"color: {_THEME['success']}; background: transparent;")
        if self.word_data.active_source == 'vocab':
            self.word_data.vocab_correct(word)
            self._refresh_vocab_count()
        self._finish_spell_word()

    def _on_spell_wrong(self):
        self.spelling_attempts += 1
        word, meaning = self.spelling_word
        if self.spelling_attempts == 1:
            # 首次错误：在格子上揭示随机位置的字母提示
            locked = self.spell_letter_box._locked
            unrevealed = [i for i in range(len(word)) if i not in locked]
            if unrevealed:
                pos = random.choice(unrevealed)
                self.spell_letter_box.reveal_letter(pos)
                self.spelling_revealed.add(pos)
            # 清空非锁定格子，让用户基于提示重新填写
            # 避免 is_complete() 残留为 True 导致后续每次输入都自动提交
            self.spell_letter_box.clear_unlocked()
            self.spell_feedback.setText("❌ 再试一次，已给出一个字母提示")
            self.spell_feedback.setStyleSheet(f"color: {_THEME['warning']}; background: transparent;")
        else:
            # 再次错误：显示完整单词并计入生词本
            self.spelling_finished = True
            self.stat_wrong += 1
            self._update_stats()
            self.spell_letter_box.reveal_all()
            if self.word_data.active_source != 'vocab':
                self.word_data.add_vocab(word, meaning)
            else:
                self.word_data.vocab_wrong(word)
            self._refresh_vocab_count()
            self.spell_feedback.setText(f"❌ 正确答案：{word}")
            self.spell_feedback.setStyleSheet(f"color: {_THEME['danger']}; background: transparent;")
            self._finish_spell_word()

    def _on_spell_forgot(self):
        if self.spelling_finished or not self.spelling_word:
            return
        self._on_spell_wrong()

    def _finish_spell_word(self):
        self.spell_letter_box.setEnabled(False)
        self.spell_forgot_btn.setEnabled(False)
        self.spell_forgot_btn.hide()
        self.spell_next_btn.show()
        self.spell_next_btn.setFocus()

    def _on_spell_next(self):
        self._start_spelling()

    # ==================== 选择做题逻辑 ====================

    def _start_quiz(self):
        words = self.word_data.get_random_words(self.settings['words_per_page'])
        if len(words) < 2:
            self.quiz_question_label.setText("📭 单词不足，需要至少 2 个")
            self.quiz_question_label.setStyleSheet(
                f"color: {_THEME['text_muted']}; background: transparent; padding: 12px;"
            )
            for b in self.quiz_option_btns:
                b.hide()
            self.quiz_feedback.setText("")
            self.quiz_next_btn.hide()
            return

        direction = random.choice(['cn_to_en', 'en_to_cn'])
        target = words[0]
        distractors = [w for w in words if w != target]
        random.shuffle(distractors)
        option_count = min(4, len(words))
        picked_distractors = distractors[:option_count - 1]
        pool = [target] + picked_distractors
        random.shuffle(pool)

        if direction == 'cn_to_en':
            question = target[1]
            options = [w[0] for w in pool]
            answer = target[0]
        else:
            question = target[0]
            options = [w[1] for w in pool]
            answer = target[1]

        self.quiz_answer = answer
        self.quiz_answer_word = target[0]
        self.quiz_answer_meaning = target[1]
        self.quiz_options = options
        self.quiz_answered = False

        prefix = "🇨🇳" if direction == 'cn_to_en' else "🇬🇧"
        self.quiz_question_label.setText(f"{prefix}  {question}")
        self.quiz_feedback.setText("")
        self.quiz_next_btn.hide()

        for i, b in enumerate(self.quiz_option_btns):
            if i < len(options):
                b.setText(f"  {'ABCD'[i]}.  {options[i]}")
                b.show()
                b.setEnabled(True)
                b.setStyleSheet(self._quiz_opt_style())
            else:
                b.hide()

    def _on_quiz_click(self, idx):
        if self.quiz_answered or idx >= len(self.quiz_options):
            return
        clicked = self.quiz_options[idx]
        answer = self.quiz_answer
        self.quiz_answered = True
        correct = (clicked == answer)

        if not correct and self.word_data.active_source != 'vocab':
            self.word_data.add_vocab(self.quiz_answer_word, self.quiz_answer_meaning)
        if self.word_data.active_source == 'vocab':
            if correct:
                self.word_data.vocab_correct(self.quiz_answer_word)
            else:
                self.word_data.vocab_wrong(self.quiz_answer_word)
        self._refresh_vocab_count()

        if correct:
            self.stat_correct += 1
            self.quiz_feedback.setText("✅ 回答正确！")
            self.quiz_feedback.setStyleSheet(f"color: {_THEME['success']}; background: transparent;")
        else:
            self.stat_wrong += 1
            self.quiz_feedback.setText(f"❌ 正确答案：{answer}")
            self.quiz_feedback.setStyleSheet(f"color: {_THEME['danger']}; background: transparent;")
        self._update_stats()

        for i, b in enumerate(self.quiz_option_btns):
            b.setEnabled(False)
            if i >= len(self.quiz_options):
                continue
            opt = self.quiz_options[i]
            if opt == answer:
                b.setStyleSheet(f"""
                    QPushButton {{
                        text-align: left; color: white;
                        background: {_THEME['success']};
                        border: 2px solid {_THEME['success']};
                        border-radius: 14px; padding: 14px 20px;
                        font-size: 15px; font-weight: bold;
                    }}
                """)
            elif i == idx:
                b.setStyleSheet(f"""
                    QPushButton {{
                        text-align: left; color: white;
                        background: {_THEME['danger']};
                        border: 2px solid {_THEME['danger']};
                        border-radius: 14px; padding: 14px 20px;
                        font-size: 15px; font-weight: bold;
                    }}
                """)
            else:
                b.setStyleSheet(self._quiz_opt_style())
        self.quiz_next_btn.show()
        self.quiz_next_btn.setFocus()

    # ==================== 单词本切换/导入 ====================

    def _show_book_menu(self):
        menu = QMenu(self)
        menu.setFont(QFont("Microsoft YaHei UI", 13))
        menu.setStyleSheet(f"""
            QMenu {{
                background: white; color: {_THEME['text_primary']};
                border: 1px solid {_THEME['border']};
                border-radius: 12px; padding: 8px; font-size: 14px;
            }}
            QMenu::item {{ padding: 10px 24px; border-radius: 8px; }}
            QMenu::item:selected {{
                background: {_THEME['hover']}; color: {_THEME['primary']};
            }}
            QMenu::separator {{ height: 1px; background: {_THEME['border']}; margin: 8px; }}
        """)

        wb_act = QAction(f"📚 内置单词本 ({len(self.word_data.builtin_wb)} 词)", self)
        wb_act.triggered.connect(lambda: self._switch_source('builtin'))
        menu.addAction(wb_act)

        vocab_act = QAction(f"📝 生词本 ({len(self.word_data.vocab)} 词)", self)
        vocab_act.triggered.connect(lambda: self._switch_source('vocab'))
        menu.addAction(vocab_act)

        ext_books = self.word_data.config.get('word_books', [])
        if ext_books:
            menu.addSeparator()
            for path in ext_books:
                abs_path = os.path.abspath(path)
                name = os.path.splitext(os.path.basename(path))[0]
                count = len(self.word_data.books.get(abs_path, []))
                act = QAction(f"📖 {name} ({count} 词)", self)
                act.triggered.connect(lambda checked, p=abs_path: self._switch_source(p))
                menu.addAction(act)

        menu.addSeparator()
        add_act = QAction("➕ 导入辞书...", self)
        add_act.triggered.connect(self._import_book_dialog)
        menu.addAction(add_act)

        btn_pos = self.book_btn.mapToGlobal(QPoint(0, 0))
        menu.exec_(QPoint(btn_pos.x(), btn_pos.y() + self.book_btn.height()))

    def _switch_source(self, source):
        self.word_data.switch_source(source)
        self._refresh_book_label()
        self._refresh_vocab_count()
        if self.floating and self.floating.isVisible():
            self.floating.on_source_changed()
        self._start_current_mode()

    def _import_book_dialog(self):
        fp, _ = QFileDialog.getOpenFileName(
            self, "选择CSV单词本", BASE_DIR, "CSV (*.csv);;所有 (*)"
        )
        if not fp:
            return
        self._import_book_path(fp)

    def _import_book_path(self, filepath):
        copy_path, count = self.word_data.add_book_and_copy(filepath)
        if count == 0:
            QMessageBox.warning(self, "⚠️", "无法解析该文件")
            return
        self._switch_source(copy_path)
        name = os.path.splitext(os.path.basename(copy_path))[0]
        QMessageBox.information(self, "📚 导入成功", f"已导入「{name}」（{count} 词）")

    def _refresh_book_label(self):
        self.book_btn.setText(f"📚  {self.word_data.get_active_book_name()}")

    def _refresh_vocab_count(self):
        self.vocab_btn.setText(f"📝  生词本 {len(self.word_data.vocab)}")

    # ==================== 悬浮窗 ====================

    def _toggle_floating(self):
        if self.floating is None:
            self.floating = FloatingWindow(self)
            self.floating.show()
            self.floating.refresh_content()
            self._apply_floating_btn_style(True)
        else:
            if self.floating.isVisible():
                self.floating.hide()
                self._apply_floating_btn_style(False)
            else:
                self.floating.show()
                self.floating.refresh_content()
                self._apply_floating_btn_style(True)

    def _apply_floating_btn_style(self, active):
        if active:
            self.floating_btn.setStyleSheet(f"""
                QPushButton {{
                    background: {_THEME['primary']}; color: white;
                    border: 1px solid {_THEME['primary']};
                    border-radius: 10px; font-size: 16px;
                }}
            """)
        else:
            self.floating_btn.setStyleSheet(f"""
                QPushButton {{
                    background: rgba(255, 255, 255, 0.6);
                    color: {_THEME['primary']};
                    border: 1px solid {_THEME['border']};
                    border-radius: 10px; font-size: 16px;
                }}
                QPushButton:hover {{
                    background: {_THEME['primary']}; color: white;
                }}
            """)

    def _on_floating_hidden(self):
        self._apply_floating_btn_style(False)

    # ==================== 设置 ====================

    def open_settings(self):
        SettingsDialog(self).exec_()

    # ==================== 拖拽导入 / 关闭 ====================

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
            self._import_book_path(filepath)
        event.acceptProposedAction()

    def closeEvent(self, event):
        if self.floating is not None:
            self.floating.close()
        super().closeEvent(event)
