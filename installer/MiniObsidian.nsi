; Mini-Obsidian installer (NSIS 3).
; Build with installer\build_installer.bat. Result: dist\MiniObsidian-Setup.exe
;
; Per-user install into %LOCALAPPDATA%\Programs\Mini-Obsidian so the app can
; write notes.db without an admin prompt. "Apps & features" entry is written to
; HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\MiniObsidian.

Unicode true
SetCompressor /SOLID lzma

!include "MUI2.nsh"
!include "FileFunc.nsh"

!define APPNAME "Mini-Obsidian"
!define APPEXE "mini_obsidian.exe"
!define APPVERSION "1.0.0"
!define PUBLISHER "Mini-Obsidian"
!define REGKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\MiniObsidian"

!ifndef PROJECT
  !define PROJECT ".."
!endif
!ifndef OUTDIR
  !define OUTDIR "..\dist"
!endif

Name "${APPNAME}"
OutFile "${OUTDIR}\MiniObsidian-Setup.exe"
InstallDir "$LOCALAPPDATA\Programs\Mini-Obsidian"
InstallDirRegKey HKCU "Software\Mini-Obsidian" "InstallDir"
RequestExecutionLevel user
BrandingText "${APPNAME} ${APPVERSION}"

VIProductVersion "1.0.0.0"
VIAddVersionKey "ProductName" "${APPNAME}"
VIAddVersionKey "FileVersion" "${APPVERSION}"
VIAddVersionKey "ProductVersion" "${APPVERSION}"
VIAddVersionKey "CompanyName" "${PUBLISHER}"
VIAddVersionKey "LegalCopyright" "MIT License"
VIAddVersionKey "FileDescription" "${APPNAME} setup"

!define MUI_ICON "${PROJECT}\resources\app.ico"
!define MUI_UNICON "${PROJECT}\resources\app.ico"
!define MUI_ABORTWARNING

!define MUI_WELCOMEPAGE_TITLE "Install ${APPNAME}"
!define MUI_WELCOMEPAGE_TEXT "This installs ${APPNAME}: a simple notebook that keeps every note as a plain text file on this computer.$\r$\n$\r$\nIt installs for your Windows account only. No administrator rights needed.$\r$\n$\r$\nClick Next to continue."

!define MUI_FINISHPAGE_RUN "$INSTDIR\${APPEXE}"
!define MUI_FINISHPAGE_RUN_TEXT "Open ${APPNAME} now"
!define MUI_FINISHPAGE_LINK "Read the quick start guide"
!define MUI_FINISHPAGE_LINK_LOCATION "$INSTDIR\QUICKSTART.txt"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

Section "Mini-Obsidian" SecApp
  SetOutPath "$INSTDIR"

  File "${PROJECT}\build\Release\mini_obsidian.exe"

  SetOutPath "$INSTDIR\web"
  File /r "${PROJECT}\web\*.*"

  SetOutPath "$INSTDIR\resources"
  File "${PROJECT}\resources\app.ico"

  SetOutPath "$INSTDIR"
  File "${PROJECT}\QUICKSTART.txt"
  File "${PROJECT}\README.md"
  File "${PROJECT}\LICENSE"

  ; Ship the starter templates and example plugin, but never the author's notes.
  SetOutPath "$INSTDIR\templates"
  File /r "${PROJECT}\templates\*.*"

  SetOutPath "$INSTDIR\plugins"
  File /r "${PROJECT}\plugins\*.*"

  WriteUninstaller "$INSTDIR\Uninstall.exe"

  ; Start menu
  CreateDirectory "$SMPROGRAMS\${APPNAME}"
  CreateShortcut "$SMPROGRAMS\${APPNAME}\${APPNAME}.lnk" "$INSTDIR\${APPEXE}" "" "$INSTDIR\resources\app.ico" 0 SW_SHOWNORMAL "" "Your notes, on your computer"
  CreateShortcut "$SMPROGRAMS\${APPNAME}\Quick start guide.lnk" "$INSTDIR\QUICKSTART.txt"
  CreateShortcut "$SMPROGRAMS\${APPNAME}\Uninstall ${APPNAME}.lnk" "$INSTDIR\Uninstall.exe"

  ; Desktop shortcut
  CreateShortcut "$DESKTOP\${APPNAME}.lnk" "$INSTDIR\${APPEXE}" "" "$INSTDIR\resources\app.ico" 0 SW_SHOWNORMAL "" "Your notes, on your computer"

  ; Register in "Apps & features"
  WriteRegStr HKCU "Software\Mini-Obsidian" "InstallDir" "$INSTDIR"
  WriteRegStr HKCU "${REGKEY}" "DisplayName" "${APPNAME}"
  WriteRegStr HKCU "${REGKEY}" "DisplayVersion" "${APPVERSION}"
  WriteRegStr HKCU "${REGKEY}" "DisplayIcon" "$INSTDIR\resources\app.ico"
  WriteRegStr HKCU "${REGKEY}" "Publisher" "${PUBLISHER}"
  WriteRegStr HKCU "${REGKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${REGKEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKCU "${REGKEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  WriteRegStr HKCU "${REGKEY}" "URLInfoAbout" "https://github.com/"
  WriteRegDWORD HKCU "${REGKEY}" "NoModify" 1
  WriteRegDWORD HKCU "${REGKEY}" "NoRepair" 1

  ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
  IntFmt $0 "0x%08X" $0
  WriteRegDWORD HKCU "${REGKEY}" "EstimatedSize" "$0"
SectionEnd

Section "Uninstall"
  ; Stop a running copy so files are not locked.
  ExecWait 'taskkill /IM ${APPEXE} /F'

  Delete "$DESKTOP\${APPNAME}.lnk"
  Delete "$SMPROGRAMS\${APPNAME}\${APPNAME}.lnk"
  Delete "$SMPROGRAMS\${APPNAME}\Quick start guide.lnk"
  Delete "$SMPROGRAMS\${APPNAME}\Uninstall ${APPNAME}.lnk"
  RMDir "$SMPROGRAMS\${APPNAME}"

  ; Notes are real files the user wrote. Copy them into Documents first so the
  ; program folder can be removed completely without losing anything.
  IfFileExists "$INSTDIR\notes\*.*" 0 doneNotes
    ExecWait 'xcopy "$INSTDIR\notes" "$DOCUMENTS\Mini-Obsidian Notes" /E /I /H /Y /Q'
    IfFileExists "$DOCUMENTS\Mini-Obsidian Notes\*.*" 0 doneNotes
    CopyFiles /SILENT "$INSTDIR\notes.db" "$DOCUMENTS\Mini-Obsidian Notes"
  doneNotes:

  RMDir /r "$INSTDIR"

  DeleteRegKey HKCU "${REGKEY}"
  DeleteRegKey HKCU "Software\Mini-Obsidian"
SectionEnd
