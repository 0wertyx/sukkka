Unicode true
!include LogicLib.nsh
!include x64.nsh
!include MUI2.nsh
!ifndef BIN64
  !error "Pass /DBIN64=<absolute x64 binaries directory>"
!endif
!ifndef BIN32
  !error "Pass /DBIN32=<absolute x86 binaries directory>"
!endif
!ifndef PACKAGE
  !define PACKAGE "Lingua-Setup-x64.exe"
!endif
Name "Lingua"
OutFile "${PACKAGE}"
RequestExecutionLevel admin
InstallDir "$PROGRAMFILES64\Lingua"
SetCompressor /SOLID lzma
ShowInstDetails show
ShowUninstDetails show
!define ARP "Software\Microsoft\Windows\CurrentVersion\Uninstall\Lingua.Desktop"
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "Russian"
!insertmacro MUI_LANGUAGE "English"

Function .onInit
  ${IfNot} ${IsNativeAMD64}
    MessageBox MB_OK|MB_ICONSTOP "Lingua requires Windows 11 x64." /SD IDOK
    Abort
  ${EndIf}
  SetRegView 64
  ; Keep the broker and both in-process servers in the same ACL-protected directory.
  StrCpy $INSTDIR "$PROGRAMFILES64\Lingua"
  IfFileExists "$INSTDIR\Lingua.exe" 0 clean
    MessageBox MB_OK|MB_ICONSTOP "Uninstall the existing Lingua build first. Your dictionary will be retained." /SD IDOK
    Abort
  clean:
FunctionEnd

!macro Reg64 FLAGS OUT
  ${DisableX64FSRedirection}
  ExecWait '"$SYSDIR\regsvr32.exe" /s ${FLAGS} "$INSTDIR\LinguaTip.dll"' ${OUT}
  ${EnableX64FSRedirection}
!macroend
!macro Reg32 FLAGS OUT
  ExecWait '"$WINDIR\SysWOW64\regsvr32.exe" /s ${FLAGS} "$INSTDIR\LinguaTip32.dll"' ${OUT}
!macroend

Section "Lingua"
  SetShellVarContext all
  SetOutPath "$INSTDIR"
  File "${BIN64}\Lingua.exe"
  File "${BIN64}\LinguaTip.dll"
  File "${BIN32}\LinguaTip32.dll"
  ClearErrors
  !insertmacro Reg64 "" $0
  IfErrors failed
  StrCmp $0 0 +2
    Goto failed
  !insertmacro Reg32 "" $0
  IfErrors failed
  StrCmp $0 0 ok
  failed:
    DetailPrint "TSF registration failed ($0). Rolling back."
    !insertmacro Reg32 "/u" $1
    !insertmacro Reg64 "/u" $1
    Delete "$INSTDIR\LinguaTip32.dll"
    Delete "$INSTDIR\LinguaTip.dll"
    Delete "$INSTDIR\Lingua.exe"
    SetOutPath "$TEMP"
    RMDir "$INSTDIR"
    SetErrorLevel 1
    Abort
  ok:
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateShortcut "$SMPROGRAMS\Lingua.lnk" "$INSTDIR\Lingua.exe"
  WriteRegStr HKLM "${ARP}" "DisplayName" "Lingua"
  WriteRegStr HKLM "${ARP}" "DisplayVersion" "0.1.0"
  WriteRegStr HKLM "${ARP}" "DisplayIcon" "$INSTDIR\Lingua.exe,0"
  WriteRegStr HKLM "${ARP}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${ARP}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKLM "${ARP}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  WriteRegDWORD HKLM "${ARP}" "NoModify" 1
  WriteRegDWORD HKLM "${ARP}" "NoRepair" 1
SectionEnd

Section "Uninstall"
  SetRegView 64
  SetShellVarContext all
  StrCpy $INSTDIR "$PROGRAMFILES64\Lingua"
  ExecWait '"$INSTDIR\Lingua.exe" --exit'
  StrCpy $2 0
  ClearErrors
  !insertmacro Reg32 "/u" $0
  ${If} ${Errors}
  ${OrIf} $0 != 0
    StrCpy $2 1
  ${EndIf}
  ClearErrors
  !insertmacro Reg64 "/u" $0
  ${If} ${Errors}
  ${OrIf} $0 != 0
    StrCpy $2 1
  ${EndIf}
  ${If} $2 != 0
    DetailPrint "TSF removal failed. Files retained so removal can be retried."
    SetErrorLevel 2
    Abort
  ${EndIf}
  Delete "$SMPROGRAMS\Lingua.lnk"
  DeleteRegKey HKLM "${ARP}"
  Delete /REBOOTOK "$INSTDIR\LinguaTip32.dll"
  Delete /REBOOTOK "$INSTDIR\LinguaTip.dll"
  Delete /REBOOTOK "$INSTDIR\Lingua.exe"
  Delete /REBOOTOK "$INSTDIR\Uninstall.exe"
  SetOutPath "$TEMP"
  RMDir /REBOOTOK "$INSTDIR"
SectionEnd
