#include "ModelViewer.h"

#include <SweetDream/Platform/Application.h>

#include <boost/nowide/args.hpp>
#include <boost/nowide/iostream.hpp>

#include <SDL3/SDL_main.h>

#include <charconv>
#include <cstdlib>
#include <exception>
#include <format>
#include <string_view>

namespace
{

using namespace sd;

constexpr std::string_view usage =
    "Usage: ModelViewer [--frames N] [model-file]\n"
    "Open a model in the interactive Vulkan viewer, or drop a file into the window.\n"
    "--frames N exits after N submitted frames outside model loads.\n";

[[nodiscard]] int UsageError(std::string_view message)
{
    boost::nowide::cerr << std::format("ModelViewer: {}\n{}", message, usage);
    return EXIT_FAILURE;
}

[[nodiscard]] int RunModelViewer(int argc, char** argv)
{
    bool parseOptions = true;
    uint32_t frameLimit = 0;
    std::string_view model;
    for (int i = 1; i < argc; ++i)
    {
        const std::string_view arg = argv[i];
        if (parseOptions && (arg == "--help" || arg == "-h"))
        {
            boost::nowide::cout << usage;
            return EXIT_SUCCESS;
        }
        if (parseOptions && arg == "--")
        {
            parseOptions = false;
        }
        else if (parseOptions && arg == "--frames")
        {
            if (++i == argc || frameLimit != 0)
            {
                return UsageError("--frames requires a single positive frame count");
            }
            const std::string_view value = argv[i];
            const auto result =
                std::from_chars(value.data(), value.data() + value.size(), frameLimit);
            if (result.ec != std::errc{} || result.ptr != value.data() + value.size() ||
                frameLimit == 0)
            {
                return UsageError("--frames requires a single positive frame count");
            }
        }
        else if (parseOptions && arg.starts_with('-'))
        {
            return UsageError(std::format("unknown option: {}", arg));
        }
        else if (!model.empty())
        {
            return UsageError("expected exactly one model file");
        }
        else
        {
            model = arg;
        }
    }
    SDL_SetMainReady();
    return CreateApplication(rad::MakeFilePath(model), frameLimit)->Run(argc, argv);
}

} // namespace

int main(int argc, char** argv)
{
    try
    {
        boost::nowide::args utf8Args(argc, argv);
        return RunModelViewer(argc, argv);
    }
    catch (const std::exception& error)
    {
        boost::nowide::cerr << std::format("ModelViewer: {}\n", error.what());
        return EXIT_FAILURE;
    }
}
