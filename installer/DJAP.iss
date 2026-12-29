; Setup for DJAP, the DJ Audio Processor (Windows 10 / 11, x64; called AudioProcessor up to 0.1.57), built with
; Inno Setup 6: tools\make_installer.ps1.
; The programs are linked with the static runtime (/MT): no Visual C++ redistributable is needed. Everything else
; they load is part of Windows; setup checks that it is there. Media Foundation (DJAPCmd reads MP3 / M4A /
; WMA / FLAC through it) is missing on the N editions of Windows: setup offers to add the Media Feature Pack.
; VAC (Virtual Audio Cable, a separate program) is needed only to run Windows' own sound through the processor:
; setup looks for it and points to its download page when it is not there.

#ifndef BuildDir
  #define BuildDir "..\build"
#endif
#define AppExe BuildDir + "\DJAP.exe"
#if !FileExists(AppExe)
  #error DJAP.exe not found in BuildDir: run build.cmd first
#endif
#define AppVersion GetStringFileInfo(AppExe, "ProductVersion")
; the plug-in for DJ software (a bundle folder), when the build made it (third_party/vst3sdk present)
#define PluginBundle BuildDir + "\VST3\Release\DJAP.vst3"
#if DirExists(PluginBundle)
  #define HavePlugin
#endif
; the native VirtualDJ plug-in, when the build made it (third_party/vdjsdk present)
#define VdjDll BuildDir + "\VDJ\DJAP-VDJ.dll"
#if FileExists(VdjDll)
  #define HaveVdj
  #define VdjType "virtualdj"
#else
  #define VdjType ""
#endif
; VirtualDJ's home folder: '' = the one VirtualDJ names in the registry; tests compile with /DVdjHomeDir=<scratch folder>
; so they never touch the user's own VirtualDJ
#ifndef VdjHomeDir
  #define VdjHomeDir ""
#endif
#define AppNumVersion GetVersionNumbersString(AppExe)
; the setup's identity (AudioProcessor's, so DJAP updates it); tests compile with /DAppGuid=<another> so they never
; meet the real installation
#ifndef AppGuid
  #define AppGuid "4E31023D-F7DA-4855-AD11-F0ADCB3094CB"
#endif
#define VacPage "https://vac.muzychenko.net/en/download.htm"
; the Run value of "Start DJAP when Windows starts" (the program's menu item uses the same name); tests compile with
; /DRunValue=<another> so they never change the user's own entry
#ifndef RunValue
  #define RunValue "DJAP"
#endif
; the program's single-instance mutexes (also the old name's); tests compile with /DAppMutexes=<another> so a running
; DJAP of the user does not stop them
#ifndef AppMutexes
  #define AppMutexes "DJAP.Running,AudioProcessor.Running"
#endif

