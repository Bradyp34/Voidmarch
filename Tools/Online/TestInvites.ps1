#requires -Version 7.0
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
. "$PSScriptRoot/InviteLab.ps1"

$Checks = 0
function Assert-VMResult([bool] $Condition, [string] $Label) {
    if (!$Condition) { throw "Failed: $Label" }
    $script:Checks++
}

function Assert-VMRejection([string] $Reason, [scriptblock] $Action) {
    try { & $Action }
    catch {
        if ($_.Exception.Message -cne $Reason) { throw }
        $script:Checks++
        return
    }
    throw "Expected $Reason from $Action"
}

$Lab = [VMInviteLab]::new()
$Captain, $Blue, $Copper, $Dawn, $Extra = 'lab/A','lab/B','lab/C','lab/D','lab/E'
function Join-VMGuest([string] $Account) {
    $Number = $Lab.Invite($Captain, $Account)
    $Lab.Reply($Account, $Number, $true, $Lab.Build)
}

Assert-VMRejection UnknownAccount { $Lab.Grant('Captain') }
Assert-VMRejection AccessDenied { $Lab.Open($Captain) }
foreach ($Account in $Captain,$Blue,$Copper,$Dawn,$Extra,'other/A','other/B') {
    $Lab.Grant($Account)
}
$Lab.Open($Captain)
Assert-VMRejection AlreadyOpen { $Lab.Open($Blue) }
Assert-VMRejection HostOnly { $Lab.Invite($Blue, $Copper) }
Assert-VMRejection AlreadyJoined { $Lab.Invite($Captain, $Captain) }
Assert-VMRejection NoInvitation { $Lab.Reply($Blue, 0, $true, 1) }

$Offer = $Lab.Invite($Captain, $Blue)
Assert-VMRejection NoInvitation { $Lab.Reply($Copper, $Offer, $true, 1) }
$Lab.Reply($Blue, $Offer, $false, 1)
Assert-VMRejection NoInvitation { $Lab.Reply($Blue, $Offer, $true, 1) }
$Old = $Lab.Invite($Captain, $Blue)
$Offer = $Lab.Invite($Captain, $Blue)
Assert-VMRejection NoInvitation { $Lab.Reply($Blue, $Old, $true, 1) }
$Lab.Seconds += 60
Assert-VMRejection Expired { $Lab.Reply($Blue, $Offer, $true, 1) }
$Offer = $Lab.Invite($Captain, $Blue)
Assert-VMRejection BuildMismatch { $Lab.Reply($Blue, $Offer, $true, 2) }
$Offer = $Lab.Invite($Captain, $Blue)
$Lab.Revoke($Blue)
Assert-VMRejection AccessDenied { $Lab.Reply($Blue, $Offer, $true, 1) }
$Lab.Grant($Blue)
Assert-VMRejection NoInvitation { $Lab.Reply($Blue, $Offer, $true, 1) }
Assert-VMResult ($Lab.Members.Count -eq 1) 'Rejected or declined offers left no seats occupied'

$Offer = $Lab.Invite($Captain, $Extra)
$Accepted = $Lab.Invite($Captain, $Blue)
$Lab.Reply($Blue, $Accepted, $true, 1)
Assert-VMRejection NoInvitation { $Lab.Reply($Blue, $Accepted, $true, 1) }
Assert-VMRejection AlreadyJoined { $Lab.Invite($Captain, $Blue) }
Join-VMGuest $Copper
Join-VMGuest $Dawn
Assert-VMRejection Full { $Lab.Reply($Extra, $Offer, $true, 1) }
Assert-VMResult ($Lab.Members.Count -eq 4) 'One host and three guests'
$Lab.Revoke($Dawn)
Assert-VMResult (!$Lab.Members.Contains($Dawn)) 'Revoked guest removed'
Assert-VMRejection HostOnly { $Lab.Launch($Blue, $false) }
$Offer = $Lab.Invite($Captain, $Extra)
$Lab.Launch($Captain, $false)
Assert-VMRejection LobbyClosed { $Lab.Reply($Extra, $Offer, $true, 1) }
Assert-VMRejection LobbyClosed { $Lab.Invite($Captain, $Extra) }
Assert-VMRejection HostOnly { $Lab.ReturnToBase($Blue) }
$Lab.Disconnect($Blue)
Assert-VMResult ($Lab.Phase -eq 'Deployed' -and !$Lab.Kits.ContainsKey($Blue)) 'Guest lost mid-run'
$Lab.ReturnToBase($Captain)
Assert-VMRejection NoInvitation { $Lab.Reply($Extra, $Offer, $true, 1) }
Join-VMGuest 'other/B'
Assert-VMRejection WrongCrew { $Lab.Launch($Captain, $true) }
Assert-VMResult ($Lab.Phase -eq 'Base' -and !$Lab.Kits.Count) 'Rejected Continue applied no kits'
$Lab.Disconnect('other/B')
Join-VMGuest $Blue
Assert-VMRejection HostOnly { $Lab.Launch($Blue, $true) }
$Lab.Launch($Captain, $true)
Assert-VMResult ($Lab.Kits[$Captain] -eq 'Kit-1' -and $Lab.Kits[$Blue] -eq 'Kit-2' -and
                 $Lab.Kits[$Copper] -eq 'Kit-3') 'Restored by account after join order changed'

$Lab.Disconnect($Captain)
Assert-VMResult ($Lab.Phase -eq 'Offline' -and !$Lab.Kits.Count) 'Lost the host during combat'
$Lab.Open($Captain)
Join-VMGuest $Blue
Join-VMGuest $Copper
$Lab.Launch($Captain, $true)
Assert-VMResult ($Lab.Kits[$Blue] -eq 'Kit-2') 'Reopened from the last host checkpoint'
$Lab.ReturnToBase($Captain)
$Offer = $Lab.Invite($Captain, $Extra)
$Lab.Disconnect($Captain)
Assert-VMResult ($Lab.Phase -eq 'Offline' -and !$Lab.Members.Count) 'Host loss closed the lobby'
$Lab.Open('other/A')
Assert-VMRejection NoCheckpoint { $Lab.Launch('other/A', $true) }
$Lab.Launch('other/A', $false)
$Lab.Revoke('other/A')
Assert-VMResult ($Lab.Phase -eq 'Offline') 'Revoked host closed the lobby'
$Lab.Open($Captain)
Assert-VMRejection NoInvitation { $Lab.Reply($Extra, $Offer, $true, 1) }
Join-VMGuest $Copper
$Lab.Launch($Captain, $true)
Assert-VMResult ($Lab.Kits.Count -eq 2 -and $Lab.Kits[$Copper] -eq 'Kit-3') 'Original host resumed a subset'
$Lab.ReturnToBase($Captain)
Join-VMGuest $Blue
Assert-VMRejection WrongCrew { $Lab.Launch($Captain, $true) }
Write-Output "VOID-33 PASS | $Checks offline checks | synthetic accounts only"
