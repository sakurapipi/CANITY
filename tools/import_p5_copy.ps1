# Local, copy-only import. No Steam, no upload, no in-place migration and no overwrite.
# Close Preview before importing. Start from PowerShell, or pass -Source <file> -Slot 0..2.
[CmdletBinding()]
param([string] $Source,[ValidateRange(0,2)][int] $Slot=0)
$ErrorActionPreference='Stop'
if (!$Source) {
    Add-Type -AssemblyName System.Windows.Forms
    $dialog=New-Object System.Windows.Forms.OpenFileDialog
    $dialog.Filter='CANITY save copies (*.sav)|*.sav'
    $dialog.Title='Select an existing CANITY save to COPY (original will not be changed)'
    if ($dialog.ShowDialog() -ne [System.Windows.Forms.DialogResult]::OK) { return }
    $Source=$dialog.FileName
}
$file=Get-Item -LiteralPath $Source
if($file.PSIsContainer -or ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
   !$file.Length -or $file.Length -gt 16777216){throw 'Not a regular bounded CANITY save.'}
$parent=if($env:CANITY_DATA_DIR){$env:CANITY_DATA_DIR}else{$env:LOCALAPPDATA}
if(!$parent){throw 'No local profile base directory.'}
$base=[IO.Path]::GetFullPath($parent)
$dir=[IO.Path]::Combine($base,'CANITY-2.6-Preview-5')
[void][IO.Directory]::CreateDirectory($dir)
if(([IO.File]::GetAttributes($dir) -band [IO.FileAttributes]::ReparsePoint)){throw 'Preview directory is a junction/link; refusing.'}
$to=[IO.Path]::Combine($dir,('canity{0}.sav' -f $Slot))
if([IO.File]::Exists($to) -or (Get-ChildItem -LiteralPath $dir -File | Where-Object { $_.Name -like ('canity{0}.sav.*' -f $Slot) })){
    throw 'Slot already has a save or recovery file. Select an unused slot.'
}
# File.Copy with overwrite=false enforces slot exclusivity if two imports race.
[IO.File]::Copy($file.FullName,$to,$false)
Write-Output ('Copied to '+$to+'. Start Preview and Continue; invalid copies will be reported, not rewritten.')
