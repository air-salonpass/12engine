param(
    [ValidateSet('Debug','Release')][string]$Configuration = 'Release',
    [string]$Scene = 'resources/samples/Maps/07_Windcut_Basin.jscene',
    [switch]$GpuValidation,
    [switch]$Visible
)
$ErrorActionPreference = 'Stop'
$rendering = (Resolve-Path (Join-Path $PSScriptRoot '../Rendering')).Path
$exe = Join-Path $rendering "x64/$Configuration/3dgp.exe"
$log = Join-Path $rendering 'load-profile.tsv'
if ($GpuValidation -and $Configuration -ne 'Debug') { throw 'GPU検証にはDebugを指定してください' }
if (Get-Process 3dgp -ErrorAction SilentlyContinue) { throw '計測の前に起動中のエンジンを閉じてください' }
if ($Scene -and !(Test-Path -LiteralPath (Join-Path $rendering $Scene))) { throw "Sceneが見つかりません $Scene" }

# PERF_LOAD_PROFILE 既存の環境変数を保管し この実行にだけ計測を有効にする
$options = @{
    JISAKU_LOAD_PROFILE = '1'
    JISAKU_LOAD_BENCHMARK = '1'
    JISAKU_LOAD_VISIBLE = $(if ($Visible) { '1' } else { $null })
    JISAKU_GPU_VALIDATION = $(if ($GpuValidation) { '1' } else { $null })
}
$previous = @{}
foreach ($key in $options.Keys) {
    $previous[$key] = [Environment]::GetEnvironmentVariable($key, 'Process')
    [Environment]::SetEnvironmentVariable($key, $options[$key], 'Process')
}
$process = $null
try {
    $launch = @{
        FilePath = $exe
        WorkingDirectory = $rendering
        PassThru = $true
        WindowStyle = $(if ($Visible) { 'Normal' } else { 'Hidden' })
    }
    if ($Scene) { $launch.ArgumentList = '"' + $Scene + '"' }
    $process = Start-Process @launch
    if (!$process.WaitForExit(90000)) { throw '計測が90秒以内に終わりませんでした' }
    $lines = Get-Content -LiteralPath $log
    $lines
    if ($process.ExitCode -ne 0 -or $lines -match '^asset\terror' -or
        !($lines -match '^initial_assets\tok') -or
        ($GpuValidation -and !($lines -match '^gpu_errors\t0$'))) {
        throw "読み込みまたはGPUの検証に失敗しました 終了コード $($process.ExitCode)"
    }
}
finally {
    if ($process -and !$process.HasExited) { Stop-Process -Id $process.Id }
    foreach ($key in $previous.Keys) { [Environment]::SetEnvironmentVariable($key, $previous[$key], 'Process') }
}
