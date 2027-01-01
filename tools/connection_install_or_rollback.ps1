# Install or undo only packaged files; never remove user music, saves or unrelated EXEs.
[CmdletBinding()]param([ValidateSet('Install','Rollback')][string]$Action='Install',
    [Parameter(Mandatory=$true)][string]$TargetDir)
$ErrorActionPreference='Stop'
$root=[IO.Path]::GetFullPath($TargetDir).TrimEnd('\')
$pkg=[IO.Path]::GetFullPath($PSScriptRoot).TrimEnd('\')
if ($root.Length -le 3 -or $root -eq $pkg -or
    $pkg.StartsWith($root+'\',[StringComparison]::OrdinalIgnoreCase) -or
    $root.StartsWith($pkg+'\',[StringComparison]::OrdinalIgnoreCase)) { throw 'Choose a separate application directory.' }
function Under([string]$base,[string]$rel) {
    if ([IO.Path]::IsPathRooted($rel) -or $rel.Contains(':') -or $rel.Split([char[]]'\/') -contains '..') {throw 'Invalid relative file name.'}
    $p=[IO.Path]::GetFullPath([IO.Path]::Combine($base,$rel))
    if (!$p.StartsWith($base+'\',[StringComparison]::OrdinalIgnoreCase)) {throw 'Path escapes the selected directory.'}
    # Do not overwrite or back up through a junction or a symbolic link.
    $cursor=$p
    while ($cursor -and $cursor.Length -ge $base.Length) {
        if ((Test-Path -LiteralPath $cursor) -and ((Get-Item -LiteralPath $cursor -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) {throw "Linked path is not an install target: $cursor"}
        if ($cursor -eq $base) {break}; $cursor=[IO.Path]::GetDirectoryName($cursor)
    }
    return $p
}
function HashFile([string]$path) {
    $sha=[Security.Cryptography.SHA256]::Create(); $stream=[IO.File]::OpenRead($path)
    try { return [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','') }
    finally { $stream.Dispose(); $sha.Dispose() }
}
function MkDir([string]$path) {[void][IO.Directory]::CreateDirectory($path)}
function ValidateEntry($r) {
    if ($r.name -notin @('CANITY_2.6.0_Connection.exe','README_Client.txt') -and
        $r.name -notmatch '^music[\\/].+') {throw 'Unexpected packaged file in manifest.'}
}
function RestoreSnapshot([string]$snap,$m,[bool]$checkNew) {
    if ($m.schema -ne 2 -or $m.target -ne $root) {throw 'Backup is not for this installation.'}
    # Check every prior file before modifying any installed one.
    foreach ($r in $m.files) {
        ValidateEntry $r
        $dest=Under $root $r.name
        if ($r.existed) {
            $saved=Under $snap ('prior\'+$r.name)
            if (!(Test-Path -LiteralPath $saved -PathType Leaf) -or (HashFile $saved) -ne $r.before) {throw "Backup mismatch: $($r.name)"}
        }
        if ($checkNew -and (Test-Path -LiteralPath $dest) -and (HashFile $dest) -ne $r.after) {throw "Installation changed since this backup: $($r.name)"}
    }
    foreach ($rel in $m.created_dirs) {
        if ($rel -ne 'music' -and $rel -notmatch '^music[\\/].+') {throw 'Unexpected directory in manifest.'}
        [void](Under $root $rel)
    }
    foreach ($r in $m.files) {
        $dest=Under $root $r.name
        if ($r.existed) {
            MkDir ([IO.Path]::GetDirectoryName($dest)); Copy-Item -LiteralPath (Under $snap ('prior\'+$r.name)) -Destination $dest -Force
            if ((HashFile $dest) -ne $r.before) {throw "Rollback verification failed: $($r.name)"}
        } elseif (Test-Path -LiteralPath $dest -PathType Leaf) {Remove-Item -LiteralPath $dest -Force}
    }
    foreach ($rel in @($m.created_dirs | Sort-Object Length -Descending)) {
        $dir=Under $root $rel
        if ([IO.Directory]::Exists($dir) -and [IO.Directory]::GetFileSystemEntries($dir).Length -eq 0) {[IO.Directory]::Delete($dir)}
    }
    [IO.File]::WriteAllText((Join-Path $snap 'restored.txt'),[DateTime]::UtcNow.ToString('o'))
}
if ($Action -eq 'Rollback') {
    $snap=Get-ChildItem -LiteralPath $root -Directory -Filter '.canity_v2_*' |
        Where-Object { (Test-Path -LiteralPath (Join-Path $_.FullName 'backup.json')) -and !(Test-Path -LiteralPath (Join-Path $_.FullName 'restored.txt')) } |
        Sort-Object Name -Descending | Select-Object -First 1
    if (!$snap) {throw 'No active v2 snapshot. For earlier packages use the installer that created their snapshot.'}
    $snapPath=Under $root $snap.Name
    $m=Get-Content -LiteralPath (Under $snapPath 'backup.json') -Raw -Encoding UTF8 | ConvertFrom-Json
    RestoreSnapshot $snapPath $m $true
    Write-Output "ROLLBACK_OK target=$root"; exit 0
}
if (!(Test-Path -LiteralPath (Join-Path $pkg 'CANITY_2.6.0_Connection.exe') -PathType Leaf)) {throw 'Missing packaged executable.'}
MkDir $root
$snap=Under $root ('.canity_v2_'+[DateTime]::UtcNow.ToString('yyyyMMdd_HHmmss_fffffff')+'_'+[guid]::NewGuid().ToString('N'))
$files=@('CANITY_2.6.0_Connection.exe')
if (Test-Path -LiteralPath (Join-Path $pkg 'README_Client.txt')) {$files+='README_Client.txt'}
if (Test-Path -LiteralPath (Join-Path $pkg 'music')) {
    $files+=@(Get-ChildItem -LiteralPath (Join-Path $pkg 'music') -Recurse -File | ForEach-Object {$_.FullName.Substring($pkg.Length+1)})
}
$records=@(); $created=@()
foreach ($rel in $files) {
    $src=Under $pkg $rel; $dest=Under $root $rel
    $dir=[IO.Path]::GetDirectoryName($dest)
    while ($dir -ne $root -and ![IO.Directory]::Exists($dir)) {
        $dr=$dir.Substring($root.Length+1); if ($created -notcontains $dr) {$created+=$dr}
        $dir=[IO.Path]::GetDirectoryName($dir)
    }
    if (Test-Path -LiteralPath $dest -PathType Container) {throw "File conflicts with a directory: $rel"}
    $rec=@{name=$rel;existed=[IO.File]::Exists($dest);after=(HashFile $src)}
    if ($rec.existed) {
        $old=Under $snap ('prior\'+$rel); MkDir ([IO.Path]::GetDirectoryName($old))
        Copy-Item -LiteralPath $dest -Destination $old
        $rec.before=HashFile $dest
        if ((HashFile $old) -ne $rec.before) {throw "Backup verification failed: $rel"}
    }
    $records+=$rec
}
$m=@{schema=2;target=$root;files=$records;created_dirs=$created}; MkDir $snap
$m | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $snap 'backup.json') -Encoding UTF8
try {
    foreach ($r in $records) {
        $dest=Under $root $r.name; MkDir ([IO.Path]::GetDirectoryName($dest))
        Copy-Item -LiteralPath (Under $pkg $r.name) -Destination $dest -Force
        if ((HashFile $dest) -ne $r.after) {throw "Install verification failed: $($r.name)"}
    }
} catch { $cause=$_; RestoreSnapshot $snap $m $false; throw $cause }
Write-Output "INSTALL_OK target=$root backup=$snap"
