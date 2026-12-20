#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/engine_factory.h>

namespace goldsrcext
{

inline constexpr const char* kGoldSrcServerEngineFactoryInterfaceName = "GoldSrcServerDll_EngineFactory_001";

// Optional game DLL interface, queried through the DLL's CreateInterface after GiveFnptrsToDll.
// The engine factory stays valid until the engine shuts down. A server DLL must tolerate a host
// that never supplies a factory, or supplies one without the services it requests.
// Virtual slots and signatures under this version string are frozen.
class IGoldSrcServerEngineFactory : public ::IBaseInterface
{
public:
    ~IGoldSrcServerEngineFactory() noexcept override = default;

    virtual void SetEngineFactory(EngineFactoryFn engineFactory) noexcept = 0;
};

} // namespace goldsrcext
