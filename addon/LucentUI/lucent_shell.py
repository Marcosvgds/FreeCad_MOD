# SPDX-License-Identifier: LGPL-2.1-or-later
"""Lucent "Liquid Glass" shell for FreeCAD.

Turns the main window into the approved layout: the 3D view fills the window and
everything else floats over it on glass:

* a sidebar (workbench switcher + FreeCAD's own model tree and property view),
* capsule toolbars built from the active workbench's toolbars,
* a bottom view bar (fit, standard views, draw style ...),
* a status chip mirroring the status bar,
* a menu button giving access to the whole menu bar.

Nothing FreeCAD saves is changed:
* toolbars keep their visibility (FreeCAD stores it per workbench); they are only
  collapsed to zero size and their actions are shown in the capsules;
* the model panel's content is moved into the sidebar and put back, and the menu bar,
  status bar and document tabs shown again, before FreeCAD saves its window layout
  when it closes (and whenever the shell is turned off).

The glass is real frosted glass where it covers the 3D view: a blurred copy of the
view is painted behind each panel, refreshed when the view redraws (throttled).
"""

import sys
import time

import FreeCAD as App
import FreeCADGui as Gui
from PySide import QtCore, QtGui, QtWidgets

try:  # Qt 6: QOpenGLWidget lives in its own module
    from PySide6.QtOpenGLWidgets import QOpenGLWidget
except ImportError:  # pragma: no cover - Qt 5 builds of FreeCAD
    QOpenGLWidget = getattr(QtWidgets, "QOpenGLWidget", None)

MARGIN = 10          # gap between window edge and panels
SHADOW = 14          # room around a glass shape for its shadow
SIDEBAR_W = 286
CAPSULE_H = 44
BUTTON = 36
EXCLUDED_TOOLBARS = {"File", "Edit", "Clipboard", "Workbench", "Macro", "View", "Individual Views",
                     "Structure", "Help", "Navigation"}
VIEW_TOOLBARS = ("View", "Individual Views")
NAVICUBE_CLEARANCE = 150   # keep the top-right corner free for FreeCAD's navigation cube

_shell = None


def _log(msg):
    App.Console.PrintLog("LucentUI shell: {}\n".format(msg))


def is_dark():
    try:
        import lucent_ui
        return lucent_ui.resolve_dark()
    except Exception:
        return QtWidgets.QApplication.palette().window().color().lightnessF() < 0.45


# ------------------------------------------------------------------------------ backdrop
class Backdrop(QtCore.QObject):
    """Keeps a blurred copy of the active 3D view, in main-window coordinates."""

    changed = QtCore.Signal()
    SCALE = 10  # down-sampling factor; bilinear up-sampling of the small image = blur

    def __init__(self, mw):
        super().__init__(mw)
        self.mw = mw
        self.image = None          # small blurred QImage
        self.rect = QtCore.QRect() # area it covers, main-window coordinates
        self._gl = None
        self._grabbing = False
        self._timer = QtCore.QTimer(self)
        self._timer.setSingleShot(True)
        self._timer.timeout.connect(self.refresh)
        self._last = 0.0
        self.enabled = App.ParamGet("User parameter:BaseApp/Preferences/Mod/LucentUI").GetBool("Blur", True)

    def gl_widget(self):
        mdi = self.mw.findChild(QtWidgets.QMdiArea)
        sub = mdi.activeSubWindow() if mdi else None
        if sub is None and mdi and mdi.subWindowList():
            sub = mdi.subWindowList()[0]
        if sub is None:
            return None
        if QOpenGLWidget is None:
            return None
        gls = [w for w in sub.findChildren(QOpenGLWidget) if w.isVisible()]
        return gls[0] if gls else None

    def track(self):
        gl = self.gl_widget()
        if gl is self._gl:
            return
        if self._gl is not None:
            try:
                self._gl.removeEventFilter(self)
            except RuntimeError:
                pass
        self._gl = gl
        if gl is not None:
            gl.installEventFilter(self)
        self.schedule(30)

    def eventFilter(self, obj, event):
        if not self._grabbing and event.type() in (QtCore.QEvent.Paint, QtCore.QEvent.UpdateRequest,
                                                    QtCore.QEvent.Resize):
            self.schedule()
        return False

    def schedule(self, ms=None):
        if not self.enabled:
            return
        if ms is None:
            # at most ~8 refreshes per second while the view keeps changing
            ms = max(30, int(120 - (time.time() - self._last) * 1000))
        if not self._timer.isActive():
            self._timer.start(ms)

    def refresh(self):
        gl = self._gl
        try:
            visible = gl is not None and gl.isVisible()
        except RuntimeError:
            gl, visible, self._gl = None, False, None
        if not visible:
            if self.image is not None:
                self.image = None
                self.changed.emit()
            return
        self._grabbing = True
        try:
            img = gl.grabFramebuffer()
        except RuntimeError:  # the view was closed
            self._gl = None
            return
        finally:
            self._grabbing = False
        self._last = time.time()
        if img.isNull():
            return
        dpr = img.devicePixelRatio() or 1.0
        w = max(8, int(img.width() / dpr / self.SCALE))
        h = max(8, int(img.height() / dpr / self.SCALE))
        small = img.scaled(w * 3, h * 3, QtCore.Qt.IgnoreAspectRatio, QtCore.Qt.SmoothTransformation)
        small = small.scaled(w, h, QtCore.Qt.IgnoreAspectRatio, QtCore.Qt.SmoothTransformation)
        self.image = small
        top_left = gl.mapTo(self.mw, QtCore.QPoint(0, 0))
        self.rect = QtCore.QRect(top_left, gl.size())
        self.changed.emit()


