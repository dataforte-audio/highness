// Highness - treble booster emulation after the KAT TB Plush
//
// Copyright (C) 2026 Dataforte
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The circuit is the one published by Knight Audio Technologies in the
// KAT-KIT TB PLUSH build manual ("The TB PLUSH Schematic", 2018) and
// traced from a real unit by Paul in the Lab (2025):
//
//   guitar in --+-- C1 4n7 --+-- R3 1k --+-- base Q1 (BC239)
//               |            |           |
//              R1 120k      R2 100k     R4 22k
//               |            |           |
//              gnd          +9V         gnd        C2 1n (base-emitter)
//
//   Q1 collector -- R6 6k8 -- +9V,  emitter -- R5 2k4 -- gnd (C4 47u)
//   collector -- C3 47n -- out -- R7 47k -- gnd, C5 4n7 -- gnd
//   supply R8 100R + C6 47u (filter, idealised here: the 47u makes the
//   supply an AC ground at audio)
//
// The stage is solved as a circuit, not as a filter: Ebers-Moll NPN
// (Is, beta_f, beta_r), trapezoidal companion models for C1..C5, and a
// 3-unknown Newton iteration on (Vb, Ve, Vc) per sample. The linear
// network around the device is reduced analytically (input divider and
// output load eliminated), so each Newton step is a 3x3 solve.
//
// DC operating point of this netlist: Vb 1.5922 V, Ve 0.9333 V,
// Vc 6.3622 V, Ic 0.388 mA (matches the published BC239 readings of
// 1.6 V / 1.0 V / 6.3 V). The cap states are fed back as offsets from
// that point so the plugin starts at equilibrium instead of charging
// 47 uF from zero.
//
// Deviations from the pedal (documented in the README):
//  * LEVEL is an output trim the pedal does not have.
//  * GUITAR sets the source impedance seen by the input network
//    (0..20 kOhm). The pedal's voicing depends on it (KAT: a Red Special
//    with two Tri-Sonics in series is ~14-15 kOhm); a plugin fed by a
//    buffered interface has no way to know it.
//  * VCC is an ideal 9 V: R8/C6 only decouple the supply.

import("stdfaust.lib");

// ------------------------------------------------------------------
// Circuit constants (KAT TB Plush schematic designators)
// ------------------------------------------------------------------
R1 = 120000.0;  // input load
R2 = 100000.0;  // bias divider upper (to +9V)
R3 = 1000.0;    // base stopper
R4 = 22000.0;   // bias divider lower
R5 = 2400.0;    // emitter
R6 = 6800.0;    // collector
R7 = 47000.0;   // output load / anti-pop

C1 = 4.7e-9;    // input coupling
C2 = 1.0e-9;    // base-emitter (RF/neutralisation)
C3 = 47.0e-9;   // output coupling
C4 = 47.0e-6;   // emitter bypass
C5 = 4.7e-9;    // output HF shunt

VCC = 9.0;      // supply
VT  = 0.02585;  // thermal voltage at 300 K
IS  = 3.3e-15;  // BC239 saturation current (Vbe ~0.66 V at 0.39 mA)
BF  = 400.0;    // BC239 hFE (datasheet group, ~240..500)
BR  = 3.0;      // reverse beta

// DC operating point of the stage (computed from the netlist)
VBO = 1.592236963;
VEO = 0.933317285;
VCO = 6.362195537;
V1O = 1.665581152;              // node after C1/R3 at DC
VC1O = 0.0 - V1O;               // C1 voltage (in - a)
VC2O = VBO - VEO;               // C2 voltage (base - emitter)
VC3O = VCO;                     // C3 voltage (collector - out), out = 0
VC4O = VEO;                     // C4 voltage
VC5O = 0.0;                     // C5 voltage

