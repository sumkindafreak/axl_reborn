param([Parameter(Mandatory=$true)][ValidateSet('recognize','speak','probe')][string]$Mode)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Speech
$wire = [Convert]::FromBase64String([Console]::In.ReadToEnd())
$output = $null
if ($Mode -eq 'speak') {
    $voice = [System.Speech.Synthesis.SpeechSynthesizer]::new()
    $stream = [System.IO.MemoryStream]::new()
    try {
        $enc = [System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen
        $mono = [System.Speech.AudioFormat.AudioChannel]::Mono
        $format = [System.Speech.AudioFormat.SpeechAudioFormatInfo]::new(16000, $enc, $mono)
        $voice.SetOutputToWaveStream($stream, $format)
        $voice.Speak([Text.Encoding]::UTF8.GetString($wire))
        $voice.SetOutputToNull()
        $output = $stream.ToArray()
    } finally { $voice.Dispose(); $stream.Dispose() }
} else {
    $item = [System.Speech.Recognition.SpeechRecognitionEngine]::InstalledRecognizers() |
        Where-Object { $_.Culture.TwoLetterISOLanguageName -eq 'en' } |
        Sort-Object @{Expression={ if ($_.Culture.Name -eq 'en-GB') {0} else {1} }} |
        Select-Object -First 1
    if (-not $item) { throw 'Install a desktop English speech recognizer in Windows.' }
    $engine = [System.Speech.Recognition.SpeechRecognitionEngine]::new($item.Id)
    try {
        $grammar = [System.Speech.Recognition.DictationGrammar]::new()
        $engine.LoadGrammar($grammar)
        if ($Mode -eq 'probe') {
            $probeVoice = [System.Speech.Synthesis.SpeechSynthesizer]::new()
            try { $null = $probeVoice.Voice; $output = [Text.Encoding]::UTF8.GetBytes('ok') }
            finally { $probeVoice.Dispose() }
        } else {
            $engine.EndSilenceTimeout = [TimeSpan]::FromMilliseconds(850)
            $stream = [System.IO.MemoryStream]::new([byte[]]$wire, $false)
            try {
                $engine.SetInputToWaveStream($stream)
                $phrases = [Collections.Generic.List[string]]::new()
                for ($i = 0; $i -lt 12; $i++) {
                    $result = $engine.Recognize()
                    if ($null -eq $result) { break }
                    $phrases.Add($result.Text)
                }
                $output = [Text.Encoding]::UTF8.GetBytes(($phrases -join ' '))
            } finally { $engine.SetInputToNull(); $stream.Dispose() }
        }
    } finally { $engine.Dispose() }
}
[Console]::Out.Write([Convert]::ToBase64String($output))
