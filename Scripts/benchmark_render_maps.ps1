param(
    [string]$Project = "C:\00_Project\Unreal\WEVORA\WEVORA.uproject",
    [string]$UEEditorCmd = "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe",
    [int]$Seconds = 8,
    [int]$ResX = 1280,
    [int]$ResY = 720,
    [string]$OutDir = "C:\00_Project\Unreal\WEVORA\Saved\Benchmark"
)

$ErrorActionPreference = "Stop"
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$runs = @(
    @{ Name = "Playground_Baseline"; Map = "/Game/WEVORA/Maps/L_CombatPlayground"; Exec = "t.MaxFPS 0" },
    @{ Name = "SoloArena_Baseline";  Map = "/Game/WEVORA/Maps/L_SoloArenaPrototype"; Exec = "t.MaxFPS 0" },
    @{ Name = "ThirdPerson_Baseline"; Map = "/Game/ThirdPerson/Lvl_ThirdPerson"; Exec = "t.MaxFPS 0" },
    @{ Name = "Playground_LowPreset"; Map = "/Game/WEVORA/Maps/L_CombatPlayground"; Exec = "t.MaxFPS 0; r.DynamicGlobalIlluminationMethod 0; r.ReflectionMethod 0; r.Shadow.Virtual.Enable 0; r.VolumetricFog 0; r.AmbientOcclusionLevels 0; r.ScreenPercentage 75" }
)

$results = @()

foreach ($run in $runs) {
    $csvDir = Join-Path $OutDir $run.Name
    $logFile = Join-Path $OutDir "$($run.Name).log"
    New-Item -ItemType Directory -Force -Path $csvDir | Out-Null

    $execCmd = "$($run.Exec); csvprofile start"
    $argsList = @(
        "`"$Project`"",
        $run.Map,
        "-game",
        "-d3d12",
        "-windowed",
        "-ResX=$ResX",
        "-ResY=$ResY",
        "-unattended",
        "-nop4",
        "-nosplash",
        "-log",
        "-abslog=`"$logFile`"",
        "-csvDir=`"$csvDir`"",
        "-csvName=$($run.Name)",
        "-csvStartFrame=15",
        "-csvCaptureFrames=180",
        "-ExecCmds=`"$($run.Exec); quit`""
    )
    # Wait: use -seconds=$Seconds with -csvStartFrame instead of immediate quit
    $argsList[-1] = "-ExecCmds=`"$($run.Exec)`""
    $argsList += "-seconds=$Seconds"

    Write-Host "Running $($run.Name) ($($run.Map))..."
    $proc = Start-Process -FilePath $UEEditorCmd -ArgumentList $argsList -Wait -PassThru -NoNewWindow
    Write-Host "  ExitCode=$($proc.ExitCode)"

    $csvFile = Get-ChildItem -Path $csvDir -Filter "*.csv" -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    $entry = [ordered]@{
        name = $run.Name
        map = $run.Map
        exit_code = $proc.ExitCode
        csv_file = if ($csvFile) { $csvFile.FullName } else { $null }
        avg_fps = $null
        avg_frame_ms = $null
        avg_gpu_ms = $null
        avg_draw_calls = $null
        frames = 0
    }

    if ($csvFile) {
        $rows = Import-Csv $csvFile.FullName
        if ($rows.Count -gt 0) {
            # Skip first 10 frames for PSO/warmup stability if enough rows exist
            $sampleRows = if ($rows.Count -gt 30) { $rows | Select-Object -Skip 10 } else { $rows }
            $ftCol = ($sampleRows[0].PSObject.Properties.Name | Where-Object { $_ -eq "FrameTime" } | Select-Object -First 1)
            $gpuCol = ($sampleRows[0].PSObject.Properties.Name | Where-Object { $_ -eq "GPU/FrameTime" -or $_ -eq "GPUTime" -or $_ -eq "RenderThreadTime" } | Select-Object -First 1)
            $dcCol = ($sampleRows[0].PSObject.Properties.Name | Where-Object { $_ -eq "RHI/DrawCalls" -or $_ -eq "DrawCalls" } | Select-Object -First 1)

            if ($ftCol) {
                $ftVals = $sampleRows | ForEach-Object { [double]($_.$ftCol) } | Where-Object { $_ -gt 0 }
                if ($ftVals.Count -gt 0) {
                    $avgMs = ($ftVals | Measure-Object -Average).Average
                    $entry.avg_frame_ms = [math]::Round($avgMs, 2)
                    $entry.avg_fps = [math]::Round(1000.0 / $avgMs, 1)
                    $entry.frames = $ftVals.Count
                }
            }
            if ($gpuCol) {
                $gpuVals = $sampleRows | ForEach-Object { [double]($_.$gpuCol) } | Where-Object { $_ -ge 0 }
                if ($gpuVals.Count -gt 0) {
                    $entry.avg_gpu_ms = [math]::Round(($gpuVals | Measure-Object -Average).Average, 2)
                }
            }
            if ($dcCol) {
                $dcVals = $sampleRows | ForEach-Object { [double]($_.$dcCol) } | Where-Object { $_ -ge 0 }
                if ($dcVals.Count -gt 0) {
                    $entry.avg_draw_calls = [math]::Round(($dcVals | Measure-Object -Average).Average, 1)
                }
            }
        }
    }
    $results += [pscustomobject]$entry
}

$summaryPath = Join-Path $OutDir "benchmark-summary.json"
$results | ConvertTo-Json -Depth 4 | Set-Content -Path $summaryPath -Encoding UTF8
Write-Host "Summary written to $summaryPath"
$results | Format-Table -AutoSize