// ------------------------------------------------------------------
// Controls
// ------------------------------------------------------------------
level  = hslider("level", 1.0, 0.0, 2.0, 0.001);
guitar = hslider("guitar[unit:ohm]", 10000.0, 0.0, 20000.0, 1.0);

// The source is never truly zero impedance: keep 1/gs finite.
Rs = max(50.0, guitar);

// ------------------------------------------------------------------
// Conductances; trapezoidal companion G = 2C/T for the caps
// ------------------------------------------------------------------
gs  = 1.0 / Rs;
g1  = 1.0 / R1;
g2  = 1.0 / R2;
g3  = 1.0 / R3;
g4  = 1.0 / R4;
g5  = 1.0 / R5;
g6  = 1.0 / R6;
g7  = 1.0 / R7;
gl  = 1.0e-6;                   // 1 MOhm host input

gc1 = 2.0 * C1 * ma.SR;
gc2 = 2.0 * C2 * ma.SR;
gc3 = 2.0 * C3 * ma.SR;
gc4 = 2.0 * C4 * ma.SR;
gc5 = 2.0 * C5 * ma.SR;

// Input network reduced to node A and the base (IN eliminated)
g0  = gs + g1 + gc1;
B11 = g2 + g3 + gc1 - gc1 * gc1 / g0;
Gb  = g3 * (1.0 - g3 / B11);

// Output network reduced to the collector (OUT eliminated)
gout = gc3 + g7 + gc5 + gl;
Gc   = gc3 * (1.0 - gc3 / gout);

// ------------------------------------------------------------------
// Ebers-Moll helpers with a safe exponential (linear extension above 38)
// ------------------------------------------------------------------
EX38 = 31855931757113760.0;     // exp(38)

// exp(x) with a linear extension above 38, and its derivative
exv(x) = select2(x > 38.0, exp(min(x, 38.0)), EX38 * (1.0 + (x - 38.0)));
exd(x) = select2(x > 38.0, exp(min(x, 38.0)), EX38);

// ------------------------------------------------------------------
// One sample: solve the 3 transistor node voltages, then update states.
//
// Inputs :  vs, C1v, C2v, C3v, C4v, C5v, C1i, C2i, C3i, C4i, C5i,
//           Vb offset, Ve offset, Vc offset
// Outputs:  out, C1v', ... C5v', C1i' ... C5i', Vb', Ve', Vc' (offsets)
// ------------------------------------------------------------------
solver(vc1s, vc2s, vc3s, vc4s, vc5s, ic1p, ic2p, ic3p, ic4p, ic5p,
       vbs, ves, vcs, vs) =
    (vbs, ves, vcs) : nstep : nstep : nstep : nstep : nstep : nstep : nstep : nstep : nstep : nstep : nstep : nstep : nstep : nstep : nstep : nstep : nstep : nstep : nstep : nstep : finish
