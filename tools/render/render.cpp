/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (ULIS-DMNA) */
/* The panel as a picture (for the README, the website and checking the look without a DAW):
 *   ud_render out.png [preset number] [scale] [shift] [module 2]                                                         */
#include "../../src/PluginEditor.h"
#include <iostream>
#include <chrono>
#include <cstdlib>
static double msSince(std::chrono::steady_clock::time_point t) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); }

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String out = argc > 1 ? argv[1] : "panel.png";
    int preset = argc > 2 ? juce::String(argv[2]).getIntValue() : 0;
    float scale = argc > 3 ? juce::String(argv[3]).getFloatValue() : 1.0f;
    bool shift = argc > 4 && juce::String(argv[4]) == "shift";
    {
        auto t0 = std::chrono::steady_clock::now();
        UdProcessor proc;
        proc.setCurrentProgram(preset);
        double tProc = msSince(t0);
        if (std::getenv("UD_WAIT_MS") != nullptr) juce::Thread::sleep(juce::String(std::getenv("UD_WAIT_MS")).getIntValue());   /* (as a user would: the window opened a moment later) */
        t0 = std::chrono::steady_clock::now();
        UdEditor ed(proc);
        double tEd = msSince(t0); t0 = std::chrono::steady_clock::now();
        auto &panel = ed.getPanel();
        panel.setTransform({});
        panel.shift = shift;
        if (argc > 5) proc.setValue(P_SELECT, juce::String(argv[5]).getFloatValue());
        auto img = panel.createComponentSnapshot(panel.getLocalBounds(), true, scale);
        double tPaint = msSince(t0); t0 = std::chrono::steady_clock::now();
        panel.repaint();
        auto img2 = panel.createComponentSnapshot(panel.getLocalBounds(), true, scale);
        std::cout << "timing: processor " << (int)tProc << " ms, editor " << (int)tEd << " ms, first paint " << (int)tPaint
                  << " ms, second paint " << (int)msSince(t0) << " ms\n";
        juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
        f.deleteFile();
        juce::FileOutputStream os(f);
        juce::PNGImageFormat png;
        if (!png.writeImageToStream(img, os)) { std::cerr << "could not write " << out << "\n"; return 1; }
        {   /* (the window closed and opened again) */
            ed.setVisible(false);
            auto t1 = std::chrono::steady_clock::now();
            UdEditor again(proc);
            auto img3 = again.getPanel().createComponentSnapshot(again.getPanel().getLocalBounds(), true, scale);
            std::cout << "timing: reopened " << (int)msSince(t1) << " ms\n";
        }
        std::cout << "wrote " << out << " (" << img.getWidth() << " x " << img.getHeight() << ")\n";
    }
    return 0;
}
