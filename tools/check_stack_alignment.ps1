# Looks in a 32-bit program for a code generation error of MSVC 14.44: a function that aligns its stack to less than 16
# bytes, then reads a 16-byte value there with an instruction that needs 16 (mulps xmm1,[ebp-0A0h]). It crashes or not
# depending on who calls it, so the tests may not see it. Throws with the addresses.
#   tools/check_stack_alignment.ps1 build/pc-x86/Release/mc3runtime.dll
param([Parameter(Mandatory)][string]$Path)
$ErrorActionPreference = "Stop"
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
$dumpbin = (Get-ChildItem "$vs\VC\Tools\MSVC\*\bin\Hostx64\x86\dumpbin.exe" | Sort-Object FullName | Select-Object -Last 1).FullName
if (-not $dumpbin) { throw "dumpbin.exe not found" }
$listing = New-TemporaryFile
try {
    & $dumpbin /nologo /disasm:nobytes "/out:$listing" (Resolve-Path $Path).Path | Out-Null; if ($LASTEXITCODE) { throw "dumpbin failed" }
    $align = [regex]::new('and\s+esp,0FFFFFF([0-9A-F]{2})h', 'Compiled')
    # The unaligned moves and the ones of 8 bytes or less are fine anywhere.
    $use = [regex]::new(':\s(?!movu|lddqu|movl|movh|movs|movd |movq )\w+\s.*xmmword ptr \[e[sb]p', 'Compiled')
    $small = $false; $lines = 0; $bad = @()
    foreach ($line in [IO.File]::ReadLines($listing)) {
        $lines++
        if ($line.Contains(': int         3')) { $small = $false; continue }  # between functions
        $found = $align.Match($line)
        if ($found.Success) { $small = [Convert]::ToInt32($found.Groups[1].Value, 16) -gt 0xF0; continue }
        if ($small -and $use.IsMatch($line)) { $bad += $line.Trim() }
    }
} finally { Remove-Item $listing -Force }
if ($lines -lt 1000) { throw "dumpbin listed no code for $Path" }
if ($bad) { throw "$(Split-Path $Path -Leaf): 16-byte reads on a stack aligned to less:`n$($bad -join "`n")" }
"$(Split-Path $Path -Leaf): stack alignment checked"
