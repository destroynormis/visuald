param([Parameter(Mandatory=$true)][string]$Tool)
$ErrorActionPreference="Stop"
$exe=(Resolve-Path $Tool).Path
$dir=Join-Path (Split-Path -Parent $exe) ("cli-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $dir | Out-Null

try {
    function Assert-ReaderFailure([int]$Code, [string]$Diagnostic, [string[]]$Arguments) {
        # Windows PowerShell 5.1 treats redirected native stderr as PowerShell errors.
        $start = New-Object System.Diagnostics.ProcessStartInfo
        $start.FileName = $exe
        $start.UseShellExecute = $false
        $start.RedirectStandardError = $true
        # These test arguments are fixed tokens or file paths, including paths with spaces.
        $start.Arguments = ($Arguments | ForEach-Object { '"' + $_ + '"' }) -join ' '
        $process = [Diagnostics.Process]::Start($start)
        try {
            $message = $process.StandardError.ReadToEnd().Trim()
            $process.WaitForExit()
            if ($process.ExitCode -ne $Code -or -not $message.Contains($Diagnostic)) {
                throw "Expected exit $Code and '$Diagnostic', got $($process.ExitCode) and '$message'"
            }
        } finally {
            $process.Dispose()
        }
    }
    $usage = 'rltool verify g00|nwa|ovk FILE...'
    Assert-ReaderFailure 2 $usage @('unknown', "$dir/missing")
    Assert-ReaderFailure 2 $usage @('verify', 'unknown', "$dir/missing")
    Assert-ReaderFailure 2 $usage @('g00', "$dir/missing")
    function Invoke-Reader {
        $lines=& $exe @args
        if ($LASTEXITCODE -ne 0) { throw "rltool failed on $args" }
        return ($lines -join " ")
    }
    function Assert-Bytes([string]$Path,[byte[]]$Expected) {
        $actual=[IO.File]::ReadAllBytes($Path)
        if ([Convert]::ToBase64String($actual) -ne [Convert]::ToBase64String($Expected)) {
            throw "Unexpected bytes in $Path"
        }
    }
    $ini=Join-Path $dir 'sample.ini'
    [IO.File]::WriteAllText($ini,'#CAPTION = "Sample"',[Text.Encoding]::ASCII)
    if ((Invoke-Reader gameexe $ini --find '#CAPTION') -ne '"Sample"') {throw 'caption'}
    if ((Invoke-Reader info $ini) -notmatch 'Gameexe') {throw 'ini info'}
    $g=Join-Path $dir 'sample.g00'
    [IO.File]::WriteAllBytes($g,[byte[]](0,1,0,1,0,12,0,0,0,3,0,0,0,1,1,2,3))
    if ((Invoke-Reader info $g) -notmatch 'width=1 height=1') {throw 'image info'}
    Invoke-Reader g00 $g "$dir/out"
    Assert-ReaderFailure 1 'Cannot create' @('g00', $g, "$dir/out")
    Assert-Bytes "$dir/out.ppm" ([byte[]](80,54,10,49,32,49,10,50,53,53,10,3,2,1))
    $n=Join-Path $dir 'sample.nwa'
    $p=New-Object byte[] 48
    ([byte[]](1,0,16,0,68,172,0,0,255,255,255,255)).CopyTo($p,0)
    $p[20]=4; $p[45]=128; $p[46]=255; $p[47]=127
    [IO.File]::WriteAllBytes($n,$p)
    if ((Invoke-Reader info $n) -notmatch 'rate=44100 frames=2') {throw 'audio info'}
    Invoke-Reader nwa $n "$dir/out.wav"
    Assert-Bytes "$dir/out.wav" ([byte[]](82,73,70,70,40,0,0,0,87,65,86,69,102,109,116,32,16,0,0,0,1,0,1,0,68,172,0,0,136,88,1,0,2,0,16,0,100,97,116,97,4,0,0,0,0,128,255,127))
    $v=Join-Path $dir 'sample.ovk'
    [IO.File]::WriteAllBytes($v,[byte[]](1,0,0,0,4,0,0,0,20,0,0,0,47,0,0,0,0,0,0,0,79,103,103,83))
    if ((Invoke-Reader ovk-list $v) -ne '47 20 4') {throw 'voice index'}
    Invoke-Reader ovk-extract $v $dir
    Assert-Bytes "$dir/47.ogg" ([byte[]](79,103,103,83))
    $s=Join-Path $dir 'sample.bin'
    $b=New-Object byte[] 80474
    ([byte[]](128,56,1,0,218,1)).CopyTo($b,0)
    ([byte[]](208,1,0,0,18,39)).CopyTo($b,80000)
    $b[80032]=208; $b[80033]=1; $b[80036]=1; $b[80040]=10
    $b[80464]=10; $b[80468]=1; $b[80472]=1 -bxor 53; $b[80473]=42 -bxor 61
    $maskPath=Join-Path $dir 'synthetic mask.bin'
    $mask=New-Object byte[] 256
    $mask[8]=53; $mask[9]=61
    [IO.File]::WriteAllBytes($s,$b)
    if ((Invoke-Reader seen-list $s) -ne '0000 80000 474') {throw 'scene index'}
    $badOut="$dir/rejected.bin"
    $dumpArgs = @('seen-dump', $s, '0', $badOut)
    Assert-ReaderFailure 2 'Usage: rltool seen-dump FILE ID|- OUTPUT --mask FILE256' $dumpArgs
    $dumpArgs += @('--mask', $maskPath)
    Assert-ReaderFailure 1 'Cannot open SEEN mask file' $dumpArgs
    foreach ($length in 0,255,257,4096) {
        [IO.File]::WriteAllBytes($maskPath,(New-Object byte[] $length))
        Assert-ReaderFailure 1 'SEEN mask file must contain exactly 256 bytes' $dumpArgs
    }
    if (Test-Path -LiteralPath $badOut) {throw 'unexpected output on mask error'}
    [IO.File]::WriteAllBytes($maskPath,$mask)
    Invoke-Reader seen-dump $s 0 "$dir/code.bin" --mask $maskPath
    Assert-Bytes "$dir/code.bin" ([byte[]](42))
    [IO.File]::WriteAllBytes("$dir/entry.bin",[byte[]]$b[80000..80473])
    Invoke-Reader seen-dump "$dir/entry.bin" '-' "$dir/single.bin" --mask $maskPath
    Assert-Bytes "$dir/single.bin" ([byte[]](42))
    foreach ($kind in "g00","nwa","ovk") {
        $result=Invoke-Reader verify $kind "$dir/sample.$kind"
        if ($result -notmatch ' OK 0$') {throw "verify $kind"}
    }
    Write-Output "Synthetic CLI tests passed"
} finally {
    if (Test-Path -LiteralPath $dir -PathType Container) {
        $expectedParent = [IO.Path]::GetFullPath((Split-Path -Parent $exe))
        $actual = Get-Item -LiteralPath $dir -Force
        $actualParent = [IO.Path]::GetFullPath($actual.Parent.FullName)
        if ($actualParent -ne $expectedParent -or $actual.Name -notmatch '^cli-[0-9a-f]{32}$' -or
            ($actual.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw 'Unexpected synthetic CLI test directory; refusing cleanup.'
        }
        Remove-Item -LiteralPath $actual.FullName -Recurse -Force -ErrorAction Stop
    }
}
