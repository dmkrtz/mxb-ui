; MXB-UI.nsi - the installer of MXB-UI (with MXB TrackTalk and MXB Runtime Fixes) and its uninstaller "Uninstall MXB-UI.exe".
; Built by package\Build-Installer.ps1 (NSIS 3.x, makensis). The ZIP of the same release holds the same files: this is the wizard version of
; "copy the plugins folder into the game folder".
;
; INSTALL: finds the game (Steam, C:\Program Files\MX Bikes ...) or asks for the folder, lets you choose the parts (all three preselected),
;   copies them into <game>\plugins\, writes "Uninstall MXB-UI.exe" next to them and one entry in Windows' "Installed apps" (of the current user).
;   NO ADMINISTRATOR RIGHTS by default: setup and the uninstaller start as the normal user. Only when the game's plugins folder cannot be
;   written (a game in a protected folder), they start themselves again through Windows' administrator prompt (UAC) for that one copy job.
;   Nothing else: no game file is changed. Silent: Setup.exe /S [/NOTRACKTALK] [/NOFIXES] [/D=<game folder>]   (/D must be last)
; UNINSTALL: "Uninstall MXB-UI.exe" (plugins folder) or Windows' Installed apps. Choose what goes: the parts, and - separately - your settings
;   and data (favourites, server history, filters, Spotify login ...). Your music and downloads folders are never touched.
; Only the files named below are removed, each folder only when the file that proves it is ours is inside.

Unicode true
ManifestDPIAware true
RequestExecutionLevel user    ; no administrator prompt; asked for only when the plugins folder is not writable (see CanWrite / Elevate)
SetCompressor /SOLID lzma

!include "MUI2.nsh"
!include "FileFunc.nsh"
!include "LogicLib.nsh"
!include "x64.nsh"
!insertmacro GetParameters
!insertmacro GetOptions
!insertmacro un.GetParent

!ifndef VERSION
  !define VERSION "0.0.0"
!endif
!ifndef STAGE
  !error "STAGE (the staged plugins folder) is not defined - use package\Build-Installer.ps1"
!endif
!ifndef LICENSE_FILE
  !error "LICENSE_FILE is not defined"
!endif
!ifndef OUTFILE
  !define OUTFILE "MXB-UI-Setup.exe"
!endif

!define NAME "MXB-UI"
!define PUBLISHER "dmkrtz"
!define URL "https://dmkrtz.github.io/mxb-ui/"
!define UNINST_EXE "Uninstall MXB-UI.exe"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\MXB-UI"
!define STEAM_APPID "655500"

Name "${NAME} ${VERSION}"
OutFile "${OUTFILE}"
InstallDir ""
BrandingText "MXB-UI ${VERSION} - ${URL}"
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "MXB-UI"
VIAddVersionKey "CompanyName" "${PUBLISHER}"
VIAddVersionKey "FileDescription" "MXB-UI installer"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "(c) 2026 dmkrtz"

!define MUI_ABORTWARNING
!define MUI_UNABORTWARNING
; ---- install pages
!define MUI_PAGE_CUSTOMFUNCTION_PRE SkipIfElevated
!insertmacro MUI_PAGE_WELCOME
!define MUI_PAGE_CUSTOMFUNCTION_PRE SkipIfElevated
!insertmacro MUI_PAGE_LICENSE "${LICENSE_FILE}"
!define MUI_PAGE_CUSTOMFUNCTION_PRE SkipIfElevated
!insertmacro MUI_PAGE_COMPONENTS
!define MUI_DIRECTORYPAGE_TEXT_TOP "Setup installs into the folder of MX Bikes (the folder that holds mxbikes.exe). Steam and the standalone game are found automatically - choose another folder if yours is elsewhere."
!define MUI_DIRECTORYPAGE_TEXT_DESTINATION "MX Bikes folder"
!define MUI_PAGE_CUSTOMFUNCTION_PRE SkipIfElevated
!define MUI_PAGE_CUSTOMFUNCTION_LEAVE LeaveDirectory
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_TITLE "MXB-UI is installed"
!define MUI_FINISHPAGE_TEXT "Start MX Bikes. A first-start window asks a few things (theme, language, update channel, and whether to use Online Services - nothing is sent online before you have chosen).$\r$\n$\r$\nThe game's own menus come back with F9. To remove MXB-UI: Windows' Installed apps, or 'Uninstall MXB-UI.exe' in the game's plugins folder."
!insertmacro MUI_PAGE_FINISH
; ---- uninstall pages
!define MUI_UNCONFIRMPAGE_TEXT_TOP "MXB-UI is removed from the folder below. On the next page you choose which parts go."
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_COMPONENTS
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Var GameDir
Var Silent
Var OptTT
Var OptFX
Var Elevated      ; 1 = this is the copy started again through the administrator prompt (/ELEVATED): the wizard pages were answered already

