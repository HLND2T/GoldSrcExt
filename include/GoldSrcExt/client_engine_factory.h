#pragma once

#include <GoldSrcExt/base_interface.h>

namespace goldsrcext
{

// Interface name passed to the client DLL's CreateInterface factory.
inline constexpr const char* kGoldSrcClientEngineFactoryInterfaceName = "GoldSrcClientDll_EngineFactory_001";

// The engine's CreateInterface factory, as Valve's CreateInterfaceFn (public/interface.h): returns the engine's
// interface `pName`, or null, and stores 0 (IFACE_OK) or 1 (IFACE_FAILED) in `pReturnCode` when it is not null.
using EngineFactoryFn = void* (*)(const char* pName, int* pReturnCode);

// What a client DLL provides, through its own CreateInterface, to be handed the engine's CreateInterface factory, from
// which it obtains the engine's services for client DLLs (e.g. IGoldSrcVGUIMenuExt, vgui_menu_ext.h). For a client
// DLL the engine hands no factory of its own: the HLSDK's Initialize takes only the engine functions, and a VGUI1
// client DLL implements no IClientVGUI.
//
// The engine calls SetEngineFactory once, after the client DLL's Initialize and before HUD_Init. A dedicated server
// loads no client DLL. A client DLL that does not provide it, or an engine that does not call it, leaves the client
// DLL without the engine's services, so the client DLL falls back to its own behavior.
//
// ABI compatibility policy:
// - Derives from ::IBaseInterface for full compatibility with Valve's
//   CreateInterface / EXPOSE_SINGLE_INTERFACE conventions.
// - Pure virtual interface with no data members and no STL types.
// - All methods are noexcept.
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; breaking changes require a new version string.
class IGoldSrcClientEngineFactory : public ::IBaseInterface
{
public:
    ~IGoldSrcClientEngineFactory() noexcept override = default;

    // Hands the client DLL the engine's factory. The factory is never null and stays valid while the engine runs; the
    // client DLL queries the services it uses here, and the interfaces they return stay valid as long.
    virtual void SetEngineFactory(EngineFactoryFn engineFactory) noexcept = 0;
};

} // namespace goldsrcext
