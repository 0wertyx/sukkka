param([Parameter(Mandatory=$true)][string]$Setup)
$ErrorActionPreference = 'Stop'
$dir = Join-Path $env:ProgramFiles 'Lingua'
$clsid = '{9C025F11-D1A2-4ADB-98B6-54848C9DC317}'
$cls = "SOFTWARE\Classes\CLSID\$clsid\InprocServer32"
$profile = "SOFTWARE\Microsoft\CTF\TIP\$clsid"
function Read-MachineValue([string]$view,[string]$key,[string]$name='') {
    $base = [Microsoft.Win32.RegistryKey]::OpenBaseKey('LocalMachine',$view)
    try { $item=$base.OpenSubKey($key); if ($item) { try { return $item.GetValue($name) } finally { $item.Dispose() } } } finally { $base.Dispose() }
}
function Has-Key([string]$view,[string]$key) {
    $base=[Microsoft.Win32.RegistryKey]::OpenBaseKey('LocalMachine',$view)
    try { $item=$base.OpenSubKey($key); if ($item) { $item.Dispose(); return $true }; return $false } finally { $base.Dispose() }
}
if ((Test-Path -LiteralPath $dir) -or (Has-Key Registry64 $profile) -or (Has-Key Registry32 $profile) -or (Has-Key Registry64 $cls) -or (Has-Key Registry32 $cls)) { throw 'Existing installation: refusing to change it.' }
$installed=$false
try {
    $r=Start-Process -FilePath $Setup -ArgumentList '/S' -Wait -PassThru
    if ($r.ExitCode) { throw "Installer exit $($r.ExitCode)" }; $installed=$true
    foreach ($pair in @(@('Registry64','LinguaTip.dll'),@('Registry32','LinguaTip32.dll'))) {
        if ((Read-MachineValue $pair[0] $cls) -ne (Join-Path $dir $pair[1])) { throw "COM server missing: $($pair[0])" }
        foreach ($lang in '00000409','00000419','00000415','00000422') {
            if (!(Has-Key $pair[0] "$profile\LanguageProfile\0x$lang\{DBFB444B-2839-41C7-92B2-DEA01D5C09AD}")) { throw "Missing TSF profile $lang in $($pair[0])" }
        }
    }
} finally {
    if ($installed) {
        # _?= waits for the actual uninstaller process, not its temporary launcher.
        $u=Start-Process -FilePath (Join-Path $dir 'Uninstall.exe') -ArgumentList "/S _?=$dir" -Wait -PassThru
        if ($u.ExitCode) { throw "Uninstaller exit $($u.ExitCode)" }
        if (Test-Path -LiteralPath (Join-Path $dir 'Uninstall.exe')) { Remove-Item -LiteralPath (Join-Path $dir 'Uninstall.exe') }
        if (Test-Path -LiteralPath $dir) { [System.IO.Directory]::Delete($dir,$false) }
    }
}
foreach ($v in 'Registry64','Registry32') { if ((Has-Key $v $cls) -or (Has-Key $v $profile)) { throw "TSF/COM residue in $v" } }
if (Has-Key Registry64 'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Lingua.Desktop') { throw 'ARP residue' }
'Install/remove: verified both COM views, all four TSF profiles and removal.'
