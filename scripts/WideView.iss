; Build from a vc6 package build. See the Windows installer section in README.md.
#ifndef BuildDir
  #define BuildDir "..\build\vc6"
#endif
#ifndef BuildId
  #define BuildId "local"
#endif

[Setup]
AppId=bommerts.WideViewRTS
AppName=WideView RTS
AppVersion={#BuildId}
AppVerName=WideView RTS
AppPublisher=bommerts
AppSupportURL=https://github.com/bommerts/GeneralsGameCode
DefaultDirName={localappdata}\Programs\WideView RTS
PrivilegesRequired=lowest
DisableWelcomePage=yes
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=no
DisableFinishedPage=yes
WizardStyle=modern
OutputBaseFilename=WideView-Setup
OutputDir=..\build
Compression=lzma2
SolidCompression=yes

[Files]
Source: "{#BuildDir}\Generals\WideView.exe"; DestDir: "{app}"; Flags: ignoreversion; Check: HasBase
Source: "{#BuildDir}\GeneralsMD\WideViewExpansion.exe"; DestDir: "{app}"; Flags: ignoreversion; Check: HasExpansion
Source: "WideView.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BuildDir}\_deps\gamespy-src\LICENSE"; DestDir: "{app}"; DestName: "GameSpy-LICENSE.txt"; Flags: ignoreversion
Source: "{#BuildDir}\_deps\stb-src\LICENSE"; DestDir: "{app}"; DestName: "stb-LICENSE.txt"; Flags: ignoreversion

[Icons]
Name: "{userdesktop}\WideView - Base Game"; Filename: "{app}\WideView.exe"; WorkingDir: "{code:BasePath}"; Parameters: "-useCwd"; IconFilename: "{code:BasePath}\Generals.exe"; Check: HasBase
Name: "{userdesktop}\WideView - Expansion"; Filename: "{app}\WideViewExpansion.exe"; WorkingDir: "{code:ExpansionPath}"; Parameters: "{code:ExpansionArgs}"; IconFilename: "{code:ExpansionPath}\Generals.exe"; Check: HasExpansion
Name: "{userprograms}\WideView RTS\WideView - Base Game"; Filename: "{app}\WideView.exe"; WorkingDir: "{code:BasePath}"; Parameters: "-useCwd"; IconFilename: "{code:BasePath}\Generals.exe"; Check: HasBase
Name: "{userprograms}\WideView RTS\WideView - Expansion"; Filename: "{app}\WideViewExpansion.exe"; WorkingDir: "{code:ExpansionPath}"; Parameters: "{code:ExpansionArgs}"; IconFilename: "{code:ExpansionPath}\Generals.exe"; Check: HasExpansion
Name: "{userprograms}\WideView RTS\Controls and credits"; Filename: "{app}\WideView.txt"

[Code]
var
  BaseDir, ExpansionDir: String;
  BrowseButton: TNewButton;

function HasArchives(Dir, Suffix: String): Boolean;
begin
  Result := FileExists(Dir + '\INI' + Suffix + '.big') and
            FileExists(Dir + '\W3D' + Suffix + '.big') and
            FileExists(Dir + '\Textures' + Suffix + '.big') and
            FileExists(Dir + '\Window' + Suffix + '.big');
end;

function HasBase: Boolean;
begin
  Result := BaseDir <> '';
end;

function HasBundledData: Boolean;
begin
  Result := HasArchives(ExpansionDir + '\ZH_Generals', '') or HasArchives(ExpansionDir, '');
end;

function HasExpansion: Boolean;
begin
  Result := (ExpansionDir <> '') and (HasBase or HasBundledData);
end;

function BasePath(Param: String): String;
begin
  Result := BaseDir;
end;

function ExpansionPath(Param: String): String;
begin
  Result := ExpansionDir;
end;

function ExpansionArgs(Param: String): String;
begin
  Result := '-useCwd';
  { The engine already scans subfolders of the working directory. }
  if HasExpansion and not HasBundledData then
    Result := Result + ' -dataDir "' + BaseDir + '"';
end;

procedure CheckFolder(Dir: String);
begin
  if not (FileExists(Dir + '\Generals.exe') and FileExists(Dir + '\mss32.dll') and
          FileExists(Dir + '\binkw32.dll')) then Exit;
  if HasArchives(Dir, 'ZH') then begin
    if not HasExpansion then ExpansionDir := Dir;
  end else if not HasBase and HasArchives(Dir, '') then
    BaseDir := Dir;
end;

procedure Probe(Dir: String);
begin
  Dir := RemoveBackslashUnlessRoot(RemoveQuotes(Trim(Dir)));
  StringChangeEx(Dir, '/', '\', True);
  if (Copy(Dir, 2, 2) <> ':\') or not DirExists(Dir) then Exit;
  CheckFolder(Dir);
  CheckFolder(Dir + '\Command and Conquer Generals');
  CheckFolder(Dir + '\Command and Conquer Generals Zero Hour');
  CheckFolder(Dir + '\Command & Conquer Generals');
  CheckFolder(Dir + '\Command & Conquer Generals - Zero Hour');
end;

procedure ProbeRegistry(Root: Integer; Key, Value: String);
var
  Dir: String;
begin
  if RegQueryStringValue(Root, Key, Value, Dir) then Probe(Dir);
end;

procedure ProbeSteam(Root: Integer);
var
  Key: String;
begin
  Key := 'Software\Microsoft\Windows\CurrentVersion\Uninstall\Steam App ';
  ProbeRegistry(Root, Key + '2229870', 'InstallLocation');
  ProbeRegistry(Root, Key + '2732960', 'InstallLocation');
end;

procedure DetectGames;
var
  Key, Dir: String;
begin
  Key := 'Software\Electronic Arts\EA Games\';
  ProbeRegistry(HKLM32, Key + 'Generals', 'InstallPath');
  ProbeRegistry(HKLM32, Key + 'Command and Conquer Generals Zero Hour', 'InstallPath');
  ProbeRegistry(HKLM32, 'Software\EA Games\Command and Conquer Generals Zero Hour', 'Install Dir');
  ProbeRegistry(HKLM32, Key + 'Command and Conquer The First Decade', 'gr_folder');
  ProbeRegistry(HKLM32, Key + 'Command and Conquer The First Decade', 'zh_folder');
  ProbeSteam(HKLM32);
  if IsWin64 then ProbeSteam(HKLM64);
  if RegQueryStringValue(HKCU, 'Software\Valve\Steam', 'SteamPath', Dir) then
    Probe(Dir + '\steamapps\common');
  Probe(ExpandConstant('{commonpf}\EA Games\Command and Conquer Generals Zero Hour'));
  if IsWin64 then
    Probe(ExpandConstant('{commonpf64}\EA Games\Command and Conquer Generals Zero Hour'));
end;

function InitializeSetup: Boolean;
var
  Dir, Prompt: String;
begin
  DetectGames;
  Result := HasBase or HasExpansion;
  while not Result do begin
    if WizardSilent then Exit;
    if ExpansionDir <> '' then
      Prompt := 'The expansion also needs base game files. Select the installed base game folder.'
    else
      Prompt := 'Install the original game first, then select its folder containing Generals.exe.';
    if not BrowseForFolder(Prompt, Dir, False) then Exit;
    Probe(Dir);
    Result := HasBase or HasExpansion;
    if not Result then
      MsgBox('Required game files are missing. Choose another folder or cancel and repair the original installation.', mbError, MB_OK);
  end;
end;

function InstallSummary(Space, NewLine: String): String;
begin
  Result := 'Setup will add these desktop and Start menu shortcuts.' + NewLine;
  if HasBase then Result := Result + NewLine + 'WideView - Base Game' + NewLine + Space + BaseDir + NewLine;
  if HasExpansion then Result := Result + NewLine + 'WideView - Expansion' + NewLine + Space + ExpansionDir + NewLine;
  Result := Result + NewLine + 'Your original game files will stay in place.' + NewLine +
    'Zoom with the mouse wheel. In campaign or skirmish, use = or + to speed up, - to slow down and Backspace to reset. Number pad +, - and * also work.';
end;

function UpdateReadyMemo(Space, NewLine, MemoUserInfoInfo, MemoDirInfo, MemoTypeInfo,
  MemoComponentsInfo, MemoGroupInfo, MemoTasksInfo: String): String;
begin
  Result := InstallSummary(Space, NewLine);
end;

procedure FindMissingGame(Sender: TObject);
var
  Dir: String;
begin
  if not BrowseForFolder('Select the other installed game folder containing Generals.exe.', Dir, False) then Exit;
  Probe(Dir);
  BrowseButton.Visible := not (HasBase and HasExpansion);
  if BrowseButton.Visible then
    MsgBox('Could not find the other game here. You can still install the game listed.', mbInformation, MB_OK);
  WizardForm.ReadyMemo.Text := InstallSummary('    ', #13#10);
end;

procedure InitializeWizard;
begin
  BrowseButton := TNewButton.Create(WizardForm);
  BrowseButton.Parent := WizardForm;
  BrowseButton.SetBounds(WizardForm.Bevel.Left + ScaleX(12), WizardForm.NextButton.Top,
    ScaleX(122), WizardForm.NextButton.Height);
  BrowseButton.Caption := 'Find another game...';
  BrowseButton.OnClick := @FindMissingGame;
  BrowseButton.Visible := False;
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  BrowseButton.Visible := (CurPageID = wpReady) and not (HasBase and HasExpansion);
end;
