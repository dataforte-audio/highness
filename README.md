# Highness

<p align="center">
  <img src="screenshot.png" alt="Highness GUI" width="240">
</p>

**Highness** is a Faust-based emulation of the **KAT TB Plush** treble booster
(LV2 with a modgui, VST3, CLAP and a standalone JACK app, with a scalable
GUI that recalls the original folded-steel pedal). It is a single BC239
common-emitter stage with a small input capacitor, solved per sample as a
nonlinear circuit: the 4n7 input cap and the pedal's ~18 kΩ input impedance
cut the bass, the 6k8 collector and 2k4 emitter give ~33 dB of gain, and the
single transistor compresses and clips asymmetrically when the guitar pushes
it.

The pedal is the 2018 KAT TB Plush — Knight Audio Technologies' recreation
of the 1980s-era Brian May treble booster ("think Wembley… Think Live Aid",
~33 dB), built from the schematic KAT publishes in the kit manual:

* [KAT-KIT TB PLUSH build manual](https://deacyamp.com/products/kat-kit-tb-plush-diy-tb)
  ("The TB PLUSH Schematic", Knight Audio Technologies, 2018) — the
  authoritative component values and the BC239.
* [Paul in the Lab: KAT Treble Booster tagboard layout](https://paulinthelab.blogspot.com/2025/03/kat-treble-booster-tagboard-layout.html)
  (March 2025) — a trace of a real unit (BC184, R5 2k4, C5 4n7, R7 47k),
  which matches the manual's netlist.
* [KAT / BMG treble booster response curves](https://dsgb.net/wp-content/uploads/2022/08/bmg-treble-booster-response-curves.pdf)
  (Knight Audio Technologies, 2018) — measured peak frequencies and boosts
  for the Rangemaster, TB-83, RED-18, STB and Fryer Strap units, at
  16.5 mVrms from a 600 Ω source into 10 kΩ.
* [KAT: the input impedance and the guitar volume interaction](https://deacyamp.com/products/kat-stb-strap-mount-treble-booster)
  — "a treble booster is much lower [than 100 kΩ]", and two Red Special
  Tri-Sonics in series present ~14–15 kΩ. This is what the GUITAR control
  models.

The KAT Simple TB schematic from the [KAT Project Room](https://deacyamp.com/pages/project-room)
(KAT12.01, 2012) was used as a cross-check of the topology; it lists the
same circuit with input-capacitor options (4n7 / 6n8 / 10n) for the
different eras.

## Circuit

```
guitar in --+-- C1 4n7 --+-- R3 1k --+-- base Q1 (BC239)
            |            |           |
           R1 120k      R2 100k     R4 22k       C2 1n (base-emitter)
            |            |           |
           gnd          +9V         gnd

Q1 collector -- R6 6k8 -- +9V          emitter -- R5 2k4 -- gnd
     |                                              |
     +-- C3 47n -- out -- R7 47k -- gnd, C5 4n7 -- gnd
```

* **Input network**: R1 (120k) is the pedal's low input load. C1 (4n7)
  works into it and into the bias divider (R2 100k / R4 22k, with R3 1k as
  a base stopper), which puts the input high-pass corner at ~2 kHz — the
  "bass cut" that makes a treble booster. C2 (1n) from base to emitter is
  the RF/neutralisation capacitor.
* **Stage**: BC239 NPN, R6 6k8 collector, R5 2k4 emitter, C4 47 µF
  emitter bypass. Bias: Vb 1.592 V, Ve 0.933 V, Vc 6.362 V, Ic 0.388 mA
  (the published BC239 readings for this circuit are 1.6 / 1.0 / 6.3 V).
* **Output**: C3 47n, with R7 47k and C5 4n7 to ground (the pedal's fixed
  treble shunt). The output network's high-pass into the load and the
  input high-pass together form the band-pass with the ~33 dB peak.
* **Supply**: R8 100 Ω and C6 47 µF decouple the battery. The 47 µF makes
  the supply an AC ground at audio, so the DSP uses an ideal 9 V.

Small-signal response of this netlist (VCC 9 V, 48 kHz, into 1 MΩ):

| Source | 100 Hz | 1 kHz | 3.4 kHz | 5 kHz | 8 kHz |
|---|---|---|---|---|---|
| 600 Ω (KAT's measurement source) | +6.4 dB | +27.4 dB | +32.9 dB | +32.6 dB | +29.1 dB |
| 10 kΩ (default GUITAR) | +5.7 dB | +25.9 dB | +29.3 dB | +28.5 dB | +26.1 dB |

Into the 600 Ω source the peak is ~33 dB, matching KAT's "approximately
33 dB" and their measured peak-boost figures. With a hotter input the stage
compresses: at 0.2 Vrms (10 kΩ source) the gain is 22.2 dB and the negative
(cutoff) half of the waveform is clipped harder than the positive one
(|min|/max ≈ 2.2) — the single-ended asymmetry behind the pedal's voice.

### How the DSP is built

`src/highness.dsp` is a circuit solver, not a filter chain. It solves the
stage's three transistor node voltages per sample with a fixed 20-iteration
Newton loop:

* **Device**: Ebers-Moll NPN (Is 3.3e-15 A, βf 400, βr 3, Vt 25.85 mV),
  both junctions. The base-collector junction is what limits the collector
  in saturation.
* **Linear network**: all five capacitors use trapezoidal companion models
  (a bilinear discretisation: accurate to ~1 dB up to 12 kHz at 48 kHz,
  then warping). The input divider (IN and node A) and the output load
  (OUT) are eliminated analytically, so each Newton step is a 3×3 solve.
* **Initial state**: the capacitor voltages and the node voltages are fed
  back as offsets from the DC operating point, so the plugin starts at
  equilibrium instead of charging 47 µF from zero — no startup thump.
* The 20 iterations are a fixed count (deterministic, real-time safe); the
  Newton needs ~3 at small signals and up to ~20 when the transistor goes
  into deep saturation on hot pickups.

Idealised/deliberate simplifications, all noted again under
[Deviations](#deviations):

* the 9 V supply is ideal (R8/C6 only decouple it);
* the transistor has no Cπ/Cµ, and there is no stray capacitance;
* the output is loaded by the host (1 MΩ in the model), not by KAT's
  10 kΩ measurement load — the published curves into 10 kΩ are lower in
  the bass (their output coupling corner is 340 Hz), so compare the gain
  figures, not the 100 Hz point;
* above ~12 kHz at 48 kHz the bilinear warping rolls the response off a
  little early (it mostly disappears at 88.2/96 kHz).

## Controls

| Port | Symbol   | Range       | Default | Meaning |
|------|----------|-------------|---------|---------|
| 0    | `level`  | 0–2         | 1       | output trim (the pedal has none); 1 = the pedal's own output, 2 = +6 dB |
| 1    | `guitar` | 0–20000 Ω   | 10000   | source impedance seen by the input network |
| 2    | `lv2_enabled` | 0/1    | 1       | bypass (the case toggle) |

The pedal itself has no knobs. **LEVEL** is a practical output trim: at
unity the pedal's 33 dB can exceed 0 dBFS with a hot pickup, just as the
hardware is meant to slam an amp. **GUITAR** reproduces the documented
source-impedance interaction — the input high-pass corner and the treble
peak both move with it:

| GUITAR | Typical source | 1 kHz | 3.4 kHz |
|---|---|---|---|
| 50 Ω | after a buffer | +27.5 dB | +33.1 dB |
| 6 kΩ | single coil | +26.5 dB | +30.7 dB |
| 10 kΩ | two pickups (default) | +25.9 dB | +29.3 dB |
| 14 kΩ | two Tri-Sonics in series (KAT) | +25.3 dB | +28.0 dB |
| 20 kΩ | hot/parallel pair | +24.3 dB | +26.4 dB |

The value is clamped internally to 50 Ω minimum (a zero-ohm source would
make the input conductance infinite).

## Presets

Program 0 is the default. The pedal has no controls, so the presets are
house settings for the two additions; their sources are recorded in
`presets/highness.json`.

| Preset | LEVEL | GUITAR | Why |
|---|---|---|---|
| Natural (default) | 1.0 | 10 kΩ | a typical two-pickup guitar, pedal output at unity |
| Published measurement (600 Ω) | 1.0 | 600 Ω | KAT's published measurement condition (~33 dB peak) |
| Two pickups in series | 1.0 | 14 kΩ | KAT: two Burns Tri-Sonics (the Red Special's pickups) in series ≈ 14–15 kΩ |
| Single coil | 1.0 | 6 kΩ | a typical single-coil source impedance |
| After a buffer | 1.0 | 50 Ω | the pedal after a buffered pedal/interface |
| Level match −6 dB | 0.5 | 10 kΩ | for amps or interfaces that clip on the full boost |

## GUI

The desktop UI and the modgui are drawn from the same header
(`plugins/Highness/Artwork.hpp`, cairo). The face is **The Crowned Peak**, a
full-bleed night scene: an aurora over a dark massif, a golden crown on the
summit, and a snowfield below with two granite erratics carrying the LEVEL
and GUITAR knobs; the on/off toggle (used here as bypass) sits on a flat
stone, and the CHECK lamp is the crown's centre jewel. The maker line
"dataforte" is baked from the Bitcount Grid Double font
(`tools/gen_brand.py`), so the UI and the modgui match on machines without
the font. All names, colours and marks are ours; no KAT logo or trade dress
is reproduced.

The knobs drag (Shift for fine), take the mouse wheel, and double-click to
reset. The UI is resizable from 0.5× with the aspect ratio kept, and honours
HiDPI scale factors. Linux GUIs are `ui:X11UI`; Wayland works through
XWayland (LV2 has no Wayland UI type).

## Build and test

```bash
make                 # LV2 + modgui, VST3, CLAP, JACK standalone in bin/
make NOUI=true       # DSP only (no cairo/X11)
make install INSTALL_DIR=~/.lv2
make install-all INSTALL_DIR=~/.lv2 VST3_DIR=~/.vst3 CLAP_DIR=~/.clap BIN_DIR=~/.local/bin
make test-all        # LV2 harness, CLAP, real UI under Xvfb, modgui in Chrome
make dsp             # regenerate src/highness.cc (needs faust + dsp2cc)
make presets         # regenerate plugins/Highness/Presets.hpp from the JSON
make modgui          # re-render the modgui from the artwork
make screenshot      # re-render this README's image
```

`make test` checks the measured behaviour of the circuit, not just that it
runs: the 1 kHz gain (~25.9 dB at 10 kΩ), the bass cut (100 Hz is 20 dB
below 1 kHz), the treble peak (+3.4 dB at 3.4 kHz over 1 kHz), the GUITAR
source-impedance shift (−6.7 dB at 3.4 kHz from 50 Ω to 20 kΩ), hot-input
compression, the asymmetric clipping (|min|/max 2.18 at 0.2 Vrms), LEVEL 0
mute and LEVEL 2 = +6 dB, a click-free bypass to exact dry, 2048 blocks of
noise with random controls, and 44.1/88.2/96/192 kHz.

CPU: **1.9 % of one x86-64 core** at 48 kHz (60 s of audio in 1.14 s). The
fixed 20-step Newton is the cost; a Pi 4 should land around 5–7 % of a core.

## Deviations

* **LEVEL and GUITAR do not exist on the pedal.** LEVEL is an output trim;
  GUITAR is the source impedance the pedal's input network sees. KAT's own
  notes make the input interaction part of the design, but a plugin fed by a
  buffered interface cannot know the guitar's impedance, so it is exposed.
* **The pickup's resonance and the guitar volume pot are not modelled.**
  The plugin receives an already-buffered signal; the pickup's HF resonance
  and the volume pot's loading happened before the interface. GUITAR
  reproduces the source-impedance part of KAT's explanation, and rolling the
  guitar volume down still cleans the plugin up through its input level.
* **The transistor is an Ebers-Moll BC239** with Is/β from the datasheet
  range, no Cπ/Cµ and no noise. The bias it produces (1.592 / 0.933 /
  6.362 V) matches the published readings for the circuit.
* **The supply is an ideal 9 V**; R8/C6 are decoupling only.
* **The output load is the host's high impedance**, not KAT's 10 kΩ
  measurement load. The 600 Ω preset is the published measurement
  condition, but even that preset is measured into 1 MΩ in the plugin, so
  its 100 Hz level is higher than the published curve's (the curve's
  340 Hz output high-pass is the difference).
* **Above ~12 kHz** the bilinear discretisation rolls off early at 48 kHz;
  the model is most accurate at 88.2/96 kHz.
* **The case toggle is the bypass**; the pedal's switch is a battery
  on/off, and the real pedal is always on when plugged in.

## Layout

```
highness/
├── src/highness.dsp        circuit solver (Faust)
├── src/highness.cc         generated by dsp2cc -- do not edit
├── src/highness.h          PortIndex (parameter order)
├── src/hi_glue.h           dsp2cc glue
├── plugins/Highness/       DPF wrapper, cairo UI, artwork, presets
├── presets/highness.json   preset data (source of truth)
├── tools/                  gen_presets.py, gen_brand.py, render_modgui.cpp
├── tests/                  LV2 harness, CLAP check, UI test, modgui check
└── modgui/                 generated modgui shipped in the bundle
```

## Licence

GPL-2.0-or-later. The Bitcount Grid Double font is shipped under the SIL
Open Font License (`plugins/Highness/fonts/OFL-Bitcount.txt`).
