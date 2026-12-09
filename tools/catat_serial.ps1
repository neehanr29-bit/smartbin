# catat_serial.ps1 - menyimpan keluaran Serial ESP32 ke file teks (untuk tes 24 jam)
# Pemakaian:  .\tools\catat_serial.ps1 -Port COM13 -Keluar log_24jam.csv
# Tutup dulu Serial Monitor di Arduino IDE (port hanya bisa dipakai satu program).
# Hentikan dengan Ctrl+C.
param(
  [string]$Port = "COM13",
  [string]$Keluar = "log_durabilitas.csv",
  [int]$Baud = 115200
)

$sp = New-Object System.IO.Ports.SerialPort $Port, $Baud
$sp.NewLine = "`n"
$sp.ReadTimeout = 2000
$sp.Open()
Write-Host "Mencatat $Port ke $Keluar (Ctrl+C untuk berhenti)"
try {
  while ($true) {
    try {
      $baris = $sp.ReadLine().TrimEnd("`r")
      $cap = "{0:yyyy-MM-dd HH:mm:ss},{1}" -f (Get-Date), $baris
      Add-Content -Path $Keluar -Value $cap -Encoding utf8
      Write-Host $baris
    } catch [System.TimeoutException] { }
  }
} finally {
  $sp.Close()
}
