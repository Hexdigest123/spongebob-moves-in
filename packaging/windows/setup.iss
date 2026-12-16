; ISCC /DStage=<absolute Play tree> /DGameVersion=0.1.0 /O<dist> setup.iss
[Setup]
AppId=BikiniBottom.win-x64
AppMutex=BikiniBottom.win-x64.Running
SetupMutex=BikiniBottom.win-x64.Installing
AppName=SpongeBob: My Bikini Bottom
AppPublisher=merckel.dev
AppPublisherURL=https://merckel.dev/
AppVersion={#GameVersion}
VersionInfoVersion={#GameVersion}
SetupArchitecture=x64
PrivilegesRequired=lowest
DefaultDirName={localappdata}\Programs\Bikini Bottom
UsePreviousAppDir=yes
DisableDirPage=no
DisableProgramGroupPage=yes
DisableWelcomePage=no
WizardStyle=modern dynamic
WizardImageFile=welcome.png
WizardSmallImageFile={#Stage}\assets\desktop\bikini-bottom.png
SetupIconFile=..\bikini-bottom.ico
UninstallDisplayIcon={app}\bikini-bottom.exe
OutputBaseFilename=BikiniBottom-{#GameVersion}-win-x64-Setup
; A single solid stream with a 16 MiB dictionary for the binaries and media.
Compression=lzma2/max
LZMADictionarySize=16384
SolidCompression=yes

[Tasks]
Name: "desktopicon"; Description: "Create a &desktop shortcut"; Flags: unchecked

[Files]
Source: "{#Stage}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[InstallDelete]
Type: files; Name: "{userdesktop}\Bikini Bottom.lnk"; Check: RemovePreviousShortcut

[Icons]
Name: "{userprograms}\Bikini Bottom"; Filename: "{app}\bikini-bottom.exe"; WorkingDir: "{app}"
Name: "{userdesktop}\Bikini Bottom"; Filename: "{app}\bikini-bottom.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\bikini-bottom.exe"; WorkingDir: "{app}"; Description: "Launch SpongeBob: My Bikini Bottom"; Flags: postinstall nowait skipifsilent

[Code]
const
  UninstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\BikiniBottom.win-x64_is1';

function RemovePreviousShortcut: Boolean;
begin
  Result := (GetPreviousData('DesktopIcon', '') = 'yes') and
    not WizardIsTaskSelected('desktopicon');
end;

procedure RegisterPreviousData(PreviousDataKey: Integer);
begin
  if WizardIsTaskSelected('desktopicon') then
    SetPreviousData(PreviousDataKey, 'DesktopIcon', 'yes')
  else
    SetPreviousData(PreviousDataKey, 'DesktopIcon', 'no');
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  SaveRoot, Backup, Base, Source, Dest, Installed: String;
  OldVersion, NewVersion: Int64;
  I, Attempt: Integer;
  Names: array[0..4] of String;
begin
  Result := 'Close Bikini Bottom so it can finish saving, then try again.';
  if CheckForMutexes('BikiniBottom.win-x64.Running') then exit;
  Result := 'A newer version of Bikini Bottom is installed. Download the latest installer.';
  if RegQueryStringValue(HKCU, UninstallKey, 'DisplayVersion', Installed) and
     StrToVersion(Installed, OldVersion) and StrToVersion('{#GameVersion}', NewVersion) and
     (ComparePackedVersion(OldVersion, NewVersion) > 0) then exit;

  SaveRoot := ExpandConstant('{localappdata}\bikini-bottom\');
  Result := 'Please choose an installation folder outside the saved towns folder.';
  if Pos(Lowercase(SaveRoot), Lowercase(AddBackslash(ExpandConstant('{app}')))) = 1 then exit;
  Names[0] := 'layout.v1';
  Names[1] := 'layout.v1.town1';
  Names[2] := 'layout.v1.town2';
  Names[3] := 'layout.v1.town3';
  Names[4] := 'layout.v1.audio';
  Backup := '';
  Result := 'Setup could not verify a backup of your saves. Check free space and permissions in ' +
    SaveRoot + ' and try again. Your original files have not been replaced.';
  try
    for I := 0 to 4 do begin
      Source := SaveRoot + Names[I];
      if FileExists(Source) then begin
        if Backup = '' then begin
          Base := SaveRoot + 'Backups\' + GetDateTimeString('yyyymmdd-hhnnss', '-', '-');
          Backup := Base;
          Attempt := 0;
          while DirExists(Backup) or DirExists(Backup + '.partial') do begin
            Attempt := Attempt + 1;
            Backup := Base + '-' + IntToStr(Attempt);
          end;
          if not ForceDirectories(Backup + '.partial') then exit;
        end;
        Dest := Backup + '.partial\' + Names[I];
        if not CopyFile(Source, Dest, True) then exit;
        if GetSHA256OfFile(Source) <> GetSHA256OfFile(Dest) then exit;
      end;
    end;
    { Copies belong to the player, never to the installer's uninstall log. }
    if Backup <> '' then begin
      if not RenameFile(Backup + '.partial', Backup) then exit;
      Log('Verified saved towns in ' + Backup);
    end;
    Result := '';
  except
    Log(GetExceptionMessage);
  end;
end;
