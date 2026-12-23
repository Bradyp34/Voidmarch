#requires -Version 7.0
param(
    [ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Label='sample',
    [ValidateRange(1,2147483647)][int]$Seed=483404,
    [string]$GameExe="$PSScriptRoot\..\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe"
)
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$Game=(Get-Item -LiteralPath $GameExe).FullName
$Dir="$Root\Saved\Perf\$Label-$Seed-$([guid]::NewGuid().ToString('N'))"
$null=[IO.Directory]::CreateDirectory($Dir)
$Log="$Dir\Run.log"
$Flags="-game -VMVerify -VMPerf -VMSeed=$Seed -RenderOffscreen -ForceRes -windowed -ResX=1920 -ResY=1080 -unattended -NoSplash -NoP4 -NoSteam -nosound -dx11 -UseFixedTimeStep -FPS=60 -NoVSync"
$Clock=[Diagnostics.Stopwatch]::StartNew()
$Player=Start-Process -FilePath $Game -ArgumentList "$Flags -UserDir=""$Dir"" -abslog=""$Log"" -ExecCmds=""r.ScreenPercentage 100,t.MaxFPS 0,r.GPUStatsEnabled 1""" -WindowStyle Hidden -PassThru
if(!$Player.WaitForExit(600000)){$Player.Kill();throw "Timed out in $Dir"}
$Clock.Stop()
if($Player.ExitCode -or !(Select-String -LiteralPath $Log -Pattern 'VM PERF COMPLETE rooms=12 shots=[1-9]\d* errors=0' -Quiet)){
    throw "Incomplete frame test. Check $Log"
}
$Samples=@(Import-Csv -LiteralPath "$Dir\Saved\Frames.csv")
if($Samples.Count -ne 3600){throw "Wrong frame count in $Dir"}
function Measure-FrameSeries($Data,$Name) {
    $Values=[double[]]@($Data.$Name)
    [Array]::Sort($Values)
    foreach($P in 50,95,99,100){
        [math]::Round($Values[[math]::Ceiling($P*$Values.Length/100)-1],3)
    }
}
$Stats=foreach($Phase in 'all','load','gate','arrivals','fire','boss','loot'){
    $Data=if($Phase -eq 'all'){$Samples}else{$Samples|Where-Object phase -eq $Phase}
    $Frame=Measure-FrameSeries $Data wall
    $CPU=Measure-FrameSeries $Data game
    $GPU=Measure-FrameSeries $Data gpu
    $Render=Measure-FrameSeries $Data render
    $Rebuild=Measure-FrameSeries $Data rebuild
    [PSCustomObject]@{
        Label=$Label;Seed=$Seed;Phase=$Phase;Frames=$Data.Count
        P50=$Frame[0];P95=$Frame[1];P99=$Frame[2];Worst=$Frame[3]
        GameP95=$CPU[1];RenderP95=$Render[1];GpuP95=$GPU[1];RebuildP95=$Rebuild[1]
        OverBudget=@($Data|Where-Object {[double]$_.wall -gt 1000/60}).Count
        PeakMiB=[math]::Round(($Data|Measure-Object peak -Maximum).Maximum/1MB,1)
    }
}
if(!$Stats[0].GpuP95){Write-Warning 'GPU frame time unavailable from this RHI. Zero does not mean free.'}
$Stats|Export-Csv -LiteralPath "$Dir\Summary.csv" -UseQuotes AsNeeded
$Samples|Where-Object { $_.step -in 12,240,299 }|Select-Object room,step,rss,peak,actors,boxes,effects,live,shots |
    Export-Csv -LiteralPath "$Dir\Residency.csv" -UseQuotes AsNeeded
$Stats|Format-Table Phase,Frames,P50,P95,P99,Worst,GameP95,RenderP95,GpuP95,RebuildP95,OverBudget,PeakMiB
"Process seconds $([math]::Round($Clock.Elapsed.TotalSeconds,2))"
"Results in $Dir"
