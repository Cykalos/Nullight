$ErrorActionPreference = 'Stop'
$taskRoot = $PSScriptRoot
$taskBuild = Join-Path $taskRoot 'build'
cmake -S $taskRoot -B $taskBuild -G 'Visual Studio 18 2026' -A x64
if ($LASTEXITCODE -ne 0) { throw 'Configuration impossible.' }
cmake --build $taskBuild --config Release --parallel
if ($LASTEXITCODE -ne 0) { throw 'Compilation impossible.' }
ctest --test-dir $taskBuild -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { throw 'Tests en echec.' }
$taskDist = Join-Path $taskRoot 'dist\Nullight-0.6.3'
New-Item -ItemType Directory -Force -Path $taskDist | Out-Null
Copy-Item -LiteralPath (Join-Path $taskBuild 'Release\Nullight.exe') -Destination (Join-Path $taskDist 'Nullight.exe')
Copy-Item -LiteralPath (Join-Path $taskRoot 'README.md') -Destination $taskDist
Copy-Item -LiteralPath (Join-Path $taskRoot 'LIRE-AVANT-UTILISATION.txt') -Destination $taskDist
Copy-Item -LiteralPath (Join-Path $taskRoot 'docs') -Destination $taskDist -Recurse -Force
Copy-Item -LiteralPath (Join-Path $taskRoot 'profiles') -Destination $taskDist -Recurse -Force
if (-not (Test-Path -LiteralPath (Join-Path $taskDist 'Nullight.ini'))) {
    $taskPrevious = Join-Path $taskRoot 'dist\Nullight-0.6.2'
    if (Test-Path -LiteralPath (Join-Path $taskPrevious 'Nullight.ini')) {
        Copy-Item -LiteralPath (Join-Path $taskPrevious 'Nullight.ini') -Destination (Join-Path $taskDist 'Nullight.ini')
        if (Test-Path -LiteralPath (Join-Path $taskPrevious 'Nullight.zones')) {
            Copy-Item -LiteralPath (Join-Path $taskPrevious 'Nullight.zones') -Destination (Join-Path $taskDist 'Nullight.zones')
        }
        if (Test-Path -LiteralPath (Join-Path $taskPrevious 'Nullight.positions')) { Copy-Item -LiteralPath (Join-Path $taskPrevious 'Nullight.positions') -Destination (Join-Path $taskDist 'Nullight.positions') }
    } else {
        Copy-Item -LiteralPath (Join-Path $taskRoot 'profiles\Hyperion-86.ini') -Destination (Join-Path $taskDist 'Nullight.ini')
        Copy-Item -LiteralPath (Join-Path $taskRoot 'profiles\Hyperion-86-canonical.zones') -Destination (Join-Path $taskDist 'Nullight.zones')
    }
}
Write-Host "Logiciel pret : $taskDist\Nullight.exe"
