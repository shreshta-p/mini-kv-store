# PowerShell test script for KV Store
Write-Host "Testing KV Store Cluster" -ForegroundColor Green
Write-Host "=========================" -ForegroundColor Green
Write-Host ""

# Test PUT on node1
Write-Host "1. Testing PUT command on node1..." -ForegroundColor Cyan
$client = New-Object System.Net.Sockets.TcpClient("localhost", 5001)
$stream = $client.GetStream()
$writer = New-Object System.IO.StreamWriter($stream)
$reader = New-Object System.IO.StreamReader($stream)

$writer.WriteLine("PUT user1 alice")
$writer.Flush()
$response = $reader.ReadLine()
Write-Host "   Response: $response" -ForegroundColor Yellow
$client.Close()

Start-Sleep -Milliseconds 500

# Test GET on node1
Write-Host "2. Testing GET command on node1..." -ForegroundColor Cyan
$client = New-Object System.Net.Sockets.TcpClient("localhost", 5001)
$stream = $client.GetStream()
$writer = New-Object System.IO.StreamWriter($stream)
$reader = New-Object System.IO.StreamReader($stream)

$writer.WriteLine("GET user1")
$writer.Flush()
$response = $reader.ReadLine()
Write-Host "   Response: $response" -ForegroundColor Yellow
$client.Close()

Start-Sleep -Milliseconds 500

# Test GET on node2 (should have replicated data)
Write-Host "3. Testing GET on node2 (replication)..." -ForegroundColor Cyan
$client = New-Object System.Net.Sockets.TcpClient("localhost", 5002)
$stream = $client.GetStream()
$writer = New-Object System.IO.StreamWriter($stream)
$reader = New-Object System.IO.StreamReader($stream)

$writer.WriteLine("GET user1")
$writer.Flush()
$response = $reader.ReadLine()
Write-Host "   Response: $response" -ForegroundColor Yellow
$client.Close()

Start-Sleep -Milliseconds 500

# Test PUT more data
Write-Host "4. Testing multiple PUT commands..." -ForegroundColor Cyan
$client = New-Object System.Net.Sockets.TcpClient("localhost", 5001)
$stream = $client.GetStream()
$writer = New-Object System.IO.StreamWriter($stream)
$reader = New-Object System.IO.StreamReader($stream)

$writer.WriteLine("PUT product:1 laptop")
$writer.Flush()
$response = $reader.ReadLine()
Write-Host "   Response: $response" -ForegroundColor Yellow

$writer.WriteLine("PUT config:timeout 30")
$writer.Flush()
$response = $reader.ReadLine()
Write-Host "   Response: $response" -ForegroundColor Yellow
$client.Close()

Start-Sleep -Milliseconds 500

# Test DEL
Write-Host "5. Testing DEL command..." -ForegroundColor Cyan
$client = New-Object System.Net.Sockets.TcpClient("localhost", 5001)
$stream = $client.GetStream()
$writer = New-Object System.IO.StreamWriter($stream)
$reader = New-Object System.IO.StreamReader($stream)

$writer.WriteLine("DEL user1")
$writer.Flush()
$response = $reader.ReadLine()
Write-Host "   Response: $response" -ForegroundColor Yellow
$client.Close()

Start-Sleep -Milliseconds 500

# Test GET after DEL
Write-Host "6. Testing GET after DEL..." -ForegroundColor Cyan
$client = New-Object System.Net.Sockets.TcpClient("localhost", 5001)
$stream = $client.GetStream()
$writer = New-Object System.IO.StreamWriter($stream)
$reader = New-Object System.IO.StreamReader($stream)

$writer.WriteLine("GET user1")
$writer.Flush()
$response = $reader.ReadLine()
Write-Host "   Response: $response" -ForegroundColor Yellow
$client.Close()

Write-Host ""
Write-Host "Testing complete!" -ForegroundColor Green
Write-Host ""
Write-Host "View logs with: docker logs kvstore-node1" -ForegroundColor Gray
