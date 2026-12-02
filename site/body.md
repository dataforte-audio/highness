A single BC239 common-emitter stage with a 4n7 input capacitor, a 120k
input load and a bias divider, driven from whatever the guitar presents. The
whole circuit is solved per sample rather than approximated: an Ebers-Moll
transistor with both junctions, trapezoidal companion models for C1–C5, and a
fixed 20-step Newton iteration on the base, emitter and collector voltages,
with the input and output networks eliminated analytically.

The result is a booster that is not a fixed EQ curve. Into 1 MΩ it gives
25.9 dB at 1 kHz and 29.3 dB at 3.4 kHz; with the 600 Ω source KAT used for
their published measurement the peak is 32.9 dB — their "approximately 33 dB".
Because the input impedance is part of the circuit, GUITAR sets the source
resistance from 0 Ω (buffered) to 20 kΩ, so the same pedal behaves differently
with a buffered pedal in front of it.

## Deviations

The 9 V supply is idealised (R8 and C6 only decouple), Cπ and Cµ are omitted,
the load is the host's high impedance rather than KAT's 10 kΩ measurement load,
and the bilinear transform warps above roughly 12 kHz at 48 kHz. LEVEL is an
addition: the pedal has no controls at all.
