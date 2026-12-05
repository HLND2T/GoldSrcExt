#pragma once

#include <GoldSrcExt/base_interface.h>
#include <GoldSrcExt/hook_chain.h>

#include <cstdarg>
#include <cstddef>
#include <cstdint>

// Forward declarations matching Sven Co-op server & AngelScript runtime types.
// Plugins using ISvenCoopAngelScriptExt do not need to pull <angelscript.h>
// into GoldSrcExt itself, and should treat host objects as opaque where possible.
class asIScriptEngine;
class asIScriptContext;
class asIScriptFunction;
class asITypeInfo;
class CASServerManager;
class CASDocumentation;
class CASDirectoryList;
class CASModule;
class CASFunction;
class CASHook;
class CASBLOB;
class CString;
class CScriptArray;
class CScriptAny;
class CScriptDictionary;
class CScriptBuilder;

namespace goldsrcext
{
namespace svencoop
{

// Interface name passed to the Sven Co-op server DLL's CreateInterface factory.
inline constexpr const char* kSvenCoopAngelScriptExtInterfaceName = "SvenCoopServerExt_AngelScript_003";

// ABI-neutral function/method pointer descriptor for AngelScript registration.
// Avoids passing compiler/build-dependent asSFuncPtr across DLL boundaries
// (original 32-bit Sven Co-op uses 32-byte storage while upstream AngelScript
// uses 25-byte storage).
struct ASFuncPtrDesc
{
    static constexpr std::size_t kMaxBytes = 32;

    std::uint8_t bytes[kMaxBytes];
    std::uint8_t size; // number of valid bytes in `bytes` (<= kMaxBytes)
    std::uint8_t flag; // matches AngelScript: 1 = generic, 2 = global func, 3 = method
};

// Fixed-size opaque storage for a CScriptDictionary::CIterator.
// Matches 2 pointers (unordered_map::const_iterator + const CScriptDictionary&)
// on MSVC (_ITERATOR_DEBUG_LEVEL=0) and libstdc++.
struct ASDictIteratorStorage
{
    void* slots[2];
};

// Lifecycle notification callback signatures.
// Declared noexcept: the callbacks call only noexcept methods (see Host Frame Aborts in README.md).
using ASDocInitCallbackFn             = void (*)(CASDocumentation* docs, void* userData) noexcept;
using ASDirInitCallbackFn             = void (*)(CASDirectoryList* dirList, void* userData) noexcept;
using ASScriptBuilderDefineCallbackFn = void (*)(CScriptBuilder* builder, void* userData) noexcept;

// Sven Co-op server-side AngelScript extension host interface.
//
// Provided natively by compatible Sven Co-op server DLLs (e.g. HLND2T
// SvenCoopSDK) via the game DLL's CreateInterface(), or synthesized by a
// plugin's legacy 32-bit bridge on original Sven Co-op binaries.
//
// ABI compatibility policy:
// - Derives from ::IBaseInterface for compatibility with Valve's
//   CreateInterface / EXPOSE_SINGLE_INTERFACE conventions.
// - Pure virtual interface with no data members, no STL types, and no
//   compiler-dependent asSFuncPtr across the binary boundary.
// - All methods are noexcept, except the ones that run script code: CallHookV,
//   CallCallableV, DictSet, DictGet and DictIterGetValue (which run the copy,
//   assignment and cast methods of script classes). The host lets a frame abort
//   raised in the script leave through them (see Host Frame Aborts in README.md).
// - Existing virtual slots and signatures under a published interface version
//   string are frozen; breaking changes require a new version string.
class ISvenCoopAngelScriptExt : public ::IBaseInterface
{
public:
    ~ISvenCoopAngelScriptExt() noexcept override = default;

    // -------------------------------------------------------------------------
    // Lifecycle callbacks
    // -------------------------------------------------------------------------

