#pragma once

// D3D12 Device Removed Extended Data: after a device loss, the log gets the
// faulting GPU address with the objects that lived there and the command lists
// the GPU had not finished. Breadcrumbs cost 2-5 % GPU time, so it follows the
// Debug log setting at launch; LO_D3D12_DRED=1 or =0 overrides it.
#include <cstdint>
#ifdef _WIN32
struct ID3D12Device;
struct ID3D12GraphicsCommandList4;
#endif

namespace gpu::dred
{
    struct Draw
    {
        uint64_t vs = 0, ps = 0;
        uint32_t frame = 0, number = 0, primitive = 0, count = 0;
        uint32_t target = 0, depth = 0, blend = 0, loop = 0; // guest registers; loop constant 31
        uint32_t width = 0, height = 0;                       // viewport
    };

#ifdef _WIN32
    // Before the D3D12 device is created; later calls have no effect on it.
    void ConfigureBeforeDeviceCreation(bool debugLog);
    bool Enabled();
    // Once per process, and only for a removed device.
    void LogRemovedDevice(ID3D12Device* device);

    // Some drivers report no breadcrumbs after a reset, so the GPU also writes
    // the guest draw it starts and the one it finished into memory the process
    // owns. That memory is readable while the GPU hangs and after the loss.
    void CreateDrawMarkers(ID3D12Device* device);
    void ReleaseDrawMarkers();
    void BeginDraw(ID3D12GraphicsCommandList4* list, const Draw& draw);
    void EndDraw(ID3D12GraphicsCommandList4* list);
    // Any thread: the draws the GPU has started but not finished.
    void LogDrawProgress();
#else
    inline bool Enabled() { return false; }
    inline void LogDrawProgress() {}
#endif
}
