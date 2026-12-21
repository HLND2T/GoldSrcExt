#pragma once

#include <GoldSrcExt/base_interface.h>

#include <cstdint>
#include <memory>

namespace goldsrcext
{

inline constexpr const char* kGoldSrcDataBlobFactoryInterfaceName = "GoldSrcDataBlobFactory_001";

// Fixed-size engine storage. Hold a reference while accessing the bytes. References may
// cross threads, but the producer must publish the sealed blob through a synchronized handoff.
// Release all module-owned references before unloading. Never implement these interfaces locally.
class IGoldSrcDataBlob : public ::IBaseInterface
{
public:
    virtual void AddRef() noexcept  = 0;
    virtual void Release() noexcept = 0;

    virtual std::uint32_t GetSize() const noexcept         = 0;
    virtual std::uint32_t GetCapacity() const noexcept     = 0;
    virtual bool          IsSealed() const noexcept        = 0;
    virtual const void*   GetConstDataPtr() const noexcept = 0;

protected:
    ~IGoldSrcDataBlob() noexcept override = default;
};

class IGoldSrcMutableDataBlob : public IGoldSrcDataBlob
{
public:
    // One writer. Stop using all writable pointers before Seal, which is irreversible
    // and makes GetDataPtr return null through every alias.
    virtual void* GetDataPtr() noexcept = 0;
    virtual void  Seal() noexcept       = 0;

protected:
    ~IGoldSrcMutableDataBlob() noexcept override = default;
};

class IGoldSrcDataBlobFactory : public ::IBaseInterface
{
public:
    // Each successful call gives the caller one reference. Failure clears the output.
    // Create zeroes the buffer. CreateCopy copies once and returns a sealed blob.
    virtual bool Create(std::uint32_t bytes, IGoldSrcMutableDataBlob** blob) noexcept                = 0;
    virtual bool CreateCopy(const void* data, std::uint32_t bytes, IGoldSrcDataBlob** blob) noexcept = 0;
};

// Local convenience only. Adopts a reference, including the one returned by the factory.
struct DataBlobRelease
{
    void operator()(IGoldSrcDataBlob* blob) const noexcept
    {
        blob->Release();
    }
};

template <class T>
using DataBlobPtr = std::unique_ptr<T, DataBlobRelease>;

} // namespace goldsrcext
