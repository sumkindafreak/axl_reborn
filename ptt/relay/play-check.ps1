$ErrorActionPreference = 'Stop'
$data = [Convert]::FromBase64String([Console]::In.ReadToEnd())
$stream = [System.IO.MemoryStream]::new([byte[]]$data, $false)
try {
    $player = [System.Media.SoundPlayer]::new($stream)
    try {
        $player.Load()
        $player.PlaySync()
    } finally { $player.Dispose() }
} finally { $stream.Dispose() }
