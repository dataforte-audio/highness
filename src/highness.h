#pragma once

#ifndef HI_HIGHNESS_H
#define HI_HIGHNESS_H

// Port order of the faust-generated DSP (dsp2cc binds its controls by
// this enum) and of the plugin's parameters, minus the DPF bypass.
typedef enum
{
  LEVEL,
  GUITAR,
  EFFECTS_OUTPUT,
  EFFECTS_INPUT,
} PortIndex;

#endif // HI_HIGHNESS_H