[Setup]
AppId={{{#AppGuid}}
AppName=DJAP
AppVersion={#AppVersion}
AppVerName=DJAP (DJ Audio Processor) {#AppVersion}
AppCopyright=Copyright (C) 2026 hghaken. GPL-3.0-or-later.
AppPublisher=hghaken
AppPublisherURL=https://github.com/hghaken/DJAP
DefaultDirName={autopf}\DJAP
; the same AppId as AudioProcessor's setup: an update; its old folder is replaced by the new one (see [Code])
UsePreviousAppDir=no
DefaultGroupName=DJAP
DisableProgramGroupPage=yes
OutputDir=..\release
OutputBaseFilename=DJAP-Setup-{#AppVersion}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
MinVersion=10.0
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; admin for Program Files and the Media Feature Pack; /CURRENTUSER on the command line installs for one user
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=commandline
CloseApplications=yes
; only the program's own files: a plug-in held by DJ software is never a reason to close that program (in the middle
; of a set); it is replaced at the next start of Windows instead (restartreplace below)
CloseApplicationsFilter=DJAP.exe,DJAPCmd.exe
RestartApplications=no
; the program keeps running in the notification area: setup and uninstall ask to end it first (its menu: Shutdown)
AppMutex={#AppMutexes}
SetupIconFile=..\assets\DJAP.ico
WizardSmallImageFile=wizard-small-55.bmp,wizard-small-64.bmp,wizard-small-83.bmp,wizard-small-92.bmp,wizard-small-110.bmp
UninstallDisplayName=DJAP (DJ Audio Processor)
UninstallDisplayIcon={app}\DJAP.exe
VersionInfoVersion={#AppNumVersion}
VersionInfoProductName=DJAP
VersionInfoDescription=DJAP setup
SetupLogging=yes

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"

[CustomMessages]
VacTitle=VAC (Virtual Audio Cable)
VacSubtitle=Needed only to run Windows' own sound through DJAP.
VacText=VAC was not found on this PC.%n%nYou need it (the free Lite version is enough) to send ordinary Windows sound - browser, music player, video - through DJAP with one channel: make a VAC line the Windows default playback device, choose that line as the input in DJAP's Setup window and your speakers as the output.%n%nDJ use with two decks through an ASIO® audio interface does not need it.%n%nVAC is a separate program by another author and setup does not install it. Leave "Open the VAC download page" ticked on the last page to get it.
MediaTitle=Media Foundation
MediaSubtitle=A part of Windows that this edition does not have.
MediaText=This Windows edition (an N edition) has no Media Foundation. DJAP itself runs without it, but the command-line tool DJAPCmd needs it to start and to read MP3, M4A, WMA and FLAC files.%n%nSetup can add Microsoft's Media Feature Pack now; Windows downloads it from Windows Update, which can take a few minutes.
MediaInstall=Add the Media Feature Pack now
MediaNoAdmin=(This needs an installation with administrator rights.)
MediaBusy=Adding the Media Feature Pack from Windows Update...
MediaFailed=Windows could not add the Media Feature Pack (code %1).%n%nAdd it later in Settings > System > Optional features > Add a feature > "Media Feature Pack". DJAP itself works without it.
CoreMissing=These parts of Windows are missing:%n%n%1%n%nDJAP cannot run without them. Repair Windows (for example "sfc /scannow" in an administrator command prompt) and run setup again.
ReadyChecks=System check:
ReadyCore=Windows components: all present
ReadyMediaOk=Media Foundation: present
ReadyMediaMissing=Media Foundation: missing (only DJAPCmd needs it)
ReadyMediaAdd=Media Feature Pack: will be added from Windows Update
ReadyVacFound=VAC: found (%1)
ReadyVacMissing=VAC: not found (only needed for Windows' own sound)
ReadyAsio=ASIO® drivers: %1
ReadyNoAsio=ASIO® drivers: none (two decks need an ASIO interface; one channel also works with WASAPI)
OpenVacPage=Open the VAC download page
DeleteSettings=Also delete your DJAP settings and own presets?%n%n%1
StartupGroup=When Windows starts:
StartupTask=Start DJAP in the notification area, with the audio devices used last
TypeFull=DJAP and the VST® plug-in for DJ software
TypeVirtualDJ=DJAP and the plug-in for VirtualDJ
TypeProgram=Only the DJAP program
TypePlugin=Only the VST® plug-in for DJ software
TypeVdjOnly=Only the plug-in for VirtualDJ
TypeCustom=Custom
CompProgram=DJAP - the program (two decks or one channel, in the notification area)
CompPlugin=VST® plug-in for DJ software (one deck per plug-in, the same presets and colours)
CompVdj=Plug-in for VirtualDJ (use this one or the VST® plug-in, not both)
ReadyVdjFound=VirtualDJ: found (%1)
ReadyVdjMissing=VirtualDJ: not found (only needed for its own plug-in)

[Types]
Name: "full"; Description: "{cm:TypeFull}"
#ifdef HaveVdj
Name: "virtualdj"; Description: "{cm:TypeVirtualDJ}"; Check: VdjFound
#endif
Name: "program"; Description: "{cm:TypeProgram}"
#ifdef HavePlugin
Name: "plugin"; Description: "{cm:TypePlugin}"; Check: IsAdminInstallMode
#endif
#ifdef HaveVdj
Name: "vdjonly"; Description: "{cm:TypeVdjOnly}"; Check: VdjFound
#endif
Name: "custom"; Description: "{cm:TypeCustom}"; Flags: iscustom

[Components]
Name: "program"; Description: "{cm:CompProgram}"; Types: full {#VdjType} program custom
#ifdef HavePlugin
; into the computer's plug-in folder (Common Files): an installation for all users only
Name: "plugin"; Description: "{cm:CompPlugin}"; Types: full plugin custom; Check: IsAdminInstallMode
#endif
#ifdef HaveVdj
; into the user's own VirtualDJ folder; offered only when VirtualDJ is there. Not part of "full": both plug-ins on one
; deck would process it twice, and an update must not put a new effect into someone's VirtualDJ unasked
Name: "vdjplugin"; Description: "{cm:CompVdj}"; Types: virtualdj vdjonly; Check: VdjFound
#endif

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Components: program; Flags: unchecked
Name: "startup"; Description: "{cm:StartupTask}"; GroupDescription: "{cm:StartupGroup}"; Components: program

[Files]
; never the developer's DJAP.ini from the build folder: settings live in %APPDATA%\DJAP
Source: "{#BuildDir}\DJAP.exe"; DestDir: "{app}"; Components: program; Flags: ignoreversion
Source: "{#BuildDir}\DJAPCmd.exe"; DestDir: "{app}"; Components: program; Flags: ignoreversion
#ifdef HavePlugin
; the plug-in as one file in a folder of its own, VST3\DJAP\DJAP.vst3 (client, 2026-10-26: the bundle folder hid the
; module three folders deep; hosts read the single-file form too); a module in use by DJ software is replaced when
; Windows starts again
Source: "{#PluginBundle}\Contents\x86_64-win\DJAP.vst3"; DestDir: "{commoncf64}\VST3\DJAP"; Components: plugin; Flags: ignoreversion restartreplace uninsrestartdelete
#endif
#ifdef HaveVdj
Source: "{#VdjDll}"; DestDir: "{code:VdjEffects}"; Components: vdjplugin; Flags: ignoreversion restartreplace uninsrestartdelete
#endif
; no .pdb symbol files: the setup is public and they hold the build machine's paths; make_installer.ps1 keeps them
; next to the setup in release\ for --diag reports
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\THIRD_PARTY.md"; DestDir: "{app}"; Flags: ignoreversion
; the manuals (tools\make_manuals.py)
Source: "..\docs\DJAP-Manual.pdf"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\docs\DJAP-Technical-Manual.pdf"; DestDir: "{app}"; Flags: ignoreversion

[InstallDelete]
; the shortcuts of the program's old name
Type: files; Name: "{autoprograms}\AudioProcessor.lnk"
Type: files; Name: "{autodesktop}\AudioProcessor.lnk"
; symbol files of an older installation: they would not match the new programs
Type: files; Name: "{app}\DJAP.pdb"
Type: files; Name: "{app}\DJAPCmd.pdb"

[Icons]
Name: "{autoprograms}\DJAP"; Filename: "{app}\DJAP.exe"; Components: program
Name: "{autoprograms}\DJAP manual"; Filename: "{app}\DJAP-Manual.pdf"
Name: "{autoprograms}\DJAP technical manual"; Filename: "{app}\DJAP-Technical-Manual.pdf"
Name: "{autodesktop}\DJAP"; Filename: "{app}\DJAP.exe"; Tasks: desktopicon; Components: program

[Run]
Filename: "{app}\DJAP.exe"; Description: "{cm:LaunchProgram,DJAP}"; Components: program; Flags: nowait postinstall skipifsilent
; an update started by the program itself (/UPDATE=1, silent): the program comes back after it, as the user
Filename: "{app}\DJAP.exe"; Parameters: "{code:RestartParams}"; Components: program; Flags: nowait runasoriginaluser; Check: IsUpdateRun
Filename: "{#VacPage}"; Description: "{cm:OpenVacPage}"; Components: program; Flags: shellexec nowait postinstall skipifsilent; Check: not VacFound

[Code]
const
  // imported by the programs, or loaded by the audio code (MME, DirectSound, WASAPI thread priority)
  CoreDlls = 'kernel32.dll,user32.dll,gdi32.dll,comctl32.dll,shell32.dll,ole32.dll,advapi32.dll,gdiplus.dll,dbghelp.dll,winmm.dll,dsound.dll,avrt.dll';
  MediaDlls = 'mfplat.dll,mfreadwrite.dll';
  MediaCapability = 'Media.MediaFeaturePack~~~~0.0.1.0';
  // endpoint property: the name of the device the endpoint belongs to ("Virtual Audio Cable" for VAC)
  DeviceNameValue = '{b3f8fa53-0004-438e-9003-51a46e139bfc},6';

var
  VacPresent, MediaPresent, RestartWanted: Boolean;
  VacName, VdjHome: String;
  VacPage: TOutputMsgWizardPage;
  MediaPage: TInputOptionWizardPage;

// The DLLs of a comma-separated list that are not in the system folder, one per line.
function MissingDlls(List: String): String;
var
  Name: String;
  P: Integer;
begin
  Result := '';
  List := List + ',';
  while List <> '' do begin
    P := Pos(',', List);
    Name := Copy(List, 1, P - 1);
    Delete(List, 1, P);
    if (Name <> '') and not FileExists(ExpandConstant('{sys}\') + Name) then
      Result := Result + Name + #13#10;
  end;
end;

function UninstallEntryFound(Root: Integer; Text: String): Boolean;
var
  Keys: TArrayOfString;
  I: Integer;
  Name: String;
begin
  Result := False;
  if RegGetSubkeyNames(Root, 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall', Keys) then
    for I := 0 to GetArrayLength(Keys) - 1 do
      if RegQueryStringValue(Root, 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\' + Keys[I], 'DisplayName', Name)
         and (Pos(Text, Name) > 0) then begin
        Result := True;
        Exit;
      end;
end;

// A present (active or disabled) playback or recording endpoint of a device whose name contains Text.
function EndpointFound(Text: String): Boolean;
var
  Flows, Keys: TArrayOfString;
  F, I: Integer;
  Base, Name: String;
  State: Cardinal;
begin
  Result := False;
  SetArrayLength(Flows, 2);
  Flows[0] := 'Render';
  Flows[1] := 'Capture';
  for F := 0 to 1 do begin
    Base := 'SOFTWARE\Microsoft\Windows\CurrentVersion\MMDevices\Audio\' + Flows[F];
    if RegGetSubkeyNames(HKLM64, Base, Keys) then
      for I := 0 to GetArrayLength(Keys) - 1 do
        if RegQueryDWordValue(HKLM64, Base + '\' + Keys[I], 'DeviceState', State)
           and (((State and $F) = 1) or ((State and $F) = 2))
           and RegQueryStringValue(HKLM64, Base + '\' + Keys[I] + '\Properties', DeviceNameValue, Name)
           and (Pos(Text, Name) > 0) then begin
          Result := True;
          Exit;
        end;
  end;
end;

// The name of an installed sound driver by VAC's author: VAC itself, or a VAC built into another product under
// its own name (for example by a broadcast audio processor). '' when there is none.
function VacDriverName: String;
var
  Keys: TArrayOfString;
  I: Integer;
  Base, Provider: String;
begin
  Result := '';
  Base := 'SYSTEM\CurrentControlSet\Control\Class\{4d36e96c-e325-11ce-bfc1-08002be10318}';
  if RegGetSubkeyNames(HKLM64, Base, Keys) then
    for I := 0 to GetArrayLength(Keys) - 1 do
      if RegQueryStringValue(HKLM64, Base + '\' + Keys[I], 'ProviderName', Provider)
         and (Pos('Muzychenko', Provider) > 0)
         and RegQueryStringValue(HKLM64, Base + '\' + Keys[I], 'DriverDesc', Result) then
        Exit;
  Result := '';
end;

function VacFound: Boolean;
begin
  Result := VacPresent;
end;

// VAC is there when its driver file, its uninstall entry, one of its endpoints or a driver by its author is found.
function FindVac: Boolean;
begin
  VacName := VacDriverName;
  Result := (VacName <> '') or FileExists(ExpandConstant('{sys}\drivers\vrtaucbl.sys'))
    or UninstallEntryFound(HKLM64, 'Virtual Audio Cable') or UninstallEntryFound(HKLM32, 'Virtual Audio Cable')
    or UninstallEntryFound(HKCU, 'Virtual Audio Cable') or EndpointFound('Virtual Audio Cable');
  if VacName = '' then VacName := 'Virtual Audio Cable';
end;

// The installed ASIO drivers, comma-separated ('' when none).
function AsioDrivers: String;
var
  Keys: TArrayOfString;
  I: Integer;
begin
  Result := '';
  if RegGetSubkeyNames(HKLM64, 'SOFTWARE\ASIO', Keys) then
    for I := 0 to GetArrayLength(Keys) - 1 do begin
      if Result <> '' then Result := Result + ', ';
      Result := Result + Keys[I];
    end;
end;

// VirtualDJ's home folder, where its own plug-ins live: the one it writes into the registry (the user can move it), else
// its default place of today or of older versions. '' when VirtualDJ is not there. HKCU, {localappdata}
// and {userdocs} are those of the account the setup runs in: with another administrator's password that is not the DJ's
// own, and then the HKLM entry, which VirtualDJ writes too, finds the folder.
function FindVdjHome: String;
var
  Dirs: TArrayOfString;
  I: Integer;
begin
  SetArrayLength(Dirs, 4);
  if '{#VdjHomeDir}' <> '' then
    Dirs[0] := '{#VdjHomeDir}'
  else begin
    if not RegQueryStringValue(HKCU, 'Software\VirtualDJ', 'HomeFolder', Dirs[0]) then Dirs[0] := '';
    if not RegQueryStringValue(HKLM64, 'Software\VirtualDJ', 'HomeFolder', Dirs[1]) then Dirs[1] := '';
    Dirs[2] := ExpandConstant('{localappdata}\VirtualDJ');
    Dirs[3] := ExpandConstant('{userdocs}\VirtualDJ');
  end;
  Result := '';
  for I := 0 to GetArrayLength(Dirs) - 1 do
    if (Dirs[I] <> '') and DirExists(Dirs[I]) then begin
      Result := RemoveBackslashUnlessRoot(Dirs[I]);
      Exit;
    end;
end;

function VdjFound: Boolean;
begin
  Result := VdjHome <> '';
end;

// Where 64-bit VirtualDJ looks for sound effects.
function VdjEffects(Param: String): String;
begin
  Result := VdjHome + '\Plugins64\SoundEffect';
end;

// Started by the program's Install update (DJAP passes /UPDATE=1 with /SILENT).
function IsUpdateRun: Boolean;
begin
  Result := ExpandConstant('{param:UPDATE|0}') = '1';
end;

// The program's options after an update: a test run (--ini <file>) passes its settings file as /RESTARTINI=<file>.
function RestartParams(Param: String): String;
begin
  Result := ExpandConstant('{param:RESTARTINI|}');
  if Result <> '' then Result := '--ini "' + Result + '"';
end;

function InitializeSetup: Boolean;
var
  Missing: String;
  I: Integer;
begin
  // an update from the program: it ends right after starting this setup - wait for it (at most 30 s)
  if IsUpdateRun then begin
    for I := 1 to 60 do begin
      if not CheckForMutexes('{#AppMutexes}') then Break;
      Sleep(500);
    end;
    Log(Format('Update run: the program has ended: %d', [Ord(not CheckForMutexes('{#AppMutexes}'))]));
  end;
  Missing := MissingDlls(CoreDlls);
  if Missing <> '' then begin
    SuppressibleMsgBox(FmtMessage(CustomMessage('CoreMissing'), [Missing]), mbCriticalError, MB_OK, IDOK);
    Result := False;
    Exit;
  end;
  MediaPresent := MissingDlls(MediaDlls) = '';
  VacPresent := FindVac;
  VdjHome := FindVdjHome;
  Log('System check: VirtualDJ folder "' + VdjHome + '"');
  // (a [Code] line must not start with "[": the compiler takes it for a section)
  Log(Format('System check: Windows components present, Media Foundation %d, VAC %d (%s), ASIO drivers "%s"', [
    Ord(MediaPresent), Ord(VacPresent), VacName, AsioDrivers]));
  Result := True;
end;

procedure InitializeWizard;
var
  Text: String;
begin
  VacPage := CreateOutputMsgPage(wpSelectTasks, CustomMessage('VacTitle'), CustomMessage('VacSubtitle'),
    CustomMessage('VacText'));
  Text := CustomMessage('MediaText');
  if not IsAdminInstallMode then Text := Text + #13#10#13#10 + CustomMessage('MediaNoAdmin');
  MediaPage := CreateInputOptionPage(VacPage.ID, CustomMessage('MediaTitle'), CustomMessage('MediaSubtitle'),
    Text, False, False);
  MediaPage.Add(CustomMessage('MediaInstall'));
  MediaPage.Values[0] := IsAdminInstallMode;
  MediaPage.CheckListBox.ItemEnabled[0] := IsAdminInstallMode;
#ifdef HaveVdj
  // a DJAP-VDJ.dll put there by hand is kept up to date from now on, whatever was chosen last time
  if VdjFound and FileExists(VdjEffects('') + '\DJAP-VDJ.dll') and not WizardIsComponentSelected('vdjplugin') then begin
    Log('The VirtualDJ plug-in is there already: updating it');
    WizardSelectComponents('vdjplugin');
    // the ticks are no longer those of the type in the list above them: "Custom", its last line
    WizardForm.TypesCombo.ItemIndex := WizardForm.TypesCombo.Items.Count - 1;
  end;
#endif
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  // the VAC and Media Foundation pages are about the program, not the plug-in
  Result := ((PageID = VacPage.ID) and (VacPresent or not WizardIsComponentSelected('program'))) or
            ((PageID = MediaPage.ID) and (MediaPresent or not WizardIsComponentSelected('program')));
end;

function AddMedia: Boolean;
begin
  Result := not MediaPresent and IsAdminInstallMode and MediaPage.Values[0] and not IsUpdateRun and
            WizardIsComponentSelected('program');
end;

function UpdateReadyMemo(Space, NewLine, MemoUserInfoInfo, MemoDirInfo, MemoTypeInfo, MemoComponentsInfo,
  MemoGroupInfo, MemoTasksInfo: String): String;
var
  Asio: String;
begin
  Result := MemoDirInfo + NewLine + NewLine;
  if MemoComponentsInfo <> '' then Result := Result + MemoComponentsInfo + NewLine + NewLine;
  if MemoTasksInfo <> '' then Result := Result + MemoTasksInfo + NewLine + NewLine;
  Result := Result + CustomMessage('ReadyChecks') + NewLine + Space + CustomMessage('ReadyCore') + NewLine;
  if MediaPresent then
    Result := Result + Space + CustomMessage('ReadyMediaOk') + NewLine
  else begin
    Result := Result + Space + CustomMessage('ReadyMediaMissing') + NewLine;
    if AddMedia then Result := Result + Space + CustomMessage('ReadyMediaAdd') + NewLine;
  end;
  if VacPresent then
    Result := Result + Space + FmtMessage(CustomMessage('ReadyVacFound'), [VacName]) + NewLine
  else
    Result := Result + Space + CustomMessage('ReadyVacMissing') + NewLine;
#ifdef HaveVdj
  if VdjFound then
    Result := Result + Space + FmtMessage(CustomMessage('ReadyVdjFound'), [VdjHome]) + NewLine
  else
    Result := Result + Space + CustomMessage('ReadyVdjMissing') + NewLine;
#endif
  Asio := AsioDrivers;
  if Asio <> '' then
    Result := Result + Space + FmtMessage(CustomMessage('ReadyAsio'), [Asio])
  else
    Result := Result + Space + CustomMessage('ReadyNoAsio');
end;

procedure InstallMediaPack;
var
  Code: Integer;
begin
  WizardForm.StatusLabel.Caption := CustomMessage('MediaBusy');
  WizardForm.ProgressGauge.Style := npbstMarquee;
  try
    if not Exec(ExpandConstant('{sys}\dism.exe'), '/online /add-capability /capabilityname:' + MediaCapability +
                ' /norestart /quiet', '', SW_HIDE, ewWaitUntilTerminated, Code) then
      Code := -1;
  finally
    WizardForm.ProgressGauge.Style := npbstNormal;
  end;
  if Code = 3010 then
    RestartWanted := True
  else if Code <> 0 then
    SuppressibleMsgBox(FmtMessage(CustomMessage('MediaFailed'), [IntToStr(Code)]), mbError, MB_OK, IDOK);
end;

// The folder of the installation this setup updates (the same AppId, the same kind), '' when none.
function PreviousDir: String;
var
  Key: String;
begin
  Key := 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{{#AppGuid}}_is1'; // AppId
  // only an installation of the same kind: a per-user setup never touches the one in Program Files
  if IsAdminInstallMode then begin
    if not RegQueryStringValue(HKLM64, Key, 'InstallLocation', Result) then Result := '';
  end else if not RegQueryStringValue(HKCU, Key, 'InstallLocation', Result) then
    Result := '';
end;

// Up to 0.1.57 the program was called AudioProcessor, in its own folder: its files go, the folder when empty.
procedure RemoveOldProgram;
var
  Dir: String;
begin
  Dir := RemoveBackslashUnlessRoot(PreviousDir);
  if (Dir = '') or (CompareText(Dir, RemoveBackslashUnlessRoot(ExpandConstant('{app}'))) = 0) or
     not FileExists(Dir + '\AudioProcessor.exe') then Exit;
  Log('Removing the old AudioProcessor files from ' + Dir);
  DeleteFile(Dir + '\AudioProcessor.exe');
  DeleteFile(Dir + '\AudioProcessorCmd.exe');
  DeleteFile(Dir + '\AudioProcessor.pdb');
  DeleteFile(Dir + '\AudioProcessorCmd.pdb');
  DeleteFile(Dir + '\LICENSE.txt');
  DeleteFile(Dir + '\README.md');
  DeleteFile(Dir + '\THIRD_PARTY.md');
  DeleteFile(Dir + '\unins000.exe');
  DeleteFile(Dir + '\unins000.dat');
  DeleteFile(Dir + '\unins000.msg');
  RemoveDir(Dir);
end;

// 0.1.106 put the plug-in into a bundle folder, VST3\DJAP.vst3; now it is VST3\DJAP\DJAP.vst3. The old folder goes
// (else a host would list DJAP twice); a module still loaded by DJ software is deleted when Windows starts again.
procedure RemoveOldPluginBundle;
var
  Dir, Module: String;
begin
  if not IsAdminInstallMode then Exit;
  Dir := ExpandConstant('{commoncf64}\VST3\DJAP.vst3');
  if not DirExists(Dir) then Exit;
  Log('Removing the plug-in bundle of an earlier version: ' + Dir);
  DelTree(Dir, True, True, True);
  Module := Dir + '\Contents\x86_64-win\DJAP.vst3';
  if FileExists(Module) then begin
    Log('The old plug-in is in use: deleted when Windows starts again');
    RestartReplace(Module, '');
  end;
end;

const
  RunKey = 'Software\Microsoft\Windows\CurrentVersion\Run';

// Does the user's Run value start the DJAP of this installation folder?
function RunValueIsOurs: Boolean;
var
  Cmd: String;
begin
  Result := RegQueryStringValue(HKCU, RunKey, '{#RunValue}', Cmd) and
            (Pos(Lowercase(ExpandConstant('{app}\DJAP.exe')), Lowercase(Cmd)) > 0);
end;

// "Start DJAP when Windows starts": the same value the program's menu item writes (Audio -> Start with Windows).
// Unticked, only an entry of this installation is removed. In an admin install HKCU is the installing user's.
procedure SetStartWithWindows;
begin
  // an update from the program keeps what the user set there (the task list is the first installation's)
  if IsUpdateRun or not WizardIsComponentSelected('program') then Exit;
  if WizardIsTaskSelected('startup') then begin
    if not RegWriteStringValue(HKCU, RunKey, '{#RunValue}', '"' + ExpandConstant('{app}\DJAP.exe') + '" --autostart') then
      Log('Start with Windows: the Run value could not be written');
  end else if RunValueIsOurs then
    RegDeleteValue(HKCU, RunKey, '{#RunValue}');
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssInstall then begin
    RemoveOldProgram;
    RemoveOldPluginBundle;
  end;
  if CurStep = ssPostInstall then begin
    SetStartWithWindows;
    if AddMedia then InstallMediaPack;
  end;
end;

function NeedRestart: Boolean;
begin
  Result := RestartWanted;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Dir: String;
begin
  // the start with Windows goes with the program (also when the program's menu item made it)
  if (CurUninstallStep = usUninstall) and RunValueIsOurs then RegDeleteValue(HKCU, RunKey, '{#RunValue}');
  // settings and own presets stay unless the user says otherwise (never in a silent uninstall)
  if (CurUninstallStep = usPostUninstall) and not UninstallSilent then begin
    Dir := ExpandConstant('{userappdata}\DJAP');
    if DirExists(Dir) and (MsgBox(FmtMessage(CustomMessage('DeleteSettings'), [Dir]), mbConfirmation,
                                  MB_YESNO or MB_DEFBUTTON2) = IDYES) then
      DelTree(Dir, True, True, True);
  end;
end;