# ------------------------------------------------------------------------------ glass
def glass_colors(dark):
    if dark:
        return dict(tint=QtGui.QColor(34, 34, 40, 150), tint_flat=QtGui.QColor(38, 38, 44, 236),
                    border=QtGui.QColor(255, 255, 255, 34), rim=QtGui.QColor(255, 255, 255, 44),
                    shadow=QtGui.QColor(0, 0, 0, 70), text=QtGui.QColor(245, 245, 247),
                    secondary=QtGui.QColor(161, 161, 166), hover=QtGui.QColor(255, 255, 255, 30),
                    on=QtGui.QColor(10, 132, 255, 70), on_text=QtGui.QColor(64, 156, 255))
    return dict(tint=QtGui.QColor(255, 255, 255, 150), tint_flat=QtGui.QColor(250, 250, 252, 238),
                border=QtGui.QColor(255, 255, 255, 200), rim=QtGui.QColor(255, 255, 255, 240),
                shadow=QtGui.QColor(15, 23, 42, 34), text=QtGui.QColor(29, 29, 31),
                secondary=QtGui.QColor(110, 110, 115), hover=QtGui.QColor(0, 0, 0, 16),
                on=QtGui.QColor(0, 122, 255, 40), on_text=QtGui.QColor(0, 122, 255))


def paint_glass(painter, widget, shape, radius, backdrop, dark):
    """Paints a glass shape (QRectF in widget coordinates) with shadow and frosted backdrop."""
    c = glass_colors(dark)
    painter.save()
    painter.setRenderHint(QtGui.QPainter.Antialiasing, True)
    painter.setRenderHint(QtGui.QPainter.SmoothPixmapTransform, True)

    # soft shadow: a few expanding translucent layers
    painter.setPen(QtCore.Qt.NoPen)
    for i, alpha in enumerate((0.55, 0.35, 0.2, 0.1)):
        col = QtGui.QColor(c["shadow"])
        col.setAlphaF(col.alphaF() * alpha)
        painter.setBrush(col)
        grow = 2 + i * 3
        painter.drawRoundedRect(shape.adjusted(-grow, -grow + 3 + i, grow, grow + 4 + i * 2), radius + grow, radius + grow)

    path = QtGui.QPainterPath()
    path.addRoundedRect(shape, radius, radius)
    painter.setClipPath(path)

    covered = False
    if backdrop is not None and backdrop.image is not None:
        origin = widget.mapTo(backdrop.mw, QtCore.QPoint(0, 0))
        shape_mw = shape.translated(origin.x(), origin.y())
        inter = shape_mw.intersected(QtCore.QRectF(backdrop.rect))
        if not inter.isEmpty():
            sx = backdrop.image.width() / float(backdrop.rect.width())
            sy = backdrop.image.height() / float(backdrop.rect.height())
            src = QtCore.QRectF((inter.x() - backdrop.rect.x()) * sx, (inter.y() - backdrop.rect.y()) * sy,
                                inter.width() * sx, inter.height() * sy)
            painter.drawImage(inter.translated(-origin.x(), -origin.y()), backdrop.image, src)
            covered = inter.width() * inter.height() > 0.6 * shape.width() * shape.height()
    painter.fillRect(shape, c["tint"] if covered else c["tint_flat"])

    painter.setClipping(False)
    painter.setBrush(QtCore.Qt.NoBrush)
    painter.setPen(QtGui.QPen(c["border"], 1.0))
    painter.drawRoundedRect(shape.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius)
    grad = QtGui.QLinearGradient(shape.topLeft(), shape.bottomLeft())
    grad.setColorAt(0.0, c["rim"])
    rim_end = QtGui.QColor(c["rim"])
    rim_end.setAlpha(0)
    grad.setColorAt(min(1.0, 28.0 / max(1.0, shape.height())), rim_end)
    painter.setPen(QtGui.QPen(QtGui.QBrush(grad), 1.0))
    painter.drawRoundedRect(shape.adjusted(1.5, 1.5, -1.5, -1.5), radius - 1, radius - 1)
    painter.restore()


