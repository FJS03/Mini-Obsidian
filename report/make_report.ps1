# Rebuilds the report in all three formats: Word, LaTeX and PDF.
# Usage:  .\make_report.ps1
$ErrorActionPreference = "Stop"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $here

$docx = Join-Path $here "Mini-Obsidian-Project-Report.docx"
$tmp  = Join-Path $env:TEMP "report-pass1.pdf"
$pdf  = Join-Path $here "Mini-Obsidian-Project-Report.pdf"
$tex  = Join-Path $here "latex\main.tex"

function Export-WordPdf($source, $target) {
    if (Test-Path $target) { Remove-Item $target -Force }
    $word = New-Object -ComObject Word.Application
    $word.Visible = $false
    $doc = $word.Documents.Open($source, $false, $false)
    $doc.Fields.Update() | Out-Null
    foreach ($section in $doc.Sections) {
        foreach ($header in $section.Headers) { $header.Range.Fields.Update() | Out-Null }
        foreach ($footer in $section.Footers) { $footer.Range.Fields.Update() | Out-Null }
    }
    $doc.Repaginate()
    $doc.Save()
    $doc.ExportAsFixedFormat($target, 17)
    $pages = $doc.ComputeStatistics(2)
    $doc.Close($false)
    $word.Quit()
    [System.Runtime.InteropServices.Marshal]::ReleaseComObject($word) | Out-Null
    return $pages
}

Write-Host "1/6 Word, pass 1" -ForegroundColor Cyan
Remove-Item (Join-Path $here "page_numbers.json") -ErrorAction SilentlyContinue
python build_docx.py

Write-Host "2/6 Word to PDF, to read the page numbers" -ForegroundColor Cyan
Export-WordPdf $docx $tmp

Write-Host "3/6 Collecting caption pages" -ForegroundColor Cyan
python find_pages.py $tmp

Write-Host "4/6 Word, pass 2 with page numbers" -ForegroundColor Cyan
Export-WordPdf $docx $pdf | ForEach-Object { "Word report: $_ pages" }

Write-Host "5/6 LaTeX" -ForegroundColor Cyan
python build_tex.py
Push-Location (Join-Path $here "latex")
& pdflatex -interaction=nonstopmode -halt-on-error main.tex | Out-Null
& pdflatex -interaction=nonstopmode -halt-on-error main.tex | Out-Null
Pop-Location

Write-Host "6/6 Copying the LaTeX PDF and cleaning up" -ForegroundColor Cyan
if (Test-Path (Join-Path $here "latex\main.pdf")) {
    Copy-Item (Join-Path $here "latex\main.pdf") $pdf -Force
    Remove-Item (Join-Path $here "latex\main.aux"), (Join-Path $here "latex\main.log"), `
                (Join-Path $here "latex\main.toc"), (Join-Path $here "latex\main.lof"), `
                (Join-Path $here "latex\main.lot"), (Join-Path $here "latex\main.out") `
                -ErrorAction SilentlyContinue
}
Remove-Item $tmp -ErrorAction SilentlyContinue

Get-ChildItem $here -Filter "Mini-Obsidian-Project-Report.*" |
    ForEach-Object { "{0}  {1:N0} KB" -f $_.Name, ($_.Length / 1KB) }
