// User-Space Driver Patches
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
#include <Headers/kern_patcher.hpp>
#include <PenguinWizardry/KernelVersion.hpp>
#include <Headers/kern_user.hpp>
#include <IOKit/IOLocks.h>
#include <libkern/OSTypes.h>

// Patches Apple's user-space graphics and media drivers on macOS 11 and newer via a self-contained
// `_cs_validate_page` / `_cs_validate_range` hook (paired with APFS `vnop_verify` restoration for
// standalone `AMDRadeonX5000GLDriver`).  A masked context signature and byte check must match before
// `find` is replaced with `replace`, so unrelated binaries are never modified.
//
// GLFix is enabled by default (`-NRedNoGLFix` to opt out); VDA hardware video acceleration is also
// enabled by default (`-NRedNoHEVC` / `-NRedNoVDA` to opt out). Both log under the `UserPatch` tag.
class UserPatches
{
public:
    struct SignaturePatch;

    // A masked-context signature used by the resolver backend.  `context` contains a window around the
    // patch site; 0xFF mask bytes must match, 0x00 bytes are wildcards.  `patchOffset` is relative to the
    // start of the matched context.  `pageOffset` can restrict the signature to a file/cache page offset;
    // pass UINT64_MAX for no restriction.
    struct SignaturePatch
    {
        const UInt8* context;
        const UInt8* mask;
        size_t       contextSize;
        size_t       patchOffset;
        const UInt8* replace;
        size_t       replaceSize;
        size_t       skip;
        size_t       count;
        UInt64       pageOffset;
        const UInt8* find{nullptr};
        size_t       findSize{0};
    };

    // User-space OpenGL driver this module exists to patch.
    static constexpr const char* kGLDriverPath =
        "/System/Library/Extensions/AMDRadeonX5000GLDriver.bundle/Contents/MacOS/AMDRadeonX5000GLDriver";

    // Code signing page size used by both hooks.
    static constexpr size_t kPageSize = 0x1000;

    static UserPatches& singleton();

    // Reads boot configuration and registers the APFS kext hook.  Must be called from `NRed::init`;
    // `processPatcher` installs the page validation backend once the device profile is known.
    void init();

    // Installs the dynamic signature patch backend. Called from `NRed::processPatcher` once the device ID and
    // profile are known (it must run before user processes validate pages).
    void processPatcher(KernelPatcher& patcher);
    void processKext(KernelPatcher& patcher, size_t id, mach_vm_address_t slide, size_t size);
    bool raven2EncoderPagesReady(bool hevc) const;

    // True when VDA user-space patches are enabled and the page hook is installed.
    bool mediaSupported() const { return this->vdaEnabled && this->nativeBackendReady; }

private:
    // Maximum amount of signature patches in a patch set.
    static constexpr size_t kMaxSignatures      = 8;
    static constexpr size_t kMaxVDASignatures   = 24;
    static constexpr size_t kMaxCachedSites     = 64;
    static constexpr size_t kMaxCachedPatchSize = 128;

    enum VnodeKind : UInt8 {
        kVnodeNone        = 0,
        kVnodeGLDriver    = 1,
        kVnodeVADriver    = 2,
        kVnodeAppleGVA    = 3,
        kVnodeSharedCache = 4,
    };

    // Compact metadata for a discovered UBC patch site, allowing O(1) re-application if XNU
    // evicts the clean file-backed page under memory pressure and re-faults it from disk later,
    // and allowing APFS vnop_verify to restore original bytes in a scratch buffer during verification.
    struct CachedPatchSite
    {
        UInt64    pageOffset;
        UInt8     find[kMaxCachedPatchSize];
        UInt8     replace[kMaxCachedPatchSize];
        UInt16    inPageOffset;
        UInt8     size;
        VnodeKind vnodeKind;
    };

    const SignaturePatch* signatures{nullptr};
    size_t                signatureCount{0};
    size_t                signatureApplied[kMaxSignatures]{};
    const SignaturePatch* vdaSignatures{nullptr};
    size_t                vdaSignatureCount{0};
    size_t                vdaSignatureApplied[kMaxVDASignatures]{};
    const SignaturePatch* gvaSignature{nullptr};
    size_t                gvaSignatureApplied{0};
    bool                  mtlHwInfoApplied{false};
    bool                  glResourceBudgetApplied{false};
    bool                  resolverEnabled{false};
    bool                  resolverOnly{false};

    bool                  enabled{false};
    bool                  vdaEnabled{false};
    bool                  nativeBackendReady{false};

    CachedPatchSite       cachedSites[kMaxCachedSites]{};
    SInt32                cachedSiteCount{0};
    IOSimpleLock*         cacheLock{nullptr};

    void selectPatchSet();

    SInt32                vdaAppliedCount{0};
    static constexpr size_t kMaxVcn1Signatures = 8;
    size_t                vcn1SignatureApplied[kMaxVcn1Signatures]{};
    UInt32                raven2MediaPatchState{0};
    void recordRaven2MediaPage(UInt32 page, bool applied);

    mach_vm_address_t orgCsValidatePage{0};
    mach_vm_address_t orgCsValidateRange{0};
    mach_vm_address_t orgApfsVnopVerify{0};

    auto installNativePagePatcher(KernelPatcher& patcher) -> bool;
    void applyVdaSignatureList(VnodeKind vnodeKind, UInt64 pageOffset, const UInt8* bytes,
                               const SignaturePatch* sigs, size_t sigCount, size_t* appliedCounts,
                               size_t maxCounts, const char* label);
    void applyRaven2EncoderDebugPage(const UInt8* bytes, UInt64 pageOffset);
    void applyUnifiedMemorySites(VnodeKind vnodeKind, UInt64 pageOffset, const UInt8* bytes);
    void recordCachedSite(VnodeKind vnodeKind, UInt64 pageOffset, size_t inPageOffset, const UInt8* find,
                          const UInt8* replace, size_t size);
    void reapplyCachedSites(VnodeKind vnodeKind, UInt64 pageOffset, const UInt8* bytes);
    void patchSignaturePage(const void* data, UInt64 pageOffset, void* vnode);

    static void      wrapCsValidatePage(void* vnode, void* pager, UInt64 pageOffset, const void* data, int* validated,
                                        int* tainted, int* nx);
    static boolean_t wrapCsValidateRange(void* vnode, void* pager, UInt64 pageOffset, const void* data, UInt64 dataSize,
                                         unsigned* tainted);
    static int       wrapApfsVnopVerify(void* raw);
};