class GlassPanel(QtWidgets.QWidget):
    """A floating glass card. Its content goes into self.body (a QWidget with a layout)."""

    def __init__(self, parent, backdrop, radius=24, padding=12, name="LucentGlass"):
        super().__init__(parent)
        self.setObjectName(name)
        self.backdrop = backdrop
        self.radius = radius
        self.setAttribute(QtCore.Qt.WA_TranslucentBackground, True)
        self.setAutoFillBackground(False)
        outer = QtWidgets.QVBoxLayout(self)
        outer.setContentsMargins(SHADOW + padding, SHADOW + padding, SHADOW + padding, SHADOW + padding)
        outer.setSpacing(0)
        self.body = QtWidgets.QWidget(self)
        self.body.setAttribute(QtCore.Qt.WA_TranslucentBackground, True)
        outer.addWidget(self.body)
        backdrop.changed.connect(self.update)

    def glass_rect(self):
        return QtCore.QRectF(self.rect()).adjusted(SHADOW, SHADOW, -SHADOW, -SHADOW)

    def place(self, rect):
        """rect: the visible glass shape, in parent coordinates."""
        self.setGeometry(rect.adjusted(-SHADOW, -SHADOW, SHADOW, SHADOW))

    def paintEvent(self, event):
        p = QtGui.QPainter(self)
        paint_glass(p, self, self.glass_rect(), self.radius, self.backdrop, is_dark())
        p.end()


# ------------------------------------------------------------------------------ capsules
class CapsuleButton(QtWidgets.QToolButton):
    def __init__(self, action, parent):
        super().__init__(parent)
        self.setDefaultAction(action)
        self.setAutoRaise(True)
        self.setIconSize(QtCore.QSize(20, 20))
        self.setFixedSize(BUTTON + 2, BUTTON)
        self.setToolButtonStyle(QtCore.Qt.ToolButtonIconOnly)
        if action.menu() is not None:
            self.setPopupMode(QtWidgets.QToolButton.MenuButtonPopup)
            self.setFixedSize(BUTTON + 14, BUTTON)


