#pragma once

#include <rad/Core/FilePath.h>

#include <cstdint>
#include <memory>

namespace sd
{
class Application;
} // namespace sd

[[nodiscard]] std::unique_ptr<sd::Application> CreateApplication(
    rad::FilePath initialModel, uint32_t frameLimit);
