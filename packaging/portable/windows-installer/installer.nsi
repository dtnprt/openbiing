; Windows installer: the engine plus an import of the player's own GOG copy (import_game.py). No game files inside.
; makensis -DVERSION=... -DSTAGE=<windows package folder> -DTOOLS=<import tools folder> -DOUTFILE=... installer.nsi
; Silent use: Biing-setup.exe /S /SOURCE=<setup_*.exe, .sh, .zip or game folder>  (/SOURCE last, no quotes)
Unicode True
!include MUI2.nsh
!include nsDialogs.nsh
!include FileFunc.nsh
!include LogicLib.nsh
!include x64.nsh

Name "Biing!"
OutFile "${OUTFILE}"
; per user: the saved games are written into the game folder next to the program
InstallDir "$LOCALAPPDATA\Programs\Biing"
InstallDirRegKey HKCU "Software\BiingEngine" "Folder"
RequestExecutionLevel user
SetCompressor /SOLID lzma

Var Source
Var SourceField

!define MUI_FINISHPAGE_RUN "$INSTDIR\Biing.exe"
!define MUI_FINISHPAGE_RUN_PARAMETERS "$\"$INSTDIR\game$\""
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
Page custom SourcePage SourceLeave
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "German"
!insertmacro MUI_LANGUAGE "English"

LangString SourceTitle ${LANG_GERMAN} "Deine GOG-Version"
LangString SourceTitle ${LANG_ENGLISH} "Your GOG copy"
LangString SourceSub ${LANG_GERMAN} "Die Spieldaten werden aus deiner eigenen Kopie entpackt."
LangString SourceSub ${LANG_ENGLISH} "The game data is unpacked from your own copy."
LangString SourceText ${LANG_GERMAN} "Wähle den GOG-Installer (setup_biing….exe) oder den Ordner des installierten Spiels. Leer lassen installiert nur das Programm."
LangString SourceText ${LANG_ENGLISH} "Choose the GOG installer (setup_biing….exe) or the folder of the installed game. Leave empty to install the program only."
LangString PickFile ${LANG_GERMAN} "Datei…"
LangString PickFile ${LANG_ENGLISH} "File…"
LangString PickFolder ${LANG_GERMAN} "Ordner…"
LangString PickFolder ${LANG_ENGLISH} "Folder…"
LangString Importing ${LANG_GERMAN} "Spieldaten werden entpackt, das dauert einige Minuten…"
LangString Importing ${LANG_ENGLISH} "Unpacking the game data, this takes a few minutes…"
LangString Failed ${LANG_GERMAN} "Die Spieldaten konnten nicht entpackt werden. Das Programm ist installiert; starte den Installer noch einmal mit einer anderen Quelle."
LangString Failed ${LANG_ENGLISH} "The game data could not be unpacked. The program is installed; run the installer again with another source."

Function .onInit
    ${IfNot} ${RunningX64}
        MessageBox MB_ICONSTOP "64-bit Windows required / 64-Bit-Windows nötig" /SD IDOK
        Abort
    ${EndIf}
    ${GetParameters} $0
    ClearErrors
    ${GetOptions} $0 "/SOURCE=" $Source
    ${If} ${Errors}
        StrCpy $Source ""
        Call FindGog
    ${EndIf}
FunctionEnd

; the installed GOG game, when there is one
Function FindGog
    SetRegView 32
    StrCpy $0 0
    ${Do}
        EnumRegKey $1 HKLM "SOFTWARE\GOG.com\Games" $0
        ${If} $1 == ""
            ${ExitDo}
        ${EndIf}
        ReadRegStr $2 HKLM "SOFTWARE\GOG.com\Games\$1" "gameName"
        StrCpy $3 $2 5
        ${If} $3 == "Biing"
            ReadRegStr $Source HKLM "SOFTWARE\GOG.com\Games\$1" "path"
            ${ExitDo}
        ${EndIf}
        IntOp $0 $0 + 1
    ${Loop}
    SetRegView default
