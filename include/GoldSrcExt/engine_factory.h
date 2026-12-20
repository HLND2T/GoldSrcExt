#pragma once

namespace goldsrcext
{

// The engine's CreateInterface factory, as Valve's CreateInterfaceFn (public/interface.h): returns the engine's
// interface `pName`, or null, and stores 0 (IFACE_OK) or 1 (IFACE_FAILED) in `pReturnCode` when it is not null.
// The engine hands it to client DLLs (client_engine_factory.h) and game DLLs (server_engine_factory.h) that ask for it.
using EngineFactoryFn = void* (*)(const char* pName, int* pReturnCode);

} // namespace goldsrcext
