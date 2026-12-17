# Circuit notes

Source: a published schematic (not included here), a four-transistor octave-up fuzz: a high-gain front end, a phase splitter, and a diode full-wave rectifier. The octave comes from the rectifier. This plugin is an independent model inspired by the circuit and is not affiliated with or endorsed by any pedal maker.

## Signal path

| Stage | Parts | Model (`Source/dsp/OctaveCircuit.h`) |
|---|---|---|
| Input | C2 10n, R1 2M2, R3/R4 bias, C3 470p | HPF ~50 Hz, LPF ~17 kHz (assumed 20k source) |
| Gain stage (Q1/Q2 + DRIVE pot P1) | Q1 2N3906, Q2 MPSA13 | gain +12 to +56 dB, asymmetric soft clip (+2 V / -3 V), 9 kHz LPF |
| Coupling | C6 10n into R11/R12 | HPF ~68 Hz, this is why the effect sounds thin |
| Phase splitter (Q3) | R13 = R14 = 10k | unity inverted and non-inverted outputs, asymmetric clip (+1.75 V / -2.3 V) |
| Rectifier | C8/C9, R15 2M2, R16 820k, D1/D2 1N4148, R17 100k | `Rectifier`: Newton solve of both diodes into R17 per sample |
| Output | C10, P2 VOLUME, C11, Q4 buffer, C12 | three HPFs (~16, 14, 11 Hz), volume taper = knob squared |

The rectifier is pre-biased by R15 and R16. The DC operating point (`solveRectifierBias()`) comes out around N = 0.46 V with each diode about 0.3 V forward biased, just below conduction, so small signals still rectify.

Because the output is only the rectified signal, there is no fundamental in the output, apart from a little leakage caused by R15 and R16 being unequal. The **Dry Blend** knob (not on the original) mixes the clean input back in.

At high drive the fuzz stage flattens the waveform into a square wave. A rectified square wave is nearly DC, so the octave fades. The real circuit behaves the same way: the effect works best at low to moderate drive and with a single note at a time.

## Assumptions to verify

1. Q3 DC operating point (collector 6.65 V, emitter 2.35 V) is estimated from the bias divider, not measured.
2. The Q1/Q2 feedback pair is not simulated transistor by transistor. Its gain range (+12 to +56 dB) and clipping limits are estimates chosen to behave like the original.
3. The P1 drive taper is a straight dB mapping, not the real negative-log curve.
4. The 20k source impedance against C3 is an assumption. Pickups and cables vary a lot.
5. The bypass switch is a crossfade and does not model true bypass.
6. Tone is a model, not a SPICE match. Comparing against ngspice would be the best next step.
