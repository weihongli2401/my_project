[CmdletBinding()]
param(
    [string]$DataDir = "",
    [string]$Database = "ledger-v2.db",
    [switch]$All,
    [switch]$Force,
    [switch]$NoInitialize
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$projectRoot = [System.IO.Path]::GetFullPath(
    (Join-Path $PSScriptRoot "..")
)

if ([string]::IsNullOrWhiteSpace($DataDir)) {
    $DataDir = Join-Path $projectRoot "data"
} elseif (-not [System.IO.Path]::IsPathRooted($DataDir)) {
    $DataDir = Join-Path $projectRoot $DataDir
}
$DataDir = [System.IO.Path]::GetFullPath($DataDir)

if (-not $DataDir.StartsWith($projectRoot, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "DataDir 必须位于项目目录内：$projectRoot"
}
if ([System.IO.Path]::GetFileName($Database) -ne $Database) {
    throw "Database 只能是文件名，不能包含目录。"
}

if (-not (Test-Path -LiteralPath $DataDir)) {
    New-Item -ItemType Directory -Path $DataDir | Out-Null
}

$app = Join-Path $projectRoot "ledger_v2.exe"
if (-not $NoInitialize -and -not (Test-Path -LiteralPath $app)) {
    throw "找不到 ledger_v2.exe，请先在 code-v2 目录执行 mingw32-make。"
}

$sidecarSuffixes = @("-wal", "-shm", "-journal")
$targets = @()

if ($All) {
    $targets = @(
        Get-ChildItem -LiteralPath $DataDir -File |
            Where-Object {
                $_.Name -like "*.db" -or
                $_.Name -like "*.db-wal" -or
                $_.Name -like "*.db-shm" -or
                $_.Name -like "*.db-journal"
            }
    )
} else {
    foreach ($name in @($Database) + ($sidecarSuffixes | ForEach-Object { "$Database$_" })) {
        $path = Join-Path $DataDir $name
        if (Test-Path -LiteralPath $path) {
            $targets += Get-Item -LiteralPath $path
        }
    }
}

Write-Host ""
Write-Host "项目目录: $projectRoot"
Write-Host "数据目录: $DataDir"
Write-Host ""

if ($targets.Count -eq 0) {
    Write-Host "没有找到需要删除的数据库文件。"
} else {
    Write-Host "将删除以下文件："
    foreach ($target in $targets) {
        Write-Host ("  - {0} ({1} bytes)" -f $target.Name, $target.Length)
    }
    Write-Host ""

    if (-not $Force) {
        $answer = Read-Host "确认删除？输入 y 继续，其他键取消"
        if ($answer -ne "y" -and $answer -ne "Y") {
            Write-Host "已取消，没有删除任何文件。"
            exit 0
        }
    }

    foreach ($target in $targets) {
        Remove-Item -LiteralPath $target.FullName -Force
        Write-Host "已删除: $($target.Name)"
    }
}

if ($NoInitialize) {
    Write-Host ""
    Write-Host "已跳过初始化（-NoInitialize）。"
    exit 0
}

$dbPath = Join-Path $DataDir $Database
Write-Host ""
Write-Host "正在重新初始化数据库: $dbPath"
& $app --db $dbPath --check
if ($LASTEXITCODE -ne 0) {
    throw "初始化失败，ledger_v2.exe 退出码：$LASTEXITCODE"
}

Write-Host ""
Write-Host "重置完成。默认账户："
Write-Host "  老板   boss / Boss@123"
Write-Host "  财务   finance / Finance@123"
Write-Host "  员工   alice / Alice@123"
Write-Host "  员工   bob / Bob@123"
