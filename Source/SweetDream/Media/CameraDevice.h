#pragma once

#include <rad/Core/RefCounted.h>

#include <SDL3/SDL_camera.h>

namespace sd
{

// A video frame borrowed from a CameraDevice, returned to it on destruction. SDL only keeps a
// few frames queued: copy the pixels and release the frame quickly, or the camera drops
// frames. Release every frame before its camera is closed.
class CameraFrame final
{
public:
    CameraFrame() = default;
    ~CameraFrame();

    CameraFrame(CameraFrame&& other) noexcept;
    CameraFrame& operator=(CameraFrame&& other) noexcept;

    CameraFrame(const CameraFrame&) = delete;
    CameraFrame& operator=(const CameraFrame&) = delete;

    void Release();

    // False when no new frame was available.
    [[nodiscard]] explicit operator bool() const noexcept { return m_surface != nullptr; }
    // The pixels in the camera format, owned by the camera: do not destroy the surface. Use
    // SDL_ConvertSurface to get a copy in another format.
    [[nodiscard]] SDL_Surface* GetSurface() const noexcept { return m_surface; }
    // When the frame was captured, on the SDL_GetTicksNS clock.
    [[nodiscard]] Uint64 GetTimestampNS() const noexcept { return m_timestampNS; }

private:
    friend class CameraDevice;
    CameraFrame(SDL_Camera* camera, SDL_Surface* surface, Uint64 timestampNS) noexcept;

    SDL_Camera* m_camera = nullptr;
    SDL_Surface* m_surface = nullptr;
    Uint64 m_timestampNS = 0;
}; // class CameraFrame

// Owns an SDL_Camera: a video capture device that queues frames on its own thread.
// Close every device before the Application shuts SDL down.
class CameraDevice final : public rad::RefCounted<CameraDevice>
{
public:
    CameraDevice() = default;
    ~CameraDevice();

    CameraDevice(const CameraDevice&) = delete;
    CameraDevice& operator=(const CameraDevice&) = delete;

    // Opens a device listed by CameraSubsystem::GetDevices, or the first connected camera if
    // device is 0. SDL converts the frames to the given format; pass nullptr to use a format
    // the device provides natively.
    // Frames only arrive once the user has approved access: see GetPermissionState.
    [[nodiscard]] bool Open(SDL_CameraID device = 0, const SDL_CameraSpec* format = nullptr);
    void Close();

    [[nodiscard]] bool IsOpen() const noexcept { return m_handle != nullptr; }
    [[nodiscard]] SDL_Camera* GetHandle() const noexcept { return m_handle; }
    [[nodiscard]] SDL_CameraID GetDevice() const;
    // A property set to attach application data to; destroyed with the device.
    // Returns 0 on failure.
    [[nodiscard]] SDL_PropertiesID GetProperties() const;

    // Pending until the user answers the system prompt, if the platform has one. SDL also
    // sends SDL_EVENT_CAMERA_DEVICE_APPROVED or SDL_EVENT_CAMERA_DEVICE_DENIED once decided.
    // A denied camera can only be closed.
    [[nodiscard]] SDL_CameraPermissionState GetPermissionState() const;
    // The format of the acquired frames. Fails until access is approved.
    [[nodiscard]] bool GetFormat(SDL_CameraSpec* format) const;

    // Returns the oldest queued frame without blocking, or an empty frame if there is none,
    // such as while access is pending.
    [[nodiscard]] CameraFrame AcquireFrame();
    // Returns the newest queued frame, dropping the older ones: for a live view that falls
    // behind the camera, where showing every frame would add latency.
    [[nodiscard]] CameraFrame AcquireLatestFrame();

private:
    bool m_cameraSubsystemInitialized = false;
    SDL_Camera* m_handle = nullptr;
}; // class CameraDevice

} // namespace sd
