# Packaged Development only. Engine inputs run through the normal title,
# controls menu and practice range. Never supply -VMVerify on this path.
param([string]$GameExe="$PSScriptRoot\..\Play\Windows\Voidmarch\Binaries\Win64\Voidmarch.exe")
$ErrorActionPreference='Stop'
$Root=(Get-Item -LiteralPath "$PSScriptRoot\..").FullName
$GameExe=(Get-Item -LiteralPath $GameExe).FullName
if($GameExe -notmatch '\\Binaries\\Win64\\Voidmarch\.exe$'){
    throw 'Use the packaged Development Win64 binary directly.'
}
$Token=[guid]::NewGuid().ToString('N')
$Run="$Root\Saved\ControlsPersistence\$Token"
$Profile="$Run\Profile"
$Ini="$Profile\Saved_$Token\Config\Windows\GameUserSettings.ini"
if(Test-Path -LiteralPath $Run){throw "Unexpected existing profile directory $Run"}
[IO.Directory]::CreateDirectory($Profile) | Out-Null

function Invoke-ControlsLaunch([string]$Name,[System.Collections.IDictionary]$Timeline){
    # DEFER schedules work on the next engine frame. Use one frame on each
    # key and leave a gap between taps. No desktop events or focus changes.
    $Commands=foreach($Entry in $Timeline.GetEnumerator()){
        $Frame=[int]$Entry.Key
        $Key=$Entry.Value
        if($Key -eq 'Ammo'){
            ('defer '*$Frame)+'getall VMPilot Kit'
        }else{
            ('defer '*$Frame)+"Input.+key $Key"
            ('defer '*($Frame+1))+"Input.-key $Key"
        }
    }
    $Log="$Run\$Name.log"
    $Flags='-game -nullrhi -nosound -unattended -NoSplash -NoP4 -NoSteam -benchmark -FPS=60 -seconds=3'
    $Flags+=" -UserDir=""$Profile"" -saveddirsuffix=$Token -abslog=""$Log"" -ExecCmds=""$($Commands -join ',')"""
    if($Flags.Length -gt 15600){throw 'Input sequence exceeds the command line budget.'}
    $Peer=Start-Process -FilePath $GameExe -ArgumentList $Flags -WindowStyle Hidden -PassThru
    if(!$Peer.WaitForExit(180000)){$Peer.Kill(); throw "Timed out. See $Log"}
    if($Peer.ExitCode -ne 0 -or !(Test-Path -LiteralPath $Log)){
        throw "$Name failed with exit code $($Peer.ExitCode). See $Log"
    }
    $Text=Get-Content -LiteralPath $Log -Raw
    if($Text -match 'Fatal error|Error:|Assertion failed|Unhandled Exception|Command not recognized' -or
       $Text -notmatch 'Load map complete /Game/Maps/Relay' -or !(Test-Path -LiteralPath $Ini)){
        throw "Expected a clean Development launch and isolated settings. See $Log"
    }
    Copy-Item -LiteralPath $Ini -Destination "$Run\$Name.ini"
    $Text
}

function Confirm-ControlsConfig([string]$Name,[hashtable]$Bindings){
    $Snapshot="$Run\$Name.ini"
    $Values=@{}
    $Reading=$false
    foreach($Line in Get-Content -LiteralPath $Snapshot){
        if($Line -match '^\['){$Reading=$Line -eq '[Voidmarch]';continue}
        if($Reading -and $Line -match '^([^=]+)=(.*)$'){$Values[$Matches[1]]=$Matches[2].Trim()}
    }
    $Expected=@{Sensitivity=0.115;ADSSensitivity=1.1;FieldOfView=100;Sound=0.82;Motion=0;HudScale=1.15;StickRate=225}
    foreach($Field in $Expected.Keys){
        if(!$Values.ContainsKey($Field) -or [Math]::Abs([double]$Values[$Field]-$Expected[$Field]) -gt .0001){
            throw "Unexpected $Field in $Snapshot. Use the latest Development package."
        }
    }
    if($Values.HighContrast -notin @('True','1')){throw "High contrast missing in $Snapshot"}
    foreach($Field in 'InvertControllerY','ToggleAim'){
        if($Values[$Field] -notin @('True','1')){throw "Missing enabled $Field in $Snapshot"}
    }
    foreach($Field in 'ToggleSprint','ToggleCrouch','DoubleTapDash'){
        if($Values[$Field] -notin @('False','0')){throw "Missing disabled $Field in $Snapshot"}
    }
    if($Values.Key16 -ne 'LeftAlt' -or $Values.PadKey16 -ne 'Gamepad_DPad_Down'){throw "Unexpected dash bindings in $Snapshot"}
    foreach($Field in $Bindings.Keys){
        if($Values[$Field] -ne $Bindings[$Field]){throw "Expected $Field=$($Bindings[$Field]) in $Snapshot"}
    }
}

# Change every gameplay switch and five presentation options. Return
# to Gameplay, reassign fire and clear one binding per device.
$null=Invoke-ControlsLaunch 'Change' ([ordered]@{
    5='Two';8='One';11='Two';14='Three';17='Four';20='Five';23='Six';26='Seven';28='Eight'
    29='Tab';32='One';35='Two';38='Three';41='Six';44='Seven';47='Tab'
    50='Nine';53='Eight';56='MiddleMouseButton';59='Down';62='Delete';65='Tab'
    68='Four';71='Gamepad_DPad_Left';74='Gamepad_DPad_Down';77='Gamepad_FaceButton_Left'
})
Confirm-ControlsConfig 'Change' @{
    Key1='Unbound';Key7='MiddleMouseButton';PadKey5='Unbound';PadKey7='Gamepad_DPad_Left'
}

# A fresh process must ignore the old mouse trigger and fire once on each
# reassigned control. Restore each tab independently from the pause menu.
# Saving defaults rewrites settings from memory, exposing any reload failure.
$Result=Invoke-ControlsLaunch 'Restart' ([ordered]@{
    4='One';8='Ammo';10='LeftMouseButton';13='Ammo';15='MiddleMouseButton';19='Ammo'
    23='Gamepad_DPad_Left';27='Ammo';29='P';32='Three';35='Nine';38='Up';41='Enter'
    44='Tab';47='Up';50='Enter';53='P';56='P';59='P'
    63='LeftMouseButton';67='Ammo';71='Gamepad_RightTrigger';75='Ammo'
})
Confirm-ControlsConfig 'Restart' @{
    Key1='S';Key7='LeftMouseButton';PadKey5='Gamepad_LeftThumbstick';PadKey7='Gamepad_RightTrigger'
}
$Samples=[regex]::Matches($Result,'(?im)\.Kit = \([^\r\n]*?\bAmmo=(\d+),')
$Rounds=($Samples | ForEach-Object {$_.Groups[1].Value}) -join ','
if($Rounds -ne '32,32,31,30,29,28'){throw "Unexpected ammo trace [$Rounds]. See $Run\Restart.log"}
"Two launches passed. Settings persisted, remapped and restored triggers fired in the base. Ammo [$Rounds]. Logs and settings in $Run"
