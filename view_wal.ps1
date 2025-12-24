# View WAL file contents
param(
    [string]$Node = "node1"
)

$containerName = "kvstore-$Node"

Write-Host "Viewing WAL from $containerName..." -ForegroundColor Cyan
Write-Host ""

docker exec $containerName wal_reader /data/data.db
