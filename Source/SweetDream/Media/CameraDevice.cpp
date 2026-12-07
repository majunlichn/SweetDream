#include <SweetDream/Media/CameraDevice.h>

#include <SweetDream/Core/IO/Logging.h>

#include <SDL3/SDL.h>

#include <cassert>
#include <utility>

namespace sd
{

CameraFrame::CameraFrame(SDL_Camera* camera, SDL_Surface* surface, Uint64 timestampNS) noexcept :
    m_camera(camera),
    m_surface(surface),
    m_timestampNS(timestampNS)
{
}

CameraFrame::~CameraFrame()
{
    Release();
}

CameraFrame::CameraFrame(CameraFrame&& other) noexcept :
    m_camera(std::exchange(other.m_camera, nullptr)),
    m_surface(std::exchange(other.m_surface, nullptr)),
    m_timestampNS(std::exchange(other.m_timestampNS, 0))
{
}

CameraFrame& CameraFrame::operator=(CameraFrame&& other) noexcept
{
    if (this != &other)
    {
        Release();
        m_camera = std::exchange(other.m_camera, nullptr);
        m_surface = std::exchange(other.m_surface, nullptr);
        m_timestampNS = std::exchange(other.m_timestampNS, 0);
    }

    return *this;
}

void CameraFrame::Release()
{
    if (m_surface != nullptr)
    {
        SDL_ReleaseCameraFrame(m_camera, m_surface);
        m_surface = nullptr;
    }

    m_camera = nullptr;
    m_timestampNS = 0;
}

CameraDevice::~CameraDevice()
{
    Close();
}

bool CameraDevice::Open(SDL_CameraID device, const SDL_CameraSpec* format)
{
    if (m_handle != nullptr)
    {
        SD_LOG(err, "CameraDevice::Open called for an open device");
        return false;
    }

    // SDL reference-counts subsystems, so each open device holds its own reference.
    if (!SDL_InitSubSystem(SDL_INIT_CAMERA))
    {
        SD_LOG(err, "SDL_InitSubSystem(SDL_INIT_CAMERA) failed: {}", SDL_GetError());
        return false;
    }

    if (device == 0)
    {
        int deviceCount = 0;
        SDL_CameraID* deviceIds = SDL_GetCameras(&deviceCount);
        if (deviceIds == nullptr)
        {
            SD_LOG(err, "SDL_GetCameras failed: {}", SDL_GetError());
        }
        else if (deviceCount == 0)
        {
            SD_LOG(err, "CameraDevice::Open found no connected camera");
        }
        else
        {
            device = deviceIds[0];
        }

        SDL_free(deviceIds);
    }

    if (device != 0)
    {
        m_handle = SDL_OpenCamera(device, format);
        if (m_handle == nullptr)
        {
            SD_LOG(err, "SDL_OpenCamera failed: {}", SDL_GetError());
        }
    }

    if (m_handle == nullptr)
    {
        SDL_QuitSubSystem(SDL_INIT_CAMERA);
        return false;
    }

    m_cameraSubsystemInitialized = true;
    return true;
}

void CameraDevice::Close()
{
    if (m_handle != nullptr)
    {
        SDL_CloseCamera(m_handle);
        m_handle = nullptr;
    }

    if (m_cameraSubsystemInitialized)
    {
        SDL_QuitSubSystem(SDL_INIT_CAMERA);
        m_cameraSubsystemInitialized = false;
    }
}

SDL_CameraID CameraDevice::GetDevice() const
{
    assert(m_handle != nullptr);
    return SDL_GetCameraID(m_handle);
}

SDL_PropertiesID CameraDevice::GetProperties() const
{
    assert(m_handle != nullptr);
    return SDL_GetCameraProperties(m_handle);
}

SDL_CameraPermissionState CameraDevice::GetPermissionState() const
{
    assert(m_handle != nullptr);
    return SDL_GetCameraPermissionState(m_handle);
}

bool CameraDevice::GetFormat(SDL_CameraSpec* format) const
{
    assert(m_handle != nullptr);
    return SDL_GetCameraFormat(m_handle, format);
}

CameraFrame CameraDevice::AcquireFrame()
{
    assert(m_handle != nullptr);
    Uint64 timestampNS = 0;
    SDL_Surface* surface = SDL_AcquireCameraFrame(m_handle, &timestampNS);
    if (surface == nullptr)
    {
        return {};
    }

    return CameraFrame(m_handle, surface, timestampNS);
}

CameraFrame CameraDevice::AcquireLatestFrame()
{
    CameraFrame latestFrame = AcquireFrame();
    while (latestFrame)
    {
        CameraFrame newerFrame = AcquireFrame();
        if (!newerFrame)
        {
            break;
        }

        // Returns the older frame to the camera.
        latestFrame = std::move(newerFrame);
    }

    return latestFrame;
}

} // namespace sd