    // Register a callback invoked during CASServerRegistration::RegisterInterfaces,
    // before documentation registration completes. Returns kInvalidHookHandle if
    // documentation initialization has already completed or arguments are invalid.
    virtual HookHandle RegisterDocInitCallback(
        ASDocInitCallbackFn callback,
        void*               userData,
        std::int32_t        altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterDocInitCallback(HookHandle handle) noexcept = 0;
    virtual bool IsDocInitialized() const noexcept                     = 0;

    // Register a callback invoked during CASServerManager::SetupFileSystem to
    // add virtual filesystem directories. Returns kInvalidHookHandle if directory
    // initialization has already completed or arguments are invalid.
    virtual HookHandle RegisterDirInitCallback(
        ASDirInitCallbackFn callback,
        void*               userData,
        std::int32_t        altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterDirInitCallback(HookHandle handle) noexcept = 0;
    virtual bool IsDirInitialized() const noexcept                     = 0;

    // Register a callback invoked whenever a CScriptBuilder defines "SERVER"
    // before compiling a map or plugin AngelScript module.
    virtual HookHandle RegisterScriptBuilderDefineCallback(
        ASScriptBuilderDefineCallbackFn callback,
        void*                           userData,
        std::int32_t                    altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterScriptBuilderDefineCallback(HookHandle handle) noexcept = 0;

    // -------------------------------------------------------------------------
    // CASDocumentation API registration (call inside DocInit callback)
    // -------------------------------------------------------------------------

    virtual void RegisterObjectType(
        CASDocumentation* docs,
        const char*       docText,
        const char*       name,
        int               byteSize,
        std::uint32_t     flags) noexcept = 0;

    virtual void RegisterObjectProperty(
        CASDocumentation* docs,
        const char*       docText,
        const char*       objectName,
        const char*       propDecl,
        int               offset) noexcept = 0;

    virtual void RegisterGlobalProperty(
        CASDocumentation* docs,
        const char*       docText,
        const char*       decl,
        void*             address) noexcept = 0;

    virtual void RegisterGlobalFunction(
        CASDocumentation* docs,
        const char*       docText,
        const char*       decl,
        void*             fnPtr,
        std::uint32_t     callConv) noexcept = 0;

    virtual void RegisterObjectMethod(
        CASDocumentation* docs,
        const char*       docText,
        const char*       objectName,
        const char*       decl,
        void*             fnPtr,
        std::uint32_t     callConv) noexcept = 0;

    virtual void RegisterObjectMethodEx(
        CASDocumentation*    docs,
        const char*          docText,
        const char*          objectName,
        const char*          decl,
        const ASFuncPtrDesc* funcPtr,
        std::uint32_t        callConv) noexcept = 0;

    virtual void RegisterObjectBehaviour(
        CASDocumentation* docs,
        const char*       docText,
        const char*       objectName,
        int               behaviour,
        const char*       decl,
        void*             fnPtr,
        std::uint32_t     callConv) noexcept = 0;

    virtual void RegisterObjectBehaviourEx(
        CASDocumentation*    docs,
        const char*          docText,
        const char*          objectName,
        int                  behaviour,
        const char*          decl,
        const ASFuncPtrDesc* funcPtr,
        std::uint32_t        callConv) noexcept = 0;

    virtual void RegisterFuncDef(
        CASDocumentation* docs,
        const char*       docText,
        const char*       funcDef) noexcept = 0;

    virtual void RegisterEnum(
        CASDocumentation* docs,
        const char*       docText,
        const char*       enumName,
        int               enumType) noexcept = 0;

    virtual void RegisterEnumValue(
        CASDocumentation* docs,
        const char*       docText,
        const char*       enumName,
        const char*       valueName,
        int               value) noexcept = 0;

    virtual void SetDefaultNamespace(
        CASDocumentation* docs,
        const char*       ns) noexcept = 0;

    // -------------------------------------------------------------------------
    // Virtual file system & script builder
    // -------------------------------------------------------------------------

    virtual void CreateVirtualDirectory(
        CASDirectoryList* dirList,
        const char*       path,
        std::uint8_t      moduleFlags,
        std::uint8_t      accessFlags,
        std::uint8_t      dirFlags,
        std::uint8_t      tempFlags) noexcept = 0;

    virtual void ScriptBuilderDefineWord(
        CScriptBuilder* builder,
        const char*     word) noexcept = 0;

    // -------------------------------------------------------------------------
    // Manager, script engine, active context & type lookup
    // -------------------------------------------------------------------------

    virtual CASServerManager* GetServerManager() noexcept                 = 0;
    virtual asIScriptEngine*  GetScriptEngine() noexcept                  = 0;
    virtual CASModule*        GetCurrentModule() noexcept                 = 0;
    virtual asIScriptContext* GetCurrentContext() noexcept                = 0;
    virtual asITypeInfo*      GetTypeInfoByName(const char* name) noexcept = 0;

    // -------------------------------------------------------------------------
    // AngelScript hooks & script callables
    // -------------------------------------------------------------------------

    virtual CASHook* RegisterHook(
        const char*  docText,
        int          stopMode,
        std::uint8_t dllTypes,
        std::uint8_t moduleTypes,
        const char*  nameSpace,
        const char*  funcName,
        const char*  argList) noexcept = 0;

    virtual bool CallHookV(
        CASHook*     hook,
        int          argCount,
        std::va_list args) = 0;

    virtual CASFunction* CreateCASFunction(
        asIScriptFunction* scriptFunc,
        CASModule*         module,
        bool               releaseFunc) noexcept = 0;

    virtual bool CallCallableV(
        CASFunction* callable,
        int          argCount,
        std::va_list args) = 0;

    // Releases a CASFunction inside the host module's own allocator.
    virtual void ReleaseCASFunction(CASFunction* callable) noexcept = 0;

    // Low-level refcount decrement retained for legacy compatibility.
    virtual bool RefCountedInternalRelease(void* refPtr) noexcept = 0;

    // -------------------------------------------------------------------------
    // Script strings, containers & blobs (host allocator safe)
    // -------------------------------------------------------------------------

    virtual void        CStringAssign(CString* str, const char* src, std::size_t len) noexcept = 0;
    virtual void        CStringDestroy(CString* str) noexcept                                  = 0;
    virtual const char* CStringData(const CString* str) noexcept                               = 0;
    virtual std::size_t CStringLength(const CString* str) noexcept                             = 0;

    virtual void ScriptAnyRelease(CScriptAny* anyObj) noexcept     = 0;
    virtual void ScriptArrayRelease(CScriptArray* arrObj) noexcept = 0;

    virtual bool ScriptArrayGetBuffer(
        CScriptArray* arrObj,
        void**        outData,
        std::size_t*  outSize) noexcept = 0;

    virtual bool BlobGetData(
        const CASBLOB* blob,
        const void**   outData,
        std::size_t*   outSize) noexcept = 0;

    virtual CScriptDictionary* DictCreate(asIScriptEngine* engine) noexcept                                            = 0;
    virtual void               DictAddRef(CScriptDictionary* dict) noexcept                                            = 0;
    virtual void               DictRelease(CScriptDictionary* dict) noexcept                                           = 0;
    virtual void               DictSet(CScriptDictionary* dict, const CString* key, const void* val, int typeId)       = 0;
    virtual bool               DictGet(CScriptDictionary* dict, const CString* key, void* val, int typeId)             = 0;
    virtual bool               DictExists(CScriptDictionary* dict, const CString* key) noexcept                        = 0;
    virtual bool               DictIsEmpty(CScriptDictionary* dict) noexcept                                           = 0;
    virtual std::uint32_t      DictGetSize(CScriptDictionary* dict) noexcept                                           = 0;
    virtual bool               DictDelete(CScriptDictionary* dict, const CString* key) noexcept                        = 0;
    virtual void               DictDeleteAll(CScriptDictionary* dict) noexcept                                         = 0;

    virtual void           DictBegin(CScriptDictionary* dict, ASDictIteratorStorage* outIter) noexcept                    = 0;
    virtual void           DictEnd(CScriptDictionary* dict, ASDictIteratorStorage* outIter) noexcept                      = 0;
    virtual bool           DictIterNotEqual(const ASDictIteratorStorage* lhs, const ASDictIteratorStorage* rhs) noexcept  = 0;
    virtual bool           DictIterGetValue(const ASDictIteratorStorage* iter, void* outVal, int typeId)                  = 0;
    virtual const CString* DictIterGetKey(const ASDictIteratorStorage* iter) noexcept                                     = 0;
    virtual void           DictIterIncrement(ASDictIteratorStorage* iter) noexcept                                        = 0;

    // -------------------------------------------------------------------------
    // Map script lifecycle hook chains (around CASServerManager::OnMap*)
    // -------------------------------------------------------------------------

    virtual HookHandle RegisterMapInitHook(
        HookCallbackFn<bool> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterMapInitHook(HookHandle handle) noexcept = 0;

    virtual HookHandle RegisterMapActivateHook(
        HookCallbackFn<bool> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterMapActivateHook(HookHandle handle) noexcept = 0;

    virtual HookHandle RegisterMapStartHook(
        HookCallbackFn<bool> callback,
        void*                userData,
        std::int32_t         altitude = kAltitudeNormal) noexcept = 0;

    virtual bool UnregisterMapStartHook(HookHandle handle) noexcept = 0;
};

} // namespace svencoop
} // namespace goldsrcext
