$ErrorActionPreference = "Stop"

$reportDir = $PSScriptRoot
$repoRoot = Split-Path (Split-Path $reportDir -Parent) -Parent
$texBin = Join-Path $repoRoot ".tools\TinyTeX\bin\windows"

if (-not (Test-Path (Join-Path $texBin "pdflatex.exe"))) {
    Write-Error "Khong tim thay TinyTeX tai '$texBin'. Hay kiem tra lai thu muc .tools\TinyTeX."
    exit 1
}

$env:PATH = "$texBin;$env:PATH"
Push-Location $reportDir
try {
    Write-Host "[1/4] Chay pdflatex lan 1..." -ForegroundColor Cyan
    & pdflatex -interaction=nonstopmode -file-line-error DoAn.tex
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    Write-Host "[2/4] Chay biber..." -ForegroundColor Cyan
    & biber DoAn
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    Write-Host "[3/4] Chay pdflatex lan 2..." -ForegroundColor Cyan
    & pdflatex -interaction=nonstopmode -file-line-error DoAn.tex
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    Write-Host "[4/4] Chay pdflatex lan 3 (hoan thien muc luc & tham chieu)..." -ForegroundColor Cyan
    & pdflatex -interaction=nonstopmode -file-line-error DoAn.tex
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    $pdf = Get-Item (Join-Path $reportDir "DoAn.pdf")
    Write-Host ("BIEN DICH THANH CONG: {0} ({1:N0} bytes)" -f $pdf.FullName, $pdf.Length) -ForegroundColor Green
}
finally {
    Pop-Location
}
