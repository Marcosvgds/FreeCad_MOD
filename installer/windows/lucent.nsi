; SPDX-License-Identifier: LGPL-2.1-or-later
; Lucent UI installer for Windows (per user, no administrator rights).
;
;   makensis -DVERSION=0.1.0 -DPAYLOAD=<dir containing LucentUI> -DOUTFILE=<setup.exe> lucent.nsi
;
; Copies LucentUI into %APPDATA%\FreeCAD\Mod and into every per-version folder
; (%APPDATA%\FreeCAD\v1-1\Mod, ...). The FreeCAD installation is not touched.

Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"

!ifndef VERSION
  !define VERSION "0.0.0"
!endif
!define APPNAME "Lucent UI for FreeCAD"
!define UNINSTKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\LucentUI"

Name "${APPNAME}"
OutFile "${OUTFILE}"
RequestExecutionLevel user
InstallDir "$APPDATA\FreeCAD"
ShowInstDetails show
ShowUninstDetails show

!define MUI_WELCOMEPAGE_TEXT "This installs ${APPNAME} ${VERSION}.$\r$\n$\r$\nClose FreeCAD before continuing.$\r$\n$\r$\nOnly the look of FreeCAD changes. Uninstalling brings your previous theme back."
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${PAYLOAD}\LucentUI\LICENSE"
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_TEXT "Start FreeCAD. The new icons appear after restarting it once more.$\r$\n$\r$\nSettings: Edit > Preferences > Lucent UI."
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "PortugueseBR"

; $0 = target "Mod" folder
Function InstallTo
  RMDir /r "$0\LucentUI"
  SetOutPath "$0"
  File /r "${PAYLOAD}\LucentUI"
  DetailPrint "Installed in $0\LucentUI"
FunctionEnd

Section "Install"
  ${IfNot} ${FileExists} "$APPDATA\FreeCAD\*.*"
    MessageBox MB_ICONEXCLAMATION "No FreeCAD settings folder was found ($APPDATA\FreeCAD).$\r$\nStart FreeCAD once, close it, and run this installer again."
    Abort
  ${EndIf}

  StrCpy $0 "$APPDATA\FreeCAD\Mod"
  Call InstallTo

  FindFirst $1 $2 "$APPDATA\FreeCAD\v*"
  ${DoWhile} $2 != ""
    ${If} ${FileExists} "$APPDATA\FreeCAD\$2\*.*"
      StrCpy $0 "$APPDATA\FreeCAD\$2\Mod"
      Call InstallTo
    ${EndIf}
    FindNext $1 $2
  ${Loop}
  FindClose $1

  WriteUninstaller "$APPDATA\FreeCAD\LucentUI-uninstall.exe"
  WriteRegStr HKCU "${UNINSTKEY}" "DisplayName" "${APPNAME}"
  WriteRegStr HKCU "${UNINSTKEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${UNINSTKEY}" "Publisher" "Lucent UI"
  WriteRegStr HKCU "${UNINSTKEY}" "UninstallString" '"$APPDATA\FreeCAD\LucentUI-uninstall.exe"'
  WriteRegDWORD HKCU "${UNINSTKEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINSTKEY}" "NoRepair" 1
SectionEnd

Section "Uninstall"
  RMDir /r "$APPDATA\FreeCAD\Mod\LucentUI"
  FindFirst $1 $2 "$APPDATA\FreeCAD\v*"
  ${DoWhile} $2 != ""
    RMDir /r "$APPDATA\FreeCAD\$2\Mod\LucentUI"
    FindNext $1 $2
  ${Loop}
  FindClose $1
  DeleteRegKey HKCU "${UNINSTKEY}"
  Delete "$APPDATA\FreeCAD\LucentUI-uninstall.exe"
SectionEnd
