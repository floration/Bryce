# Build Bryce: shaders with glslc, the game with MinGW g++, every file compiled at once on all CPU threads,
# and only what changed since the last build (a changed header rebuilds everything).
# build.bat -Release makes the build players get: no headless self-test (src\selftest.cpp, -selftest), no command-line
# options or debug keys (BRYCE_RELEASE), saves in %APPDATA%\Bryce, vulkan-1.dll loaded late (a readable message when
# there's no Vulkan driver), symbols stripped. A normal build has the dev tools.
param([switch]$Release)
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$sdk = if ($env:VULKAN_SDK) { $env:VULKAN_SDK } else { 'C:\VulkanSDK\1.4.363.1' }
New-Item -ItemType Directory -Force build, build\shaders, build\obj | Out-Null
$sw = [Diagnostics.Stopwatch]::StartNew()

function Newer($a, $b) { (-not (Test-Path $b)) -or ((Get-Item $a).LastWriteTimeUtc -gt (Get-Item $b).LastWriteTimeUtc) }

# Runs the jobs (each @{ exe; args; out; label }) in parallel, a CPU thread each; stops on the first failure.
function RunAll($jobs) {
    $max = [Environment]::ProcessorCount
    $running = @()
    $failed = $false
    $queue = [Collections.Queue]::new()
    foreach ($j in $jobs) { $queue.Enqueue($j) }
    while ($queue.Count -gt 0 -or $running.Count -gt 0) {
        while ($queue.Count -gt 0 -and $running.Count -lt $max) {
            $j = $queue.Dequeue()
            $err = [IO.Path]::GetTempFileName()
            $p = Start-Process -FilePath $j.exe -ArgumentList $j.args -NoNewWindow -PassThru -RedirectStandardError $err
            $null = $p.Handle  # (Windows PowerShell 5.1 only keeps the exit code if the handle was read early)
            $running += [pscustomobject]@{ p = $p; err = $err; job = $j }
        }
        Start-Sleep -Milliseconds 20
        $still = @()
        foreach ($r in $running) {
            if ($r.p.HasExited) {
                $r.p.WaitForExit()
                $msg = Get-Content $r.err -Raw
                Remove-Item $r.err
                if ($msg) { Write-Host $msg }
                if ($r.p.ExitCode -ne 0) { Write-Host "FAILED: $($r.job.label)"; $failed = $true; if ($r.job.out -and (Test-Path $r.job.out)) { Remove-Item $r.job.out } }
            } else { $still += $r }
        }
        $running = $still
        if ($failed) { $queue.Clear() }
    }
    if ($failed) { exit 1 }
}

# shaders (common.glsl is included by all of them)
$shaders = 'sky.vert','sky.frag','terrain.vert','object.vert','lit.frag','hud.vert','hud.frag','shadow_terrain.vert','shadow_object.vert','sky_composite.frag','lod.vert'
$jobs = @()
foreach ($s in $shaders) {
    $out = "build\shaders\$s.spv"
    if ((Newer "shaders\$s" $out) -or (Newer 'shaders\common.glsl' $out)) {
        $jobs += @{ exe = "$sdk\Bin\glslc.exe"; args = @('-O', "shaders\$s", '-o', $out); out = $out; label = $s }
    }
}
RunAll $jobs

