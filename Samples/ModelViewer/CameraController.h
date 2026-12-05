#pragma once

#include <SweetDream/Scene/Camera.h>

#include <rad/Math/Matrix.h>
#include <rad/Math/Vector.h>

namespace sd
{

class CameraController
{
public:
    enum class Axis
    {
        PositiveX,
        PositiveY,
        PositiveZ,
        NegativeX,
        NegativeY,
        NegativeZ
    };

    [[nodiscard]] CameraType GetProjection() const { return m_projection; }
    [[nodiscard]] float GetFovDegrees() const { return m_fovDegrees; }
    [[nodiscard]] float GetVerticalFov() const;
    [[nodiscard]] float GetOrbitDistance() const { return m_orbitDistance; }
    [[nodiscard]] float GetOrthoHeight() const { return m_orthoHeight; }
    [[nodiscard]] float GetFlySpeed() const { return m_flySpeed; }
    [[nodiscard]] float GetLookSensitivity() const { return m_lookSensitivity; }
    [[nodiscard]] rad::Matrix4f ComputeView() const;
    [[nodiscard]] rad::Matrix4f ComputeProjection(float aspect) const;

    void SetProjection(CameraType projection) { m_projection = projection; }
    void SetFovDegrees(float fovDegrees) { m_fovDegrees = fovDegrees; }
    void SetOrbitDistance(float distance);
    void SetOrthoHeight(float height);
    void SetFlySpeed(float speed);
    void SetLookSensitivity(float sensitivity);
    void FrameModel(float aspect);
    void LookAt(Axis axis);

    void RecenterOrbitPivot();
    void Orbit(float dx, float dy);
    void Pan(float dx, float dy, float viewportHeight);
    void Zoom(float steps);

    void Look(float dx, float dy);
    void MoveFly(float right, float up, float forward, bool fast, float deltaTime);
    void AdjustFlySpeed(float steps);

private:
    [[nodiscard]] rad::Vector3f GetForward() const;
    [[nodiscard]] rad::Vector3f GetRight() const;
    void Rotate(float dx, float dy, float sensitivity);
    void UpdateOrbitPosition();

    CameraType m_projection = CameraType::Perspective;
    rad::Vector3f m_position{0.0f, 0.0f, 1.0f};
    rad::Vector3f m_orbitTarget = rad::Vector3f::Zero();
    float m_yaw = 0.0f;
    float m_pitch = 0.0f;
    float m_orbitDistance = 1.0f;
    float m_fovDegrees = 45.0f;
    float m_orthoHeight = 2.24f;
    float m_flySpeed = 2.0f;
    float m_lookSensitivity = 0.75f;
}; // class CameraController

} // namespace sd
