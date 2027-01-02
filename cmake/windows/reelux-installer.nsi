!include "MUI2.nsh"
Name "Reelux.stream"
OutFile "Reelux.stream-Windows-x64-Setup.exe"
InstallDir "$PROGRAMFILES64\Reelux.stream"
InstallDirRegKey HKLM "Software\REELUX\Reelux.stream" "InstallDir"
RequestExecutionLevel admin
SetCompressor /SOLID lzma

!define MUI_ABORTWARNING
!define MUI_ICON "frontend\cmake\windows\obs-studio.ico"
!define MUI_UNICON "frontend\cmake\windows\obs-studio.ico"
Icon "frontend\cmake\windows\obs-studio.ico"
UninstallIcon "frontend\cmake\windows\obs-studio.ico"
VIProductVersion "32.1.0.0"
VIAddVersionKey "ProductName" "Reelux.stream"
VIAddVersionKey "CompanyName" "REELUX Studio"
VIAddVersionKey "FileDescription" "Reelux.stream Installer"
VIAddVersionKey "LegalCopyright" "Copyright (c) REELUX Studio"
VIAddVersionKey "FileVersion" "32.1.0.0"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\bin\64bit\Reelux.stream.exe"
!define MUI_FINISHPAGE_RUN_PARAMETERS ""
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Section "Reelux.stream"
  ; Clean previous binaries/plugins first so mismatched DLLs from older updates can never cause Entry Point errors
  RMDir /r "$INSTDIR\bin"
  RMDir /r "$INSTDIR\data"
  RMDir /r "$INSTDIR\obs-plugins"
  SetOutPath "$INSTDIR"
  File /r "reelux_win_stage\*.*"
  ; Auto-install Visual C++ Redistributable (x64) silently to prevent missing MSVCP140.dll / VCRUNTIME140.dll
  IfFileExists "$INSTDIR\vc_redist.x64.exe" 0 +3
    DetailPrint "Installing Microsoft Visual C++ Runtime..."
    ExecWait '"$INSTDIR\vc_redist.x64.exe" /install /quiet /norestart'
  WriteRegStr HKLM "Software\REELUX\Reelux.stream" "InstallDir" "$INSTDIR"
  WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Reelux.stream" "DisplayName" "Reelux.stream"
  WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Reelux.stream" "Publisher" "REELUX Studio"
  WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Reelux.stream" "UninstallString" "$INSTDIR\Uninstall.exe"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateDirectory "$SMPROGRAMS\Reelux.stream"
  SetOutPath "$INSTDIR\bin\64bit"
  CreateShortCut "$SMPROGRAMS\Reelux.stream\Reelux.stream.lnk" "$INSTDIR\bin\64bit\Reelux.stream.exe" "" "$INSTDIR\bin\64bit\Reelux.stream.exe" 0
  CreateShortCut "$DESKTOP\Reelux.stream.lnk" "$INSTDIR\bin\64bit\Reelux.stream.exe" "" "$INSTDIR\bin\64bit\Reelux.stream.exe" 0
SectionEnd

Section "Uninstall"
  Delete "$DESKTOP\Reelux.stream.lnk"
  RMDir /r "$SMPROGRAMS\Reelux.stream"
  RMDir /r "$INSTDIR"
  DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Reelux.stream"
  DeleteRegKey HKLM "Software\REELUX\Reelux.stream"
SectionEnd
