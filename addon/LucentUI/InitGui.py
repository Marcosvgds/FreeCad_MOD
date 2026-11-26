# SPDX-License-Identifier: LGPL-2.1-or-later
# FreeCAD runs this file at GUI start-up (it is exec'd, so __file__ is not defined);
# the real work lives in lucent_ui.py, importable because FreeCAD puts every Mod
# folder on sys.path.
import lucent_ui

lucent_ui.start()

try:
    import lucent_prefs

    lucent_prefs.register()
except Exception as exc:  # the preferences page is optional
    import FreeCAD

    FreeCAD.Console.PrintWarning("LucentUI: preferences page not available: {}\n".format(exc))
