/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ULIS-DMNA) */
/* The panel's materials, drawn once and kept as images (at 2x, sharp when the window is scaled up): black pebbled
 * leather with red saddle stitching, black knurled knobs, faders, bat toggles in their wells, rubber buttons, the
 * vacuum fluorescent display's glass. The light comes from the top left. */
#pragma once
#include <juce_graphics/juce_graphics.h>
#include <atomic>
#include <vector>

namespace ud_art {

constexpr float SCALE = 2.0f;            /* the images' pixels per panel unit */

juce::Image leather(int w, int h, juce::uint32 seed,           /* black pebbled leather: the room's light, a lamp's */
                    const std::vector<juce::Rectangle<float>> &wear,    /* reflection, polished where hands rest (stop: */
                    const std::atomic<bool> *stop = nullptr);           /* given up when set, an invalid image returned) */
juce::Image dust(int w, int h, float scale, juce::uint32 seed);  /* dust and lint on the leather (under the controls) */
void seam(juce::Graphics &g, const juce::Path &p, juce::uint32 seed);   /* a stitched seam along a path: groove, thread */
void releaseCaches();                    /* (the last editor closed) */
juce::Image knob(float diameter, juce::uint32 variant);          /* a black knurled knob, its top without the pointer */
juce::Image faderCap(juce::uint32 variant);                      /* 36 x 26 */
void faderSlot(juce::Graphics &g, juce::Rectangle<float> r);     /* the slot a fader runs in */
void toggleWell(juce::Graphics &g, juce::Rectangle<float> r);    /* the pill-shaped well of a toggle */
void toggleLever(juce::Graphics &g, juce::Point<float> c, juce::Point<float> tilt, float size);
/* a real miniature toggle seen from above: its chrome hex nut and washer screwed into the leather, the threaded
 * bushing, the bat lever thrown toward tilt (a polished, tapering chrome rod, its ball tip nearer the eye), each its own */
void toggleMount(juce::Graphics &g, juce::Point<float> c, float nut, juce::uint32 variant);
void toggleBat(juce::Graphics &g, juce::Point<float> c, juce::Point<float> tilt, float length, juce::uint32 variant);
void rubberButton(juce::Graphics &g, juce::Rectangle<float> r, juce::Colour body, bool down, juce::uint32 variant);
void led(juce::Graphics &g, juce::Point<float> c, float r, juce::Colour col, float on);
void vfdGlass(juce::Graphics &g, juce::Rectangle<float> r);      /* the display's black glass, its recess */
void vfdReflection(juce::Graphics &g, juce::Rectangle<float> r);
void glowText(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, juce::Colour c,
              juce::Justification j, float glow);

} // namespace ud_art
