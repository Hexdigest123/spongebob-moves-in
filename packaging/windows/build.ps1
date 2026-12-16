#requires -Version 7.0
param(
    [Parameter(Mandatory)][string]$Stage,
    [Parameter(Mandatory)][string]$Output,
    [Parameter(Mandatory)][ValidatePattern('^\d+\.\d+\.\d+$')][string]$Version
)
$ErrorActionPreference = 'Stop'
if (!$IsWindows) { throw 'Build Setup with pwsh on Windows x64.' }
foreach ($dir in $Stage, $Output) {
    if (![IO.Path]::IsPathFullyQualified($dir)) { throw "Expected an absolute path: $dir" }
}
$Stage = (Get-Item -LiteralPath $Stage).FullName
$Output = [IO.Path]::GetFullPath($Output)
if ([IO.Path]::GetRelativePath($Stage, $Output) -notmatch '^\.\.\\|^[A-Za-z]:\\') {
    throw 'Output must be outside the Play tree.'
}
foreach ($name in 'bikini-bottom.exe', 'controls.txt', 'credits.txt', 'manifest.json') {
    if (!(Test-Path -LiteralPath "$Stage\$name" -PathType Leaf)) { throw "Missing $name" }
}
foreach ($name in 'assets', 'licenses') {
    if (!(Get-ChildItem -LiteralPath "$Stage\$name" -File -Recurse)) { throw "Empty $name" }
}
if (!(Get-ChildItem -LiteralPath $Stage -File -Filter '*.dll')) { throw 'Missing runtime DLLs' }

$url = 'https://github.com/jrsoftware/issrc/releases/download/is-7_1_1/innosetup-7.1.1-x64.exe'
$sha256 = '8a5a6711c3766a6e5fb74f280ba0e3551e719ce94538d901fdbd1f8f9920b3f0'
$temp = Join-Path ([IO.Path]::GetTempPath()) "inno-$([guid]::NewGuid())"
$null = New-Item -ItemType Directory -Path $temp
try {
    $bootstrap = "$temp\inno.exe"
    Invoke-WebRequest -Uri $url -OutFile $bootstrap
    if ((Get-FileHash -LiteralPath $bootstrap -Algorithm SHA256).Hash -ne $sha256) {
        throw 'Inno Setup SHA-256 mismatch'
    }
    $options = "/CURRENTUSER /PORTABLE=1 /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /DIR=`"$temp\compiler`""
    $process = Start-Process $bootstrap -ArgumentList $options -Wait -PassThru
    if ($process.ExitCode) { throw "Inno Setup extraction failed: $($process.ExitCode)" }

    $null = [IO.Directory]::CreateDirectory($Output)
    & "$temp\compiler\ISCC.exe" /Qp "/DStage=$Stage" "/DGameVersion=$Version" "/O$Output" "$PSScriptRoot\setup.iss"
    if ($LASTEXITCODE) { throw "ISCC failed: $LASTEXITCODE" }
    Get-Item -LiteralPath "$Output\BikiniBottom-$Version-win-x64-Setup.exe"
} finally {
    Remove-Item -LiteralPath $temp -Recurse -Force
}
