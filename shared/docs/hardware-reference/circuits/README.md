# Circuit netlists

Netlists and fitting scripts behind every `circuit` reference figure (HW-01, audio-plugins#404). See [../circuit-sources.md](../circuit-sources.md).

- One folder per unit: `eqp-1a/`, `la-2a/`, `g-bus/`, `ssl-e/`, `1176/`.
- Each netlist starts with comments naming the schematic it was drawn from (title, revision, link), every assumption (source and load impedances, valve and inductor models, anything fitted), and the simulator and analysis used.
- A fitting script reads the simulator's output and prints the figures that go into `shared/reference-measurements/`, so anyone can reproduce them.
- The schematics themselves are not copied here: they are their owners' copyright. We write our own netlists from them.

A `circuit` figure is a simulation of a published circuit, not a measurement of a unit. Nothing derived here is described as matching real hardware.

No netlists yet: each follow-up step adds its own.
