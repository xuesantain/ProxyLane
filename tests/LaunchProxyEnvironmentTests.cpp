#include "../src/ProxyLane/LaunchProxyEnvironment.h"
#include <cassert>
#include <cstdio>

namespace Env = LaunchProxyEnvironment;

static std::wstring Read(const wchar_t* key)
{
    wchar_t value[256] = {};
    const DWORD size = GetEnvironmentVariableW(key, value, 256);
    assert(size > 0 && size < 256);
    return value;
}

static void RunChild(const wchar_t* argument, void* environment)
{
    wchar_t path[MAX_PATH] = {};
    assert(GetModuleFileNameW(nullptr, path, MAX_PATH));
    std::wstring cmd = L"\"" + std::wstring(path) + L"\" " + argument;
    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    assert(CreateProcessW(path, &cmd[0], nullptr, nullptr, FALSE, CREATE_UNICODE_ENVIRONMENT,
                          environment, nullptr, &startup, &process));
    assert(WaitForSingleObject(process.hProcess, 15000) == WAIT_OBJECT_0);
    DWORD code = 0;
    assert(GetExitCodeProcess(process.hProcess, &code) && code == 0);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
}

int wmain(int argc, wchar_t** argv)
{
    // The end-to-end test launches this probe under an Electron executable
    // name. Use a distinct exit code so a failed launch cannot look like a pass.
    if (argc > 1 && !wcscmp(argv[argc - 1], L"--check-launch"))
    {
        if (argc != 3 || wcscmp(argv[1], L"--proxy-server=http://127.0.0.1:19080"))
            return 60;
        if (Read(L"HTTPS_PROXY") != L"http://127.0.0.1:19080") return 61;
        RunChild(L"child", nullptr);
        return 42;
    }
    if (argc == 2 && !wcscmp(argv[1], L"--check-disabled"))
        return Read(L"HTTPS_PROXY") == L"original" ? 43 : 62;
    if (argc == 2)
    {
        for (const wchar_t* key : { L"HTTP_PROXY", L"HTTPS_PROXY", L"ALL_PROXY" })
            assert(Read(key) == L"http://127.0.0.1:19080");
        assert(Read(L"NO_PROXY") == L"localhost,127.0.0.1,::1,[::1]");
        assert(Read(L"PL_ENV_CHECK") == L"路径=a=b");
        if (!wcscmp(argv[1], L"child")) RunChild(L"grandchild", nullptr);
        return 0;
    }

    std::vector<wchar_t> block;
    Env::Merge(L"=D:=D:\\demo\0a=1\0http_proxy=old\0HTTP_PROXY=other\0NO_proxy=*\0Z=\0", 1080, block);
    const wchar_t expected[] =
        L"=D:=D:\\demo\0a=1\0ALL_PROXY=http://127.0.0.1:1080\0HTTP_PROXY=http://127.0.0.1:1080\0"
        L"HTTPS_PROXY=http://127.0.0.1:1080\0NO_PROXY=localhost,127.0.0.1,::1,[::1]\0Z=\0";
    assert(block == std::vector<wchar_t>(expected, expected + sizeof(expected)/sizeof(wchar_t)));
    assert(Env::NeedsBrowserSwitch(L"C:\\Test\\T3 Code (Beta).exe", L""));
    assert(Env::NeedsBrowserSwitch(L"Antigravity.exe", L"--test"));
    assert(!Env::NeedsBrowserSwitch(L"T3 Code.exe", L"--proxy-server=http://localhost:9000"));
    assert(!Env::NeedsBrowserSwitch(L"Antigravity.exe", L"--no-proxy-server"));
    assert(!Env::NeedsBrowserSwitch(L"agy.exe", L""));
    assert(!Env::NeedsBrowserSwitch(L"cmd.exe", L""));

    assert(SetEnvironmentVariableW(L"HTTPS_PROXY", L"original"));
    assert(SetEnvironmentVariableW(L"PL_ENV_CHECK", L"路径=a=b"));
    assert(Env::Build(19080, block));
    RunChild(L"child", block.data());
    assert(Read(L"HTTPS_PROXY") == L"original");
    puts("PASS: Unicode environment, case folding, browser arguments, child/grandchild, parent isolation");
    return 0;
}
