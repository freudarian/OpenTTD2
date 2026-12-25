# Fetches the pinned Wicked Engine revision and applies the GPLv2 clean-up patch.
$ErrorActionPreference = 'Stop'
$revision = 'eae0a22315a8b95d7778ebf0d47dc571cb1db8ee'
$root = Split-Path -Parent $PSScriptRoot
$target = Join-Path $root 'external\WickedEngine'

function Invoke-Git { & git @args; if ($LASTEXITCODE -ne 0) { throw "git $args failed" } }

if (Test-Path (Join-Path $target 'WickedEngine\WickedEngine.h')) {
	$have = (& git -C $target rev-parse HEAD)
	if ($have -eq $revision) { Write-Host "Wicked Engine $revision is already in place."; exit 0 }
	throw "$target holds revision $have, expected $revision. Move it away and run this again."
}

New-Item -ItemType Directory -Force $target | Out-Null
Invoke-Git -C $target init -q
Invoke-Git -C $target config core.autocrlf false
Invoke-Git -C $target remote add origin https://github.com/turanszkij/WickedEngine.git
Invoke-Git -C $target sparse-checkout set WickedEngine
Invoke-Git -C $target fetch --depth 1 --filter=blob:none origin $revision
Invoke-Git -C $target checkout -q --detach FETCH_HEAD
Invoke-Git -C $target apply --whitespace=nowarn (Join-Path $root 'patches\wicked-engine-gplv2.patch')
# These two files hold Apache-2.0 code. The game does not use them, see docs/FOUNDATION.md.
Copy-Item (Join-Path $root 'patches\wiGaussianSplatModel.cpp') (Join-Path $target 'WickedEngine\wiGaussianSplatModel.cpp') -Force
Remove-Item (Join-Path $target 'WickedEngine\shaders\gaussian_splatVS.hlsl')
Write-Host "Wicked Engine $revision is ready."
