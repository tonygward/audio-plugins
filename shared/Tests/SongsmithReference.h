#pragma once

// audio-plugins#397: tests against measurements of the real hardware.
//
// Each hardware-inspired plugin has a file in shared/reference-measurements/ that lists measurements of the real unit:
// what was measured (the quantity and the conditions: the settings and the test signal), the value, the tolerance, and
// where the figure comes from. Two kinds exist:
//
//   "published"  a figure the manufacturer (or a plugin maker who modelled the unit) measured on real units and printed
//                in a manual or specification sheet: attack and release times, ratios, filter slopes, ranges.
//   "capture"    a measurement of a real unit made with the procedure in docs/hardware-reference/capturing.md
//                (a step response, a static curve, a frequency response), with the unit's serial number and date.
//   "circuit"    (HW-01, audio-plugins#404) a figure derived by simulating a published schematic, for example in
//                LTspice. It sits between the two: better than a Songsmith guess, but a simulation, never a measurement of
//                a unit. It names the simulator and the netlist kept in shared/docs/hardware-reference/circuits/, so the
//                figure can be reproduced; "source" and "url" name the schematic it was drawn from.
//
// The plugin's test executable measures its own engine under the same conditions, with a function for each quantity,
// and compares. A measurement whose quantity the plugin cannot measure fails, so adding data never passes silently.
// The format is in docs/hardware-reference/README.md.

#include <juce_core/juce_core.h>
#include <functional>
#include <map>

namespace Songsmith::Reference
{
    // Measures one quantity of the plugin's engine under the given conditions (the "conditions" object of an entry).
    using Measure = std::function<double (const juce::var& conditions)>;

    inline juce::var load (const juce::File& file)
    {
        return juce::JSON::parse (file.loadFileAsString());
    }

    // Where the simulation netlists and fitting scripts behind "circuit" figures live (relative to the repository root).
    inline constexpr const char* circuitFolder = "shared/docs/hardware-reference/circuits/";

    inline bool isKnownKind (const juce::String& kind)
    {
        return kind == "published" || kind == "circuit" || kind == "capture";
    }

    // A "circuit" figure must be reproducible: it names the simulator and a netlist kept in the repository.
    inline bool hasCircuitProvenance (const juce::var& entry)
    {
        return entry["simulator"].toString().isNotEmpty()
            && entry["netlist"].toString().startsWith (circuitFolder);
    }

    inline juce::String describe (const juce::var& entry)
    {
        return entry["unit"].toString() + " / " + entry["id"].toString();
    }

    // Runs every entry in the file against the measure functions. Returns how many entries were checked.
    inline int run (juce::UnitTest& test, const juce::File& file, const std::map<juce::String, Measure>& measures)
    {
        test.expect (file.existsAsFile(), "the reference file exists: " + file.getFullPathName());
        const auto root = load (file);
        const auto* entries = root["measurements"].getArray();
        test.expect (entries != nullptr && ! entries->isEmpty(), "the reference file lists measurements");
        if (entries == nullptr)
            return 0;

        int checked = 0;
        for (const auto& entry : *entries)
        {
            const auto what = describe (entry);
            const auto kind = entry["kind"].toString();
            test.expect (isKnownKind (kind), what + ": kind is published, circuit or capture");
            test.expect (entry["source"].toString().isNotEmpty() && entry["url"].toString().startsWith ("http"),
                         what + ": every figure says where it comes from");
            if (kind == "capture")
                test.expect (entry["serial"].toString().isNotEmpty() && entry["date"].toString().isNotEmpty(),
                             what + ": a capture names the unit's serial number and the date");
            if (kind == "circuit")
                test.expect (hasCircuitProvenance (entry), what + ": a circuit figure names its simulator and a netlist in "
                                                                  + juce::String (circuitFolder));

            const auto quantity = entry["quantity"].toString();
            const auto it = measures.find (quantity);
            test.expect (it != measures.end(), what + ": the plugin can measure \"" + quantity + "\"");
            if (it == measures.end())
                continue;

            const double measured = it->second (entry["conditions"]);
            const bool hasValue = ! entry["value"].isVoid();
            const double value = hasValue ? (double) entry["value"] : 0.0;
            const double tolerance = entry["tolerance"].isVoid() ? 0.0 : (double) entry["tolerance"];
            const double lo = entry["min"].isVoid() ? value - tolerance : (double) entry["min"];
            const double hi = entry["max"].isVoid() ? value + tolerance : (double) entry["max"];
            const auto expected = hasValue ? juce::String (value) + " ± " + juce::String (tolerance)
                                           : juce::String (lo) + " to " + juce::String (hi);
            const auto line = "REFERENCE [" + kind + "] " + what + ": measured " + juce::String (measured, 4)
                              + (kind == "circuit" ? ", the simulated circuit " : ", the unit ") + expected
                              + " " + entry["units"].toString() + " (" + entry["source"].toString() + ")";
            test.logMessage (line);

            // A known deviation: the plugin does not match the unit yet, an issue says why and how it will be fixed, and the
            // measurement is held in the range it has now, so it cannot drift further without a test failing. Removing the
            // "knownDeviation" object is how that issue proves it is fixed.
            const auto deviation = entry["knownDeviation"];
            if (deviation.isObject())
            {
                test.expect (deviation["issue"].toString().startsWith ("https://github.com/"), what + ": a known deviation names its issue");
                const bool matches = measured >= lo - 1.0e-9 && measured <= hi + 1.0e-9;
                test.logMessage ("KNOWN DEVIATION " + what + (matches ? ": now matches the unit; remove knownDeviation" : ": does not match the unit yet")
                                 + " (" + deviation["issue"].toString() + ")");
                test.expect (! matches, what + ": it matches the unit now, so remove its knownDeviation entry");
                test.expect (measured >= (double) deviation["min"] && measured <= (double) deviation["max"],
                             what + ": held where it is until " + deviation["issue"].toString() + " fixes it: " + juce::String (measured, 4));
                ++checked;
                continue;
            }

            test.expect (std::isfinite (measured) && measured >= lo - 1.0e-9 && measured <= hi + 1.0e-9, line);
            ++checked;
        }
        return checked;
    }
}
