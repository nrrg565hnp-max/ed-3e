$ErrorActionPreference = 'Continue'
$depsDir = 'D:\dx-mod\deps'
New-Item -ItemType Directory -Force $depsDir | Out-Null

$deps = @(
  @{ name = 'SDL2';            path = 'libsdl-org/SDL/archive/refs/tags/release-2.32.8.tar.gz' },
  @{ name = 'SDL_image';       path = 'libsdl-org/SDL_image/archive/refs/tags/release-2.0.5.tar.gz' },
  @{ name = 'SDL_audiolib';    path = 'realnc/SDL_audiolib/archive/cc1bb6af8d4cf5e200259072bde1edd1c8c5137e.tar.gz' },
  @{ name = 'SheenBidi';       path = 'Tehreer/SheenBidi/archive/refs/tags/v2.9.0.tar.gz' },
  @{ name = 'libpng';          path = 'pnggroup/libpng/archive/3061454d980de7d53608f594194cfac722721d2a.tar.gz' },
  @{ name = 'mpqfs';           path = 'diasurgical/mpqfs/archive/de99526f869cf647fde8a2229131c880eab442e9.tar.gz' },
  @{ name = 'libsmackerdec';   path = 'diasurgical/libsmackerdec/archive/0aaaf8c94a097b009d844db0d44dd7cd0ff81922.tar.gz' },
  @{ name = 'magic_enum';      path = 'Neargye/magic_enum/archive/refs/tags/v0.9.7.tar.gz' },
  @{ name = 'unordered_dense'; path = 'martinus/unordered_dense/archive/refs/tags/v4.4.0.tar.gz' },
  @{ name = 'asio';            path = 'diasurgical/asio/archive/112f011842f4ae713b158a0fc57009f95c761a21.tar.gz' },
  @{ name = 'find_steam_game'; path = 'cxong/find_steam_game/archive/a2bd6273fc002214052c2ee3bd48d7c1e7d3f366.tar.gz' }
)

foreach ($dep in $deps) {
  $dest = Join-Path $depsDir $dep.name
  if (Test-Path (Join-Path $dest 'CMakeLists.txt')) {
    Write-Output ("skip  " + $dep.name)
    continue
  }
  $tmp = Join-Path $depsDir ($dep.name + '.tar.gz')
  $ok = $false
  for ($i = 1; $i -le 3 -and -not $ok; $i++) {
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    try {
      Invoke-WebRequest -Uri ('https://gh-proxy.com/https://github.com/' + $dep.path) -UseBasicParsing -TimeoutSec 300 -OutFile $tmp
      if (-not (Test-Path (Join-Path $dest 'CMakeLists.txt'))) {
        if (Test-Path $dest) { Remove-Item -Recurse -Force $dest }
        New-Item -ItemType Directory -Force $dest | Out-Null
        tar -xzf $tmp -C $dest --strip-components=1
      }
      $ok = Test-Path (Join-Path $dest 'CMakeLists.txt')
      Write-Output ("ok    {0,-18} {1,8:N0} KB  {2,6:N1}s (attempt {3})" -f $dep.name, ((Get-Item $tmp).Length / 1KB), $sw.Elapsed.TotalSeconds, $i)
      if ($ok) { Remove-Item $tmp -ErrorAction SilentlyContinue }
    } catch {
      Write-Output ("fail  {0,-18} {1,6:N1}s attempt {2}: {3}" -f $dep.name, $sw.Elapsed.TotalSeconds, $i, $_.Exception.Message)
      Start-Sleep -Seconds 2
    }
  }
  if (-not $ok) { Write-Output ("MISSING " + $dep.name) }
}
Write-Output 'done'
