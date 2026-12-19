Unicode true
!include MUI2.nsh
!include x64.nsh
!include LogicLib.nsh
Name "Equalizer APO RE x64"
OutFile "..\dist\EqualizerAPO-RE-x64-Setup.exe"
InstallDir "$PROGRAMFILES64\EqualizerAPO RE"
!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\EqualizerAPO RE"
RequestExecutionLevel admin
!define MUI_DIRECTORYPAGE_TEXT_TOP "$(DirectoryHelp)"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\DeviceSelector.exe"
!define MUI_FINISHPAGE_RUN_NOTCHECKED
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_COMPONENTS
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "SimpChinese"

LangString DirectoryHelp ${LANG_ENGLISH} "Equalizer APO RE defaults to its own folder (C:\Program Files\EqualizerAPO RE), leaving original Equalizer APO files intact. If the chosen folder contains a config folder, its files are preserved. Close Configuration Editor and Device Selector before installing."
LangString DirectoryHelp ${LANG_SIMPCHINESE} "Equalizer APO RE 默认安装到独立目录 C:\Program Files\EqualizerAPO RE，原版 Equalizer APO 的文件保持不变。若所选目录中已有 config 文件夹，将保留其中的配置文件。安装前请关闭配置编辑器和设备选择器。"
LangString MigrationFailed ${LANG_ENGLISH} "Cannot migrate config.txt"
LangString MigrationFailed ${LANG_SIMPCHINESE} "无法迁移 config.txt"
LangString RegistrationFailed ${LANG_ENGLISH} "64-bit APO registration failed"
LangString RegistrationFailed ${LANG_SIMPCHINESE} "64 位 APO 注册失败"
LangString un.UnregistrationFailed ${LANG_ENGLISH} "APO unregistration failed"
LangString un.UnregistrationFailed ${LANG_SIMPCHINESE} "APO 注销失败"

LangString AclFailed ${LANG_ENGLISH} "Could not set installation or configuration permissions."
LangString AclFailed ${LANG_SIMPCHINESE} "无法设置安装目录或配置目录的访问权限。"
LangString un.RemoveData ${LANG_ENGLISH} "Remove configurations and registry backups"
LangString un.RemoveData ${LANG_SIMPCHINESE} "同时移除配置文件与注册表备份"

!macro RenameAndDelete dll
  ${If} ${FileExists} "$INSTDIR\${dll}"
    StrCpy $0 0
    ${Do}
      IntOp $0 $0 + 1
      StrCpy $1 "$INSTDIR\${dll}.old.$0"
    ${LoopWhile} ${FileExists} "$1"
    ClearErrors
    Rename "$INSTDIR\${dll}" "$1"
    ${If} ${Errors}
      Abort "Cannot rename ${dll}"
    ${EndIf}
    Delete /REBOOTOK "$1"
  ${EndIf}
!macroend

Function .onInit
  ${IfNot} ${RunningX64}
    Abort
  ${EndIf}
FunctionEnd

Section
  SetRegView 64
  SetShellVarContext all
  SetOutPath "$INSTDIR"
  !insertmacro RenameAndDelete EqualizerAPO.dll
  !insertmacro RenameAndDelete fftw3f.dll
  !insertmacro RenameAndDelete sndfile.dll
  !insertmacro RenameAndDelete FLAC.dll
  !insertmacro RenameAndDelete ogg.dll
  !insertmacro RenameAndDelete vorbis.dll
  !insertmacro RenameAndDelete vorbisenc.dll
  !insertmacro RenameAndDelete opus.dll
  !insertmacro RenameAndDelete libmp3lame.dll
  !insertmacro RenameAndDelete mpg123.dll
  !insertmacro RenameAndDelete vcruntime140.dll
  !insertmacro RenameAndDelete vcruntime140_1.dll
  !insertmacro RenameAndDelete vcruntime140_threads.dll
  !insertmacro RenameAndDelete msvcp140.dll
  !insertmacro RenameAndDelete msvcp140_1.dll
  !insertmacro RenameAndDelete msvcp140_2.dll
  !insertmacro RenameAndDelete msvcp140_atomic_wait.dll
  !insertmacro RenameAndDelete msvcp140_codecvt_ids.dll
  !insertmacro RenameAndDelete concrt140.dll
  !insertmacro RenameAndDelete vccorlib140.dll
  File /r /x config /x EqualizerAPO-RE-x64-Setup.exe "..\dist\*"
  SetOutPath "$INSTDIR\config"
  SetOverwrite off
  IfFileExists "$OUTDIR\playback_config.txt" templates
  IfFileExists "$OUTDIR\config.txt" 0 templates
  CopyFiles /SILENT "$OUTDIR\config.txt" "$OUTDIR\playback_config.txt"
  IfFileExists "$OUTDIR\playback_config.txt" templates
  Abort "$(MigrationFailed)"
