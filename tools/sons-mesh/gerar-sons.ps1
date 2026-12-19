# Gera os sons do modulo Meshtastic (mensagem recebida / enviada) em WAV para o microSD.
# Formato: PCM 8000 Hz, 16 bits, mono (o mesmo que o Voz usa). Copiar a pasta "sons" para a raiz do cartao.
# Vozes: pt-BR (Maria) e en-US (Zira). Idiomas sem voz instalada (es, fr) ficam por gravar.
Add-Type -AssemblyName System.Speech
$saida = Join-Path $PSScriptRoot 'sons'
$frases = @(
  @{ pasta = 'pt'; voz = 'Microsoft Maria Desktop'; recebida = 'Mensagem recebida'; enviada = 'Mensagem enviada' },
  @{ pasta = 'en'; voz = 'Microsoft Zira Desktop';  recebida = 'Message received';   enviada = 'Message sent' }
)
$formato = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(8000, [System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen, [System.Speech.AudioFormat.AudioChannel]::Mono)
foreach ($f in $frases) {
  $dir = Join-Path $saida $f.pasta
  New-Item -ItemType Directory -Force -Path $dir | Out-Null
  $sint = New-Object System.Speech.Synthesis.SpeechSynthesizer
  $sint.SelectVoice($f.voz)
  $sint.Rate = 0
  foreach ($tipo in 'recebida', 'enviada') {
    $ficheiro = Join-Path $dir ($tipo + '.wav')
    $sint.SetOutputToWaveFile($ficheiro, $formato)
    $sint.Speak($f[$tipo])
    $sint.SetOutputToNull()
    Write-Output ("gerado " + $ficheiro)
  }
  $sint.Dispose()
}
