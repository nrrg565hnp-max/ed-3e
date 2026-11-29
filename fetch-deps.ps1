$ErrorActionPreference = 'Continue'
$root = 'D:\dx-mod'
$depsDir = Join-Path $root 'deps'
New-Item -ItemType Directory -Force $depsDir | Out-Null

$deps = @(
  @{ name = 'SDL2';            url = 'https://codeload.github.com/libsdl-org/SDL/tar.gz/refs/tags/release-2.32.8' },
  @{ name = 'SDL_image';       url = 'https://codeload.github.com/libsdl-org/SDL_image/tar.gz/refs/tags/release-2.0.5' },
  @{ name = 'SDL_audiolib';    url = 'https://codeload.github.com/realnc/SDL_audiolib/tar.gz/cc1bb6af8d4cf5e200259072bde1edd1c8c5137e' },
  @{ name = 'SheenBidi';       url = 'https://codeload.github.com/Tehreer/SheenBidi/tar.gz/refs/tags/v2.9.0' },
  @{ name = 'libpng';          url = 'https://codeload.github.com/pnggroup/libpng/tar.gz/3061454d980de7d53608f594194cfac722721d2a' },
  @{ name = 'mpqfs';           url = 'https://codeload.github.com/diasurgical/mpqfs/tar.gz/de99526f869cf647fde8a2229131c880eab442e9' },
  @{ name = 'libsmackerdec';   url = 'https://codeload.github.com/diasurgical/libsmackerdec/tar.gz/0aaaf8c94a097b009d844db0d44dd7cd0ff81922' },
  @{ name = 'magic_enum';      url = 'https://codeload.github.com/Neargye/magic_enum/tar.gz/refs/tags/v0.9.7' },
  @{ name = 'unordered_dense'; url = 'https://codeload.github.com/martinus/unordered_dense/tar.gz/refs/tags/v4.4.0' },
  @{ name = 'asio';            url = 'https://codeload.github.com/diasurgical/asio/tar.gz/112f011842f4ae713b158a0fc57009f95c761a21' },
  @{ name = 'find_steam_game'; url = 'https://codeload.github.com/cxong/find_steam_game/tar.gz/a2bd6273fc002214052c2ee3bd48d7c1e7d3f366' }
)

foreach ($dep in $deps) {
  $dest = Join-Path $depsDir $dep.name
  if (Test-Path (Join-Path $dest 'CMakeLists.txt')) {
    Write-Output ("skip  " + $dep.name)
    continue
  }
  $ok = $false
  for ($i = 1; $i -le 4 -and -not $ok; $i++) {
    $tmp = Join-Path $depsDir ($dep.name + '.tar.gz')
    try {
      Invoke-WebRequest -Uri $dep.url -UseBasicParsing -TimeoutSec 240 -OutFile $tmp
      if (Test-Path $dest) { Remove-Item -Recurse -Force $dest }
      New-Item -ItemType Directory -Force $dest | Out-Null
      tar -xzf $tmp -C $dest --strip-components=1
      Remove-Item $tmp -ErrorAction SilentlyContinue
      $ok = Test-Path (Join-Path $dest 'CMakeLists.txt')
      Write-Output ("ok    " + $dep.name + " (attempt $i)")
    } catch {
      Write-Output ("fail  " + $dep.name + " attempt $i : " + $_.Exception.Message)
      Start-Sleep -Seconds 3
    }
  }
  if (-not $ok) { Write-Output ("MISSING " + $dep.name) }
}
Write-Output 'done'
