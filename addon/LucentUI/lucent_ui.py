# SPDX-License-Identifier: LGPL-2.1-or-later
"""Lucent UI loader for FreeCAD.

Loads the compiled Qt style plugin shipped next to this file and makes FreeCAD use
it, without modifying any file of the FreeCAD installation:

* the plugin directory is added to Qt's library path, so
  ``QStyleFactory.create("Lucent")`` can find it;
* FreeCAD's own ``MainWindow/QtStyle`` parameter is set to ``Lucent`` (FreeCAD then
  calls ``QStyleFactory::create`` itself) and the theme stylesheet is switched off,
  because a stylesheet would paint over the style;
* the user's previous values are written back when FreeCAD quits, so deleting this
  folder always leaves FreeCAD exactly as it was.

Everything is wrapped in try/except: if the plugin cannot be loaded (unsupported
FreeCAD / Qt version, missing binary) FreeCAD starts normally with its usual theme.

Settings live in ``User parameter:BaseApp/Preferences/Mod/LucentUI``:

========== ======= ==================================================
Enabled    bool    turn the mod on/off (default: True)
Appearance string  ``auto`` (follow the OS), ``light`` or ``dark``
Accent     string  ``#RRGGBB``, ``system`` (OS accent) or empty (blue)
UseFont    bool    use the bundled Inter font (default: True, not on macOS)
========== ======= ==================================================
"""

import os
import platform
import sys

import FreeCAD as App

PARAM_PATH = "User parameter:BaseApp/Preferences/Mod/LucentUI"
MAINWINDOW_PATH = "User parameter:BaseApp/Preferences/MainWindow"
STYLE_KEY = "Lucent"
MIN_QT = (6, 4)

_HERE = os.path.dirname(os.path.abspath(__file__))
_state = {"active": False, "prev": None}


def _log(msg):
    App.Console.PrintLog("LucentUI: {}\n".format(msg))


def _warn(msg):
    App.Console.PrintWarning("LucentUI: {}\n".format(msg))


def params():
    return App.ParamGet(PARAM_PATH)


def _qt():
    from PySide import QtCore, QtGui, QtWidgets  # FreeCAD's PySide shim

    return QtCore, QtGui, QtWidgets


def _qt_version():
    QtCore, _, _ = _qt()
    parts = QtCore.qVersion().split(".")
    return int(parts[0]), int(parts[1])


def plugin_dirs():
    """Candidate directories holding ``styles/<library>`` for this platform."""
    machine = platform.machine() or "unknown"
    names = ["{}-{}".format(sys.platform, machine), sys.platform]
    base = os.path.join(_HERE, "plugins")
    dirs = [os.path.join(base, n) for n in names]
    dirs.append(base)
    return [d for d in dirs if os.path.isdir(os.path.join(d, "styles"))]


def _style_available():
    _, _, QtWidgets = _qt()
    return any(k.lower() == STYLE_KEY.lower() for k in QtWidgets.QStyleFactory.keys())


def _load_fonts():
    if sys.platform == "darwin" or not params().GetBool("UseFont", True):
        return
    _, QtGui, QtWidgets = _qt()
    font_dir = os.path.join(_HERE, "fonts")
    family = None
    for name in ("Inter-Regular.otf", "Inter-Medium.otf", "Inter-SemiBold.otf"):
        path = os.path.join(font_dir, name)
        if os.path.isfile(path):
            fid = QtGui.QFontDatabase.addApplicationFont(path)
            if fid >= 0 and family is None:
                fams = QtGui.QFontDatabase.applicationFontFamilies(fid)
                family = fams[0] if fams else None
    if family:
        app = QtWidgets.QApplication.instance()
        font = app.font()
        font.setFamily(family)
        app.setFont(font)
        _log("font set to {}".format(family))


def _apply_settings_to_app():
    _, _, QtWidgets = _qt()
    app = QtWidgets.QApplication.instance()
    p = params()
    app.setProperty("lucent.appearance", p.GetString("Appearance", "auto"))
    accent = p.GetString("Accent", "")
    app.setProperty("lucent.accent", accent if accent else None)


