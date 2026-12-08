function Get-GamePluginDirectory {
    return 'D:\Hypergryph Launcher\games\Endfield Game\plugin'
}

function Assert-GameClosed([string]$PluginDirectory) {
    $gameRoot = [IO.Path]::GetFullPath((Split-Path -Parent $PluginDirectory)).TrimEnd('\') + '\'
    $running = @(Get-Process -Name @('NTEGame', 'Endfield', 'EndfieldGame') -ErrorAction SilentlyContinue | Where-Object {
        $processPath = $null
        try { $processPath = $_.Path } catch { }
        # A protected process can hide its path; fail closed for matching names.
        if (-not $processPath) { return $true }
        return [IO.Path]::GetFullPath($processPath).StartsWith($gameRoot, [StringComparison]::OrdinalIgnoreCase)
    })
    if ($running.Count -gt 0) {
        $details = ($running | ForEach-Object { "$($_.ProcessName) (PID $($_.Id))" }) -join ', '
        throw "Game DLL deployment requires the Endfield Game process to exit normally: $details"
    }
}