# game sources: one object file each
$srcs = 'app','play','codex','mobs','mob_models','worldgen_live','station','ui','mesh','save','sky','vkr','atlas','lightmap','lod','stream','voxel','gen','blocks','pack','recipes','pottery_core','audio','weather','survival','needs','campfire','metal','combat','nav','build','build_core','farm','farm_core','tools','mapping','habitat','mining','ruins','menu','fluids','trees','pad'
# the tech tree's content: content.cpp, content_art.cpp, world_content.cpp and every builder's src\content_<chunk>.cpp (content.h)
$srcs += 'world_content', 'world_b3'
$srcs += 'tutorial', 'research', 'canvas'
$srcs += 'world_b5'  # (Builder 5: electricity and the chunk's right-click effects; not headless)
$srcs += 'voyage'  # (v117: seed lines, the voyage and the destination world; not headless)
$srcs += 'soundscape'  # (the audio pass: the music's mood, the screens' and the work's sounds)
$srcs += 'lang'  # (the string table: lang.h, lang\*.txt built in through bryce.rc)
$srcs += 'winter'  # (v124: winter's rules: ice underfoot, deep snow, berries in season)
$srcs += 'balance'  # (v122: the balance pass, headless: the stage bills and times by difficulty)
$srcs += 'world_items'  # (v121: bags, water lines, rail signals, ziplines and the instruments: not headless)
$srcs += @(Get-ChildItem src\content*.cpp | ForEach-Object { $_.BaseName })
$srcs += 'selftest'  # (the headless self-test: empty unless BRYCE_SELFTEST is defined)
$headerTime = (Get-ChildItem src\*.h | Measure-Object -Property LastWriteTimeUtc -Maximum).Maximum
$flags = @('-std=c++17', '-O2', '-march=x86-64-v2', '-Wall', '-Wno-missing-field-initializers', "-I`"$sdk\Include`"")
if ($Release) { $flags += '-DBRYCE_RELEASE' } else { $flags += '-DBRYCE_SELFTEST' }
# a switch between a dev and a release build compiles everything again
$mode = if ($Release) { 'release' } else { 'dev' }
$modeFile = 'build\obj\mode.txt'
if (-not (Test-Path $modeFile) -or (Get-Content $modeFile -Raw).Trim() -ne $mode) {
    Remove-Item build\obj\*.o -ErrorAction SilentlyContinue
    Set-Content $modeFile $mode
}
$jobs = @()
foreach ($s in $srcs) {
    $o = "build\obj\$s.o"
    if ((Newer "src\$s.cpp" $o) -or ((Test-Path $o) -and $headerTime -gt (Get-Item $o).LastWriteTimeUtc)) {
        $jobs += @{ exe = 'g++'; args = $flags + @('-c', "src\$s.cpp", '-o', $o); out = $o; label = "$s.cpp" }
    }
}
RunAll $jobs

# the exe's icon, version and shaders (src\bryce.rc)
$resStale = (Newer 'src\bryce.rc' 'build\obj\bryce_res.o') -or (Newer 'assets\bryce.ico' 'build\obj\bryce_res.o')
foreach ($lf in Get-ChildItem lang\*.txt) { if (Newer $lf.FullName 'build\obj\bryce_res.o') { $resStale = $true } }  # (the built-in languages)
foreach ($sh in $shaders) { if (Newer "build\shaders\$sh.spv" 'build\obj\bryce_res.o') { $resStale = $true } }
if ($resStale) {
    $rcDef = if ($Release) { @('-DBRYCE_RELEASE') } else { @() }
    & windres @rcDef src\bryce.rc -O coff -o build\obj\bryce_res.o
    if ($LASTEXITCODE -ne 0) { Write-Host 'FAILED: bryce.rc'; exit 1 }
    $jobs += @{ label = 'bryce.rc' }
}
# link (when an object file is newer than the game, or there is no game yet)
$exe = 'build\Bryce.exe'
$objs = @($srcs | ForEach-Object { "build\obj\$_.o" }) + @('build\obj\bryce_res.o')
$stale = -not (Test-Path $exe)
if (-not $stale) { $exeTime = (Get-Item $exe).LastWriteTimeUtc; foreach ($o in $objs) { if ((Get-Item $o).LastWriteTimeUtc -gt $exeTime) { $stale = $true } } }
if ($jobs.Count -gt 0 -or $stale) {
    if (Get-Process Bryce -ErrorAction SilentlyContinue) { Write-Host 'FAILED: Bryce is running; close the game and build again'; exit 1 }
    $link = @("-L$sdk\Lib", '-lvulkan-1')
    if ($Release) {
        # vulkan-1.dll as a delay-loaded import: Windows doesn't refuse to start the game without it, so WinMain can
        # say what's wrong. The import library lists every vk* function the objects call.
        $vk = & nm -u @objs | ForEach-Object { $_.Trim() -replace '^U\s+', '' } | Where-Object { $_ -match '^vk[A-Z]' } | Sort-Object -Unique
        Set-Content build\obj\vulkan-1.def (@('LIBRARY vulkan-1.dll', 'EXPORTS') + $vk)
        & dlltool -d build\obj\vulkan-1.def -D vulkan-1.dll -y build\obj\libvulkan-1-delay.a
        if ($LASTEXITCODE -ne 0) { Write-Host 'FAILED: vulkan-1 delay-load library'; exit 1 }
        $link = @('build\obj\libvulkan-1-delay.a', '-s')
    }
    & g++ @objs -o $exe -mwindows -static @link -lgdi32 -luser32 -lwinmm
    if ($LASTEXITCODE -ne 0) { Write-Host 'FAILED: link'; exit 1 }
}
Write-Host ("Build OK: build\Bryce.exe ({0:N1} s)" -f $sw.Elapsed.TotalSeconds)
