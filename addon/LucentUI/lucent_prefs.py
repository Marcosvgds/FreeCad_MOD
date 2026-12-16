# SPDX-License-Identifier: LGPL-2.1-or-later
"""Lucent UI page in FreeCAD's preferences dialog (Edit > Preferences > Lucent UI)."""

import FreeCAD as App
import FreeCADGui as Gui

import lucent_ui

# Apple system colours (HIG), light-mode variants. "" = default (blue).
ACCENTS = [
    ("Blue", ""),
    ("Purple", "#af52de"),
    ("Pink", "#ff2d55"),
    ("Red", "#ff3b30"),
    ("Orange", "#ff9500"),
    ("Yellow", "#ffcc00"),
    ("Green", "#34c759"),
    ("Teal", "#30b0c7"),
    ("Graphite", "#8e8e93"),
    ("System", "system"),
]
APPEARANCES = [("Automatic (follow the system)", "auto"), ("Light", "light"), ("Dark", "dark")]


def _tr(text):
    return App.Qt.translate("LucentUI", text)


class LucentPreferencePage:
    """FreeCAD calls loadSettings() when the page is shown and saveSettings() on OK/Apply."""

    def __init__(self, parent=None):
        from PySide import QtCore, QtGui, QtWidgets

        self.form = QtWidgets.QWidget(parent)
        self.form.setWindowTitle(_tr("Lucent UI"))
        layout = QtWidgets.QVBoxLayout(self.form)

        general = QtWidgets.QGroupBox(_tr("Interface"))
        grid = QtWidgets.QGridLayout(general)
        self.enabled = QtWidgets.QCheckBox(_tr("Use the Lucent interface"))
        grid.addWidget(self.enabled, 0, 0, 1, 2)

        grid.addWidget(QtWidgets.QLabel(_tr("Appearance")), 1, 0)
        self.appearance = QtWidgets.QComboBox()
        for label, _value in APPEARANCES:
            self.appearance.addItem(_tr(label))
        grid.addWidget(self.appearance, 1, 1)

        grid.addWidget(QtWidgets.QLabel(_tr("Accent colour")), 2, 0)
        self.accent = QtWidgets.QComboBox()
        for label, value in ACCENTS:
            color = QtGui.QColor(value if value.startswith("#") else "#007aff")
            pix = QtGui.QPixmap(14, 14)
            pix.fill(QtCore.Qt.transparent)
            painter = QtGui.QPainter(pix)
            painter.setRenderHint(QtGui.QPainter.Antialiasing)
            painter.setPen(QtCore.Qt.NoPen)
            painter.setBrush(color)
            painter.drawEllipse(1, 1, 12, 12)
            painter.end()
            self.accent.addItem(QtGui.QIcon(pix) if value != "system" else QtGui.QIcon(), _tr(label))
        grid.addWidget(self.accent, 2, 1)
        grid.setColumnStretch(1, 1)
        layout.addWidget(general)

        extras = QtWidgets.QGroupBox(_tr("Details"))
        col = QtWidgets.QVBoxLayout(extras)
        self.glass = QtWidgets.QCheckBox(_tr("Liquid Glass layout: 3D view fills the window, panels and tools float over it"))
        self.blur = QtWidgets.QCheckBox(_tr("Frosted glass (blurs the 3D view behind the panels)"))
        self.icons = QtWidgets.QCheckBox(_tr("Lucent icons (applied fully after restarting FreeCAD)"))
        self.dark_view = QtWidgets.QCheckBox(_tr("Dark grey 3D view background with the dark appearance"))
        self.font = QtWidgets.QCheckBox(_tr("Inter font (applied after restarting FreeCAD)"))
        for w in (self.glass, self.blur, self.icons, self.dark_view, self.font):
            col.addWidget(w)
        layout.addWidget(extras)

        diag = QtWidgets.QHBoxLayout()
        self.diag_button = QtWidgets.QPushButton(_tr("Copy diagnostics"))
        self.diag_button.setToolTip(_tr("Copies a short technical report to the clipboard, to paste in a bug report."))
        self.diag_button.clicked.connect(self.copy_diagnostics)
        diag.addWidget(self.diag_button)
        diag.addStretch(1)
        layout.addLayout(diag)

        note = QtWidgets.QLabel(_tr(
            "Lucent UI only changes how FreeCAD looks. Turning it off, or deleting its folder, "
            "brings back your previous theme, icons and 3D view background."))
        note.setWordWrap(True)
        note.setEnabled(False)
        layout.addWidget(note)
        layout.addStretch(1)

    def copy_diagnostics(self):
        lucent_ui.diagnose(copy=True)
        self.diag_button.setText(_tr("Copied to the clipboard"))

    def loadSettings(self):
        p = lucent_ui.params()
        self.enabled.setChecked(p.GetBool("Enabled", True))
        mode = p.GetString("Appearance", "auto")
        self.appearance.setCurrentIndex(next((i for i, a in enumerate(APPEARANCES) if a[1] == mode), 0))
        accent = p.GetString("Accent", "")
        self.accent.setCurrentIndex(next((i for i, a in enumerate(ACCENTS) if a[1] == accent), 0))
        self.glass.setChecked(p.GetBool("GlassLayout", True))
        self.blur.setChecked(p.GetBool("Blur", True))
        self.icons.setChecked(p.GetBool("Icons", True))
        self.dark_view.setChecked(p.GetBool("DarkView", True))
        self.font.setChecked(p.GetBool("UseFont", True))

    def saveSettings(self):
        p = lucent_ui.params()
        p.SetBool("UseFont", self.font.isChecked())
        p.SetBool("GlassLayout", self.glass.isChecked())
        p.SetBool("Blur", self.blur.isChecked())
        p.SetBool("Icons", self.icons.isChecked())
        p.SetBool("DarkView", self.dark_view.isChecked())
        p.SetString("Appearance", APPEARANCES[self.appearance.currentIndex()][1])
        p.SetString("Accent", ACCENTS[self.accent.currentIndex()][1])
        if self.enabled.isChecked():
            lucent_ui.enable()
            lucent_ui.refresh()
        else:
            lucent_ui.disable()


def register():
    import os

    Gui.addIconPath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "resources"))
    Gui.addPreferencePage(LucentPreferencePage, "Lucent UI")
