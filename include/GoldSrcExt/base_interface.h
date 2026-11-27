#pragma once

// Adapts Valve's IBaseInterface across GoldSrc/HLSDK, HLND2T, and standalone builds.
//
// Resolution order:
// 1. Explicit override via GOLDSRCEXT_INTERFACE_HEADER (e.g. "public/interface.h").
// 2. Host SDK's <interface.h> when present on the include path (independent of
//    include order between host headers and GoldSrcExt headers).
// 3. Minimal layout-compatible fallback when neither INTERFACE_H nor
//    INTERFACE_REGISTRY_H has already been included (standalone builds/tests).
#if defined(GOLDSRCEXT_INTERFACE_HEADER)
#    include GOLDSRCEXT_INTERFACE_HEADER
#elif defined(__has_include)
#    if __has_include(<interface.h>)
#        include <interface.h>
#    elif !defined(INTERFACE_H) && !defined(INTERFACE_REGISTRY_H)
class IBaseInterface
{
public:
    virtual ~IBaseInterface() {}
};
#    endif
#elif !defined(INTERFACE_H) && !defined(INTERFACE_REGISTRY_H)
class IBaseInterface
{
public:
    virtual ~IBaseInterface() {}
};
#endif