; ------------------------------------------------------------------ finding the game
Function IsGameDir        ; in: $0 = folder; out: $1 = 1 when it holds mxbikes.exe
  StrCpy $1 0
  ${If} $0 != ""
  ${AndIf} ${FileExists} "$0\mxbikes.exe"
    StrCpy $1 1
  ${EndIf}
FunctionEnd

Function SkipIfElevated
  ${If} $Elevated == 1
    Abort
  ${EndIf}
FunctionEnd

; can this user write into the game's plugins folder?  in: $0 = game folder; out: $1 = 1 yes / 0 no
!macro CANWRITE un
Function ${un}CanWrite
  StrCpy $1 0
  CreateDirectory "$0\plugins"
  ClearErrors
  FileOpen $2 "$0\plugins\mxbui-write-test.tmp" w
  ${IfNot} ${Errors}
    FileClose $2
    Delete "$0\plugins\mxbui-write-test.tmp"
    StrCpy $1 1
  ${EndIf}
  ClearErrors
FunctionEnd
!macroend
!insertmacro CANWRITE ""
!insertmacro CANWRITE "un."

Function DetectGame       ; out: $INSTDIR = the game folder, or "" when not found (Steam first, then the standalone defaults)
  StrCpy $INSTDIR ""
  SetRegView 64
  ReadRegStr $0 HKLM "SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Steam App ${STEAM_APPID}" "InstallLocation"
  Call IsGameDir
  ${If} $1 == 1
    StrCpy $INSTDIR $0
    Return
  ${EndIf}
  SetRegView 32
  ReadRegStr $0 HKLM "SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Steam App ${STEAM_APPID}" "InstallLocation"
  SetRegView 64
  Call IsGameDir
  ${If} $1 == 1
    StrCpy $INSTDIR $0
    Return
  ${EndIf}
  StrCpy $0 "$PROGRAMFILES64\MX Bikes"
  Call IsGameDir
  ${If} $1 == 1
    StrCpy $INSTDIR $0
    Return
  ${EndIf}
  StrCpy $0 "$PROGRAMFILES32\MX Bikes"
  Call IsGameDir
  ${If} $1 == 1
    StrCpy $INSTDIR $0
    Return
  ${EndIf}
  StrCpy $0 "C:\MX Bikes"
  Call IsGameDir
  ${If} $1 == 1
    StrCpy $INSTDIR $0
  ${EndIf}
FunctionEnd

Function .onInit
  SetRegView 64
  StrCpy $Silent 0
  IfSilent 0 +2
    StrCpy $Silent 1
  ; a /D=<folder> from the command line (silent installs) is already in $INSTDIR; else look for the game
  ${If} $INSTDIR == ""
    Call DetectGame
  ${EndIf}
  ${GetParameters} $R0
  ${GetOptions} $R0 "/NOTRACKTALK" $R1
  ${IfNot} ${Errors}
    StrCpy $OptTT "no"
  ${EndIf}
  ClearErrors
  ${GetOptions} $R0 "/NOFIXES" $R1
  ${IfNot} ${Errors}
    StrCpy $OptFX "no"
  ${EndIf}
  ClearErrors
  StrCpy $Elevated 0
  ${GetOptions} $R0 "/ELEVATED" $R1
  ${IfNot} ${Errors}
    StrCpy $Elevated 1
  ${EndIf}
  ClearErrors
  ${If} $Silent == 1
    StrCpy $0 $INSTDIR
    Call IsGameDir
    ${If} $1 != 1
      SetErrorLevel 2   ; no MX Bikes folder: nothing installed
      Abort
    ${EndIf}
    Call ElevateIfNeeded   ; (a protected folder: the same silent install again through the administrator prompt)
  ${EndIf}
