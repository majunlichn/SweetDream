@echo off
setlocal

if not defined JAVA_HOME (
    echo Set JAVA_HOME to Android Studio's bundled JBR before running the Gradle wrapper.
    exit /b 1
)

set "JAVA_EXE=%JAVA_HOME%\bin\java.exe"
if not exist "%JAVA_EXE%" (
    echo JAVA_HOME does not point to a JDK: %JAVA_HOME%
    exit /b 1
)

"%JAVA_EXE%" "-Dorg.gradle.appname=gradlew" -classpath "%~dp0gradle\wrapper\gradle-wrapper.jar" org.gradle.wrapper.GradleWrapperMain %*
exit /b %ERRORLEVEL%
