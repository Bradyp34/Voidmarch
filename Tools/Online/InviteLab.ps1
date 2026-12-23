#requires -Version 7.0
# Offline policy model. The caller plays all roles using synthetic account names.
# No provider, authentication, sockets, real saves or game code are involved.
class VMInviteLab {
    [string] $Phase = 'Offline'
    [string] $Owner
    [int] $Seconds = 0   # virtual clock advanced by the test
    [int] $Build = 1
    [Collections.Generic.List[string]] $Members = [Collections.Generic.List[string]]::new()
    [hashtable] $Kits = [hashtable]::new([StringComparer]::Ordinal)

    hidden [Collections.Generic.HashSet[string]] $Approved = [Collections.Generic.HashSet[string]]::new()
    hidden [hashtable] $Invites = [hashtable]::new([StringComparer]::Ordinal)
    hidden [int] $NextInvite = 0
    hidden [hashtable] $Checkpoints = [hashtable]::new([StringComparer]::Ordinal)

    [void] Grant([string] $Account) {
        # The same local name in another provider namespace is a different player.
        if ($Account -cnotin 'lab/A','lab/B','lab/C','lab/D','lab/E','other/A','other/B') {
            throw 'UnknownAccount'
        }
        $null = $this.Approved.Add($Account)
    }

    [void] Revoke([string] $Account) {
        $null = $this.Approved.Remove($Account)
        $this.Disconnect($Account)
    }

    hidden [void] RequireAccess([string] $Account) {
        if (!$this.Approved.Contains($Account)) { throw 'AccessDenied' }
    }

    hidden [void] RequireHost([string] $Actor) {
        $this.RequireAccess($Actor)
        if ($Actor -cne $this.Owner) { throw 'HostOnly' }
    }

    [void] Open([string] $Actor) {
        $this.RequireAccess($Actor)
        if ($this.Phase -ne 'Offline') { throw 'AlreadyOpen' }
        $this.Owner = $Actor
        $this.Members.Add($Actor)
        $this.Phase = 'Base'
    }

    [int] Invite([string] $Actor, [string] $Target) {
        $this.RequireHost($Actor)
        if ($this.Phase -ne 'Base') { throw 'LobbyClosed' }
        $this.RequireAccess($Target)
        if ($this.Members.Contains($Target)) { throw 'AlreadyJoined' }
        if ($this.Members.Count -ge 4) { throw 'Full' }
        # Each recipient sees just their latest invite. IDs are test event numbers.
        $this.NextInvite++
        $this.Invites[$Target] = @{ Number = $this.NextInvite; Expires = $this.Seconds + 60 }
        return $this.NextInvite
    }

    [void] Reply([string] $Actor, [int] $Number, [bool] $Accept, [int] $ClientBuild) {
        $this.RequireAccess($Actor)
        if ($this.Phase -ne 'Base') { throw 'LobbyClosed' }
        $Invite = $this.Invites[$Actor]
        if (!$Invite -or $Invite.Number -ne $Number) { throw 'NoInvitation' }
        $this.Invites.Remove($Actor)
        if ($this.Seconds -ge $Invite.Expires) { throw 'Expired' }
        if (!$Accept) { return }
        if ($ClientBuild -ne $this.Build) { throw 'BuildMismatch' }
        # Sending an invitation never reserves a seat.
        if ($this.Members.Count -ge 4) { throw 'Full' }
        $this.Members.Add($Actor)
    }

    [void] Disconnect([string] $Actor) {
        if ($this.Members.Contains($Actor) -and $Actor -ceq $this.Owner) {
            $this.Phase = 'Offline'
            $this.Owner = ''
            $this.Members.Clear()
            $this.Kits.Clear()
            $this.Invites.Clear()
        } else {
            $this.Invites.Remove($Actor)
            $null = $this.Members.Remove($Actor)
            $this.Kits.Remove($Actor)
        }
    }

    [void] ReturnToBase([string] $Actor) {
        $this.RequireHost($Actor)
        if ($this.Phase -ne 'Deployed') { throw 'NotDeployed' }
        $this.Phase = 'Base'
        $this.Kits.Clear()
    }

    [void] Launch([string] $Actor, [bool] $Resume) {
        $this.RequireHost($Actor)
        if ($this.Phase -ne 'Base') { throw 'LobbyClosed' }
        $Saved = $this.Checkpoints[$Actor]
        if ($Resume -and !$Saved) { throw 'NoCheckpoint' }
        # Use distinct kit labels to detect a restore by join order. Commit the
        # smaller roster only after every active account matches a saved kit.
        $Next = [hashtable]::new([StringComparer]::Ordinal)
        foreach ($Member in $this.Members) {
            if ($Resume) {
                if (!$Saved.ContainsKey($Member)) { throw 'WrongCrew' }
                $Next[$Member] = $Saved[$Member]
            } else {
                $Next[$Member] = "Kit-$($Next.Count + 1)"
            }
        }
        $this.Kits = $Next
        $this.Checkpoints[$Actor] = $Next.Clone()
        $this.Phase = 'Deployed'
        $this.Invites.Clear()
    }
}
