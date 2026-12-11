param([switch]$Check)
$ErrorActionPreference='Stop'
# PythonがPATHに無いPCでは Codexの同梱Pythonを使う
# 一覧の整理と検査だけを行い ソースのコンパイル対象は増やさない
$bundledPython=Join-Path $env:USERPROFILE '.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
$scriptPath=Join-Path $PSScriptRoot 'SyncProjectFilters.py'
$scriptArgs=@($scriptPath)
if($Check){$scriptArgs+='--check'}
if(Test-Path -LiteralPath $bundledPython){& $bundledPython @scriptArgs}
elseif(Get-Command py -ErrorAction SilentlyContinue){& py -3 @scriptArgs}
else{throw 'Python 3が必要です Pythonを導入するか Codexの同梱環境から実行してください'}
exit $LASTEXITCODE
