Unicode true
!include MUI2.nsh
!include x64.nsh
!include LogicLib.nsh
Name "Equalizer APO RE x64"
OutFile "..\dist\EqualizerAPO-RE-x64-Setup.exe"
InstallDir "$PROGRAMFILES64\EqualizerAPO RE"
!define UNINSTALL_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\EqualizerAPO RE"
!define PRE_MIX_CLSID "{EACD2258-FCAC-4FF4-B36D-419E924A6D79}"
!define POST_MIX_CLSID "{EC1CC9CE-FAED-4822-828A-82A81A6F018F}"
!define AUDIO_REGKEY "SOFTWARE\Microsoft\Windows\CurrentVersion\Audio"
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
  File /r /x config /x EqualizerAPO-RE-x64-Setup.exe /x EqualizerAPO-RE-x64-Portable.zip /x SHA256SUMS.txt "..\dist\*"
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
  ClearErrors
  ReadRegDWORD $0 HKLM "${UNINSTALL_KEY}" "PrevDisableProtectedAudioDGSaved"
  ${If} ${Errors}
  ${OrIf} $0 != 1
    ClearErrors
    ReadRegDWORD $0 HKLM "${AUDIO_REGKEY}" "DisableProtectedAudioDG"
    ${If} ${Errors}
      ClearErrors
      WriteRegDWORD HKLM "${UNINSTALL_KEY}" "PrevDisableProtectedAudioDGExisted" 0
    ${Else}
      WriteRegDWORD HKLM "${UNINSTALL_KEY}" "PrevDisableProtectedAudioDGExisted" 1
      WriteRegDWORD HKLM "${UNINSTALL_KEY}" "PrevDisableProtectedAudioDGValue" $0
    ${EndIf}
    IfErrors 0 +2
      Abort "Cannot save DisableProtectedAudioDG"
    WriteRegDWORD HKLM "${UNINSTALL_KEY}" "PrevDisableProtectedAudioDGSaved" 1
    IfErrors 0 +2
      Abort "Cannot save DisableProtectedAudioDG"
  ${EndIf}
  WriteRegDWORD HKLM "${AUDIO_REGKEY}" "DisableProtectedAudioDG" 1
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

# Stack in/out. Scratch registers $0 through $3.
Function un.NormalizePath
  Pop $0
  StrCpy $1 $0 1
  StrCpy $2 $0 1 -1
  ${If} $1 == '"'
  ${AndIf} $2 == '"'
    StrCpy $0 $0 -1 1
  ${EndIf}
  StrCmp $0 "" invalid
  StrCpy $1 ""
  StrCpy $2 0
nextChar:
  StrCpy $3 $0 1 $2
  StrCmp $3 "" resolve
  StrCmp $3 "/" 0 +2
    StrCpy $3 "\"
  StrCpy $1 "$1$3"
  IntOp $2 $2 + 1
  Goto nextChar
resolve:
  System::Call 'kernel32::ExpandEnvironmentStringsW(w r1, w .r0, i ${NSIS_MAX_STRLEN}) i.r2'
  IntCmp $2 0 invalid invalid
  IntCmp $2 ${NSIS_MAX_STRLEN} invalid +1 invalid
  StrCpy $1 $0
  System::Call 'kernel32::GetFullPathNameW(w r1, i ${NSIS_MAX_STRLEN}, w .r0, p 0) i.r2'
  IntCmp $2 0 invalid invalid
  IntCmp $2 ${NSIS_MAX_STRLEN} invalid trimSlash invalid
trimSlash:
  StrCpy $3 $0 1 -1
  StrCmp $3 "\" 0 done
  StrCpy $0 $0 -1
  Goto trimSlash
invalid:
  StrCpy $0 ""
done:
  Push $0
FunctionEnd

Function un.IsAudiosrvRunning
  StrCpy $3 0
  System::Call 'advapi32::OpenSCManagerW(p 0, p 0, i 1) p.r0'
  StrCmp $0 0 done
  System::Call 'advapi32::OpenServiceW(p r0, w "Audiosrv", i 4) p.r1'
  StrCmp $1 0 closeManager
  System::Alloc 28
  Pop $2
  StrCmp $2 0 closeService
  System::Call 'advapi32::QueryServiceStatus(p r1, p r2) i.r4'
  StrCmp $4 0 freeStatus
  System::Call '*$2(i, i .r4)'
  StrCmp $4 4 0 freeStatus
  StrCpy $3 1
freeStatus:
  System::Free $2
closeService:
  System::Call 'advapi32::CloseServiceHandle(p r1)'
closeManager:
  System::Call 'advapi32::CloseServiceHandle(p r0)'
done:
  Push $3
FunctionEnd

