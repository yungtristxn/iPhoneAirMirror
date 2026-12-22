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
WizardStyle=modern
#if TestOnly
CreateUninstallRegKey=no
UsePreviousAppDir=no
UsePreviousGroup=no
#else
AppMutex=iPhoneAirMirror.App
#endif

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
                             ExtractFileDir(Filename), Startup, ProcessInfo) = 0 then
        Result := 'Could not prepare the audio decoder: ' + SysErrorMessage(DLLGetLastError)
      else begin
        CloseWorkerHandle(ProcessInfo.Thread);
        try
          WaitResult := WaitForWorker(ProcessInfo.Process, 15000);
          if WaitResult <> 0 then begin
            StopWorker(ProcessInfo.Process, 1460);
            WaitForWorker(ProcessInfo.Process, 5000);
            Result := 'Preparing the audio decoder took too long';
          end else if WorkerExitCode(ProcessInfo.Process, ResultCode) = 0 then
            Result := 'Could not check the audio decoder'
          else if ResultCode <> 0 then
            Result := Format('Preparing the audio decoder failed (0x%.8x)', [ResultCode]);
        finally
          CloseWorkerHandle(ProcessInfo.Process);
        end;
      end;
    except
      Result := 'Could not prepare the audio decoder: ' + GetExceptionMessage;
    end;
  finally
    SetErrorMode(PreviousErrorMode);
  end;
  if Result <> '' then
    Result := Result + '. Windows N needs Microsoft''s Media Feature Pack. Install it, then run setup again.';
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Marker: String;
  Attributes: LongWord;
  ErrorCode: Integer;
begin
  Result := '';
  WorkerPrepared := False;
  WorkerFailure := 'The audio decoder was not prepared.';
  if not TestBoundaryValid then begin
    Result := 'The test installer is restricted to its compiled workspace app/data paths. Directory overrides, inaccessible ancestors and directory links are refused.';
    Exit;
  end;
  if not SafeAncestors(ExpandConstant('{app}')) then begin
    Result := 'The installation path contains an inaccessible directory or directory link. No existing files were changed.';
    Exit;
  end;
  Marker := ExpandConstant('{app}\installation-owner.txt');
  Attributes := FileAttributes(ExpandConstant('{app}'));
  if Attributes = $FFFFFFFF then begin
    ErrorCode := DLLGetLastError;
    if (ErrorCode <> 2) and (ErrorCode <> 3) then begin
      Result := 'The destination cannot be inspected safely. No existing files were changed.';
      Exit;
    end;
  end else begin
    { Every existing destination needs our marker, even if empty or impossible
      to enumerate. A denied directory listing must never mean "empty". }
    try
      if not FileExists(Marker) then
        Result := 'The destination already exists without the iPhone Air Mirror ownership marker. Use a fresh installation location; no existing files were changed.'
      else if CompareText(GetSHA256OfFile(Marker), '{#OwnerMarkerSha256}') <> 0 then
        Result := 'The destination ownership marker does not match iPhone Air Mirror. No existing files were changed.';
    except
      Result := 'The existing installation ownership marker could not be verified. No existing files were changed.';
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
    Result := 'The audio decoder could not be checked: ' + GetExceptionMessage;
  end;
end;

function InitializeUninstall: Boolean;
begin
  Result := TestBoundaryValid and SafeAncestors(ExpandConstant('{app}'));
  if not Result then
    SuppressibleMsgBox('The installation path no longer matches its safe location. Uninstall was cancelled without deleting files.', mbError, MB_OK, IDOK);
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
    WorkerFailure := 'Preparing the audio decoder failed: ' + GetExceptionMessage;
  end;
  if not WorkerPrepared then begin
    Log(WorkerFailure);
    SuppressibleMsgBox(WorkerFailure + #13#10 +
      'The app is not ready. Run setup again.',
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

procedure CurPageChanged(CurPageID: Integer);
begin
  if (CurPageID = wpFinished) and not WorkerPrepared then begin
    WizardForm.FinishedHeadingLabel.Caption := 'iPhone Air Mirror needs repair';
    WizardForm.FinishedLabel.Caption := WorkerFailure + #13#10#13#10 +
      'The app is not ready. Run setup again.';
    WizardForm.AdjustLabelHeight(WizardForm.FinishedLabel);
  end;
end;

{ No [UninstallRun] or [UninstallDelete] entries: user data is never removed. }
