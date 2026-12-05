#include "CameraController.h"

#include <Eigen/Geometry>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>

namespace sd
{
namespace
{

constexpr float RotationRadiansPerPixel = 0.006f;
constexpr double FullTurn = 2.0 * std::numbers::pi;
constexpr float HalfPi = std::numbers::pi_v<float> / 2.0f;

float ClampScale(double value)
{
    if (std::isnan(value))
    {
        throw std::invalid_argument("Camera scale must not be NaN");
    }
    // Keep exponential zoom reversible and retain unit-scale precision at the upper end.
    constexpr double epsilon = std::numeric_limits<float>::epsilon();
    return static_cast<float>(std::clamp(value, epsilon, 1.0 / epsilon));
}

} // namespace

void CameraController::RecenterOrbitPivot()
{
    m_orbitTarget = m_position + m_orbitDistance * GetForward();
}

void CameraController::SetOrbitDistance(float distance)
{
    m_orbitDistance = ClampScale(distance);
    UpdateOrbitPosition();
}

void CameraController::SetOrthoHeight(float height)
{
    m_orthoHeight = ClampScale(height);
}

void CameraController::SetFlySpeed(float speed)
{
    m_flySpeed = ClampScale(speed);
}

void CameraController::SetLookSensitivity(float sensitivity)
{
    if (!std::isfinite(sensitivity) || sensitivity <= 0.0f)
    {
        throw std::invalid_argument("Camera look sensitivity must be finite and positive");
    }
    m_lookSensitivity = sensitivity;
}

void CameraController::FrameModel(float aspect)
{
    if (!std::isfinite(aspect) || aspect <= 0.0f)
    {
        throw std::invalid_argument("ModelViewer framing requires a finite, positive aspect ratio");
    }
    // ModelViewer normalizes each model to fit inside a unit sphere at the origin.
    constexpr float padding = 1.12f;
    const float limitingAspect = std::min(aspect, 1.0f);
    const double halfAngle =
        std::atan(std::tan(static_cast<double>(GetVerticalFov()) / 2.0) * limitingAspect);
    m_yaw = -0.52f;
    m_pitch = -0.27f;
    m_orbitTarget.setZero();
    m_orbitDistance = ClampScale(padding / std::sin(halfAngle));
    m_orthoHeight = ClampScale(2.0 * padding / limitingAspect);
    UpdateOrbitPosition();
}

void CameraController::LookAt(Axis axis)
{
    m_yaw = 0.0f;
    m_pitch = 0.0f;
    switch (axis)
    {
    case Axis::PositiveX:
        m_yaw = -HalfPi;
        break;
    case Axis::PositiveY:
        m_pitch = -HalfPi;
        break;
    case Axis::PositiveZ:
        break;
    case Axis::NegativeX:
        m_yaw = HalfPi;
        break;
    case Axis::NegativeY:
        m_pitch = HalfPi;
        break;
    case Axis::NegativeZ:
        m_yaw = std::numbers::pi_v<float>;
        break;
    }
    m_orbitTarget.setZero();
    UpdateOrbitPosition();
}

void CameraController::Orbit(float dx, float dy)
{
    Rotate(dx, dy, 1.0f);
    UpdateOrbitPosition();
}

void CameraController::Look(float dx, float dy)
{
    Rotate(dx, dy, m_lookSensitivity);
}

void CameraController::Rotate(float dx, float dy, float sensitivity)
{
    if (!std::isfinite(dx) || !std::isfinite(dy))
    {
        throw std::invalid_argument("Camera rotation deltas must be finite");
    }
    const double yawDelta = static_cast<double>(RotationRadiansPerPixel * dx) * sensitivity;
    const double pitchDelta = static_cast<double>(RotationRadiansPerPixel * dy) * sensitivity;
    m_yaw = static_cast<float>(std::remainder(m_yaw + yawDelta, FullTurn));
    m_pitch = static_cast<float>(std::clamp(
        m_pitch - pitchDelta, -static_cast<double>(HalfPi), static_cast<double>(HalfPi)));
}

void CameraController::Pan(float dx, float dy, float viewportHeight)
{
    const float viewHeight = m_projection == CameraType::Orthographic
                                 ? m_orthoHeight
                                 : 2.0f * m_orbitDistance * std::tan(GetVerticalFov() / 2.0f);
    const float unitsPerPixel = viewHeight / std::max(viewportHeight, 1.0f);
    const auto right = GetRight();
    const rad::Vector3f up = right.cross(GetForward());
    // Screen Y grows down; moving the camera up makes the model follow the drag.
    const rad::Vector3f target = m_orbitTarget + unitsPerPixel * (-dx * right + dy * up);
    if (!target.allFinite())
    {
        throw std::invalid_argument("Camera pan target must be finite");
    }
    m_orbitTarget = target;
    UpdateOrbitPosition();
}

void CameraController::Zoom(float steps)
{
    const float factor = std::exp(-0.15f * steps);
    if (m_projection == CameraType::Orthographic)
    {
        SetOrthoHeight(m_orthoHeight * factor);
    }
    else
    {
        SetOrbitDistance(m_orbitDistance * factor);
    }
}

void CameraController::MoveFly(float right, float up, float forward, bool fast, float deltaTime)
{
    const rad::Vector3f motion =
        GetRight() * right + rad::Vector3f::UnitY() * up + GetForward() * forward;
    if (!motion.isZero())
    {
        const float distance = m_flySpeed * (fast ? 4.0f : 1.0f) * std::min(deltaTime, 0.05f);
        m_position += motion.normalized() * distance;
    }
}

void CameraController::AdjustFlySpeed(float steps)
{
    SetFlySpeed(m_flySpeed * std::exp(0.2f * steps));
}

float CameraController::GetVerticalFov() const
{
    return m_fovDegrees * (std::numbers::pi_v<float> / 180.0f);
}

rad::Matrix4f CameraController::ComputeView() const
{
    const auto right = GetRight();
    const auto forward = GetForward();
    const rad::Vector3f up = right.cross(forward);
    rad::Matrix4f view = rad::Matrix4f::Identity();
    view.row(0).head<3>() = right.transpose();
    view.row(1).head<3>() = up.transpose();
    view.row(2).head<3>() = -forward.transpose();
    view.col(3).head<3>() = -view.topLeftCorner<3, 3>() * m_position;
    return view;
}

rad::Matrix4f CameraController::ComputeProjection(float aspect) const
{
    // The prepared model fits inside a unit sphere at the origin.
    const double centerDepth = -GetForward().cast<double>().dot(m_position.cast<double>());
    const double farPlane = std::max({20.0, centerDepth + 4.0, centerDepth * 1.01});
    constexpr double maxFloat = std::numeric_limits<float>::max();
    Camera camera;
    camera.m_type = m_projection;
    camera.m_aspectRatio = aspect;
    camera.m_verticalFov = GetVerticalFov();
    camera.m_orthographicHeight = m_orthoHeight;
    camera.m_nearPlane = static_cast<float>(std::max(0.002, (centerDepth - 1.0) * 0.01));
    camera.m_farPlane = m_projection == CameraType::Perspective && farPlane > maxFloat
                            ? std::numeric_limits<float>::infinity()
                            : static_cast<float>(std::min(farPlane, maxFloat));
    return camera.ComputeProjection(rad::ClipDepth::ZeroToOne).value();
}

rad::Vector3f CameraController::GetForward() const
{
    const float cosPitch = std::abs(m_pitch) == HalfPi ? 0.0f : std::cos(m_pitch);
    return {std::sin(m_yaw) * cosPitch, std::sin(m_pitch), -std::cos(m_yaw) * cosPitch};
}

rad::Vector3f CameraController::GetRight() const
{
    return {std::cos(m_yaw), 0.0f, std::sin(m_yaw)};
}

void CameraController::UpdateOrbitPosition()
{
    m_position = m_orbitTarget - m_orbitDistance * GetForward();
}

} // namespace sd
