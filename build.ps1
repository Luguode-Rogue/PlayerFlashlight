$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$true
Push-Location $PSScriptRoot
try {
    $pc=$env:PAPYRUS_COMPILER
    if (!$pc -or !$env:PAPYRUS_BASE -or !$env:MCM_PSC) {throw 'Set PAPYRUS_COMPILER, PAPYRUS_BASE and MCM_PSC'}
    New-Item -ItemType Directory -Force build/papyrus,dist/Scripts | Out-Null
    if (!(Test-Path build/papyrus/import/Institute_Papyrus_Flags.flg)) { Expand-Archive -LiteralPath $env:PAPYRUS_BASE -DestinationPath build/papyrus/import -Force }
    Copy-Item -LiteralPath "$env:MCM_PSC/MCM.psc" -Destination build/papyrus/import -Force
    Copy-Item PFControls.psc,Compile.cs build/papyrus
    Push-Location build/papyrus
    try {
        & "$env:WINDIR/Microsoft.NET/Framework/v4.0.30319/csc.exe" /nologo /platform:x86 "/reference:$pc/PCompiler.dll" Compile.cs
        ./Compile.exe $pc "$PWD;$PWD/import" PFControls
        $asm=[IO.File]::ReadAllText("$PWD/PFControls.pas") -replace '(?m)^  \.source "[^"]*"','  .source "PFControls.psc"' -replace '(?m)^  \.(user|computer) "[^"]*"','  .$1 "PlayerFlashlight"'
        [IO.File]::WriteAllText("$PWD/PFControls.pas",$asm)
        & "$pc/PapyrusAssembler.exe" PFControls
        Copy-Item PFControls.pex ../../dist/Scripts
    } finally {Pop-Location}
    xmake f -y -p windows -a x64 -m releasedbg --runtimes=MT
    xmake -y -j 8 PlayerFlashlight
    # Keep commonlib source diagnostics relative, without shifting offsets.
    $dll = Join-Path $PSScriptRoot 'dist/F4SE/Plugins/PlayerFlashlight.dll'
    $image = [IO.File]::ReadAllBytes($dll)
    $prefix = [Text.Encoding]::UTF8.GetBytes("$PSScriptRoot\")
    $latin = [Text.Encoding]::Latin1
    $path = $latin.GetString($prefix) + 'vendor\commonlibf4\include\'
    $paths = [regex]::Matches($latin.GetString($image),'(?i)' + [regex]::Escape($path) + '[^\x00]+\.h\x00')
    foreach ($match in $paths) {
        [Text.Encoding]::ASCII.GetBytes('PlayerFlashlight/'.PadRight($prefix.Length,'/')).CopyTo($image,$match.Index)
    }
    if ($paths.Count) { [IO.File]::WriteAllBytes($dll,$image) }
    $menu = 'MCM/Config/PlayerFlashlight'
    New-Item -ItemType Directory -Force -Path "dist/$menu" | Out-Null
    Copy-Item -LiteralPath "$menu/keybinds.json","$menu/config.json","$menu/settings.ini" -Destination "dist/$menu" -Force
    Get-FileHash 'dist/F4SE/Plugins/PlayerFlashlight.dll',"dist/$menu/config.json","dist/$menu/settings.ini"
} finally { Pop-Location }