class Capsule(GlassPanel):
    def __init__(self, parent, backdrop, name="LucentCapsule"):
        super().__init__(parent, backdrop, radius=CAPSULE_H // 2, padding=4, name=name)
        self.row = QtWidgets.QHBoxLayout(self.body)
        self.row.setContentsMargins(0, 0, 0, 0)
        self.row.setSpacing(2)
        self.buttons = []
        self.more = None

    def add_action(self, action):
        b = CapsuleButton(action, self.body)
        self.row.addWidget(b)
        self.buttons.append(b)
        return b

    def set_visible_count(self, n):
        """Shows the first n buttons; the others go into a trailing overflow menu."""
        n = max(1, min(n, len(self.buttons)))
        for i, b in enumerate(self.buttons):
            b.setVisible(i < n)
        hidden = self.buttons[n:]
        if hidden and self.more is None:
            self.more = QtWidgets.QToolButton(self.body)
            self.more.setAutoRaise(True)
            self.more.setPopupMode(QtWidgets.QToolButton.InstantPopup)
            self.more.setArrowType(QtCore.Qt.RightArrow)
            self.more.setFixedSize(26, BUTTON)
            self.more.setToolTip("More")
            self.more.setMenu(QtWidgets.QMenu(self.more))
            self.row.addWidget(self.more)
        if self.more is not None:
            menu = self.more.menu()
            menu.clear()
            for b in hidden:
                menu.addAction(b.defaultAction())
            self.more.setVisible(bool(hidden))
        self.body.adjustSize()

    def visible_count(self):
        return sum(1 for b in self.buttons if not b.isHidden())

    def width_for(self, n):
        n = max(1, min(n, len(self.buttons)))
        w = sum(b.width() for b in self.buttons[:n]) + 2 * max(0, n - 1)
        if n < len(self.buttons):
            w += 26 + 2
        return w + 8

    def add_widget(self, w):
        self.row.addWidget(w)
        return w

    def glass_size(self):
        hint = self.body.sizeHint()
        return QtCore.QSize(hint.width() + 8, CAPSULE_H)


# ------------------------------------------------------------------------------ ghosting
class Ghost(QtCore.QObject):
    """Makes FreeCAD widgets invisible without changing their visibility or geometry
    (which FreeCAD would save): paint events are swallowed and the mouse passes through."""

    def __init__(self, parent):
        super().__init__(parent)
        self.widgets = {}

    def eventFilter(self, obj, event):
        return event.type() == QtCore.QEvent.Paint

    def add(self, root):
        for w in [root] + root.findChildren(QtWidgets.QWidget):
            if w in self.widgets:
                continue
            self.widgets[w] = w.testAttribute(QtCore.Qt.WA_TransparentForMouseEvents)
            w.installEventFilter(self)
            w.setAttribute(QtCore.Qt.WA_TransparentForMouseEvents, True)
            w.update()

    def clear(self):
        for w, mouse in self.widgets.items():
            try:
                w.removeEventFilter(self)
                w.setAttribute(QtCore.Qt.WA_TransparentForMouseEvents, mouse)
                w.update()
            except RuntimeError:
                pass
        self.widgets = {}


# ------------------------------------------------------------------------------ task glass
class TaskGlass(QtCore.QObject):
    """Paints a glass card behind the content of FreeCAD's task overlay panel."""

    def __init__(self, shell):
        super().__init__(shell)
        self.shell = shell
        self.tab = None
        shell.backdrop.changed.connect(self.repaint)

    def attach(self, tab):
        if tab is self.tab:
            return
        self.detach()
        self.tab = tab
        tab.installEventFilter(self)
        tab.update()

    def detach(self):
        if self.tab is not None:
            try:
                self.tab.removeEventFilter(self)
                self.tab.update()
            except RuntimeError:
                pass
        self.tab = None

    def repaint(self):
        if self.tab is not None:
            try:
                self.tab.update()
            except RuntimeError:
                self.tab = None

    def content_rect(self):
        """Union of what the task panel really shows: task boxes and the OK/Cancel row."""
        tv = self.shell.task_view
        if tv is None or not tv.isVisible():
            return None
        rect = QtCore.QRect()
        for w in tv.findChildren(QtWidgets.QWidget):
            if w.inherits("QSint::ActionGroup") or isinstance(w, QtWidgets.QDialogButtonBox):
                if w.isVisible() and w.width() > 20 and w.height() > 4:
                    rect = rect.united(QtCore.QRect(w.mapTo(self.tab, QtCore.QPoint(0, 0)), w.size()))
        if rect.isEmpty():
            return None
        return QtCore.QRectF(rect.adjusted(-10, -10, 10, 12)).intersected(
            QtCore.QRectF(self.tab.rect()).adjusted(2, 2, -2, -2))

    def eventFilter(self, obj, event):
        if obj is self.tab and event.type() == QtCore.QEvent.Paint:
            rect = self.content_rect()
            if rect is not None:
                p = QtGui.QPainter(obj)
                paint_glass(p, obj, rect, 22, self.shell.backdrop, is_dark())
                p.end()
        return False


# ------------------------------------------------------------------------------ the shell
class Shell(QtCore.QObject):
    def __init__(self):
        super().__init__()
        self.mw = Gui.getMainWindow()
        self.active = False
        self.backdrop = Backdrop(self.mw)
        self.saved = {}
        self.capsules = []
        self.signature = None
        self.ghost = Ghost(self)
        self.timer = QtCore.QTimer(self)
        self.timer.setInterval(700)
        self.timer.timeout.connect(self.poll)

    # -- apply / restore ------------------------------------------------------------------
    def apply(self):
        if self.active:
            return
        mw = self.mw
        self.active = True
        self.saved = {"toolbars": {}, "menubar": mw.menuBar().isVisible(),
                      "statusbar": mw.statusBar().maximumHeight()}

        if sys.platform != "darwin":
            mw.menuBar().setVisible(False)
        mw.statusBar().setMaximumHeight(0)
        self.collapse_toolbars()
        self.mdi_tabs(False)

        # sidebar with FreeCAD's own model panel
        self.sidebar = GlassPanel(mw, self.backdrop, radius=26, padding=10, name="LucentSidebar")
        col = QtWidgets.QVBoxLayout(self.sidebar.body)
        col.setContentsMargins(0, 0, 0, 0)
        col.setSpacing(10)
        col.addWidget(self.make_workbench_button())
        self.model_dock = None
        self.combo = None
        self.combo_split = None
        for dock in mw.findChildren(QtWidgets.QDockWidget):
            inner = dock.widget()
            if inner is not None and inner.metaObject().className() == "Gui::DockWnd::ComboView":
                self.model_dock, self.combo = dock, inner
                break
        if self.combo is not None:
            splits = self.combo.findChildren(QtWidgets.QSplitter, options=QtCore.Qt.FindDirectChildrenOnly)
            self.combo_split = splits[0] if splits else None
        if self.combo_split is not None:
            # FreeCAD finds the model panel through the dock's widget (the ComboView), so the
            # ComboView stays in its dock; only its tree/property splitter moves here.
            self.saved["dock_visible"] = self.model_dock.isVisible()
            col.addWidget(self.combo_split, 1)
            self.combo_split.show()
            self.model_dock.hide()
            self.make_transparent(self.combo_split)
        else:
            col.addStretch(1)

        # inspector: FreeCAD keeps its task panel where it is (it is found through its
        # dock); when that dock floats over the view, glass is painted behind its content.
        self.tasks_dock = None
        self.task_view = None
        self.task_tab = None
        for dock in mw.findChildren(QtWidgets.QDockWidget):
            inner = dock.widget()
            if inner is not None and inner.metaObject().className() == "Gui::TaskView::TaskView":
                self.tasks_dock, self.task_view = dock, inner
                break
        self.task_painter = TaskGlass(self)

        # title, menu capsule, workbench capsules, view bar, status chip
        self.title = QtWidgets.QLabel(mw)
        self.title.setObjectName("LucentTitle")
        self.title.setAttribute(QtCore.Qt.WA_TransparentForMouseEvents, True)
        self.menu_capsule = Capsule(mw, self.backdrop, "LucentMenuCapsule")
        self.menu_capsule.add_widget(self.make_menu_button())
        for name in ("Std_Undo", "Std_Redo"):
            for a in self.command_actions(name):
                self.menu_capsule.add_action(a)
        self.view_bar = Capsule(mw, self.backdrop, "LucentViewBar")
        self.status = GlassPanel(mw, self.backdrop, radius=15, padding=0, name="LucentStatus")
        lay = QtWidgets.QHBoxLayout(self.status.body)
        lay.setContentsMargins(12, 5, 12, 5)
        self.status_label = QtWidgets.QLabel(self.status.body)
        lay.addWidget(self.status_label)
        mw.statusBar().messageChanged.connect(self.on_status)
        self.status.hide()

        mw.installEventFilter(self)
        self.backdrop.track()
        self.rebuild()
        self.timer.start()
        self.relayout()
        for w in self.floating():
            w.show()
            w.raise_()
        self.status.hide()
        self.update_inspector()
        _log("applied")

    def restore(self):
        if not self.active:
            return
        mw = self.mw
        self.timer.stop()
        mw.removeEventFilter(self)
        try:
            mw.statusBar().messageChanged.disconnect(self.on_status)
        except (RuntimeError, TypeError):
            pass
        if self.combo_split is not None:
            self.combo_split.setParent(None)
            self.combo.layout().addWidget(self.combo_split, 0, 0)
            self.combo_split.show()
            self.model_dock.setVisible(self.saved.get("dock_visible", True))
        self.task_painter.detach()
        for w in self.floating() + self.capsules:
            w.hide()
            w.deleteLater()
        self.capsules = []
        self.uncollapse_toolbars()
        self.ghost.clear()
        mw.menuBar().setVisible(self.saved.get("menubar", True))
        mw.statusBar().setMaximumHeight(self.saved.get("statusbar", 16777215))
        self.mdi_tabs(True)
        self.active = False
        self.signature = None
        _log("restored")

    def floating(self):
        return [self.sidebar, self.title, self.menu_capsule, self.view_bar, self.status]

    # -- FreeCAD chrome -------------------------------------------------------------------
    def collapse_toolbars(self):
        for tb in self.mw.findChildren(QtWidgets.QToolBar):
            if tb.parent() is not self.mw or tb in self.saved["toolbars"]:
                continue
            self.saved["toolbars"][tb] = (tb.minimumSize(), tb.maximumSize())
            tb.setMinimumSize(0, 0)
            tb.setMaximumSize(0, 0)

    def uncollapse_toolbars(self):
        for tb, (mn, mx) in self.saved.get("toolbars", {}).items():
            try:
                tb.setMinimumSize(mn)
                tb.setMaximumSize(mx)
            except RuntimeError:
                pass  # toolbar deleted meanwhile
        self.saved["toolbars"] = {}

    def mdi_tabs(self, visible):
        mdi = self.mw.findChild(QtWidgets.QMdiArea)
        if mdi is None:
            return
        for bar in mdi.findChildren(QtWidgets.QTabBar):
            if bar.parent() is mdi:
                bar.setVisible(visible)

    def make_transparent(self, root):
        """Lets the glass show through FreeCAD's tree and property view."""
        card = QtGui.QColor(glass_colors(is_dark())["tint_flat"])
        card.setAlpha(150)
        for w in [root] + root.findChildren(QtWidgets.QWidget):
            if w.metaObject().className() == "Gui::PropertyEditor::PropertyEditor":
                # Its two columns paint differently; a uniform frosted card reads better.
                w.setFrameShape(QtWidgets.QFrame.NoFrame)
                alt = QtGui.QColor(card)
                alt.setAlpha(min(255, card.alpha() + 25))
                for target in (w, w.viewport()):
                    pal = target.palette()
                    for group in (QtGui.QPalette.Active, QtGui.QPalette.Inactive, QtGui.QPalette.Disabled):
                        pal.setColor(group, QtGui.QPalette.Base, card)
                        pal.setColor(group, QtGui.QPalette.Window, card)
                        pal.setColor(group, QtGui.QPalette.AlternateBase, alt)
                    target.setPalette(pal)
                w.viewport().setAutoFillBackground(True)
                continue
            if isinstance(w, QtWidgets.QAbstractScrollArea):
                w.setFrameShape(QtWidgets.QFrame.NoFrame)
                pal = w.palette()
                for group in (QtGui.QPalette.Active, QtGui.QPalette.Inactive, QtGui.QPalette.Disabled):
                    pal.setColor(group, QtGui.QPalette.Base, QtGui.QColor(0, 0, 0, 0))
                    pal.setColor(group, QtGui.QPalette.AlternateBase, QtGui.QColor(127, 127, 127, 14))
                w.setPalette(pal)
                w.viewport().setAutoFillBackground(False)
            elif isinstance(w, (QtWidgets.QSplitter, QtWidgets.QStackedWidget, QtWidgets.QTabWidget)):
                w.setAutoFillBackground(False)

    def make_task_transparent(self, root):
        """Task panels (QSint action panels) paint opaque boxes from the palette."""
        self.make_transparent(root)
        clear = QtGui.QColor(0, 0, 0, 0)
        for w in [root] + root.findChildren(QtWidgets.QWidget):
            name = w.metaObject().className()
            if name.startswith("QSint::") or name.startswith("Gui::TaskView::") or w.objectName() == "qt_scrollarea_viewport":
                pal = w.palette()
                for group in (QtGui.QPalette.Active, QtGui.QPalette.Inactive, QtGui.QPalette.Disabled):
                    pal.setColor(group, QtGui.QPalette.Window, clear)
                    pal.setColor(group, QtGui.QPalette.Base, clear)
                w.setPalette(pal)
                w.setAutoFillBackground(False)

    # -- widgets ----------------------------------------------------------------------
    def command_actions(self, name):
        try:
            return [a for a in (Gui.Command.get(name).getAction() or []) if a is not None]
        except Exception:
            return []

    def make_workbench_button(self):
        b = QtWidgets.QToolButton()
        b.setObjectName("LucentWorkbenchButton")
        b.setPopupMode(QtWidgets.QToolButton.InstantPopup)
        b.setToolButtonStyle(QtCore.Qt.ToolButtonTextBesideIcon)
        b.setIconSize(QtCore.QSize(22, 22))
        b.setMinimumHeight(40)
        b.setSizePolicy(QtWidgets.QSizePolicy.Expanding, QtWidgets.QSizePolicy.Fixed)
        menu = QtWidgets.QMenu(b)
        for a in self.command_actions("Std_Workbench"):
            menu.addAction(a)
        b.setMenu(menu)
        self.workbench_button = b
        return b

    def make_menu_button(self):
        b = QtWidgets.QToolButton()
        b.setObjectName("LucentMenuButton")
        b.setAutoRaise(True)
        b.setPopupMode(QtWidgets.QToolButton.InstantPopup)
        b.setFixedSize(BUTTON + 2, BUTTON)
        b.setToolTip("Menu")
        b.setIcon(self.lines_icon())
        b.setIconSize(QtCore.QSize(20, 20))
        menu = QtWidgets.QMenu(b)
        menu.aboutToShow.connect(lambda: self.fill_main_menu(menu))
        b.setMenu(menu)
        return b

    def fill_main_menu(self, menu):
        menu.clear()
        for a in self.mw.menuBar().actions():
            if a.isVisible():
                menu.addAction(a)

    def lines_icon(self):
        pm = QtGui.QPixmap(40, 40)
        pm.fill(QtCore.Qt.transparent)
        p = QtGui.QPainter(pm)
        p.setRenderHint(QtGui.QPainter.Antialiasing)
        p.setPen(QtGui.QPen(glass_colors(is_dark())["text"], 3.2, QtCore.Qt.SolidLine, QtCore.Qt.RoundCap))
        for y in (12, 20, 28):
            p.drawLine(9, y, 31, y)
        p.end()
        return QtGui.QIcon(pm)

    # -- dynamic content ------------------------------------------------------------------
    def workbench_toolbars(self):
        out = []
        for tb in self.mw.findChildren(QtWidgets.QToolBar):
            if tb.parent() is not self.mw or not tb.isVisible() or tb.objectName() in EXCLUDED_TOOLBARS:
                continue
            if not tb.toggleViewAction().isVisible():
                continue
            out.append(tb)
        return out

    def current_signature(self):
        tbs = self.workbench_toolbars()
        views = [tb for tb in self.mw.findChildren(QtWidgets.QToolBar) if tb.objectName() in VIEW_TOOLBARS]
        return tuple((tb.objectName(), len(tb.actions())) for tb in tbs + views)

    def poll(self):
        if not self.active:
            return
        self.collapse_toolbars()  # toolbars created by a workbench switch
        sig = self.current_signature()
        if sig != self.signature:
            self.rebuild()
        self.backdrop.track()
        self.update_title()
        self.update_inspector()

    def task_overlay(self):
        """The FreeCAD overlay panel holding the task view, if it floats over the view."""
        w = self.tasks_dock
        while w is not None and w is not self.mw:
            if w.metaObject().className() == "Gui::OverlayTabWidget":
                return w
            w = w.parentWidget()
        return None

    def hide_empty_overlays(self):
        """Overlay panels emptied by the shell (or the task overlay's title bar) are ghosted:
        FreeCAD keeps re-showing them, and hiding them would be saved."""
        task_tab = self.task_overlay()
        for t in self.mw.findChildren(QtWidgets.QWidget):
            if t.parent() is not self.mw or t.metaObject().className() != "Gui::OverlayTabWidget":
                continue
            docks = [d for d in t.findChildren(QtWidgets.QDockWidget) if d.isVisible()]
            if t is task_tab:
                # The title bar sits on the overlay panel (newer FreeCAD) or on the
                # "Tasks" dock inside it (FreeCAD 1.1): ghost it at either level.
                for bar in t.findChildren(QtWidgets.QWidget):
                    if bar.metaObject().className() == "Gui::OverlayTitleBar":
                        self.ghost.add(bar)
            elif not any(d is not self.model_dock for d in docks):
                self.ghost.add(t)

    def update_inspector(self):
        if self.model_dock is not None and self.model_dock.isVisible() and self.combo_split is not None:
            self.model_dock.hide()  # FreeCAD re-shows it (e.g. when a dialog closes)
        self.hide_empty_overlays()
        tab = self.task_overlay()
        if tab is not None:
            self.task_painter.attach(tab)
            if self.task_view is not None:
                self.make_task_transparent(self.task_view)

    def rebuild(self):
        self.signature = self.current_signature()
        for c in self.capsules:
            c.hide()
            c.deleteLater()
        self.capsules = []
        for tb in self.workbench_toolbars():
            cap = Capsule(self.mw, self.backdrop)
            cap.setToolTip(tb.windowTitle())
            for a in tb.actions():
                if a.isSeparator() or isinstance(a, QtWidgets.QWidgetAction) or not a.isVisible():
                    continue
                cap.add_action(a)
            if cap.row.count():
                self.capsules.append(cap)
            else:
                cap.deleteLater()
        # view bar
        while self.view_bar.row.count():
            item = self.view_bar.row.takeAt(0)
            if item.widget():
                item.widget().deleteLater()
        for tb in self.mw.findChildren(QtWidgets.QToolBar):
            if tb.objectName() in VIEW_TOOLBARS:
                for a in tb.actions():
                    if not a.isSeparator() and not isinstance(a, QtWidgets.QWidgetAction):
                        self.view_bar.add_action(a)
        self.workbench_button_update()
        self.relayout()
        for c in self.capsules:
            c.show()
            c.raise_()

    def workbench_button_update(self):
        try:
            wb = Gui.activeWorkbench()
            name = wb.MenuText
        except Exception:
            name = "Workbench"
        icon = QtGui.QIcon()
        for a in self.command_actions("Std_Workbench"):
            if a.text().replace("&", "") == name:
                icon = a.icon()
        self.workbench_button.setText("  " + name)
        self.workbench_button.setIcon(icon)

    def update_title(self):
        doc = App.ActiveDocument
        label = doc.Label if doc else "FreeCAD"
        try:
            wb = Gui.activeWorkbench().MenuText
        except Exception:
            wb = ""
        modified = " · Edited" if doc is not None and getattr(Gui.ActiveDocument, "Modified", False) else ""
        c = glass_colors(is_dark())
        html = ('<div style="font-size:15px;font-weight:700;color:{};">{}</div>'
                '<div style="font-size:11px;color:{};">{}{}</div>').format(
            c["text"].name(), label, c["secondary"].name(), wb, modified)
        if self.title.text() != html:
            self.title.setText(html)
            self.title.adjustSize()

    def on_status(self, text):
        if not self.active:
            return
        if text:
            self.status_label.setText(text)
            self.status.adjustSize()
            self.relayout()
            self.status.show()
            self.status.raise_()
        else:
            self.status.hide()

    # -- geometry -------------------------------------------------------------------------
    def relayout(self):
        if not self.active:
            return
        mw = self.mw
        area = mw.centralWidget().geometry() if mw.centralWidget() else mw.rect()
        m = MARGIN
        side = QtCore.QRect(area.left() + m, area.top() + m, SIDEBAR_W, area.height() - 2 * m)
        self.sidebar.place(side)

        x0 = side.right() + 1 + 16
        self.update_title()
        self.title.move(x0, area.top() + m + 4)
        x = x0 + max(self.title.sizeHint().width(), 120) + 14
        y = area.top() + m
        right_limit = area.right() - m - NAVICUBE_CLEARANCE
        mc = self.menu_capsule
        size = mc.glass_size()
        mc.place(QtCore.QRect(x, y, size.width(), size.height()))
        x += size.width() + 10

        # One row: when it does not fit, the longest capsules fold their tail buttons
        # into a "more" menu, one button at a time.
        counts = {c: len(c.buttons) for c in self.capsules}
        def total():
            return sum(c.width_for(counts[c]) for c in self.capsules) + 10 * max(0, len(self.capsules) - 1)
        avail = right_limit - x
        while self.capsules and total() > avail:
            cap = max(self.capsules, key=lambda c: counts[c])
            if counts[cap] <= 2:
                break
            counts[cap] -= 1
        for cap in self.capsules:
            cap.set_visible_count(counts[cap])
            w = cap.width_for(counts[cap])
            cap.place(QtCore.QRect(x, y, w, CAPSULE_H))
            x += w + 10

        free_left, free_right = side.right() + 1, area.right()
        size = self.view_bar.glass_size()
        vx = free_left + (free_right - free_left - size.width()) // 2
        self.view_bar.place(QtCore.QRect(vx, area.bottom() - m - CAPSULE_H, size.width(), size.height()))

        hint = self.status.body.sizeHint()
        sw = min(hint.width() + 4, max(120, vx - free_left - 40))
        self.status.place(QtCore.QRect(free_left + 16, area.bottom() - m - 30, sw, 30))
        for w in self.floating() + self.capsules:
            w.raise_()

    def eventFilter(self, obj, event):
        if obj is self.mw:
            t = event.type()
            if t in (QtCore.QEvent.Resize, QtCore.QEvent.LayoutRequest):
                QtCore.QTimer.singleShot(0, self.relayout)
            elif t == QtCore.QEvent.Close:
                # Put FreeCAD's layout back BEFORE it saves its window state.
                self.restore()
                # If closing is cancelled (unsaved documents), come back.
                QtCore.QTimer.singleShot(300, self.reapply_if_open)
        return False

    def reapply_if_open(self):
        if self.mw.isVisible() and not QtCore.QCoreApplication.closingDown():
            self.apply()


# ------------------------------------------------------------------------------ API
def enabled():
    return App.ParamGet("User parameter:BaseApp/Preferences/Mod/LucentUI").GetBool("GlassLayout", True)


def apply():
    global _shell
    if _shell is None:
        _shell = Shell()
    try:
        _shell.apply()
    except Exception:
        # Never leave FreeCAD half-transformed.
        try:
            _shell.restore()
        finally:
            raise


def restore():
    if _shell is not None:
        _shell.restore()


def refresh_theme():
    """Called after an appearance change: repaint glass and icons drawn by the shell."""
    if _shell is not None and _shell.active:
        _shell.restore()
        _shell.apply()
