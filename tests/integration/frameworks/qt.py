import ctypes
import os
import sys
from pathlib import Path

from PySide6.QtCore import Qt, QCoreApplication
from PySide6.QtWidgets import QApplication, QTextEdit

QCoreApplication.setAttribute(Qt.ApplicationAttribute.AA_PluginApplication)
app = QApplication([])
helper = ctypes.CDLL("build/frameworks/accessory.dylib")
helper.accessory.restype = helper.ignoreMouse.restype = None
helper.accessory()
if sys.argv[1] == "chromium":
    from PySide6.QtWebEngineWidgets import QWebEngineView
    from PySide6.QtWebEngineCore import qWebEngineChromiumVersion
    print("Qt Chromium", qWebEngineChromiumVersion(), flush=True)
    widget = QWebEngineView
else:
    widget = QTextEdit
windows = []
for i in range(3):
    window = widget()
    window.setWindowOpacity(0.02)
    window.setMinimumSize(240, 160)
    window.resize(460, 320)
    window.move(100 + 40 * i, 180)
    window.setHtml("<h1>Orbit</h1>")
    window.setWindowTitle(os.environ["FIXTURE_ID"])
    window.show()
    # Qt's WindowTransparentForInput also prevents keyboard focus.
    helper.ignoreMouse()
    windows.append(window)
(Path(os.environ["FIXTURE_PROFILE"]) / "ready").touch()
app.exec()
