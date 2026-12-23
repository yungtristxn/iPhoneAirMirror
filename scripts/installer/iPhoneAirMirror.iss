; Generated constants/file entries come from Package-Installer.py after exhaustive
; portable-package verification. Compile through that script, not this file alone.
#if Ver != EncodeVer(6, 7, 3)
  #error The reviewed Inno Setup 6.7.3 compiler is required.
#endif
#include "package-config.iss"

[Setup]
AppId={#InstallerAppId}
AppName=iPhone Air Mirror
AppVersion={#AppVersion}
AppVerName=iPhone Air Mirror {#AppVersion}
DefaultDirName={#InstallDirectory}
DefaultGroupName=iPhone Air Mirror
PrivilegesRequired=lowest
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
MinVersion=10.0.15063
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=yes
AllowNetworkDrive=no
AllowUNCPath=no
AllowRootDirectory=no
; The codec worker has no window, so it cannot be asked to close.
CloseApplications=force
RestartApplications=no
SetupMutex=iPhoneAirMirror.Setup
UninstallFilesDir={app}\uninstall
UninstallDisplayIcon={app}\iPhoneAirMirror.exe
UninstallDisplayName=iPhone Air Mirror
UninstallRestartComputer=no
SetupIconFile={#IconFile}
OutputDir={#CompilerOutputDirectory}
OutputBaseFilename={#CompilerOutputName}
VersionInfoVersion={#NumericVersion}
VersionInfoTextVersion={#AppVersion}
VersionInfoProductName=iPhone Air Mirror
VersionInfoProductTextVersion={#AppVersion}
Compression=lzma2/max
SolidCompression=yes
; Follows the Windows light/dark setting. The images are transparent, so both
; appearances use the same files; the compiler stores them once.
WizardStyle=modern dynamic hidebevels
WizardSizePercent=100
WizardImageFile={#WizardLargeImages}
WizardImageFileDynamicDark={#WizardLargeImages}
WizardImageBackColor=none
WizardImageBackColorDynamicDark=none
WizardSmallImageFile={#WizardSmallImages}
WizardSmallImageFileDynamicDark={#WizardSmallImages}
WizardSmallImageBackColor=none
WizardSmallImageBackColorDynamicDark=none
#if TestOnly
CreateUninstallRegKey=no
UsePreviousAppDir=no
UsePreviousGroup=no
#else
AppMutex=iPhoneAirMirror.App
#endif

; Only stock texts that are filler, or wrong for one app with one running copy.
[Messages]
SetupWindowTitle=iPhone Air Mirror Setup
WinVersionTooLowError=iPhone Air Mirror needs Windows 10 version 1703 or later.
OnlyOnTheseArchitectures=iPhone Air Mirror needs 64-bit Windows on an Intel or AMD processor.
SetupAppRunningError=%1 is open.%n%nClose it, then click OK to continue.
UninstallAppRunningError=%1 is open.%n%nClose it, then click OK to continue.
ExitSetupMessage=Setup is not finished. Exit anyway?
WizardSelectTasks=Install iPhone Air Mirror
SelectTasksDesc=Version {#AppVersion}
SelectTasksLabel2=
WizardPreparing=Installing iPhone Air Mirror
PreparingDesc=Version {#AppVersion}
CannotContinue=
WizardInstalling=Installing iPhone Air Mirror
InstallingLabel=Version {#AppVersion}
FinishedHeadingLabel=iPhone Air Mirror is installed
FinishedLabel=
FinishedLabelNoIcons=
ClickFinish=
ConfirmUninstall=Uninstall %1?%n%nYour settings are kept.
WizardUninstalling=Uninstalling iPhone Air Mirror
UninstallStatusLabel=Version {#AppVersion}
StatusUninstalling=Removing files...
UninstalledAll=%1 was uninstalled.

#if !TestOnly
[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; Flags: unchecked

[Icons]
Name: "{autoprograms}\iPhone Air Mirror"; Filename: "{app}\iPhoneAirMirror.exe"; WorkingDir: "{app}"; Check: WorkerIsReady
Name: "{autodesktop}\iPhone Air Mirror"; Filename: "{app}\iPhoneAirMirror.exe"; WorkingDir: "{app}"; Tasks: desktopicon; Check: WorkerIsReady

[Run]
Filename: "{app}\iPhoneAirMirror.exe"; Description: "Open iPhone Air Mirror"; Flags: nowait postinstall skipifsilent; Check: WorkerIsReady
#endif

; Files the beta installed and 1.0 no longer needs. PrepareToInstall has already
; proved that this folder belongs to iPhone Air Mirror.
[InstallDelete]
Type: filesandordirs; Name: "{app}\source"
Type: files; Name: "{app}\installed-SHA256SUMS.txt"
#if !TestOnly
Type: files; Name: "{autoprograms}\iPhone Air Mirror\iPhone Air Mirror.lnk"
Type: dirifempty; Name: "{autoprograms}\iPhone Air Mirror"
#endif

[Files]
#include "package-files.iss"

[Code]
type
  { Pinned Inno 6.7.3 uses a 32-bit Setup engine even for x64 install mode. }
  TStartupInfo32 = record
    cb, Reserved, Desktop, Title, X, Y, XSize, YSize: LongWord;
    XCountChars, YCountChars, FillAttribute, Flags: LongWord;
    ShowWindow, Reserved2Size: Word;
    Reserved2, StdInput, StdOutput, StdError: LongWord;
  end;
  TProcessInfo32 = record
    Process, Thread, ProcessId, ThreadId: LongWord;
  end;

const
  TryAgain = #13#10#13#10'Run Setup again. On Windows N, install the Media Feature Pack first.';

var
  WorkerPrepared: Boolean;
  WorkerFailure: String;

function SetErrorMode(Mode: LongWord): LongWord;
  external 'SetErrorMode@kernel32.dll stdcall';
function FileAttributes(const Filename: String): LongWord;
  external 'GetFileAttributesW@kernel32.dll stdcall';
function CreateWorkerProcess(ApplicationName, CommandLine: String;
  ProcessAttributes, ThreadAttributes: LongWord; InheritHandles: Integer;
  CreationFlags, Environment: LongWord; CurrentDirectory: String;
  var Startup: TStartupInfo32; var ProcessInfo: TProcessInfo32): Integer;
  external 'CreateProcessW@kernel32.dll stdcall';
function WaitForWorker(Handle, Milliseconds: LongWord): LongWord;
  external 'WaitForSingleObject@kernel32.dll stdcall';
function WorkerExitCode(Handle: LongWord; var ExitCode: LongWord): Integer;
  external 'GetExitCodeProcess@kernel32.dll stdcall';
function StopWorker(Handle, ExitCode: LongWord): Integer;
  external 'TerminateProcess@kernel32.dll stdcall';
function CloseWorkerHandle(Handle: LongWord): Integer;
  external 'CloseHandle@kernel32.dll stdcall';

function SafeAncestors(Path: String): Boolean;
var
  Attributes: LongWord;
  ErrorCode: Integer;
  Parent: String;
begin
  Result := True;
  Path := RemoveBackslashUnlessRoot(ExpandFileName(Path));
  while Path <> '' do begin
    Attributes := FileAttributes(Path);
    if Attributes = $FFFFFFFF then begin
      ErrorCode := DLLGetLastError;
      if (ErrorCode <> 2) and (ErrorCode <> 3) then begin
        Result := False;
        Exit;
      end;
    end else if (Attributes and $400) <> 0 then begin
      Result := False;
      Exit;
    end;
    Parent := ExtractFileDir(Path);
    if Parent = Path then Break;
    Path := Parent;
  end;
end;

function FolderProblem(const Cause, NextStep: String): String;
begin
  Result := Cause + #13#10 + ExpandConstant('{app}') + #13#10#13#10 +
    'Nothing was changed. ' + NextStep;
end;

function TestBoundaryValid: Boolean;
begin
#if TestOnly
  Result :=
    (CompareText(RemoveBackslashUnlessRoot(ExpandFileName(ExpandConstant('{app}'))),
                 '{#TestInstallDirectoryPascal}') = 0) and
    SafeAncestors(ExpandConstant('{app}')) and
    SafeAncestors('{#TestDataDirectoryPascal}');
#else
  Result := True;
#endif
end;

function ProvisionExecutable(const Filename: String): String;
var
  Startup: TStartupInfo32;
  ProcessInfo: TProcessInfo32;
  CommandLine: String;
  ResultCode, WaitResult: LongWord;
  PreviousErrorMode: LongWord;
begin
  Result := '';
  Startup.cb := 68;
  Startup.Reserved := 0; Startup.Desktop := 0; Startup.Title := 0;
  Startup.X := 0; Startup.Y := 0; Startup.XSize := 0; Startup.YSize := 0;
  Startup.XCountChars := 0; Startup.YCountChars := 0; Startup.FillAttribute := 0;
  Startup.Flags := $81; { STARTF_USESHOWWINDOW | STARTF_FORCEOFFFEEDBACK }
  Startup.ShowWindow := 0; Startup.Reserved2Size := 0; Startup.Reserved2 := 0;
  Startup.StdInput := 0; Startup.StdOutput := 0; Startup.StdError := 0;
  ProcessInfo.Process := 0; ProcessInfo.Thread := 0;
  ProcessInfo.ProcessId := 0; ProcessInfo.ThreadId := 0;
  CommandLine := '"' + Filename + '" --provision-worker';
  { Inno Exec uses CREATE_DEFAULT_ERROR_MODE. Call CreateProcess directly so
    this error mode is actually inherited and missing DLLs cannot show UI. }
  PreviousErrorMode := SetErrorMode($8003);
  try
    try
      if CreateWorkerProcess(Filename, CommandLine, 0, 0, 0, $08000000, 0,
                             ExtractFileDir(Filename), Startup, ProcessInfo) = 0 then begin
        Result := 'The audio decoder could not start: ' + SysErrorMessage(DLLGetLastError) + '.';
        { Some Windows messages leave the program's name to be filled in. }
        StringChangeEx(Result, '%1', ExtractFileName(Filename), True);
      end else begin
        CloseWorkerHandle(ProcessInfo.Thread);
        try
          WaitResult := WaitForWorker(ProcessInfo.Process, 15000);
          if WaitResult <> 0 then begin
            StopWorker(ProcessInfo.Process, 1460);
            WaitForWorker(ProcessInfo.Process, 5000);
            Result := 'The audio decoder took too long to set up.';
          end else if WorkerExitCode(ProcessInfo.Process, ResultCode) = 0 then
            Result := 'The audio decoder could not be checked.'
          else if ResultCode <> 0 then
            Result := Format('The audio decoder could not be set up (error 0x%.8x).', [ResultCode]);
        finally
          CloseWorkerHandle(ProcessInfo.Process);
        end;
      end;
    except
      Result := 'The audio decoder could not be set up: ' + GetExceptionMessage;
    end;
  finally
    SetErrorMode(PreviousErrorMode);
  end;
  if Result <> '' then
    Result := Result + TryAgain;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Marker: String;
  Attributes: LongWord;
  ErrorCode: Integer;
begin
  Result := '';
  WorkerPrepared := False;
  WorkerFailure := 'The audio decoder was not set up.' + TryAgain;
  if not TestBoundaryValid then begin
    Result := 'This test installer only uses its own test folders, never another folder, a folder link or a folder it cannot open.';
    Exit;
  end;
  if not SafeAncestors(ExpandConstant('{app}')) then begin
    Result := FolderProblem('Setup cannot use this folder because it, or a folder above it, is a link or cannot be opened:',
      'Fix the folder, then run Setup again.');
    Exit;
  end;
  Marker := ExpandConstant('{app}\installation-owner.txt');
  Attributes := FileAttributes(ExpandConstant('{app}'));
  if Attributes = $FFFFFFFF then begin
    ErrorCode := DLLGetLastError;
    if (ErrorCode <> 2) and (ErrorCode <> 3) then begin
      Result := FolderProblem('Setup cannot read this folder:',
        'Check its permissions, then run Setup again.');
      Exit;
    end;
  end else begin
    { Every existing destination needs our marker, even if empty or impossible
      to enumerate. A denied directory listing must never mean "empty". }
    try
      if not FileExists(Marker) then
        Result := FolderProblem('This folder already exists, but is not marked as an iPhone Air Mirror installation:',
          'Move or rename the folder, then run Setup again.')
      else if CompareText(GetSHA256OfFile(Marker), '{#OwnerMarkerSha256}') <> 0 then
        Result := FolderProblem('This folder belongs to a different installation:',
          'Move or rename the folder, then run Setup again.');
    except
      Result := FolderProblem('Setup could not check whether this folder belongs to iPhone Air Mirror:',
        'Check its permissions, then run Setup again.');
    end;
    if Result <> '' then Exit;
  end;
  { PrepareToInstall failures stop setup before application files are changed.
    Probe the exact packaged executable bytes in the installer's temporary
    directory; the installed executable still needs its own separate ACL grant. }
  try
    ExtractTemporaryFile('iPhoneAirMirror-preflight.exe');
    Result := ProvisionExecutable(ExpandConstant('{tmp}\iPhoneAirMirror-preflight.exe'));
  except
    Result := 'The audio decoder could not be checked: ' + GetExceptionMessage + TryAgain;
  end;
end;

function InitializeUninstall: Boolean;
begin
  Result := TestBoundaryValid and SafeAncestors(ExpandConstant('{app}'));
  if not Result then
    SuppressibleMsgBox('The installation folder, or a folder above it, is now a link or cannot be opened:' + #13#10 +
      ExpandConstant('{app}') + #13#10#13#10 + 'Nothing was removed. Fix the folder, then uninstall again.', mbError, MB_OK, IDOK);
end;

procedure ProvisionWorker;
begin
  { Inno deliberately swallows file-callback exceptions. Record failure instead
    and make the final status/exit code fail closed; do not claim rollback. }
  try
    WorkerFailure := ProvisionExecutable(ExpandConstant('{app}\iPhoneAirMirror.exe'));
    WorkerPrepared := WorkerFailure = '';
  except
    WorkerPrepared := False;
    WorkerFailure := 'The audio decoder could not be set up: ' + GetExceptionMessage + TryAgain;
  end;
  if not WorkerPrepared then begin
    Log(WorkerFailure);
    SuppressibleMsgBox('iPhone Air Mirror is not ready.' + #13#10#13#10 + WorkerFailure,
      mbError, MB_OK, IDOK);
  end;
end;

function WorkerIsReady: Boolean;
begin
  Result := WorkerPrepared;
end;

function GetCustomSetupExitCode: Integer;
begin
  if WorkerPrepared then Result := 0 else Result := 20;
end;

procedure InitializeWizard;
begin
  { The label above the checkbox is empty, so the list takes its place. Lists
    draw their boxes 4 pixels in; the offset lines them up with the text. }
  WizardForm.SelectTasksLabel.Visible := False;
  WizardForm.TasksList.Top := WizardForm.SelectTasksLabel.Top;
  WizardForm.TasksList.Left := WizardForm.SelectTasksLabel.Left - 4;
end;

{ The heading and "open" checkbox sit beside the icon instead of above it. }
procedure CentreFinishedPage;
var
  Gap: Integer;
begin
  Gap := ScaleY(12);
  WizardForm.FinishedLabel.Visible := False;
  { Inno ends this caption with a line break. }
  WizardForm.FinishedHeadingLabel.Caption := SetupMessage(msgFinishedHeadingLabel);
  WizardForm.AdjustLabelHeight(WizardForm.FinishedHeadingLabel);
  WizardForm.FinishedHeadingLabel.Top := (WizardForm.FinishedPage.Height -
    WizardForm.FinishedHeadingLabel.Height - Gap - ScaleY(20)) div 2;
  WizardForm.RunList.Left := WizardForm.FinishedHeadingLabel.Left - 4;
  WizardForm.RunList.Top := WizardForm.FinishedHeadingLabel.Top +
    WizardForm.FinishedHeadingLabel.Height + Gap;
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if CurPageID = wpSelectTasks then
    WizardForm.NextButton.Caption := SetupMessage(msgButtonInstall);
  if (CurPageID = wpPreparing) and WizardForm.PreparingErrorBitmapImage.Visible
     and not WizardForm.NextButton.Enabled then
    WizardForm.PageNameLabel.Caption := 'iPhone Air Mirror was not installed';
  if CurPageID = wpFinished then begin
    WizardForm.NextButton.Left := WizardForm.CancelButton.Left;
    if not WorkerPrepared then begin
      WizardForm.FinishedHeadingLabel.Caption := 'iPhone Air Mirror is not ready';
      WizardForm.FinishedLabel.Caption := WorkerFailure;
      WizardForm.AdjustLabelHeight(WizardForm.FinishedLabel);
    end else if WizardForm.RunList.Visible then
      CentreFinishedPage;
  end;
end;

{ No [UninstallRun] or [UninstallDelete] entries: user data is never removed. }
