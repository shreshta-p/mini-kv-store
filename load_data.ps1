# Simple data loader for KV Store
# Usage: .\load_data.ps1

param(
    [string]$HostName = "localhost",
    [int]$Port = 5001
)

function Send-Command {
    param([string]$Command)

    $client = New-Object System.Net.Sockets.TcpClient($HostName, $Port)
    $stream = $client.GetStream()
    $writer = New-Object System.IO.StreamWriter($stream)
    $reader = New-Object System.IO.StreamReader($stream)

    $writer.WriteLine($Command)
    $writer.Flush()
    $response = $reader.ReadLine()

    $client.Close()

    Write-Host "$Command -> " -NoNewline
    Write-Host $response -ForegroundColor $(if ($response -eq "OK") { "Green" } else { "Yellow" })
}

Write-Host "Loading data into KV Store at ${HostName}:${Port}" -ForegroundColor Cyan
Write-Host ""

# Sample data - modify as needed
$data = @(
    "PUT user:1 Alice",
    "PUT user:2 Bob",
    "PUT user:3 Charlie",
    "PUT user:4 Diana",
    "PUT user:5 Eve",
    "PUT product:laptop Dell_XPS_15",
    "PUT product:phone iPhone_14",
    "PUT product:tablet iPad_Pro",
    "PUT config:max_connections 100",
    "PUT config:timeout 30",
    "PUT config:retry_attempts 3",
    "PUT session:abc123 user:1",
    "PUT session:def456 user:2",
    "PUT cache:homepage rendered_html_content",
    "PUT metrics:requests_today 1547"
)

foreach ($cmd in $data) {
    Send-Command $cmd
    Start-Sleep -Milliseconds 100
}

Write-Host ""
Write-Host "Data loading complete! $($data.Count) items added." -ForegroundColor Green