FunctionEnd

Function SourcePage
    !insertmacro MUI_HEADER_TEXT "$(SourceTitle)" "$(SourceSub)"
    nsDialogs::Create 1018
    Pop $0
    ${NSD_CreateLabel} 0 0 100% 30u "$(SourceText)"
    Pop $0
    ${NSD_CreateText} 0 36u 100% 13u "$Source"
    Pop $SourceField
    ${NSD_CreateButton} 0 54u 60u 15u "$(PickFile)"
    Pop $0
    ${NSD_OnClick} $0 PickFileClick
    ${NSD_CreateButton} 66u 54u 60u 15u "$(PickFolder)"
    Pop $0
    ${NSD_OnClick} $0 PickFolderClick
    nsDialogs::Show
FunctionEnd

Function PickFileClick
    nsDialogs::SelectFileDialog open "" "GOG, ZIP|*.exe;*.sh;*.zip;game.ins|*.*|*.*"
    Pop $0
    ${If} $0 != ""
        ${NSD_SetText} $SourceField $0
    ${EndIf}
FunctionEnd

Function PickFolderClick
    nsDialogs::SelectFolderDialog "$(SourceTitle)" ""
    Pop $0
    ${If} $0 != error
        ${NSD_SetText} $SourceField $0
    ${EndIf}
FunctionEnd

Function SourceLeave
    ${NSD_GetText} $SourceField $Source
FunctionEnd

Section
    SetOutPath "$INSTDIR"
    File /r "${STAGE}\*.*"
    SetOutPath "$INSTDIR\import"
    File /r "${TOOLS}\*.*"
    SetOutPath "$INSTDIR"

    WriteUninstaller "$INSTDIR\uninstall.exe"
    WriteRegStr HKCU "Software\BiingEngine" "Folder" "$INSTDIR"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BiingEngine" "DisplayName" "Biing! (open engine)"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BiingEngine" "DisplayVersion" "${VERSION}"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BiingEngine" "UninstallString" '"$INSTDIR\uninstall.exe"'
    CreateShortcut "$SMPROGRAMS\Biing!.lnk" "$INSTDIR\Biing.exe" '"$INSTDIR\game"'
    CreateShortcut "$DESKTOP\Biing!.lnk" "$INSTDIR\Biing.exe" '"$INSTDIR\game"'

    ${If} $Source != ""
        DetailPrint "$(Importing)"
        nsExec::ExecToLog '"$INSTDIR\import\python.exe" "$INSTDIR\import\import_game.py" "$Source" "$INSTDIR\game" "$PLUGINSDIR\import.log"'
        Pop $0
        ${If} $0 != 0
            StrCpy $1 ""
            ClearErrors
            FileOpen $2 "$PLUGINSDIR\import.log" r
            ${IfNot} ${Errors}
                FileReadUTF16LE $2 $1
                FileClose $2
            ${EndIf}
            SetErrorLevel 2
            MessageBox MB_ICONEXCLAMATION "$(Failed)$\r$\n$\r$\n$1" /SD IDOK
        ${EndIf}
    ${EndIf}
SectionEnd

; the game folder stays: it holds the saved games
Section Uninstall
    Delete "$SMPROGRAMS\Biing!.lnk"
    Delete "$DESKTOP\Biing!.lnk"
    RMDir /r "$INSTDIR\import"
    Delete "$INSTDIR\Biing.exe"
    Delete "$INSTDIR\biing-export.exe"
    Delete "$INSTDIR\SDL3.dll"
    Delete "$INSTDIR\*.txt"
    Delete "$INSTDIR\LICENSE"
    Delete "$INSTDIR\uninstall.exe"
    RMDir "$INSTDIR\game"
    RMDir "$INSTDIR"
    DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BiingEngine"
    DeleteRegKey HKCU "Software\BiingEngine"
SectionEnd
