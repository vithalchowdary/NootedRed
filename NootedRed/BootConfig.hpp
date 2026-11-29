// Centralized Boot Argument Configuration
//
// Copyright (C) 2026  ChefKiss.
//
// Licensed under the ChefKiss Open Knowledge License version 1.
//
// This work is licensed to you under the terms of the ChefKiss Open Knowledge
// License, either version 1 of the License, or (at your option) any later
// version published by ChefKiss.
//
// This work may not be used to train or develop artificial intelligence,
// and may not be used with artificial intelligence in any other way. See
// the ChefKiss Open Knowledge License for details.
//
// This work is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// ChefKiss Open Knowledge License for more details.
//
// You should have received a copy of the ChefKiss Open Knowledge License
// along with this work.  If not, see https://git.chefkiss.dev/ChefKiss/OpenKnowledge/raw/branch/master/LICENSE-v1.md.

#pragma once
#include <Headers/kern_util.hpp>
#include <libkern/OSTypes.h>

// Single source of truth for all `-NRed*` kernel boot arguments.
// Parsed once at boot in `NRed::init()` (or lazily on first access) so subsystems share consistent
// feature gates instead of scattering independent `checkKernelArgument()` calls.
struct BootConfig
{
    // Diagnostics & Debug
    bool debug{false};
    bool debugUltra{false};
    bool delayPanic{false};
    bool cursorDebug{false};
    bool allocTrace{false};
    bool noAccel{false};

    // Graphics & Display
    bool glFix{true};
    bool glFixResolveOnly{false};
    bool glFixResolve{true};
    bool vrr{true};
    bool oled{false};
    bool dpDelay{false};

    // Memory
    bool unifiedMemory{false};

    // Media / VDA / VCN / VP9
    bool vda{true};
    bool forceVDA{false};
    bool hevc{true};
    bool hevc10{true};
    bool vp9{true};
    bool vcnMinOn{true};
    bool vcn1Decode{false};
    bool vcn1Hevc{false};
    bool vcn1Hevc10{false};
    bool raven2AvcEncodeTest{false};
    bool raven2HevcEncodeTest{false};

    static const BootConfig& current() { return mutableInstance(); }

    static void init()
    {
        auto& cfg = mutableInstance();
        if (cfg.initialized) { return; }

        cfg.debug       = checkKernelArgument("-NRedDebug");
        cfg.debugUltra  = checkKernelArgument("-NRedDebugUltra");
        cfg.delayPanic  = checkKernelArgument("-NRedDelayPanic");
        cfg.cursorDebug = checkKernelArgument("-NRedCursorDebug");
        cfg.allocTrace  = checkKernelArgument("-NRedAllocTrace");
        cfg.noAccel     = checkKernelArgument("-NRedNoAccel");

        cfg.glFix            = !checkKernelArgument("-NRedNoGLFix") && !checkKernelArgument("-NRedGLFixOff");
        cfg.glFixResolveOnly = cfg.glFix && checkKernelArgument("-NRedGLFixResolveOnly");
        cfg.glFixResolve     = cfg.glFix && !checkKernelArgument("-NRedGLFixResolveOff")
                               && !checkKernelArgument("-NRedGLFixNoResolve");
        cfg.vrr              = !checkKernelArgument("-NRedNoVRR");
        cfg.oled             = checkKernelArgument("-NRedOLED");
        cfg.dpDelay          = checkKernelArgument("-NRedDPDelay");

        cfg.unifiedMemory = checkKernelArgument("-NRedUnifiedMemory");

        cfg.vda                  = !checkKernelArgument("-NRedNoVDA");
        cfg.forceVDA             = checkKernelArgument("-NRedForceVDA");
        cfg.hevc                 = cfg.vda && !checkKernelArgument("-NRedNoHEVC");
        cfg.hevc10               = cfg.hevc && !checkKernelArgument("-NRedNoHEVC10");
        cfg.vp9                  = cfg.vda && !checkKernelArgument("-NRedNoVP9");
        cfg.vcnMinOn             = !checkKernelArgument("-NRedNoVCNMinOn");
        cfg.vcn1Decode           = cfg.vda && checkKernelArgument("-NRedVCN1Decode");
        cfg.vcn1Hevc             = cfg.vcn1Decode && checkKernelArgument("-NRedVCN1HEVC");
        cfg.vcn1Hevc10           = cfg.vcn1Decode && checkKernelArgument("-NRedVCN1HEVC10");
        cfg.raven2AvcEncodeTest  = checkKernelArgument("-NRedRaven2AVCEncodeTest");
        cfg.raven2HevcEncodeTest = cfg.hevc && checkKernelArgument("-NRedRaven2HEVCEncodeTest");

        cfg.initialized = true;

        DBGLOG("BootConfig",
               "glFix=%u resolve=%u vrr=%u oled=%u uma=%u vda=%u hevc=%u hevc10=%u vp9=%u forceVDA=%u",
               static_cast<unsigned>(cfg.glFix), static_cast<unsigned>(cfg.glFixResolve),
               static_cast<unsigned>(cfg.vrr), static_cast<unsigned>(cfg.oled),
               static_cast<unsigned>(cfg.unifiedMemory), static_cast<unsigned>(cfg.vda),
               static_cast<unsigned>(cfg.hevc), static_cast<unsigned>(cfg.hevc10),
               static_cast<unsigned>(cfg.vp9), static_cast<unsigned>(cfg.forceVDA));
    }

private:
    bool initialized{false};

    static BootConfig& mutableInstance()
    {
        static BootConfig instance{};
        if (!instance.initialized) { initLazy(instance); }
        return instance;
    }

    static void initLazy(BootConfig& cfg)
    {
        // Only called if current() is accessed before NRed::init(); avoid recursion by setting flag first.
        cfg.initialized = true;
        cfg.initialized = false;
        init();
    }
};
