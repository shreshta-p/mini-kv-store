# Dump all keys from the KV store by querying the server logs
param(
    [string]$Node = "node1"
)

$containerName = "kvstore-$Node"

Write-Host "Current state of $containerName (from logs):" -ForegroundColor Cyan
Write-Host ""

# Get the initialization log which shows how many keys were loaded
docker logs $containerName 2>&1 | Select-String -Pattern "Server ready with" | Select-Object -Last 1

Write-Host ""
Write-Host "Recent operations:" -ForegroundColor Yellow
docker logs $containerName --tail 50 | Select-String -Pattern "\[CMD\]" | Select-Object -Last 20
