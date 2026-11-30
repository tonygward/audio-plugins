# audio-plugins#397: measure the line coverage of every plugin's tests on Windows.
#
#   .\scripts\coverage\measure-windows.ps1 [-Plugins eq,bus-compressor] [-Out coverage] [-Jobs 2]
#
# Builds each plugin's test executable in <plugin>/build-coverage with -DSONGSMITH_COVERAGE=ON, runs it under
# Microsoft.CodeCoverage.Console (part of Visual Studio, Community included), writes <Out>/<plugin>.cobertura.xml and then
# summarises them with scripts/coverage/summarise.mjs. Nothing is installed; normal build folders are not touched.
param(
    [string[]] $Plugins = @('eq', 'analog-compressor', 'maximiser', 'compressor', 'optical-leveller', 'pultec-eq',
                            'bus-compressor', 'analog-desk', 'plugin-analyzer', 'audio-analyzer'),
    [string] $Out = 'coverage',
    [string] $JuceDir = 'C:/dev/JUCE',
    [int] $Jobs = 2   # compilers at once; each coverage (/Zi) compile is large, so keep this low on machines short of memory
)
$ErrorActionPreference = 'Stop'
$tests = @{ 'eq' = 'EQTests'; 'analog-compressor' = 'AnalogCompressorTests'; 'maximiser' = 'MaximiserTests'; 'compressor' = 'CompressorTests';
            'optical-leveller' = 'OpticalLevellerTests'; 'pultec-eq' = 'PassiveEQTests'; 'bus-compressor' = 'BusCompressorTests';
            'analog-desk' = 'AnalogDeskTests'; 'plugin-analyzer' = 'PluginAnalyzerTests'; 'audio-analyzer' = 'AudioAnalyzerTests' }

$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath
$console = Join-Path $vs 'Common7\IDE\Extensions\Microsoft\CodeCoverage.Console\Microsoft.CodeCoverage.Console.exe'
if (-not (Test-Path $console)) { throw "Microsoft.CodeCoverage.Console was not found under $vs" }
New-Item -ItemType Directory -Force $Out | Out-Null

foreach ($plugin in $Plugins) {
    $exe = $tests[$plugin]
    Write-Output "== $plugin ($exe)"
    cmake -S $plugin -B "$plugin/build-coverage" -G 'Visual Studio 18 2026' -A x64 "-DJUCE_DIR=$JuceDir" -DSONGSMITH_COVERAGE=ON | Out-Null
    cmake --build "$plugin/build-coverage" --config Release --target $exe -- /v:q /nologo "/m:$Jobs" "/p:CL_MPCount=1"
    if ($LASTEXITCODE -ne 0) { throw "$plugin did not build" }
    $path = Join-Path $plugin "build-coverage/${exe}_artefacts/Release/$exe.exe"
    & $console collect --output (Join-Path $Out "$plugin.cobertura.xml") --output-format cobertura $path | Select-String -Pattern 'checks passed|failed ===='
}

node scripts/coverage/summarise.mjs (Get-ChildItem $Out -Filter '*.cobertura.xml' | ForEach-Object FullName) --markdown (Join-Path $Out 'summary.md') --json (Join-Path $Out 'summary.json')