def _fix_mdi_background():
    """FreeCAD paints the empty document area grey when no stylesheet is active."""
    try:
        import FreeCADGui as Gui

        _, QtGui, QtWidgets = _qt()
        mw = Gui.getMainWindow()
        mdi = mw.findChild(QtWidgets.QMdiArea) if mw else None
        if mdi is not None:
            mdi.setBackground(QtGui.QBrush(QtWidgets.QApplication.palette().window().color()))
    except Exception as exc:  # pragma: no cover - cosmetic only
        _log("mdi background: {}".format(exc))


def _restore_freecad_params():
    prev = _state.get("prev")
    if not prev:
        return
    mw = App.ParamGet(MAINWINDOW_PATH)
    if mw.GetString("QtStyle") == STYLE_KEY:
        mw.SetString("QtStyle", prev["QtStyle"])
    if mw.GetString("StyleSheet") == "":
        mw.SetString("StyleSheet", prev["StyleSheet"])
    _state["active"] = False
    _log("restored FreeCAD theme parameters")


def start():
    """Entry point, called from InitGui.py. Never raises."""
    try:
        _start()
    except Exception as exc:
        _warn("not activated: {}".format(exc))


def _start():
    if not params().GetBool("Enabled", True):
        _log("disabled in preferences")
        return

    if _qt_version() < MIN_QT:
        _warn("Qt {}.{} is older than {}.{}; skipped".format(*(_qt_version() + MIN_QT)))
        return

    QtCore, _, QtWidgets = _qt()
    dirs = plugin_dirs()
    if not dirs:
        _warn("no style plugin for platform '{}-{}'".format(sys.platform, platform.machine()))
        return
    for d in dirs:
        QtCore.QCoreApplication.addLibraryPath(d)
    if not _style_available():
        _warn("style plugin found but Qt could not load it (Qt {}); skipped".format(QtCore.qVersion()))
        return

    _apply_settings_to_app()
    _load_fonts()

    mw = App.ParamGet(MAINWINDOW_PATH)
    current_style = mw.GetString("QtStyle")
    current_sheet = mw.GetString("StyleSheet")
    leftover = current_style == STYLE_KEY
    if leftover:
        # Left over from a session that did not exit cleanly (crash / kill after FreeCAD
        # saved its settings). FreeCAD could not create the style at start-up because the
        # plugin path was not registered yet, and setting the same value again would not
        # notify it, so reset the value first. Restore targets come from the backup.
        current_style = params().GetString("PrevQtStyle", "")
        current_sheet = params().GetString("PrevStyleSheet", current_sheet)
        mw.SetString("QtStyle", "")
    _state["prev"] = {"QtStyle": current_style, "StyleSheet": current_sheet}
    params().SetString("PrevQtStyle", current_style)
    params().SetString("PrevStyleSheet", current_sheet)

    # FreeCAD reacts to these parameters itself: QtStyle -> QStyleFactory::create,
    # StyleSheet -> reload (delayed by ~100 ms).
    mw.SetString("StyleSheet", "")
    mw.SetString("QtStyle", STYLE_KEY)
    _state["active"] = True

    app = QtWidgets.QApplication.instance()
    app.aboutToQuit.connect(_restore_freecad_params)
    for delay in (300, 1500):
        QtCore.QTimer.singleShot(delay, _fix_mdi_background)
    _log("active (Qt {}, plugin dirs: {})".format(QtCore.qVersion(), ", ".join(dirs)))


# --- small public API, usable from FreeCAD's Python console -----------------------------

def set_appearance(mode):
    """``"auto"``, ``"light"`` or ``"dark"``; applied immediately."""
    mode = str(mode).lower()
    if mode not in ("auto", "light", "dark"):
        raise ValueError("mode must be auto, light or dark")
    params().SetString("Appearance", mode)
    _refresh()


def set_accent(color):
    """``"#RRGGBB"``, ``"system"`` or ``""`` (Apple blue); applied immediately."""
    params().SetString("Accent", str(color))
    _refresh()


def disable():
    """Turn the mod off now and on future starts."""
    params().SetBool("Enabled", False)
    _restore_freecad_params()


def enable():
    params().SetBool("Enabled", True)
    if not _state["active"]:
        start()


def _refresh():
    # The style watches the "lucent.*" application properties and re-installs itself
    # with the new theme (asynchronously).
    _apply_settings_to_app()
    QtCore, _, _ = _qt()
    QtCore.QTimer.singleShot(250, _fix_mdi_background)