FunctionEnd

; ------------------------------------------------------------------ install
Section "MXB-UI (the interface)" SEC_UI
  SectionIn RO
  StrCpy $GameDir $INSTDIR
  ; an older install is overwritten file by file - NOT deleted first: the folder holds the player's own themes (Settings > Interface > "Open theme folder")
  ClearErrors
  SetOutPath "$GameDir\plugins"
  File "${STAGE}\plugins\mxb_htmlui.dlo"
  IfErrors 0 +3
    MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "mxb_htmlui.dlo could not be written - is MX Bikes still running? Close it, then choose Retry." /SD IDCANCEL IDRETRY +2
    Abort "Setup could not write into the plugins folder."
  SetOutPath "$GameDir\plugins\mxb_htmlui_data"
  File /r "${STAGE}\plugins\mxb_htmlui_data\*.*"
SectionEnd

Section "MXB TrackTalk (proximity voice chat - off until you switch it on)" SEC_TT
  StrCmp $OptTT "no" 0 +2
    Return   ; (silent install with /NOTRACKTALK)
  StrCpy $GameDir $INSTDIR
  ${If} ${FileExists} "$GameDir\plugins\mxb_tracktalk_data\tracktalk_core.dll"
    RMDir /r "$GameDir\plugins\mxb_tracktalk_data"
  ${EndIf}
  SetOutPath "$GameDir\plugins"
  File "${STAGE}\plugins\mxb_tracktalk.dlo"
  SetOutPath "$GameDir\plugins\mxb_tracktalk_data"
  File /r "${STAGE}\plugins\mxb_tracktalk_data\*.*"
SectionEnd

Section "MXB Runtime Fixes (faster loading, crash fixes)" SEC_FX
  StrCmp $OptFX "no" 0 +2
    Return   ; (silent install with /NOFIXES)
  StrCpy $GameDir $INSTDIR
  SetOutPath "$GameDir\plugins"
  File "${STAGE}\plugins\mxb_fixes.dlo"
SectionEnd

Section "-Finish"
  StrCpy $GameDir $INSTDIR
  ; a part you did not choose stays out: MXB-UI's updates install TrackTalk / Runtime Fixes for someone who never had them, EXCEPT where the
  ; player removed them - that is told by these two marker files (the same ones MXB-UI writes itself once the plugin is there)
  SetShellVarContext current
  SectionGetFlags ${SEC_TT} $0
  IntOp $0 $0 & ${SF_SELECTED}
  ${If} $0 == 0
  ${OrIf} $OptTT == "no"
    CreateDirectory "$LOCALAPPDATA\MXBikesHtmlUI"
    FileOpen $1 "$LOCALAPPDATA\MXBikesHtmlUI\tracktalk.installed" w
    FileWrite $1 "1"
    FileClose $1
  ${EndIf}
  SectionGetFlags ${SEC_FX} $0
  IntOp $0 $0 & ${SF_SELECTED}
  ${If} $0 == 0
  ${OrIf} $OptFX == "no"
    CreateDirectory "$LOCALAPPDATA\MXBikesHtmlUI"
    FileOpen $1 "$LOCALAPPDATA\MXBikesHtmlUI\fixes.installed" w
    FileWrite $1 "1"
    FileClose $1
  ${EndIf}
  SetOutPath "$GameDir\plugins"
  WriteUninstaller "$GameDir\plugins\${UNINST_EXE}"
  ; one entry in Windows' "Installed apps" of the current user (HKCU - needs no administrator rights; the uninstaller does not need it, it works
  ; from its own folder)
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayName" "MXB-UI (MX Bikes interface)"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${UNINST_KEY}" "Publisher" "${PUBLISHER}"
  WriteRegStr HKCU "${UNINST_KEY}" "URLInfoAbout" "${URL}"
  WriteRegStr HKCU "${UNINST_KEY}" "InstallLocation" "$GameDir"
  WriteRegStr HKCU "${UNINST_KEY}" "UninstallString" '"$GameDir\plugins\${UNINST_EXE}"'
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayIcon" "$GameDir\mxbikes.exe"
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoRepair" 1
SectionEnd

