# 从源码构建 / Build from source

使用带有「使用 C++ 的桌面开发」工作负载和 Windows SDK 的 Visual Studio 2022。从仓库根目录在 PowerShell 运行 `.\build.ps1`。脚本构建 x64 Release 并运行离线测试。

Discord 登录使用各自的 OAuth 应用配置。将 `src/discord_config.example.hpp` 复制为 `src/discord_config.local.hpp`，填入应用、服务器和身份组的 ID，并在 Discord Developer Portal 为该应用添加回调地址 `http://127.0.0.1:47653/callback`。未配置时程序仍可构建，登录保持锁定。

Use Visual Studio 2022 with the Desktop development with C++ workload and a Windows SDK. Run `.\build.ps1` from the repository root in PowerShell to build x64 Release and run the offline tests.

To configure Discord sign-in, copy `src/discord_config.example.hpp` to `src/discord_config.local.hpp`. Enter your application, server, and role IDs, then register `http://127.0.0.1:47653/callback` as a redirect URI for the application in the Discord Developer Portal. The project still builds with empty settings, and sign-in stays locked.
