# Build the two desktop executables against the v1.6.2 interfaces. Package
# the unchanged runtime DLLs and third-party notices from that exact release.
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
$version = '1.6.2'
$sha = '9139058f2bce390e68ff55499a37c8b99ffad96bb1a99ac5b82c133481a8ac35'
$vswhere = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products '*' -version '[17,18)' -requires Microsoft.VisualStudio.Component.VC.ATLMFC -property installationPath
if (!$vs) { throw 'Visual Studio 2022 with C++ and MFC is required.' }
$msbuild = Join-Path $vs 'MSBuild\Current\Bin\MSBuild.exe'
$work = New-Item -ItemType Directory -Force -Path 'build\personal'
$archive = Join-Path $work "ProxyLane-$version-Windows.zip"
if (!(Test-Path -LiteralPath $archive)) {
    Invoke-WebRequest "https://github.com/threatexpert/ProxyLane/releases/download/v$version/ProxyLane-$version-Windows.zip" -OutFile $archive
}
if ((Get-FileHash -LiteralPath $archive).Hash -ne $sha) { throw 'Unexpected upstream archive hash.' }
$stage = New-Item -ItemType Directory -Path (Join-Path $work ([guid]::NewGuid().ToString('N')))
Expand-Archive -LiteralPath $archive -DestinationPath $stage
$options = @('/p:PlatformToolset=v143', '/p:WindowsTargetPlatformVersion=10.0',
    '/p:UseReleasedBackends=true', '/p:PostBuildEventUseInBuild=false')
# The hosted VS 2022 MFC headers require newer Windows APIs than v141_xp.
$savedCL = $env:CL
try {
    $env:CL = "/DWINVER=0x0A00 /D_WIN32_WINNT=0x0A00 /MP $savedCL"
    foreach ($platform in 'Win32','x64') {
        & $msbuild src\ProxyLane.sln /m /t:ProxyLane /v:minimal /p:Configuration=Release "/p:Platform=$platform" @options
        if ($LASTEXITCODE) { throw "Build failed for $platform." }
    }
} finally {
    $env:CL = $savedCL
}
Copy-Item -LiteralPath 'bin\ProxyLane.exe','bin\ProxyLane64.exe','README.md','README_EN.md' -Destination $stage
Copy-Item -LiteralPath 'examples\Fixed-1080.example.ini' -Destination $stage
New-Item -ItemType File -Path (Join-Path $stage 'portable.flag') | Out-Null
python tests/HookStaticTlsTests.py --bin $stage
if ($LASTEXITCODE) { throw 'Hook static TLS check failed.' }

& "$vs\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
$probe = Join-Path $work 'LaunchProxyEnvironmentTests.exe'
& cl.exe /nologo /utf-8 /EHsc /MT /std:c++14 /UNDEBUG "/Fo$work\" "/Fe$probe" tests\LaunchProxyEnvironmentTests.cpp
if ($LASTEXITCODE) { throw 'Could not build the proxy environment test.' }
& $probe
if ($LASTEXITCODE) { throw 'Proxy environment test failed.' }
python tests/LaunchProxyEnvironmentE2ETests.py --bin $stage --probe $probe
if ($LASTEXITCODE) { throw 'Desktop launch test failed.' }

New-Item -ItemType Directory -Force -Path 'dist' | Out-Null
$out = "dist\ProxyLane-$version-personal-Windows.zip"
Compress-Archive -Path "$stage\*" -DestinationPath $out -Force
$hash = (Get-FileHash -LiteralPath $out).Hash.ToLowerInvariant()
Set-Content -LiteralPath "$out.sha256" -Value "$hash  $(Split-Path -Leaf $out)" -Encoding ascii
Write-Output "$out SHA256 $hash"