; The plugins folder is not writable for this user (a game in a protected folder) and we are not elevated: start this setup again through
; Windows' administrator prompt with the same choices, wait for it and leave. Writable folder: nothing happens - no prompt at all.
Function ElevateIfNeeded
  StrCpy $0 $INSTDIR
  Call CanWrite
  ${If} $1 == 1
    Return
  ${EndIf}
  System::Call 'shell32::IsUserAnAdmin() i .r3'
  ${If} $3 != 0
  ${OrIf} $Elevated == 1
    Return   ; (already with administrator rights: the copy itself reports what fails)
  ${EndIf}
  StrCpy $R2 "/ELEVATED"
  ${If} $Silent == 1
    StrCpy $R2 "/S /ELEVATED"
  ${EndIf}
  SectionGetFlags ${SEC_TT} $4
  IntOp $4 $4 & ${SF_SELECTED}
  ${If} $4 == 0
  ${OrIf} $OptTT == "no"
    StrCpy $R2 "$R2 /NOTRACKTALK"
  ${EndIf}
  SectionGetFlags ${SEC_FX} $4
  IntOp $4 $4 & ${SF_SELECTED}
  ${If} $4 == 0
  ${OrIf} $OptFX == "no"
    StrCpy $R2 "$R2 /NOFIXES"
  ${EndIf}
  ${If} $Silent != 1
    MessageBox MB_OKCANCEL|MB_ICONINFORMATION "The folder $INSTDIR\plugins is protected: Windows only lets an administrator write there.$\r$\n$\r$\nSetup now asks Windows for that (the administrator prompt) and continues with your choices." IDOK +2
    Abort
    HideWindow
  ${EndIf}
  ClearErrors
  ExecShellWait "runas" "$EXEPATH" "$R2 /D=$INSTDIR"
  ${If} ${Errors}
    ${If} $Silent == 1
      SetErrorLevel 5   ; the administrator prompt was declined: nothing installed
      Quit
    ${EndIf}
    ShowWindow $HWNDPARENT ${SW_SHOW}
    MessageBox MB_OK|MB_ICONEXCLAMATION "Windows did not grant administrator rights - nothing was installed. Choose another folder, or copy the plugins folder of the ZIP into the game folder yourself."
    Abort
  ${EndIf}
  Quit
FunctionEnd

Function LeaveDirectory
  StrCpy $0 $INSTDIR
  Call IsGameDir
  ${If} $1 != 1
    MessageBox MB_OK|MB_ICONEXCLAMATION "mxbikes.exe was not found in this folder.$\r$\n$\r$\nChoose the folder of MX Bikes (the one that contains mxbikes.exe), for example the folder of the Steam game: Steam > MX Bikes > Manage > Browse local files."
    Abort
  ${EndIf}
  Call ElevateIfNeeded
FunctionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SEC_UI} "The interface: replaces the game's menus with themes, a better server browser and chat, controller navigation and more. Required."
  !insertmacro MUI_DESCRIPTION_TEXT ${SEC_TT} "Proximity voice chat for multiplayer servers: you hear riders near you. Off until you switch it on in the game; peers see your public IP address."
  !insertmacro MUI_DESCRIPTION_TEXT ${SEC_FX} "Faster loading (INI cache, archive cache, mip levels on all cores, no 3 s splash), three crash fixes and a menu animation fix."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

; ------------------------------------------------------------------ uninstall
Var UnGame
Var UnSave

