$ErrorActionPreference = 'Stop'
function HashFile([string] $path) {
  $stream = [System.IO.File]::OpenRead($path)
  $sha = [System.Security.Cryptography.SHA256]::Create()
  try { return ([System.BitConverter]::ToString($sha.ComputeHash($stream))).Replace('-', '').ToLower() }
  finally { $sha.Dispose(); $stream.Dispose() }
}
$meta = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'package-manifest.json') -Raw | ConvertFrom-Json
$target = Join-Path $PSScriptRoot 'display-complete-learning-package-20261030.zip'
if (Test-Path -LiteralPath $target) {
  if ((HashFile $target) -eq $meta.sha256) { Write-Host 'Already complete and verified.'; exit 0 }
  throw 'An output with different content exists. Keep a backup before replacing it.'
}
$partial = $target + '.partial'
$out = [System.IO.File]::Open($partial, [System.IO.FileMode]::CreateNew)
try {
  foreach ($part in $meta.parts) {
    if ($part.name -notmatch '^learning-package\.zip\.part[0-9]{3}$') { throw 'Invalid part name' }
    $file = Join-Path $PSScriptRoot $part.name
    if ((HashFile $file) -ne $part.sha256) { throw ('Invalid part: ' + $part.name) }
    $inputFile = [System.IO.File]::OpenRead($file)
    try { $inputFile.CopyTo($out) } finally { $inputFile.Dispose() }
  }
} finally { $out.Dispose() }
if ((HashFile $partial) -ne $meta.sha256) { throw 'Final checksum mismatch' }
Move-Item -LiteralPath $partial -Destination $target
Write-Host ('Created and SHA256 verified: ' + $target)
