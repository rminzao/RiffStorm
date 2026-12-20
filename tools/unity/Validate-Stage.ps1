#requires -Version 7.2
[CmdletBinding()]
param(
    [Parameter(Mandatory)] [string] $StageRoot,
    [Parameter(Mandatory)] [string] $WorkRoot,
    [Parameter(Mandatory)] [ValidateSet('Capture', 'Auto', 'All', 'VerifyLogs')] [string] $Mode,
    [ValidateRange(1, 900)] [int] $TimeoutSeconds = 150
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

# Never follow links out of an explicitly selected project or evidence folder.
function Resolve-StagePath([string] $Path) {
    if ($Path -notmatch '^[DE]:[\\/]' -or $Path.Substring(2) -match '[:"]') {
        throw "Use um caminho absoluto em D: ou E: para '$Path'."
    }
    $full = [IO.Path]::GetFullPath($Path)
    $cursor = $full
    while ($cursor) {
        if (Test-Path -LiteralPath $cursor) {
            $item = Get-Item -LiteralPath $cursor -Force
            if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
                throw "Caminho redirecionado recusado. $cursor"
            }
        }
        $cursor = Split-Path -LiteralPath $cursor
    }
    return $full
}

function Read-StageEvents([string] $File, [string[]] $Expected) {
    $path = Resolve-StagePath $File
    $lines = [IO.File]::ReadAllLines($path)
    $events = [Collections.Generic.List[string]]::new()
    foreach ($line in $lines) {
        if ($line -match 'Exception\b|Fatal error|Shader error|ReadPixels was called|^Crash!!!') {
            throw "Falha registrada em $path. $line"
        }
        $entry = $line.Trim()
        if ($entry.StartsWith('STAGE_')) {
            $events.Add($entry)
        }
    }
    if ($events.Count -ne $Expected.Length) {
        throw "Eventos ausentes ou duplicados em $path."
    }
    for ($i = 0; $i -lt $Expected.Length; $i++) {
        if ($events[$i] -cnotmatch $Expected[$i]) {
            throw "Evento inesperado em $path. $($events[$i])"
        }
    }
    return $events
}

function Assert-StageCapture([string] $Folder) {
    $events = Read-StageEvents (Join-Path $Folder 'frame.log') @(
        '^STAGE_NATIVE_OK notes=212 rate=44100$',
        '^STAGE_CAPTURE_OK 6200 ms 1280x720 frames=[0-9]+ lit=[0-9]+$'
    )
    $counts = [regex]::Match($events[1], 'frames=(\d+) lit=(\d+)$')
    $frames = [int]$counts.Groups[1].Value
    $lit = [int]$counts.Groups[2].Value
    $minimum = 1280 * 720 / 50
    if ($frames -lt 3 -or $lit -lt $minimum -or $lit -gt 1280 * 720 - $minimum) {
        throw 'Quadros ou luminosidade insuficientes na captura.'
    }
    $path = Resolve-StagePath (Join-Path $Folder 'palco.png')
    $image = [Drawing.Bitmap]::FromFile($path)
    try {
        if ($image.RawFormat.Guid -ne [Drawing.Imaging.ImageFormat]::Png.Guid -or
            $image.Width -ne 1280 -or $image.Height -ne 720) {
            throw "Esperava um PNG 1280x720 em $path."
        }
        # These are the same integer thresholds used by GarageStage.SaveFrame.
        $bright = 0
        $dark = 0
        for ($y = 0; $y -lt 720; ++$y) {
            for ($x = 0; $x -lt 1280; ++$x) {
                $pixel = $image.GetPixel($x, $y)
                $luma = [int]$pixel.R + 2 * [int]$pixel.G + [int]$pixel.B
                if ($luma -gt 240) { ++$bright }
                if ($luma -lt 160) { ++$dark }
            }
        }
        if ($bright -ne $lit -or $dark -lt $minimum) {
            throw "Contraste do PNG inválido ou incompatível com o log. Claros $bright, escuros $dark."
        }
    } finally {
        $image.Dispose()
    }
    Write-Output $events[1]
}

function Assert-StageAuto([string] $Folder) {
    $events = Read-StageEvents (Join-Path $Folder 'auto.log') @(
        '^STAGE_NATIVE_OK notes=212 rate=44100$',
        '^STAGE_AUDIO_OK position=[1-9][0-9]* rate=44100 frames=[1-9][0-9]* channels=2$',
        '^STAGE_END hits=212/212 combo=212 score=96200$'
    )
    $audio = [regex]::Match($events[1], 'position=(\d+) rate=44100 frames=(\d+)')
    if ([long]$audio.Groups[1].Value -gt [long]$audio.Groups[2].Value) {
        throw 'Posição de reprodução além do fim da faixa.'
    }
    Write-Output $events[1]
    Write-Output $events[2]
}

function Invoke-StagePlayer([string] $Folder, [ValidateSet('Capture', 'Auto')] [string] $Test) {
    $arguments = '-screen-fullscreen 0 -screen-width 1280 -screen-height 720'
    if ($Test -eq 'Capture') {
        $arguments += ' -logFile "{0}\frame.log" --demo --capture "{0}\palco.png" --time-ms 6200' -f $Folder
    } else {
        # Only the automatic mode mutes the AudioSource during playback.
        $arguments += ' -logFile "{0}\auto.log" --auto' -f $Folder
    }
    $player = Start-Process -FilePath (Join-Path $StageRoot 'RiffStormStage.exe') -ArgumentList $arguments `
        -WorkingDirectory $StageRoot -WindowStyle Hidden -PassThru
    try {
        if (-not $player.WaitForExit($TimeoutSeconds * 1000)) {
            if (-not $player.HasExited) {
                $player.Kill()
                [void]$player.WaitForExit(5000)
            }
            throw "Tempo excedido no teste $Test após $TimeoutSeconds segundos."
        }
        if ($player.ExitCode -ne 0) {
            throw "O player encerrou com código $($player.ExitCode) no teste $Test."
        }
    } finally {
        $player.Dispose()
    }
}

$StageRoot = Resolve-StagePath $StageRoot
$WorkRoot = Resolve-StagePath $WorkRoot
if (-not [IO.Directory]::Exists($StageRoot)) {
    throw "Pasta do palco ausente. $StageRoot"
}
if ($Mode -eq 'VerifyLogs') {
    Assert-StageAuto $WorkRoot
    Assert-StageCapture $WorkRoot
    return
}

foreach ($name in 'RiffStormStage.exe', 'RiffRhythm.dll', 'Asfalto.wav', 'dificil.json') {
    $inputFile = Resolve-StagePath (Join-Path $StageRoot $name)
    if (-not [IO.File]::Exists($inputFile)) {
        throw "Arquivo ausente. $inputFile"
    }
}

# A fresh run cannot inherit success markers from an earlier invocation.
$folder = Join-Path $WorkRoot ('stage-' + [guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($folder)
Write-Output "Evidências em $folder"
$priorTemp = $env:TEMP
$priorTmp = $env:TMP
$priorTmpDir = $env:TMPDIR
try {
    $env:TEMP = $env:TMP = $env:TMPDIR = $folder
    if ($Mode -in 'Capture', 'All') {
        Invoke-StagePlayer $folder Capture
        Assert-StageCapture $folder
    }
    if ($Mode -in 'Auto', 'All') {
        Invoke-StagePlayer $folder Auto
        Assert-StageAuto $folder
    }
} finally {
    $env:TEMP = $priorTemp
    $env:TMP = $priorTmp
    $env:TMPDIR = $priorTmpDir
}