Section "un.MXB-UI (the interface)" UNSEC_UI
  SectionIn RO
  Delete "$UnGame\plugins\mxb_htmlui.dlo"
  Delete "$UnGame\plugins\mxb_htmlui.dlo.old"
  ; the player's own themes (every folder in web\themes that MXB-UI does not ship) are moved to Documents before the folder goes - never deleted
  FindFirst $2 $3 "$UnGame\plugins\mxb_htmlui_data\web\themes\*.*"
  ${DoWhile} $3 != ""
    ${If} $3 != "."
    ${AndIf} $3 != ".."
    ${AndIf} $3 != "original"
    ${AndIf} $3 != "original-html"
    ${AndIf} $3 != "mxbui-original"
    ${AndIf} $3 != "mxbui-dark"
    ${AndIf} $3 != "original-mxbui"
    ${AndIf} $3 != "dark-mxbui"
    ${AndIf} ${FileExists} "$UnGame\plugins\mxb_htmlui_data\web\themes\$3\*.*"
      CreateDirectory "$UnSave\MXB-UI themes (kept)"
      ; copied (works across drives) under a free name, and only counted as kept when the copy worked - else the uninstall stops and nothing is deleted
      StrCpy $4 "$UnSave\MXB-UI themes (kept)\$3"
      StrCpy $5 1
      ${While} ${FileExists} "$4\*.*"
        IntOp $5 $5 + 1
        StrCpy $4 "$UnSave\MXB-UI themes (kept)\$3 ($5)"
      ${EndWhile}
      ClearErrors
      CopyFiles /SILENT "$UnGame\plugins\mxb_htmlui_data\web\themes\$3\*.*" "$4"
      ${If} ${Errors}
      ${OrIfNot} ${FileExists} "$4\*.*"
        MessageBox MB_OK|MB_ICONSTOP "Your own theme $3 could not be copied to $UnSave. Nothing was deleted - copy the theme folder by hand, then run the uninstaller again." /SD IDOK
        FindClose $2
        Abort "Your own theme $3 could not be kept."
      ${EndIf}
      DetailPrint "Your own theme $3 was kept: $4"
    ${EndIf}
    FindNext $2 $3
  ${Loop}
  FindClose $2
  ${If} ${FileExists} "$UnGame\plugins\mxb_htmlui_data\WebView2Loader.dll"
    RMDir /r "$UnGame\plugins\mxb_htmlui_data"
  ${EndIf}
  ${If} ${FileExists} "$UnGame\plugins\mxb-ui_data\WebView2Loader.dll"
    RMDir /r "$UnGame\plugins\mxb-ui_data"
  ${EndIf}
  ${If} ${FileExists} "$UnGame\plugins\htmlui\WebView2Loader.dll"
    RMDir /r "$UnGame\plugins\htmlui"
  ${EndIf}
  ; what MXB-UI keeps outside the game folder: log, browser profiles, installed updates, the graphics made from your ui.pkz
  RMDir /r "$LOCALAPPDATA\MXBikesHtmlUI"
  Delete "$UnGame\plugins\${UNINST_EXE}"
  DeleteRegKey HKCU "${UNINST_KEY}"
  DeleteRegKey HKLM "${UNINST_KEY}"   ; (the entry of test builds before 1.0.101, which wrote it for all users - only goes when elevated)
  ; (the uninstaller deletes itself last; the plugins folder stays - it holds the game's other plugins)
SectionEnd

Section /o "un.MXB TrackTalk (proximity voice chat)" UNSEC_TT
  Delete "$UnGame\plugins\mxb_tracktalk.dlo"
  Delete "$UnGame\plugins\mxb_tracktalk.dlo.old"
  ${If} ${FileExists} "$UnGame\plugins\mxb_tracktalk_data\tracktalk_core.dll"
    RMDir /r "$UnGame\plugins\mxb_tracktalk_data"
  ${EndIf}
  ${If} ${FileExists} "$UnGame\plugins\tracktalk_data\tracktalk_core.dll"
    RMDir /r "$UnGame\plugins\tracktalk_data"
  ${EndIf}
  RMDir /r "$LOCALAPPDATA\MXBTrackTalk"
SectionEnd

Section /o "un.MXB Runtime Fixes (faster loading, crash fixes)" UNSEC_FX
  Delete "$UnGame\plugins\mxb_fixes.dlo"
  Delete "$UnGame\plugins\mxb_fixes.dlo.old"
  RMDir /r "$LOCALAPPDATA\MXBRuntimeFixes"
  ${If} ${FileExists} "$UnGame\plugins\mxb_fixes\mxb_fixes.ini"
    RMDir /r "$UnGame\plugins\mxb_fixes"
  ${EndIf}
SectionEnd

Section "un.My settings and data (favourites, server history, filters, Spotify login ...)" UNSEC_DATA
  ; <Documents>\PiBoSo\MX Bikes\mxb-ui (and \tracktalk when TrackTalk goes too). The folders music and downloads are YOURS and stay.
  ${If} ${FileExists} "$UnSave\mxb-ui\*.*"
    RMDir /r "$UnSave\mxb-ui"
  ${EndIf}
  SectionGetFlags ${UNSEC_TT} $0
  IntOp $0 $0 & ${SF_SELECTED}
  ${If} $0 != 0
  ${AndIf} ${FileExists} "$UnSave\tracktalk\*.*"
    RMDir /r "$UnSave\tracktalk"
  ${EndIf}
SectionEnd

Function un.onInit
  SetRegView 64
  ; the uninstaller sits in the plugins folder of the game
  ${un.GetParent} "$INSTDIR" $UnGame
  ${IfNot} ${FileExists} "$UnGame\mxbikes.exe"
    MessageBox MB_OK|MB_ICONEXCLAMATION "This uninstaller must stay in the plugins folder of MX Bikes. Nothing was removed." /SD IDOK
    Abort
  ${EndIf}
  ; no administrator rights by default - only when this user cannot write into the plugins folder: the same uninstaller again through
  ; Windows' administrator prompt
  StrCpy $0 $UnGame
  Call un.CanWrite
  ${If} $1 != 1
    System::Call 'shell32::IsUserAnAdmin() i .r3'
    ${If} $3 == 0
      StrCpy $R2 ""
      IfSilent 0 +2
        StrCpy $R2 "/S"
      ClearErrors
      ExecShell "runas" "$INSTDIR\${UNINST_EXE}" "$R2"
      ${If} ${Errors}
        MessageBox MB_OK|MB_ICONEXCLAMATION "The plugins folder is protected and Windows did not grant administrator rights. Nothing was removed." /SD IDOK
      ${EndIf}
      Quit
    ${EndIf}
  ${EndIf}
  SetShellVarContext current
  StrCpy $UnSave "$DOCUMENTS\PiBoSo\MX Bikes"
  ; the parts that are not installed are not offered; the others are ticked (settings too: "uninstall with all settings")
  ${IfNot} ${FileExists} "$UnGame\plugins\mxb_tracktalk.dlo"
  ${AndIfNot} ${FileExists} "$UnGame\plugins\mxb_tracktalk_data\tracktalk_core.dll"
    SectionSetText ${UNSEC_TT} ""
  ${Else}
    SectionSetFlags ${UNSEC_TT} ${SF_SELECTED}
  ${EndIf}
  ${IfNot} ${FileExists} "$UnGame\plugins\mxb_fixes.dlo"
    SectionSetText ${UNSEC_FX} ""
  ${Else}
    SectionSetFlags ${UNSEC_FX} ${SF_SELECTED}
  ${EndIf}
  SectionSetFlags ${UNSEC_DATA} ${SF_SELECTED}
FunctionEnd

!insertmacro MUI_UNFUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${UNSEC_UI} "Removes MXB-UI, its caches and its browser profiles. The game's own menus come back."
  !insertmacro MUI_DESCRIPTION_TEXT ${UNSEC_TT} "Removes MXB TrackTalk and its caches (untick to keep it)."
  !insertmacro MUI_DESCRIPTION_TEXT ${UNSEC_FX} "Removes MXB Runtime Fixes (untick to keep it)."
  !insertmacro MUI_DESCRIPTION_TEXT ${UNSEC_DATA} "Deletes your MXB-UI settings in Documents\PiBoSo\MX Bikes\mxb-ui (and TrackTalk's, when it goes too). Untick to keep them for a later reinstall. Your music and downloads folders are never touched."
!insertmacro MUI_UNFUNCTION_DESCRIPTION_END
