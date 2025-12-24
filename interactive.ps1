# Interactive KV Store Client
# Usage: .\interactive.ps1

param(
    [string]$Host = "localhost",
    [int]$Port = 5001
)

Write-Host "===================================" -ForegroundColor Cyan
Write-Host "  KV Store Interactive Client" -ForegroundColor Cyan
Write-Host "  Connected to: ${Host}:${Port}" -ForegroundColor Cyan
Write-Host "===================================" -ForegroundColor Cyan
Write-Host ""
Write-Host "Commands:" -ForegroundColor Yellow
Write-Host "  PUT <key> <value>  - Store a key-value pair"
Write-Host "  GET <key>          - Retrieve a value"
Write-Host "  DEL <key>          - Delete a key"
Write-Host "  exit               - Quit"
Write-Host ""

while ($true) {
    Write-Host "kvstore> " -NoNewline -ForegroundColor Green
    $input = Read-Host

    if ($input -eq "exit" -or $input -eq "quit" -or $input -eq "q") {
        Write-Host "Goodbye!" -ForegroundColor Yellow
        break
    }

    if ([string]::IsNullOrWhiteSpace($input)) {
        continue
    }

    try {
        $client = New-Object System.Net.Sockets.TcpClient($Host, $Port)
        $stream = $client.GetStream()
        $writer = New-Object System.IO.StreamWriter($stream)
        $reader = New-Object System.IO.StreamReader($stream)

        $writer.WriteLine($input)
        $writer.Flush()
        $response = $reader.ReadLine()

        $color = switch -Wildcard ($response) {
            "OK" { "Green" }
            "VALUE*" { "Cyan" }
            "NOTFOUND" { "Yellow" }
            "ERR*" { "Red" }
            default { "White" }
        }

        Write-Host $response -ForegroundColor $color

        $client.Close()
    }
    catch {
        Write-Host "Error: $_" -ForegroundColor Red
    }
}
