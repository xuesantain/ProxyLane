#pragma once

#include <windows.h>
#include <cwchar>
#include <map>
#include <string>
#include <vector>

// Desktop launch only. Never change the environment of ProxyLane itself.
namespace LaunchProxyEnvironment
{
    struct NameLess
    {
        bool operator()(const std::wstring& a, const std::wstring& b) const
        {
            return _wcsicmp(a.c_str(), b.c_str()) < 0;
        }
    };

    inline std::wstring Url(int port)
    {
        return L"http://127.0.0.1:" + std::to_wstring(port);
    }

    inline void Merge(const wchar_t* source, int port, std::vector<wchar_t>& block)
    {
        std::map<std::wstring, std::wstring, NameLess> variables;
        for (const wchar_t* entry = source; *entry; entry += wcslen(entry) + 1)
        {
            // Drive current directories have names such as "=C:". Values can contain '='.
            const wchar_t* delimiter = wcschr(entry + 1, L'=');
            if (delimiter)
                variables[std::wstring(entry, delimiter)] = entry;
        }
        const std::wstring url = Url(port);
        for (const wchar_t* name : { L"HTTP_PROXY", L"HTTPS_PROXY", L"ALL_PROXY" })
            variables[name] = std::wstring(name) + L"=" + url;
        variables[L"NO_PROXY"] = L"NO_PROXY=localhost,127.0.0.1,::1,[::1]";
        block.clear();
        for (const auto& variable : variables)
        {
            const auto& value = variable.second;
            block.insert(block.end(), value.begin(), value.end());
            block.push_back(L'\0');
        }
        block.push_back(L'\0');
    }

    inline bool Build(int port, std::vector<wchar_t>& block)
    {
        LPWCH source = GetEnvironmentStringsW();
        if (!source) return false;
        Merge(source, port, block);
        FreeEnvironmentStringsW(source);
        return true;
    }

    // These Electron desktop clients use Chromium for part of their traffic.
    // Other executables (including their CLI tools) must not get extra arguments.
    inline bool NeedsBrowserSwitch(const wchar_t* path, const wchar_t* arguments)
    {
        const wchar_t* slash = wcsrchr(path, L'\\');
        const wchar_t* name = slash ? slash + 1 : path;
        if (_wcsicmp(name, L"T3 Code (Beta).exe") && _wcsicmp(name, L"T3 Code.exe") &&
            _wcsicmp(name, L"Antigravity.exe"))
            return false;
        return !wcsstr(arguments, L"--proxy-server") && !wcsstr(arguments, L"--no-proxy-server") &&
               !wcsstr(arguments, L"--proxy-pac-url") && !wcsstr(arguments, L"--proxy-auto-detect");
    }
}
