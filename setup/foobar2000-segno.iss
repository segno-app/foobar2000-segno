; Setup of Segno for foobar2000 (Inno Setup 6.5 or newer), built by scripts/build-setup.ps1.
; It makes a foobar2000 of its own for Segno: a portable one, for this user only, without administrator rights, file types or registry
; entries of foobar2000. A foobar2000 that is there already is not touched. foobar2000 and Columns UI are not in this file: setup gets
; them from their makers, at a fixed version and checksum, and only when it needs them.

#ifndef AppVersion
  #error AppVersion is required
#endif
#define Foobar "2.26.4"
#define FoobarUrl "https://www.foobar2000.org/downloads/foobar2000-x64_v" + Foobar + ".exe"
#define FoobarSha256 "457347f6124a759208e3a24425351c864072be8394b0c8ea55b1efa7b8730d12"
#define ColumnsUI "3.7.1"
#define ColumnsUIUrl "https://github.com/reupen/columns_ui/releases/download/v" + ColumnsUI + "/foo_ui_columns-" + ColumnsUI + ".x86-x64.fb2k-component"
#define ColumnsUISha256 "c02327c2f407a2fa0717e4c9d90eb1bfed849561f6103f6f58b618f61651e296"

[Setup]
AppId={{5E0C7B36-1F4D-4C8A-9B52-7D3A60E81F94}
AppName=Segno for foobar2000
AppVersion={#AppVersion}
AppPublisher=The Segno Authors
AppPublisherURL=https://github.com/segno-app/foobar2000-segno
VersionInfoVersion={#AppVersion}
PrivilegesRequired=lowest
DefaultDirName={autopf}\Segno for foobar2000
DisableDirPage=yes
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; The first long-lived Windows 10 whose own tar unpacks a .zip
MinVersion=10.0.17763
Compression=lzma2/ultra64
SolidCompression=yes
OutputBaseFilename=segno-foobar2000-{#AppVersion}-x64-setup
SetupIconFile=segno.ico
UninstallDisplayIcon={app}\segno.ico
WizardStyle=modern
CloseApplications=no

[Files]
Source: "..\out\package\*"; DestDir: "{app}\profile\user-components-x64\foo_segno"; Flags: ignoreversion
Source: "segno.ico"; DestDir: "{app}"; Flags: ignoreversion
; Columns UI as foobar2000's window, with the Segno panel alone in it. Only for a new install: later they are the user's.
Source: "profile\*"; DestDir: "{app}\profile"; Flags: recursesubdirs onlyifdoesntexist uninsneveruninstall
Source: "{#FoobarUrl}"; DestDir: "{tmp}"; DestName: "foobar2000-setup.exe"; Hash: "{#FoobarSha256}"; ExternalSize: 8386768; Flags: external download ignoreversion; Check: NeedsFoobar
Source: "{#ColumnsUIUrl}"; DestDir: "{tmp}"; DestName: "columns-ui.zip"; Hash: "{#ColumnsUISha256}"; ExternalSize: 8000000; Flags: external download ignoreversion; Check: NeedsColumnsUI

[Icons]
Name: "{userprograms}\Segno for foobar2000"; Filename: "{app}\foobar2000.exe"; IconFilename: "{app}\segno.ico"; Comment: "Plays the music of your Segno server"

[Run]
Filename: "{app}\foobar2000.exe"; Description: "Start foobar2000 with Segno"; Flags: nowait postinstall skipifsilent

[Code]
function SetEnvironmentVariable(Name, Value: String): Boolean; external 'SetEnvironmentVariableW@kernel32.dll stdcall setuponly';

function Foobar: String;
begin
  Result := ExpandConstant('{app}\foobar2000.exe');
end;

function ColumnsUI: String;
begin
  Result := ExpandConstant('{app}\profile\user-components-x64\foo_ui_columns\foo_ui_columns.dll');
end;

// Missing or older. A newer one that foobar2000 fetched itself stays.
function NeedsFoobar: Boolean;
var
  Found, Wanted: Int64;
begin
  Result := not GetPackedVersion(Foobar, Found) or not StrToVersion('{#Foobar}', Wanted) or (ComparePackedVersion(Found, Wanted) < 0);
end;

// Only when missing: its file names no version. foobar2000 updates it by itself.
function NeedsColumnsUI: Boolean;
begin
  Result := not FileExists(ColumnsUI);
end;

function IsRunning: Boolean;
var
  Stream: TFileStream;
begin
  Result := False;
  if not FileExists(Foobar) then Exit;
  try
    Stream := TFileStream.Create(Foobar, fmOpenReadWrite or fmShareExclusive);
    Stream.Free;
  except
    Result := True;
  end;
end;

// Our foobar2000 closes by its own command, so that it saves its settings and the queue's place.
function Quit: Boolean;
var
  Code, Tries: Integer;
begin
  if IsRunning then
    Exec(Foobar, '/exit', '', SW_HIDE, ewNoWait, Code);
  for Tries := 1 to 60 do
    if IsRunning then Sleep(250);
  Result := not IsRunning;
end;

// Removing it empties the folder. So it has to be new, ours (segno.ico is there), or hold only the profile that an earlier one left.
// /DIR= could name any other, such as the user's own foobar2000.
function IsForeign: Boolean;
var
  Dir: String;
  Find: TFindRec;
begin
  Result := False;
  Dir := ExpandConstant('{app}');
  if FileExists(Dir + '\segno.ico') then Exit;
  if FindFirst(Dir + '\*', Find) then
  try
    repeat
      if (Find.Name <> '.') and (Find.Name <> '..') and (CompareText(Find.Name, 'profile') <> 0) then Result := True;
    until not FindNext(Find);
  finally
    FindClose(Find);
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  if IsForeign then
    Result := 'There are files of something else in ' + ExpandConstant('{app}') + '. Setup needs a folder of its own.'
  else if not Quit then
    Result := 'foobar2000 with Segno is still open. Close it, then try again.';
end;

function UpdateReadyMemo(Space, NewLine, MemoUserInfoInfo, MemoDirInfo, MemoTypeInfo, MemoComponentsInfo, MemoGroupInfo, MemoTasksInfo: String): String;
begin
  Result := 'Setup makes a foobar2000 of its own for Segno. A foobar2000 you have already stays as it is.' + NewLine + NewLine;
  if NeedsFoobar then
    Result := Result + 'From foobar2000.org: foobar2000 {#Foobar}, freeware by Peter Pawlowski' + NewLine
      + Space + 'Licence: https://www.foobar2000.org/license' + NewLine;
  if NeedsColumnsUI then
    Result := Result + 'From github.com/reupen/columns_ui: Columns UI {#ColumnsUI}, under the LGPL 3.0' + NewLine;
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  Code: Integer;
  Done: Boolean;
  Folder: String;
begin
  if CurStep <> ssPostInstall then Exit;
  Folder := ExpandConstant('{tmp}');
  if FileExists(Folder + '\foobar2000-setup.exe') then
  begin
    // As the user, whatever rights it would like: a portable copy needs none. /D has to be the last and takes no quotes.
    SetEnvironmentVariable('__COMPAT_LAYER', 'RunAsInvoker');
    Done := Exec(Folder + '\foobar2000-setup.exe', '/S /PORTABLE /D=' + ExpandConstant('{app}'), '', SW_HIDE, ewWaitUntilTerminated, Code);
    SetEnvironmentVariable('__COMPAT_LAYER', ''); // or the foobar2000 that setup starts at its end would have it too
    if not Done or (Code <> 0) or not FileExists(Foobar) then
      RaiseException('foobar2000 could not be installed (' + IntToStr(Code) + ')');
  end;
  if FileExists(Folder + '\columns-ui.zip') then
  begin
    // Windows' own tar: Inno Setup's for .zip would put 7-Zip into this file, which has a licence to follow.
    ForceDirectories(ExtractFileDir(ColumnsUI));
    // It runs in the folder, because it doesn't take every letter in a path.
    if not Exec(ExpandConstant('{sys}\tar.exe'), '-xf columns-ui.zip x64/foo_ui_columns.dll', Folder, SW_HIDE,
      ewWaitUntilTerminated, Code) or (Code <> 0) or not CopyFile(Folder + '\x64\foo_ui_columns.dll', ColumnsUI, False) then
      RaiseException('Columns UI could not be installed');
  end;
end;

function InitializeUninstall: Boolean;
begin
  Result := Quit;
  if not Result then
    SuppressibleMsgBox('foobar2000 with Segno is still open. Close it, then try again.', mbError, MB_OK, IDOK);
end;

// The program goes. The settings, playlists and the sign-in go only when the user says so.
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Dir: String;
  Find: TFindRec;
  All: Boolean;
begin
  if CurUninstallStep <> usPostUninstall then Exit;
  Dir := ExpandConstant('{app}');
  All := SuppressibleMsgBox('Remove the settings, playlists and the sign-in too?', mbConfirmation, MB_YESNO or MB_DEFBUTTON2, IDNO) = IDYES;
  // Not the components that the user added
  DelTree(Dir + '\profile\user-components-x64\foo_segno', True, True, True);
  DelTree(Dir + '\profile\user-components-x64\foo_ui_columns', True, True, True);
  if FindFirst(Dir + '\*', Find) then
  try
    repeat
      if (Find.Name <> '.') and (Find.Name <> '..') and (All or (CompareText(Find.Name, 'profile') <> 0)) then
        DelTree(Dir + '\' + Find.Name, (Find.Attributes and FILE_ATTRIBUTE_DIRECTORY) <> 0, True, True);
    until not FindNext(Find);
  finally
    FindClose(Find);
  end;
  RemoveDir(Dir);
end;