with {
    vc1p = vc1s + VC1O;
    vc2p = vc2s + VC2O;
    vc3p = vc3s + VC3O;
    vc4p = vc4s + VC4O;
    vc5p = vc5s + VC5O;

    c1 = gc1 * vc1p + ic1p;
    c2 = gc2 * vc2p + ic2p;
    c3 = gc3 * vc3p + ic3p;
    c4 = gc4 * vc4p + ic4p;
    c5 = gc5 * vc5p + ic5p;

    RHS1 = VCC * g2 + c1 * (gc1 / g0 - 1.0) + vs * gc1 * gs / g0;
    srcB = -g3 * RHS1 / B11;
    srcC = -g6 * VCC - c3 * (1.0 - gc3 / gout) - (gc3 / gout) * c5;

    nstep(vb, ve, vc) = (vb + dvb, ve + dve, vc + dvc)
    with {
        // Ebers-Moll NPN, both junctions: the C-B junction is what
        // limits the collector in saturation (deep saturation is part of
        // the pedal's voice on hot pickups).
        vbe = vb - ve;
        vbc = vb - vc;

        ebe = exv(vbe / VT);
        ebc = exv(vbc / VT);

        ib = IS / BF * (ebe - 1.0) + IS / BR * (ebc - 1.0);
        ic = IS * (ebe - ebc) - IS / BR * (ebc - 1.0);
        ie = 0.0 - (ib + ic);

        dibbe = IS / BF / VT * exd(vbe / VT);
        dibbc = IS / BR / VT * exd(vbc / VT);
        dicbe = IS / VT * exd(vbe / VT);
        dicbc = (0.0 - (IS / VT + IS / (BR * VT))) * exd(vbc / VT);

        dib_db = dibbe + dibbc;
        dib_de = 0.0 - dibbe;
        dib_dc = 0.0 - dibbc;
        dic_db = dicbe + dicbc;
        dic_de = 0.0 - dicbe;
        dic_dc = 0.0 - dicbc;
        die_db = 0.0 - (dib_db + dic_db);
        die_de = 0.0 - (dib_de + dic_de);
        die_dc = 0.0 - (dib_dc + dic_dc);

        f1 = (Gb + g4 + gc2) * vb - gc2 * ve + ib + srcB - c2;
        f2 = 0.0 - gc2 * vb + (g5 + gc4 + gc2) * ve + ie + c2 - c4;
        f3 = (g6 + Gc) * vc + ic + srcC;

        j11 = (Gb + g4 + gc2) + dib_db;
        j12 = 0.0 - gc2 + dib_de;
        j13 = dib_dc;
        j21 = 0.0 - gc2 + die_db;
        j22 = (g5 + gc4 + gc2) + die_de;
        j23 = die_dc;
        j31 = dic_db;
        j32 = dic_de;
        j33 = (g6 + Gc) + dic_dc;

        r1 = 0.0 - f1;
        r2 = 0.0 - f2;
        r3 = 0.0 - f3;

        det = j11 * (j22 * j33 - j23 * j32)
            - j12 * (j21 * j33 - j23 * j31)
            + j13 * (j21 * j32 - j22 * j31);

        dvb = (r1 * (j22 * j33 - j23 * j32)
               - j12 * (r2 * j33 - j23 * r3)
               + j13 * (r2 * j32 - j22 * r3)) / det;
        dve = (j11 * (r2 * j33 - j23 * r3)
               - r1 * (j21 * j33 - j23 * j31)
               + j13 * (j21 * r3 - r2 * j31)) / det;
        dvc = (j11 * (j22 * r3 - r2 * j32)
               - j12 * (j21 * r3 - r2 * j31)
               + r1 * (j21 * j32 - j22 * j31)) / det;
    };

    finish(vb, ve, vc) = (nvc1 - VC1O, nvc2 - VC2O, nvc3 - VC3O,
                          nvc4 - VC4O, nvc5 - VC5O,
                          nic1, nic2, nic3, nic4, nic5,
                          vb - VBO, ve - VEO, vc - VCO,
                          level * vo)
    with {
        v1 = (vb * g3 + RHS1) / B11;
        v0 = (vs * gs + gc1 * v1 + c1) / g0;
        vo = (gc3 * vc - c3 + gc5 * vc5p + ic5p) / gout;

        nvc1 = v0 - v1;
        nvc2 = vb - ve;
        nvc3 = vc - vo;
        nvc4 = ve;
        nvc5 = vo;

        nic1 = gc1 * (nvc1 - vc1p) - ic1p;
        nic2 = gc2 * (nvc2 - vc2p) - ic2p;
        nic3 = gc3 * (nvc3 - vc3p) - ic3p;
        nic4 = gc4 * (nvc4 - vc4p) - ic4p;
        nic5 = gc5 * (nvc5 - vc5p) - ic5p;
    };
};

// The first 13 inputs/outputs are the loop (capacitor and node states);
// the last input is the audio in and the last output the audio out.
process = solver ~ par(i, 13, _) : par(i, 13, !), _;
