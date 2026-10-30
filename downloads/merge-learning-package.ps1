$ErrorActionPreference = 'Stop'
$meta = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'package-manifest.json') -Raw | ConvertFrom-Json
$target = Join-Path $PSScriptRoot 'display-complete-learning-package-20261030.zip'
if (Test-Path -LiteralPath $target) {
  if ((Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash.ToLower() -eq $meta.sha256) { Write-Host 'Already complete and verified.'; exit 0 }
  throw 'An output with different content exists. Keep a backup before replacing it.'
}
$partial = $target + '.partial'
$out = [System.IO.File]::Open($partial, [System.IO.FileMode]::CreateNew)
try {
  foreach ($part in $meta.parts) {
    if ($part.name -notmatch '^learning-package\.zip\.part[0-9]{3}$') { throw 'Invalid part name' }
    $file = Join-Path $PSScriptRoot $part.name
    if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLower() -ne $part.sha256) { throw ('Invalid part: ' + $part.name) }
    $inputFile = [System.IO.File]::OpenRead($file)
    try { $inputFile.CopyTo($out) } finally { $inputFile.Dispose() }
  }
} finally { $out.Dispose() }
if ((Get-FileHash -LiteralPath $partial -Algorithm SHA256).Hash.ToLower() -ne $meta.sha256) { throw 'Final checksum mismatch' }
Move-Item -LiteralPath $partial -Destination $target
Write-Host ('Created and SHA256 verified: ' + $target)
