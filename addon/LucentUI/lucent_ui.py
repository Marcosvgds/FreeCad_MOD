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
Icons      bool    use the Lucent icon theme (default: True)
DarkView   bool    dark grey 3D view background with the dark appearance (default: True)
========== ======= ==================================================

Icons use FreeCAD's external icon theme (``Preferences/Bitmaps/ExternalTheme``),
which FreeCAD reads at start-up: the first activation, and later changes of
appearance or accent colour, show up in the icons after a restart. The coloured
icons are generated into ``.cache`` inside this folder, so deleting the folder also
switches the icon theme off (FreeCAD ignores a theme path that does not exist).
"""

import os
import platform
import sys

import FreeCAD as App

PARAM_PATH = "User parameter:BaseApp/Preferences/Mod/LucentUI"
ICON_THEME_PATH = "User parameter:BaseApp/Preferences/Bitmaps/ExternalTheme"
VIEW_PATH = "User parameter:BaseApp/Preferences/View"

# 3D view background used with the dark appearance (packed 0xRRGGBBAA, FreeCAD's format):
# a soft vertical gradient in the same grey family as the dark interface.
DARK_VIEW_BACKGROUND = {
    "Boolean": {"Gradient": True, "RadialGradient": False, "Simple": False, "UseBackgroundColorMid": False},
    "Unsigned Long": {"BackgroundColor": 0x2A2A2CFF, "BackgroundColor2": 0x343436FF,
                      "BackgroundColor3": 0x222224FF},
}
MAINWINDOW_PATH = "User parameter:BaseApp/Preferences/MainWindow"
STYLE_KEY = "Lucent"
MIN_QT = (6, 4)

_HERE = os.path.dirname(os.path.abspath(__file__))
_state = {"active": False, "prev": None, "startup_icons": None, "icon_search": None}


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


def _overlay_qss():
    return os.path.join(_HERE, "overlay.qss").replace("\\", "/")


def _restore_freecad_params():
    prev = _state.get("prev")
    if not prev:
        return
    mw = App.ParamGet(MAINWINDOW_PATH)
    if mw.GetString("QtStyle") == STYLE_KEY:
        mw.SetString("QtStyle", prev["QtStyle"])
    if mw.GetString("StyleSheet") == "":
        mw.SetString("StyleSheet", prev["StyleSheet"])
    if mw.GetString("OverlayActiveStyleSheet") == _overlay_qss():
        mw.SetString("OverlayActiveStyleSheet", prev.get("OverlayActiveStyleSheet", ""))
    try:
        _restore_view_background()
    except Exception as exc:
        _warn("3D view background not restored: {}".format(exc))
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
    dark = resolve_dark()
    try:
        _apply_icons(dark)
    except Exception as exc:
        _warn("icons not applied: {}".format(exc))
    try:
        _apply_view_background(dark)
    except Exception as exc:
        _warn("3D view background not applied: {}".format(exc))

    mw = App.ParamGet(MAINWINDOW_PATH)
    current_style = mw.GetString("QtStyle")
    current_sheet = mw.GetString("StyleSheet")
    current_overlay = mw.GetString("OverlayActiveStyleSheet")
    if current_overlay == _overlay_qss():
        current_overlay = params().GetString("PrevOverlayStyleSheet", "")
    leftover = current_style == STYLE_KEY
    if leftover:
        # Left over from a session that did not exit cleanly (crash / kill after FreeCAD
        # saved its settings). FreeCAD could not create the style at start-up because the
        # plugin path was not registered yet, and setting the same value again would not
        # notify it, so reset the value first. Restore targets come from the backup.
        current_style = params().GetString("PrevQtStyle", "")
        current_sheet = params().GetString("PrevStyleSheet", current_sheet)
        mw.SetString("QtStyle", "")
    _state["prev"] = {"QtStyle": current_style, "StyleSheet": current_sheet,
                      "OverlayActiveStyleSheet": current_overlay}
    params().SetString("PrevQtStyle", current_style)
    params().SetString("PrevStyleSheet", current_sheet)
    params().SetString("PrevOverlayStyleSheet", current_overlay)

    # FreeCAD reacts to these parameters itself: QtStyle -> QStyleFactory::create,
    # StyleSheet -> reload (delayed by ~100 ms).
    mw.SetString("StyleSheet", "")
    mw.SetString("OverlayActiveStyleSheet", _overlay_qss())
    mw.SetString("QtStyle", STYLE_KEY)
    _state["active"] = True

    app = QtWidgets.QApplication.instance()
    app.aboutToQuit.connect(_restore_freecad_params)
    QtCore.QTimer.singleShot(600, _apply_shell)
    try:
        app.styleHints().colorSchemeChanged.connect(lambda *_: _refresh())
    except AttributeError:  # Qt < 6.5
        pass
    for delay in (300, 1500):
        QtCore.QTimer.singleShot(delay, _fix_mdi_background)
    _log("active (Qt {}, plugin dirs: {})".format(QtCore.qVersion(), ", ".join(dirs)))


# --- Liquid Glass layout --------------------------------------------------------------------

def _apply_shell():
    try:
        import lucent_shell

        if lucent_shell.enabled():
            lucent_shell.apply()
    except Exception as exc:
        import traceback

        _warn("glass layout not applied: {}\n{}".format(exc, traceback.format_exc()))


def _refresh_shell():
    try:
        import lucent_shell

        if _state["active"] and lucent_shell.enabled():
            lucent_shell.refresh_theme()
        else:
            lucent_shell.restore()
    except Exception as exc:
        _warn("glass layout not refreshed: {}".format(exc))


def _restore_shell():
    try:
        import lucent_shell

        lucent_shell.restore()
    except Exception as exc:
        _warn("glass layout not restored: {}".format(exc))


# --- icons ---------------------------------------------------------------------------------

def resolve_dark():
    """Appearance used for the icons (same rules as the style)."""
    mode = (os.environ.get("LUCENT_APPEARANCE") or params().GetString("Appearance", "auto")).lower()
    if mode in ("dark", "light"):
        return mode == "dark"
    QtCore, QtGui, QtWidgets = _qt()
    try:
        scheme = QtGui.QGuiApplication.styleHints().colorScheme()
        if scheme == QtCore.Qt.ColorScheme.Dark:
            return True
        if scheme == QtCore.Qt.ColorScheme.Light:
            return False
    except AttributeError:  # Qt < 6.5
        pass
    return QtWidgets.QApplication.instance().palette().window().color().lightnessF() < 0.45


def _cache_root():
    root = os.path.join(_HERE, ".cache")
    try:
        os.makedirs(root, exist_ok=True)
        probe = os.path.join(root, ".write-test")
        open(probe, "w").close()
        os.remove(probe)
        return root
    except OSError:
        root = os.path.join(App.getUserAppDataDir(), "LucentUI-cache")
        os.makedirs(root, exist_ok=True)
        return root


def _apply_icons(dark):
    import lucent_icons

    group = App.ParamGet(ICON_THEME_PATH)
    if not params().GetBool("Icons", True):
        _restore_icon_params()
        return
    src = lucent_icons.template_dir(_HERE)
    if not os.path.isdir(src):
        return
    accent = params().GetString("Accent", "")
    if _state["startup_icons"] is None:
        # The theme FreeCAD loaded at start-up; it keeps reading it until restart.
        _state["startup_icons"] = group.GetString("Path", "") if group.GetBool("Enabled", False) else ""
    path = lucent_icons.build_theme(src, _cache_root(), dark, accent if accent.startswith("#") else None,
                                    keep=(_state["startup_icons"],))
    _state["icons"] = path
    _set_icon_search_path(path)

    if not params().GetBool("IconBackupDone", False):
        params().SetBool("PrevIconEnabled", group.GetBool("Enabled", False))
        params().SetBool("PrevIconPreferExternal", group.GetBool("PreferExternal", True))
        params().SetString("PrevIconPath", group.GetString("Path", ""))
        params().SetBool("IconBackupDone", True)

    changed = not group.GetBool("Enabled", False) or os.path.normpath(group.GetString("Path", "")) != os.path.normpath(path)
    group.SetBool("Enabled", True)
    group.SetBool("PreferExternal", True)
    group.SetString("Path", path)
    if changed and os.path.normpath(_state["startup_icons"] or "") != os.path.normpath(path):
        if _state["active"]:
            # Live change: toolbar and menu icons can be swapped now; icons in the tree
            # and other places follow at the next start.
            _refresh_command_icons(path)
        else:
            # Start-up with a different theme than FreeCAD loaded (first run, or the
            # appearance changed since): swap command icons once the GUI is up.
            QtCore, _, _ = _qt()
            QtCore.QTimer.singleShot(1500, lambda: _refresh_command_icons(path))
            App.Console.PrintMessage("Lucent UI: icon theme updated; icons in the model tree follow after a restart.\n")
    _log("icon theme: {}".format(path))


def _refresh_command_icons(theme_dir):
    """Re-applies icons of all FreeCAD commands (toolbars, menus) from ``theme_dir``."""
    import FreeCADGui as Gui

    _, QtGui, _ = _qt()
    count = 0
    for name in Gui.Command.listAll():
        try:
            cmd = Gui.Command.get(name)
            pixmap = cmd.getInfo().get("pixmap") or ""
        except Exception:
            continue
        base = os.path.splitext(os.path.basename(pixmap))[0]
        if not base:
            continue
        svg = os.path.join(theme_dir, base + ".svg")
        if not os.path.isfile(svg):
            continue
        icon = QtGui.QIcon(svg)
        try:
            actions = cmd.getAction()
        except Exception:
            actions = []
        for action in actions or []:
            action.setIcon(icon)
            count += 1
    _log("refreshed {} command icons".format(count))


def _set_icon_search_path(path):
    """Puts ``path`` first in Qt's "icons:" search path, for this session only.

    FreeCAD releases without the external icon theme (1.0, 1.1) look icons up by name in
    this search path, so this is what makes the theme work there; newer releases read
    ``Bitmaps/ExternalTheme`` first and are not affected. Nothing is saved: the order is
    gone when FreeCAD closes. ``path`` None removes the entry.
    """
    QtCore, _, _ = _qt()
    old = _state.get("icon_search")
    paths = [p for p in QtCore.QDir.searchPaths("icons")
             if not old or os.path.normpath(p) != os.path.normpath(old)]
    if path:
        paths.insert(0, path)
    QtCore.QDir.setSearchPaths("icons", paths)
    _state["icon_search"] = path


def _restore_icon_params():
    try:
        _set_icon_search_path(None)
    except Exception as exc:
        _warn("icon search path not restored: {}".format(exc))
    if not params().GetBool("IconBackupDone", False):
        return
    group = App.ParamGet(ICON_THEME_PATH)
    group.SetBool("Enabled", params().GetBool("PrevIconEnabled", False))
    group.SetBool("PreferExternal", params().GetBool("PrevIconPreferExternal", True))
    group.SetString("Path", params().GetString("PrevIconPath", ""))
    params().SetBool("IconBackupDone", False)
    _log("restored icon theme parameters")


# --- 3D view background ----------------------------------------------------------------------

def _view_values(group):
    """Current values of the background keys: {type: {name: value}} (missing keys absent)."""
    wanted = {name for values in DARK_VIEW_BACKGROUND.values() for name in values}
    out = {"Boolean": {}, "Unsigned Long": {}}
    for kind, name, value in group.GetContents() or []:
        if name in wanted and kind in out:
            out[kind][name] = value
    return out


def _set_view_values(group, values, remove_missing=False):
    # Colours first, then the mode, so FreeCAD redraws once with the final colours.
    for name, value in values.get("Unsigned Long", {}).items():
        group.SetUnsigned(name, int(value))
    for name, value in values.get("Boolean", {}).items():
        group.SetBool(name, bool(value))
    if remove_missing:
        for kind, remover in (("Unsigned Long", group.RemUnsigned), ("Boolean", group.RemBool)):
            for name in DARK_VIEW_BACKGROUND[kind]:
                if name not in values.get(kind, {}):
                    remover(name)


def _view_is_ours(group):
    cur = _view_values(group)
    return all(cur[k].get(n) == v for k, vals in DARK_VIEW_BACKGROUND.items() for n, v in vals.items())


def _apply_view_background(dark):
    group = App.ParamGet(VIEW_PATH)
    if dark and params().GetBool("DarkView", True):
        if not params().GetBool("ViewBackupDone", False):
            import json
            params().SetString("PrevViewBackground", json.dumps(_view_values(group)))
            params().SetBool("ViewBackupDone", True)
        if not _view_is_ours(group):
            _set_view_values(group, DARK_VIEW_BACKGROUND)
    else:
        _restore_view_background()


def _restore_view_background():
    if not params().GetBool("ViewBackupDone", False):
        return
    import json

    group = App.ParamGet(VIEW_PATH)
    # If the user picked another background meanwhile, keep theirs.
    if _view_is_ours(group):
        try:
            prev = json.loads(params().GetString("PrevViewBackground", "{}"))
        except ValueError:
            prev = {}
        _set_view_values(group, prev, remove_missing=True)
    params().SetBool("ViewBackupDone", False)
    _log("restored 3D view background")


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


def set_icons(on):
    """Use (True) or not (False) the Lucent icons; applies at the next start."""
    params().SetBool("Icons", bool(on))
    _apply_icons(resolve_dark())


def set_dark_view(on):
    """Dark grey 3D view background with the dark appearance (True) or keep yours (False)."""
    params().SetBool("DarkView", bool(on))
    _apply_view_background(resolve_dark())


def disable():
    """Turn the mod off now and on future starts (icons: at the next start)."""
    params().SetBool("Enabled", False)
    _restore_shell()
    _restore_freecad_params()
    _restore_icon_params()


def enable():
    params().SetBool("Enabled", True)
    if not _state["active"]:
        start()


def refresh():
    """Re-applies the current settings (appearance, accent, icons, 3D view background)."""
    _refresh()


def _refresh():
    # The style watches the "lucent.*" application properties and re-installs itself
    # with the new theme (asynchronously).
    _apply_settings_to_app()
    QtCore, _, _ = _qt()
    QtCore.QTimer.singleShot(250, _fix_mdi_background)
    QtCore.QTimer.singleShot(450, _refresh_shell)
    dark = resolve_dark()
    try:
        _apply_icons(dark)  # toolbar/menu icons now, the rest at the next start
    except Exception as exc:
        _warn("icons not updated: {}".format(exc))
    try:
        _apply_view_background(dark)
    except Exception as exc:
        _warn("3D view background not updated: {}".format(exc))


# --- diagnostics -------------------------------------------------------------------------

def diagnose(copy=True):
    """Returns (and copies to the clipboard) a short report for bug reports."""
    lines = []

    def add(key, value):
        lines.append("{:<22} {}".format(key + ":", value))

    try:
        QtCore, QtGui, QtWidgets = _qt()
        app = QtWidgets.QApplication.instance()
        add("Lucent UI", _addon_version())
        add("OS", "{} {} ({})".format(platform.system(), platform.release(), platform.machine()))
        add("Python", sys.version.split()[0])
        add("FreeCAD", " ".join(App.Version()[:4]))
        add("Qt (run time)", QtCore.qVersion())
        try:
            import PySide6
            add("PySide", PySide6.__version__)
        except Exception:
            add("PySide", "?")
        add("Qt platform", QtGui.QGuiApplication.platformName())
        add("Mod folder", _HERE)
        dirs = plugin_dirs()
        add("Plugin dirs", ", ".join(dirs) or "NONE for {}-{}".format(sys.platform, platform.machine()))
        for d in dirs:
            styles = os.path.join(d, "styles")
            add("  files", ", ".join(sorted(os.listdir(styles))))
        add("Style factory keys", ", ".join(QtWidgets.QStyleFactory.keys()))
        style = app.style()
        base = style.metaObject().className()
        add("Application style", "{} ({})".format(base, style.objectName() or "-"))
        mw = App.ParamGet(MAINWINDOW_PATH)
        add("QtStyle param", mw.GetString("QtStyle"))
        add("StyleSheet param", repr(mw.GetString("StyleSheet")))
        add("Active", _state["active"])
        p = params()
        add("Settings", "Enabled={} Appearance={} Accent={!r} Glass={} Blur={} Icons={} DarkView={}".format(
            p.GetBool("Enabled", True), p.GetString("Appearance", "auto"), p.GetString("Accent", ""),
            p.GetBool("GlassLayout", True), p.GetBool("Blur", True), p.GetBool("Icons", True),
            p.GetBool("DarkView", True)))
        add("Dark resolved", resolve_dark())
        g = App.ParamGet(ICON_THEME_PATH)
        path = g.GetString("Path", "")
        add("Icon theme", "{} enabled={} exists={}".format(path or "-", g.GetBool("Enabled", False),
                                                         os.path.isdir(path) if path else False))
        try:
            import lucent_shell
            sh = lucent_shell._shell
            if sh is None:
                add("Glass layout", "not created")
            else:
                gl = sh.backdrop.gl_widget()
                add("Glass layout", "active={} capsules={} 3D view={} backdrop={}".format(
                    sh.active, len(sh.capsules), gl is not None, sh.backdrop.image is not None))
        except Exception as exc:
            add("Glass layout", "error: {}".format(exc))
    except Exception as exc:
        add("diagnose error", exc)

    text = "\n".join(lines)
    if copy:
        try:
            _, _, QtWidgets = _qt()
            QtWidgets.QApplication.clipboard().setText(text)
        except Exception:
            pass
    App.Console.PrintMessage(text + "\n")
    return text


def _addon_version():
    try:
        with open(os.path.join(_HERE, "package.xml"), encoding="utf-8") as f:
            import re
            m = re.search(r"<version>([^<]+)</version>", f.read())
            return m.group(1) if m else "?"
    except OSError:
        return "?"
