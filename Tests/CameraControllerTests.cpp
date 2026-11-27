#include "CameraController.h"

#include <gtest/gtest.h>

#include <cmath>

namespace
{

TEST(ModelViewerCamera, FramesTheModelInWideAndNarrowViews)
{
    sd::CameraController controller;
    for (float aspect : {0.3f, 2.0f})
    {
        controller.FrameModel(aspect);
        const auto view = controller.ComputeView();
        const rad::Vector3f center = view.col(3).head<3>();
        EXPECT_NEAR(center.x(), 0.0f, 1e-5f);
        EXPECT_NEAR(center.y(), 0.0f, 1e-5f);
        ASSERT_LT(center.z(), -1.0f);
        const float towardEye = -1.0f / center.z();
        const float tangent = std::sqrt(1.0f - towardEye * towardEye);

        for (auto type : {sd::CameraType::Perspective, sd::CameraType::Orthographic})
        {
            controller.SetProjection(type);
            const auto projection = controller.ComputeProjection(aspect);
            for (int axis : {0, 1})
            {
                rad::Vector4f point{center.x(), center.y(), center.z(), 1.0f};
                if (type == sd::CameraType::Perspective)
                {
                    point[axis] += tangent;
                    point.z() += towardEye;
                }
                else
                {
                    point[axis] += 1.0f;
                }
                const rad::Vector4f clip = projection * point;
                ASSERT_GT(clip.w(), 0.0f);
                EXPECT_LT(clip.head<2>().cwiseAbs().maxCoeff(), clip.w());
                EXPECT_GT(clip.z(), 0.0f);
                EXPECT_LT(clip.z(), clip.w());
            }
        }
    }
}

TEST(ModelViewerCamera, OrthographicClippingKeepsTheModelAfterALargeLateralPan)
{
    sd::CameraController controller;
    controller.FrameModel(1.0f);
    controller.SetProjection(sd::CameraType::Orthographic);
    controller.SetOrthoHeight(4096.0f);
    controller.Pan(125.0f, 0.0f, 1000.0f);
    const rad::Vector4f center = controller.ComputeView().col(3);
    ASSERT_GT(center.x(), 500.0f);

    const auto projection = controller.ComputeProjection(1.0f);
    for (float offset : {-1.0f, 1.0f})
    {
        rad::Vector4f point = center;
        point.z() += offset;
        const rad::Vector4f clip = projection * point;
        EXPECT_LT(std::abs(clip.x()), clip.w());
        EXPECT_GT(clip.z(), 0.0f);
        EXPECT_LT(clip.z(), clip.w());
    }
}

TEST(ModelViewerCamera, RecentersOrbitAfterFlyingWithoutMovingTheView)
{
    sd::CameraController controller;
    controller.FrameModel(1.5f);
    controller.MoveFly(0.0f, 0.0f, 1.0f, true, 0.05f);
    controller.Look(20.0f, 30.0f);
    const auto flyView = controller.ComputeView();
    controller.RecenterOrbitPivot();
    EXPECT_TRUE(controller.ComputeView().isApprox(flyView));

    const rad::Matrix3f rotation = flyView.topLeftCorner<3, 3>();
    const rad::Vector3f eye = -rotation.transpose() * flyView.col(3).head<3>();
    const float distance = controller.GetOrbitDistance();
    const rad::Vector3f pivot = eye - distance * rotation.row(2).transpose();
    controller.Orbit(30.0f, 20.0f);
    const auto newView = controller.ComputeView();
    const rad::Vector3f target = newView.topLeftCorner<3, 3>() * pivot + newView.col(3).head<3>();
    EXPECT_TRUE(target.isApprox(rad::Vector3f{0.0f, 0.0f, -distance}));
}

} // namespace
