# Test replication specifically
Write-Host "Testing Replication..." -ForegroundColor Green
Write-Host ""

Start-Sleep -Seconds 2

# PUT to node1
Write-Host "1. Sending PUT to node1..." -ForegroundColor Cyan
$client = New-Object System.Net.Sockets.TcpClient("localhost", 5001)
$stream = $client.GetStream()
$writer = New-Object System.IO.StreamWriter($stream)
$reader = New-Object System.IO.StreamReader($stream)

$writer.WriteLine("PUT replication_test working")
$writer.Flush()
$response = $reader.ReadLine()
Write-Host "   Node1 Response: $response" -ForegroundColor Yellow
$client.Close()

Start-Sleep -Seconds 1

# GET from node2
Write-Host "2. Checking if replicated to node2..." -ForegroundColor Cyan
$client = New-Object System.Net.Sockets.TcpClient("localhost", 5002)
$stream = $client.GetStream()
$writer = New-Object System.IO.StreamWriter($stream)
$reader = New-Object System.IO.StreamReader($stream)

$writer.WriteLine("GET replication_test")
$writer.Flush()
$response = $reader.ReadLine()
Write-Host "   Node2 Response: $response" -ForegroundColor Yellow
$client.Close()

Start-Sleep -Milliseconds 500

# GET from node3
Write-Host "3. Checking if replicated to node3..." -ForegroundColor Cyan
$client = New-Object System.Net.Sockets.TcpClient("localhost", 5003)
$stream = $client.GetStream()
$writer = New-Object System.IO.StreamWriter($stream)
$reader = New-Object System.IO.StreamReader($stream)

$writer.WriteLine("GET replication_test")
$writer.Flush()
$response = $reader.ReadLine()
Write-Host "   Node3 Response: $response" -ForegroundColor Yellow
$client.Close()

Write-Host ""
Write-Host "Checking logs for replication evidence..." -ForegroundColor Gray
