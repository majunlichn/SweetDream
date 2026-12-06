#include <rad/Application.h>

#include <gtest/gtest.h>

namespace
{

// Process-wide setup shared by all tests, such as the logging that failure paths write to.
class TestEnvironment final : public testing::Environment
{
public:
    TestEnvironment(int argc, char** argv) :
        m_argc(argc),
        m_argv(argv)
    {
    }

    void SetUp() override { rad::Application::Instance().Init(m_argc, m_argv); }

private:
    int m_argc = 0;
    char** m_argv = nullptr;
}; // class TestEnvironment

} // namespace

int main(int argc, char** argv)
{
    testing::InitGoogleTest(&argc, argv);
    // GoogleTest takes ownership of the environment.
    testing::AddGlobalTestEnvironment(new TestEnvironment(argc, argv));
    return RUN_ALL_TESTS();
}