Section "un.Equalizer APO RE"
  SectionIn RO
  SetRegView 64
  SetShellVarContext all
  SetOutPath "$INSTDIR"
  StrCpy $R4 0
  ReadRegStr $R0 HKLM "SOFTWARE\Classes\CLSID\${PRE_MIX_CLSID}\InprocServer32" ""
  ReadRegStr $R1 HKLM "SOFTWARE\Classes\CLSID\${POST_MIX_CLSID}\InprocServer32" ""
  Push $R0
  Call un.NormalizePath
  Pop $R0
  Push $R1
  Call un.NormalizePath
  Pop $R1
  Push "$INSTDIR\EqualizerAPO.dll"
  Call un.NormalizePath
  Pop $R2
  StrCmp $R2 "" foreign
  StrCmp $R0 $R2 0 foreign
  StrCmp $R1 $R2 0 foreign
  Call un.IsAudiosrvRunning
  Pop $R4
  ClearErrors
  ExecWait '"$INSTDIR\DeviceSelector.exe" /u' $0
  ${If} ${Errors}
  ${OrIf} $0 != 0
    DetailPrint "DeviceSelector /u failed (exit $0)"
  ${EndIf}
  ${If} $R4 == 1
    nsExec::ExecToLog '"$SYSDIR\net.exe" stop Audiosrv /y'
    Pop $0
    ${If} $0 != 0
      DetailPrint "Audiosrv stop returned $0"
    ${EndIf}
    Sleep 1000
  ${EndIf}
  ${DisableX64FSRedirection}
  ClearErrors
  ExecWait '"$SYSDIR\regsvr32.exe" /s /u "$INSTDIR\EqualizerAPO.dll"' $0
  ${If} ${Errors}
  ${OrIf} $0 != 0
    DetailPrint "$(un.UnregistrationFailed) (exit $0)"
  ${EndIf}
  ${EnableX64FSRedirection}
  ClearErrors
  ReadRegDWORD $0 HKLM "${UNINSTALL_KEY}" "PrevDisableProtectedAudioDGSaved"
  ${IfNot} ${Errors}
  ${AndIf} $0 == 1
    ClearErrors
    ReadRegDWORD $0 HKLM "${UNINSTALL_KEY}" "PrevDisableProtectedAudioDGExisted"
    IfErrors cleanup
    ${If} $0 == 1
      ReadRegDWORD $0 HKLM "${UNINSTALL_KEY}" "PrevDisableProtectedAudioDGValue"
      IfErrors cleanup
      WriteRegDWORD HKLM "${AUDIO_REGKEY}" "DisableProtectedAudioDG" $0
    ${ElseIf} $0 == 0
      DeleteRegValue HKLM "${AUDIO_REGKEY}" "DisableProtectedAudioDG"
    ${EndIf}
  ${EndIf}
  Goto cleanup
foreign:
  DetailPrint "APO ownership mismatch. Skipping DeviceSelector /u, Audiosrv stop/start, regsvr32 /u and DisableProtectedAudioDG changes."
cleanup:
  ReadRegStr $0 HKLM "SOFTWARE\EqualizerAPO" "ConfigPath"
  Push $0
  Call un.NormalizePath
  Pop $R0
  Push "$INSTDIR\config"
  Call un.NormalizePath
  Pop $R1
  ${If} $R0 != ""
  ${AndIf} $R0 == $R1
    DeleteRegValue HKLM "SOFTWARE\EqualizerAPO" "ConfigPath"
  ${EndIf}
  ReadRegStr $0 HKLM "SOFTWARE\EqualizerAPO" "InstallPath"
  Push $0
  Call un.NormalizePath
  Pop $R0
  Push "$INSTDIR"
  Call un.NormalizePath
  Pop $R1
  ${If} $R0 != ""
  ${AndIf} $R0 == $R1
    DeleteRegValue HKLM "SOFTWARE\EqualizerAPO" "InstallPath"
  ${EndIf}
  DeleteRegKey HKLM "${UNINSTALL_KEY}"
  !include "..\build\uninstall-files.nsh"
  Delete /REBOOTOK "$INSTDIR\*.old.*"
  Delete /REBOOTOK "$INSTDIR\Uninstall-RE.exe"
  Delete /REBOOTOK "$SMPROGRAMS\Equalizer APO RE\*.lnk"
  RMDir "$SMPROGRAMS\Equalizer APO RE"
  SetOutPath "$TEMP"
  ${If} $R4 == 1
    nsExec::ExecToLog '"$SYSDIR\net.exe" start Audiosrv'
    Pop $0
    ${If} $0 != 0
      DetailPrint "Audiosrv start returned $0"
    ${EndIf}
  ${EndIf}
SectionEnd

Section /o "un.$(un.RemoveData)"
  Delete /REBOOTOK "$INSTDIR\*.reg"
  RMDir /REBOOTOK /r "$INSTDIR\config"
SectionEnd

Section "un.-Finish"
  RMDir /REBOOTOK "$INSTDIR"
SectionEnd
