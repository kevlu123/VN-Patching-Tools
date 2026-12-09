#pragma once
#include "pch.h"

struct registry_t
{
    static registry_t& get_instance();

    registry_t(const std::filesystem::path& save_path);
    bool owns_handle(HKEY handle) const;
    bool value_exists(HKEY handle, std::string_view value_name) const;
    void set_binary(
        HKEY handle,
        std::string_view subkey,
        std::string_view value_name,
        const uint8_t* data,
        size_t len
    );
    void set_string(
        HKEY handle,
        std::string_view subkey,
        std::string_view value_name,
        std::string_view value
    );

    LSTATUS RegCreateKeyExA(
        HKEY                        hKey,
        LPCSTR                      lpSubKey,
        DWORD                       Reserved,
        LPSTR                       lpClass,
        DWORD                       dwOptions,
        REGSAM                      samDesired,
        const LPSECURITY_ATTRIBUTES lpSecurityAttributes,
        PHKEY                       phkResult,
        LPDWORD                     lpdwDisposition
    );

    LSTATUS RegOpenKeyExA(
        HKEY   hKey,
        LPCSTR lpSubKey,
        DWORD  ulOptions,
        REGSAM samDesired,
        PHKEY  phkResult
    );

    LSTATUS RegCloseKey(
        HKEY hKey
    );

    LSTATUS RegSetValueExA(
        HKEY       hKey,
        LPCSTR     lpValueName,
        DWORD      Reserved,
        DWORD      dwType,
        const BYTE *lpData,
        DWORD      cbData
    );

    LSTATUS RegQueryValueExA(
        HKEY    hKey,
        LPCSTR  lpValueName,
        LPDWORD lpReserved,
        LPDWORD lpType,
        LPBYTE  lpData,
        LPDWORD lpcbData
    );

private:
    void save() const;
    LSTATUS get_path(
        HKEY handle,
        std::string_view subkey,
        bool create_if_missing,
        nlohmann::json** node,
        std::vector<std::string>* parts,
        bool* created);

    const std::filesystem::path save_path;
    nlohmann::json reg;
    std::unordered_map<HKEY, std::vector<std::string>> handles;
    mutable std::mutex mtx;
};
