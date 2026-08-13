"""PyInstaller 打包入口：使用绝对导入调用 WordFloater 包

直接实例化 MainWindow（继承 MainWindowLogic）运行，不经中间 main() 壳。
"""
import sys
from PyQt5.QtWidgets import QApplication
from WordFloater.ui.main_window import MainWindow

if __name__ == '__main__':
    app = QApplication(sys.argv)
    w = MainWindow()
    w.show()
    sys.exit(app.exec_())
