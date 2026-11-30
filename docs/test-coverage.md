# Test line coverage

How much of each plugin's code its own tests run, measured for audio-plugins#397. Measure it again with
`.\scripts\coverage\measure-windows.ps1` (Windows, Visual Studio's Microsoft.CodeCoverage.Console; nothing is installed) or
read the **CI - Line coverage** workflow, which measures every plugin on macOS after each merge to `main`.

## 30 November 2026 (0.5.92 plus audio-plugins#397), Windows

| Code | Lines | Lines run by the tests | Line coverage | Least covered file |
|---|---:|---:|---:|---|
| Analog Compressor | 946 | 687 | 72.6 % | `analog-compressor/Source/PluginProcessor.h` (25.0 %) |
| Analog Desk | 673 | 606 | 90.0 % | `analog-desk/Source/PluginProcessor.h` (20.0 %) |
| Audio Analyzer | 493 | 386 | 78.3 % | `audio-analyzer/Source/AnalyzerGraphs.cpp` (67.7 %) |
| Bus Compressor | 584 | 513 | 87.8 % | `bus-compressor/Source/PluginProcessor.h` (75.0 %) |
| Compressor | 392 | 305 | 77.8 % | `compressor/Source/PluginProcessor.h` (33.3 %) |
| EQ | 1916 | 1375 | 71.8 % | `eq/Source/BandPanel.h` (0.0 %) |
| Maximiser | 866 | 700 | 80.8 % | `maximiser/Source/Meters.h` (15.9 %) |
| Optical Leveller | 624 | 536 | 85.9 % | `optical-leveller/Source/PluginEditor.cpp` (70.4 %) |
| Plugin Analyzer | 875 | 789 | 90.2 % | `plugin-analyzer/Source/PluginProcessor.h` (80.0 %) |
| Passive EQ | 629 | 522 | 83.0 % | `pultec-eq/Source/PluginProcessor.h` (42.9 %) |
| Shared code (all plugins together) | 1005 | 929 | 92.4 % | `shared/Source/SongsmithLookAndFeel.h` (63.2 %) |

"Lines" counts only lines that compile to code, in each plugin's `Source` folder; the shared row counts `shared/Source` as run by any
plugin's tests. JUCE and the tests themselves are left out.

## Known quirk: checks that fail only under the coverage tool

With Microsoft.CodeCoverage.Console attached, text that contains spaces measures as zero width. That fails one shared check in every
plugin ("The title splits brand and product and measures both"), 16 click-target checks in the Analog Compressor and 25
label-truncation checks in the EQ. The same coverage-built test programs pass every check when run on their own, and so do the normal
builds, so these failures are a property of the measuring tool, not of the plugins. The coverage figures are unaffected: the code
those checks exercise still runs.
