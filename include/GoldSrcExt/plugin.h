#pragma once

#include <GoldSrcExt/base_interface.h>

#include <cstdint>

namespace goldsrcext
{

// Interface name a plugin module exposes through its exported CreateInterface function.
inline constexpr const char* kGoldSrcPluginInterfaceName = "GoldSrcExtPlugin_002";

// Interface name passed to the host's CreateInterface factory (PluginLoadInfo::hostFactory).
inline constexpr const char* kGoldSrcPluginHostInterfaceName = "GoldSrcExtPluginHost_003";

// Valve's CreateInterfaceFn as the engine declares it, returning void*. The host's factory, the factories the BaseUI
// Initialize hooks receive and the CreateInterface a plugin module exports are called through this type, so they
// return void* too: a factory declared to return IBaseInterface*, as some SDKs declare CreateInterfaceFn, has another
// function type.
using InterfaceFactoryFn = void* (*)(const char* name, int* returnCode);

// Result of IGoldSrcPlugin::Load().
enum class PluginLoadResult : std::int32_t
{
    // The plugin is active. The host calls Unload() before unloading the module.
    kLoaded = 0,
    // The plugin has nothing to do in this host, e.g. a client-only plugin under a
    // dedicated server. Not an error; the host unloads the module without calling Unload().
    kDeclined = 1,
    // Initialization failed. The host reports it and unloads the module without calling Unload().
    kFailed = 2,
};

// Per-plugin data passed to IGoldSrcPlugin::Load().
//
// Paths are null-terminated strings in the narrow encoding the host uses for its file
// APIs (the ANSI code page on Windows, as GoldSrc's own paths; UTF-8 elsewhere).
// All pointers stay valid until Unload() returns, or until Load() returns when the
// result is not kLoaded.
struct PluginLoadInfo
{
    // The host's CreateInterface factory: kGoldSrcPluginHostInterfaceName and every other
    // extension interface the host provides. An HLND2T engine also provides its file system
    // there, Valve's IFileSystem ("VFileSystem009"), so a plugin reads and writes game files
    // from Load() on, before the engine loads the client DLL and VGUI2. Declare it as HLND2T's
    // public/filesystem.h does: Read and Write take a size_t size, where older copies of
    // FileSystem.h take an int, which does not match on 64-bit.
    InterfaceFactoryFn hostFactory = nullptr;

    // Name of the plugin's entry in the plugin manifest.
    const char* name = nullptr;

    // Absolute path of the directory that holds the plugin module, without a trailing separator.
    const char* directory = nullptr;
};

// Interface implemented by a plugin module.
//
// The host loads the modules listed in its plugin manifests in manifest order, requests
// kGoldSrcPluginInterfaceName from each module's CreateInterface and calls Load() once.
// At shutdown it calls Unload() on the loaded plugins in reverse load order and then
// unloads their modules.
//
// ABI compatibility policy:
// - Derives from ::IBaseInterface for full compatibility with Valve's
//   CreateInterface / EXPOSE_SINGLE_INTERFACE conventions.
// - Pure virtual interface with no data members and no STL types.
// - All methods are noexcept.
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; breaking changes require a new version string.
class IGoldSrcPlugin : public ::IBaseInterface
{
public:
    ~IGoldSrcPlugin() noexcept override = default;

    // Called once after the module is loaded. Plugins earlier in the manifest order are
    // already loaded and reachable through IGoldSrcPluginHost::GetPluginFactory().
    virtual PluginLoadResult Load(const PluginLoadInfo& info) noexcept = 0;

    // Called once before the module is unloaded, only after Load() returned kLoaded.
    // The plugin must unregister every hook and callback it registered with the host or
    // with other plugins; nothing of the module may be called after Unload() returns.
    virtual void Unload() noexcept = 0;
};

// Interface provided by the host that loads the plugins.
//
// Follows the ABI compatibility policy of IGoldSrcPlugin. Returned strings use the
// encoding described at PluginLoadInfo and stay valid while any plugin is loaded.
class IGoldSrcPluginHost : public ::IBaseInterface
{
public:
    ~IGoldSrcPluginHost() noexcept override = default;

    // Absolute path of the install root (the directory that holds the game directories),
    // without a trailing separator.
    virtual const char* GetBaseDirectory() const noexcept = 0;

    // Name of the current game directory under the install root, e.g. "valve" or "svencoop".
    virtual const char* GetGameDirectory() const noexcept = 0;

    // Absolute paths, without a trailing separator, of the two directories plugins are listed in and loaded
    // from: the one of the install root, and the one of the current game directory. A plugin finds the files a
    // game adds for it below the game one, under its own directory name. The game path is an empty string when
    // the host has no plugins directory for the current game.
    virtual const char* GetBasePluginsDirectory() const noexcept = 0;
    virtual const char* GetGamePluginsDirectory() const noexcept = 0;

    // True when the host runs as a dedicated server, without client, renderer or UI.
    virtual bool IsDedicatedServer() const noexcept = 0;

    // CreateInterface factory of a loaded plugin, by its manifest name (ASCII case-insensitive).
    // Returns nullptr when no plugin of that name has finished Load() with kLoaded.
    virtual InterfaceFactoryFn GetPluginFactory(const char* name) const noexcept = 0;

    // PluginHost_003: looks up the parameter `name` (e.g. "-dev") on the host process's command line, as the engine's
    // own COM_CheckParm does: case-sensitive, skipping the program name. Returns the matching argument, or nullptr
    // when the command line does not have it or `name` is null. When `value` is not null it receives the argument
    // that follows, when there is one that does not begin with '-' or '+', and nullptr otherwise. A plugin can decide
    // in Load() whether to activate. The command line does not change while plugins are loaded.
    virtual const char* CheckParm(const char* name, const char** value = nullptr) const noexcept = 0;
};

} // namespace goldsrcext
