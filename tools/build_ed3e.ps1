# Builds both ed-3e binaries and deploys them to the game folder.
#
# The two builds differ only by the ED3E_TEST_BUILD macro. It is easy to deploy a release binary
# under the test name (or the other way round), so this script verifies the binaries afterwards:
#
#   test build    -> contains "ed3e self-check", must NOT contain the /cow refusal text
#   release build -> must NOT contain any test marker or the /cow / /cowexit commands
#
# Usage: powershell -File tools\build_ed3e.ps1

$ErrorActionPreference = 'Stop'

# The running game locks its exe, so close it first.
Get-Process ed-3e, ed-3e-test -ErrorAction SilentlyContinue | ForEach-Object { $_.Kill() }
Start-Sleep -Seconds 2
$repo = Split-Path -Parent $PSScriptRoot
# The game folder contains Chinese characters. Building the path from code points keeps this
# script correct no matter how its own text is decoded (Windows PowerShell 5.1 reads a script
# without a BOM as ANSI, which used to turn this literal into a mojibake directory).
$gameDir = "D:\$([char]0x684C)$([char]0x9762)\$([char]0x5DE5)$([char]0x4F5C)$([char]0x533A)\devilutionx"
Write-Host ("deploy to: " + $gameDir)
$flagsPath = Join-Path $repo 'Source\ed3e\build_flags.hpp'
$vsVars = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
$cmake = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'

function Set-TestFlag([int]$value) {
    $text = [System.IO.File]::ReadAllText($flagsPath)
    $text = $text -replace '#define ED3E_TEST_BUILD \d', "#define ED3E_TEST_BUILD $value"
    [System.IO.File]::WriteAllText($flagsPath, $text, (New-Object System.Text.UTF8Encoding($false)))
    # This build has no header dependency tracking, so editing build_flags.hpp alone rebuilds
    # nothing. Every translation unit that includes the header or names the constant has to be
    # touched, or a later build keeps objects compiled with the other flag (that is how
    # test-only code from msg.cpp/inv.cpp ended up in the release exe).
    $sources = Get-ChildItem (Join-Path $repo 'Source') -Recurse -File -Filter *.cpp
    foreach ($source in $sources) {
        if (Select-String -Path $source.FullName -Pattern 'build_flags\.hpp|ED3E_TEST_BUILD|Ed3eTestBuild' -Quiet) {
            $source.LastWriteTime = Get-Date
        }
    }
}

function Invoke-Build([string]$name) {
    $log = Join-Path $repo "build\$name.log"
    cmd /c "call `"$vsVars`" >nul && `"$cmake`" --build `"$repo\build`" --parallel > `"$log`" 2>&1"
    if ($LASTEXITCODE -ne 0) {
        $errors = Select-String -Path $log -Pattern 'error C|error LNK' | Select-Object -First 5
        throw "build failed: $errors"
    }
}

function Test-Marker([string]$path, [string]$needle) {
    # Latin-1 maps every byte to one character, so the search is a single .NET string search.
    # The byte-by-byte PowerShell loop this replaced took about 33 seconds per check on a 13 MB
    # binary, four times per build.
    $text = [System.Text.Encoding]::GetEncoding(28591).GetString([System.IO.File]::ReadAllBytes($path))
    return $text.Contains($needle)
}

# The MSVC include notes are localized ("??: ????:"), so ninja records no header
# dependencies for this build. A header edit would then leave object files compiled against the
# old layout, and mixing two Player layouts corrupts the game state. Rebuild every source file
# when a header is newer than the newest object.
function Reset-ObjectsIfHeadersChanged {
    $objDir = Join-Path $repo 'build\Source\CMakeFiles'
    if (-not (Test-Path $objDir)) { return }
    $newestHeader = Get-ChildItem (Join-Path $repo 'Source') -Recurse -Include *.h, *.hpp | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    $newestObject = Get-ChildItem $objDir -Recurse -Filter *.obj | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if ($null -eq $newestObject -or ($null -ne $newestHeader -and $newestHeader.LastWriteTime -gt $newestObject.LastWriteTime)) {
        Get-ChildItem $objDir -Recurse -Filter *.obj | Remove-Item -Force
        Write-Host 'a header changed: rebuilding every source file'
    }
}

Reset-ObjectsIfHeadersChanged
Set-TestFlag 1
Invoke-Build 'ed3e-test'
$testExe = Join-Path $repo 'build\ed-3e.exe'
if (-not (Test-Marker $testExe 'ed3e self-check')) { throw 'the test build is missing its self-check marker' }
if (-not (Test-Marker $testExe 'ed3e-pick:')) { throw 'the test build is missing the test-only pickup trace (msg.cpp was not rebuilt)' }
if (Test-Marker $testExe 'This command is only available in the test build.') { throw 'the test build still contains the /cow refusal' }
if (-not (Test-Marker $testExe '/cowexit')) { throw 'the test build is missing its /cowexit command' }
if (-not (Test-Marker $testExe '/cow')) { throw 'the test build is missing its /cow command' }
Copy-Item $testExe (Join-Path $gameDir 'ed-3e-test.exe') -Force
Copy-Item $testExe (Join-Path $repo 'build\ed-3e-test-deploy.exe') -Force
Copy-Item (Join-Path $repo 'build\ed-3e.map') (Join-Path $repo 'build\ed-3e-test.map') -Force -ErrorAction SilentlyContinue
Copy-Item (Join-Path $repo 'build\ed-3e.pdb') (Join-Path $repo 'build\ed-3e-test.pdb') -Force -ErrorAction SilentlyContinue
Write-Host ('test    : ' + (Get-FileHash (Join-Path $gameDir 'ed-3e-test.exe') -Algorithm MD5).Hash)

Set-TestFlag 0
Invoke-Build 'ed3e-release'
$releaseExe = Join-Path $repo 'build\ed-3e.exe'
if (Test-Marker $releaseExe 'ed3e self-check') { throw 'the release build contains the test self-check' }
if (Test-Marker $releaseExe 'ed3e-pick:') { throw 'the release build still contains the test-only pickup trace' }
if (Test-Marker $releaseExe 'ed3e: pickup refused') { throw 'the release build still contains test-only code from inv.cpp' }
if (Test-Marker $releaseExe '/cowexit') { throw 'the release build still contains the test-only /cowexit command' }
if (Test-Marker $releaseExe '/cow') { throw 'the release build still contains the test-only /cow command' }
if (Test-Marker $releaseExe 'This command is only available in the test build.') { throw 'the release build still contains the /cow refusal' }
Copy-Item $releaseExe (Join-Path $gameDir 'ed-3e.exe') -Force
Copy-Item (Join-Path $repo 'build\ed-3e.map') (Join-Path $repo 'build\ed-3e-release.map') -Force -ErrorAction SilentlyContinue
Copy-Item (Join-Path $repo 'build\ed-3e.pdb') (Join-Path $repo 'build\ed-3e-release.pdb') -Force -ErrorAction SilentlyContinue
Write-Host ('release : ' + (Get-FileHash (Join-Path $gameDir 'ed-3e.exe') -Algorithm MD5).Hash)