templates:
  File "..\dist\config\*.txt"
  SetOutPath "$INSTDIR\config\liveprog"
  File "..\dist\config\liveprog\*.eel"
  SetOverwrite on
  CreateDirectory "$INSTDIR\VSTPlugins"
  nsExec::ExecToLog '"$SYSDIR\icacls.exe" "$INSTDIR" /grant *S-1-5-19:(OI)(CI)RX'
  Pop $0
  ${If} $0 != 0
    Abort "$(AclFailed)"
  ${EndIf}
  nsExec::ExecToLog '"$SYSDIR\icacls.exe" "$INSTDIR\config" /grant *S-1-5-32-545:(OI)(CI)F /grant *S-1-5-19:(OI)(CI)RX /T'
  Pop $0
  ${If} $0 != 0
    Abort "$(AclFailed)"
  ${EndIf}
  ClearErrors
  ReadRegStr $0 HKLM "SOFTWARE\EqualizerAPO" "EnableTrace"
  ${If} ${Errors}
    WriteRegStr HKLM "SOFTWARE\EqualizerAPO" "EnableTrace" "false"
  ${EndIf}
  ClearErrors
  SetOutPath "$INSTDIR"
  ${DisableX64FSRedirection}
  ExecWait '"$SYSDIR\regsvr32.exe" /s "$INSTDIR\EqualizerAPO.dll"' $0
  ${EnableX64FSRedirection}
  ${If} ${Errors}
  ${OrIf} $0 != 0
    Abort "$(RegistrationFailed)"
  ${EndIf}
  WriteRegStr HKLM "SOFTWARE\EqualizerAPO" "ConfigPath" "$INSTDIR\config"
  WriteRegStr HKLM "SOFTWARE\EqualizerAPO" "InstallPath" "$INSTDIR"
  WriteRegDWORD HKLM "SOFTWARE\Microsoft\Windows\CurrentVersion\Audio" "DisableProtectedAudioDG" 1
  WriteUninstaller "$INSTDIR\Uninstall-RE.exe"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayName" "Equalizer APO RE"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "DisplayVersion" "1.4.2"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNINSTALL_KEY}" "UninstallString" '"$INSTDIR\Uninstall-RE.exe"'
  WriteRegDWORD HKLM "${UNINSTALL_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINSTALL_KEY}" "NoRepair" 1
  CreateDirectory "$SMPROGRAMS\Equalizer APO RE"
  CreateShortcut "$SMPROGRAMS\Equalizer APO RE\Configuration Editor.lnk" "$INSTDIR\Editor.exe"
  CreateShortcut "$SMPROGRAMS\Equalizer APO RE\Device Selector.lnk" "$INSTDIR\DeviceSelector.exe"
  CreateShortcut "$SMPROGRAMS\Equalizer APO RE\Uninstall.lnk" "$INSTDIR\Uninstall-RE.exe"
SectionEnd

Section "un.Equalizer APO RE"
  SectionIn RO
  SetRegView 64
  SetShellVarContext all
  SetOutPath "$INSTDIR"
  ExecWait '"$INSTDIR\DeviceSelector.exe" /u' $0
  nsExec::ExecToLog '"$SYSDIR\net.exe" stop Audiosrv /y'
  Pop $0
  Sleep 1000
  ClearErrors
  ${DisableX64FSRedirection}
  ExecWait '"$SYSDIR\regsvr32.exe" /s /u "$INSTDIR\EqualizerAPO.dll"' $0
  ${EnableX64FSRedirection}
  ${If} ${Errors}
  ${OrIf} $0 != 0
    DetailPrint "$(un.UnregistrationFailed)"
  ${EndIf}
  ReadRegStr $1 HKLM "SOFTWARE\EqualizerAPO" "ConfigPath"
  ${If} $1 == "$INSTDIR\config"
    DeleteRegValue HKLM "SOFTWARE\EqualizerAPO" "ConfigPath"
  ${EndIf}
  ReadRegStr $1 HKLM "SOFTWARE\EqualizerAPO" "InstallPath"
  ${If} $1 == "$INSTDIR"
    DeleteRegValue HKLM "SOFTWARE\EqualizerAPO" "InstallPath"
  ${EndIf}
  DeleteRegKey HKLM "${UNINSTALL_KEY}"
  !include "..\build\uninstall-files.nsh"
  Delete /REBOOTOK "$INSTDIR\Uninstall-RE.exe"
  Delete /REBOOTOK "$SMPROGRAMS\Equalizer APO RE\*.lnk"
  RMDir "$SMPROGRAMS\Equalizer APO RE"
  SetOutPath "$TEMP"
  nsExec::ExecToLog '"$SYSDIR\net.exe" start Audiosrv'
  Pop $0
  ${If} $0 != 0
    DetailPrint "Audiosrv start returned $0"
  ${EndIf}
SectionEnd

Section /o "un.$(un.RemoveData)"
  Delete /REBOOTOK "$INSTDIR\*.reg"
  RMDir /REBOOTOK /r "$INSTDIR\config"
SectionEnd

Section "un.-Finish"
  RMDir /REBOOTOK "$INSTDIR"
SectionEnd
