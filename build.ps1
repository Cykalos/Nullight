$ErrorActionPreference = 'Stop'
$taskRoot = $PSScriptRoot
$taskBuild = Join-Path $taskRoot 'build'
cmake -S $taskRoot -B $taskBuild -G 'Visual Studio 18 2026' -A x64
if ($LASTEXITCODE -ne 0) { throw 'Configuration impossible.' }
cmake --build $taskBuild --config Release --parallel
if ($LASTEXITCODE -ne 0) { throw 'Compilation impossible.' }
ctest --test-dir $taskBuild -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { throw 'Tests en echec.' }
$taskVersion = (Select-String -LiteralPath (Join-Path $taskRoot 'CMakeLists.txt') -Pattern 'project\(Nullight VERSION ([0-9.]+)').Matches[0].Groups[1].Value
$taskDist = Join-Path $taskRoot "dist\Nullight-$taskVersion"
New-Item -ItemType Directory -Force -Path $taskDist | Out-Null
Copy-Item -LiteralPath (Join-Path $taskBuild 'Release\Nullight.exe') -Destination (Join-Path $taskDist 'Nullight.exe')
Copy-Item -LiteralPath (Join-Path $taskRoot 'README.md') -Destination $taskDist
Copy-Item -LiteralPath (Join-Path $taskRoot 'LIRE-AVANT-UTILISATION.txt') -Destination $taskDist
Copy-Item -LiteralPath (Join-Path $taskRoot 'CHANGELOG.md') -Destination $taskDist
Copy-Item -LiteralPath (Join-Path $taskRoot 'docs') -Destination $taskDist -Recurse -Force
Copy-Item -LiteralPath (Join-Path $taskRoot 'profiles') -Destination $taskDist -Recurse -Force
if (-not (Test-Path -LiteralPath (Join-Path $taskDist 'Nullight.ini'))) {
    # Reuse the settings of the most recent previous build, if any.
    $taskPrevious = Get-ChildItem -LiteralPath (Join-Path $taskRoot 'dist') -Directory -Filter 'Nullight-*' |
        Where-Object { $_.FullName -ne $taskDist -and (Test-Path -LiteralPath (Join-Path $_.FullName 'Nullight.ini')) } |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1 -ExpandProperty FullName
    if ($taskPrevious) {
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
