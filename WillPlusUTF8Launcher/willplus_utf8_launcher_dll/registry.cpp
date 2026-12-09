#include "pch.h"
#include "registry.h"

#define PRIVATE_HANDLE_BASE      0xF0000000
#define PRIVATE_HANDLE_MAX_COUNT 10000

static const std::filesystem::path SAVE_PATH = "willplus_utf8_launcher_registry.json";
static std::mutex handle_mtx;
static std::vector<bool> handles_in_use;

static bool get_next_handle(HKEY* handle)
{
    std::lock_guard<std::mutex> lock(handle_mtx);
    for (size_t i = 0; i < handles_in_use.size(); i++)
    {
        if (!handles_in_use[i])
        {
            handles_in_use[i] = true;
            *handle = (HKEY)(i + PRIVATE_HANDLE_BASE);
            return true;
        }
    }
    if (handles_in_use.size() < PRIVATE_HANDLE_MAX_COUNT)
    {
        handles_in_use.push_back(true);
        *handle = (HKEY)(handles_in_use.size() - 1 + PRIVATE_HANDLE_BASE);
        return true;
    }
    return false;
}

static std::vector<std::string> split_path(std::string_view path)
{
    std::vector<std::string> parts;
    size_t start = 0;
    size_t end = path.find('\\');
    while (end != std::string_view::npos)
    {
        parts.emplace_back(path.substr(start, end - start));
        start = end + 1;
        end = path.find('\\', start);
    }
    parts.emplace_back(path.substr(start));

    std::vector<std::string> ret;
    for (const auto& part : parts)
    {
        std::string utf8_part = encoding_sjis_to_utf8(part.c_str()).string;
        std::string lowercase_part = encoding_utf8_to_lowercase(utf8_part.c_str());
        if (!lowercase_part.empty())
        {
            ret.emplace_back(std::move(lowercase_part));
        }
    }
    return ret;
}

registry_t& registry_t::get_instance()
{
    static registry_t instance(SAVE_PATH);
    return instance;
}

registry_t::registry_t(const std::filesystem::path& save_path)
    : save_path(save_path)
{
    std::lock_guard<std::mutex> lock(mtx);

    handles[HKEY_CLASSES_ROOT] = { "HKEY_CLASSES_ROOT" };
    handles[HKEY_CURRENT_CONFIG] = { "HKEY_CURRENT_CONFIG" };
    handles[HKEY_CURRENT_USER] = { "HKEY_CURRENT_USER" };
    handles[HKEY_LOCAL_MACHINE] = { "HKEY_LOCAL_MACHINE" };
    handles[HKEY_USERS] = { "HKEY_USERS" };

    std::ifstream file(save_path, std::ios::binary);
    reg = nlohmann::json::parse(file, nullptr, false, true);
    if (!reg.is_object())
    {
        reg = nlohmann::json::object();
        for (const auto& [handle, value] : handles)
        {
            reg[value[0]] = nlohmann::json::object();
        }
    }
}

bool registry_t::owns_handle(HKEY handle) const
{
    auto it = handles.find(handle);
    return it != handles.end() && it->second.size() > 1;
}

bool registry_t::value_exists(HKEY handle, std::string_view value_name) const
{
    std::lock_guard<std::mutex> lock(mtx);
    nlohmann::json* node;
    LSTATUS status = ((registry_t*)this)->get_path(handle, {}, false, &node, nullptr, nullptr);
    if (status == ERROR_SUCCESS)
    {
        return node->contains(value_name);
    }
    return false;
}

void registry_t::set_binary(
    HKEY handle,
    std::string_view subkey,
    std::string_view value_name,
    const uint8_t* data,
    size_t len
)
{
    std::lock_guard<std::mutex> lock(mtx);
    nlohmann::json* node;
    LSTATUS status = get_path(handle, subkey, true, &node, nullptr, nullptr);
    if (status == ERROR_SUCCESS)
    {
        std::string v = "b" + std::string((const char*)data, len);
        (*node)[value_name] = std::move(v);
    }
}

void registry_t::set_string(
    HKEY handle,
    std::string_view subkey,
    std::string_view value_name,
    std::string_view value
)
{
    std::lock_guard<std::mutex> lock(mtx);
    nlohmann::json* node;
    LSTATUS status = get_path(handle, subkey, true, &node, nullptr, nullptr);
    if (status == ERROR_SUCCESS)
    {
        std::string v = "s" + std::string(value);
        (*node)[value_name] = std::move(v);
    }
}

void registry_t::save() const
{
    std::ofstream file(save_path, std::ios::binary | std::ios::trunc);
    file << reg.dump(4, ' ', true, nlohmann::json::error_handler_t::keep);
}

LSTATUS registry_t::get_path(
    HKEY handle,
    std::string_view subkey,
    bool create_if_missing,
    nlohmann::json** node,
    std::vector<std::string>* parts,
    bool* created)
{
    nlohmann::json* _node;
    if (node == nullptr)
    {
        node = &_node;
    }
    *node = nullptr;

    std::vector<std::string> _parts;
    if (parts == nullptr)
    {
        parts = &_parts;
    }
    parts->clear();

    bool _created = false;
    if (created == nullptr)
    {
        created = &_created;
    }
    *created = false;

    auto base = handles.find(handle);
    if (base == handles.end())
    {
        return ERROR_INVALID_HANDLE;
    }

    *parts = split_path(subkey);
    parts->insert(parts->begin(), base->second.begin(), base->second.end());

    nlohmann::json* current = &reg;
    for (const auto& part : *parts)
    {
        if (part.empty())
        {
            return ERROR_INVALID_PARAMETER;
        }
        if (!current->contains(part) || !(*current)[part].is_object())
        {
            if (current->contains(part))
            {
                LOG_WARN("Overwriting non-object registry key: %s", part.c_str());
            }
            if (!create_if_missing)
            {
                return ERROR_FILE_NOT_FOUND;
            }
            *created = true;
            (*current)[part] = nlohmann::json::object();
        }
        current = &(*current)[part];
    }
    *node = current;
    return ERROR_SUCCESS;
}

LSTATUS registry_t::RegCreateKeyExA(
    HKEY                        hKey,
    LPCSTR                      lpSubKey,
    DWORD                       Reserved,
    LPSTR                       lpClass,
    DWORD                       dwOptions,
    REGSAM                      samDesired,
    const LPSECURITY_ATTRIBUTES lpSecurityAttributes,
    PHKEY                       phkResult,
    LPDWORD                     lpdwDisposition
)
{
    std::lock_guard<std::mutex> lock(mtx);
    nlohmann::json* node;
    std::vector<std::string> parts;
    bool created;
    LSTATUS status = get_path(hKey, lpSubKey, true, &node, &parts, &created);
    if (status == ERROR_SUCCESS)
    {
        if (!get_next_handle(phkResult))
        {
            return ERROR_OUTOFMEMORY;
        }
        handles[*phkResult] = parts;
        if (lpdwDisposition)
        {
            *lpdwDisposition = created ? REG_CREATED_NEW_KEY : REG_OPENED_EXISTING_KEY;
        }
    }
    return status;
}

LSTATUS registry_t::RegOpenKeyExA(
    HKEY   hKey,
    LPCSTR lpSubKey,
    DWORD  ulOptions,
    REGSAM samDesired,
    PHKEY  phkResult
)
{
    std::lock_guard<std::mutex> lock(mtx);
    nlohmann::json* node;
    std::vector<std::string> parts;
    bool created;
    LSTATUS status = get_path(hKey, lpSubKey, false, &node, &parts, &created);
    if (status == ERROR_SUCCESS)
    {
        if (!get_next_handle(phkResult))
        {
            return ERROR_OUTOFMEMORY;
        }
        handles[*phkResult] = parts;
    }
    return status;
}

LSTATUS registry_t::RegCloseKey(
    HKEY hKey
)
{
    std::lock_guard<std::mutex> lock(mtx);
    std::lock_guard<std::mutex> handle_lock(handle_mtx);
    handles_in_use[(intptr_t)hKey - PRIVATE_HANDLE_BASE] = false;
    size_t erased = handles.erase(hKey);
    return erased > 0 ? ERROR_SUCCESS : ERROR_INVALID_HANDLE;
}

LSTATUS registry_t::RegSetValueExA(
    HKEY       hKey,
    LPCSTR     lpValueName,
    DWORD      Reserved,
    DWORD      dwType,
    const BYTE *lpData,
    DWORD      cbData
)
{
    std::lock_guard<std::mutex> lock(mtx);
    nlohmann::json* node;
    LSTATUS status = get_path(hKey, "", false, &node, nullptr, nullptr);
    if (status == ERROR_SUCCESS)
    {
        switch (dwType)
        {
        case REG_DWORD:
            if (cbData != sizeof(DWORD))
            {
                return ERROR_INVALID_PARAMETER;
            }
            (*node)[lpValueName] = *(const DWORD*)lpData;
            break;
        case REG_SZ:
            (*node)[lpValueName] = "s" + std::string((const char*)lpData, cbData);
            break;
        case REG_BINARY:
            (*node)[lpValueName] = "b" + std::string((const char*)lpData, cbData);
            break;
        default:
            LOG_ERROR("Unsupported registry value type: %d", dwType);
            return ERROR_INVALID_PARAMETER;
        }
        save();
    }
    return status;
}

LSTATUS registry_t::RegQueryValueExA(
    HKEY    hKey,
    LPCSTR  lpValueName,
    LPDWORD lpReserved,
    LPDWORD lpType,
    LPBYTE  lpData,
    LPDWORD lpcbData
)
{
    if (lpcbData == nullptr && lpData != nullptr)
    {
        return ERROR_INVALID_PARAMETER;
    }

    std::lock_guard<std::mutex> lock(mtx);
    nlohmann::json* node;
    LSTATUS status = get_path(hKey, "", false, &node, nullptr, nullptr);
    if (status == ERROR_SUCCESS)
    {
        if (!node->contains(lpValueName))
        {
            return ERROR_FILE_NOT_FOUND;
        }
        DWORD _type;
        if (lpType == nullptr) lpType = &_type;
        switch ((*node)[lpValueName].type())
        {
            case nlohmann::json::value_t::number_integer:
            case nlohmann::json::value_t::number_unsigned:
                if (lpType != nullptr)
                {
                    *lpType = REG_DWORD;
                }
                if (lpcbData != nullptr)
                {
                    *lpcbData = sizeof(DWORD);
                }
                if (lpData != nullptr)
                {
                    if (*lpcbData < sizeof(DWORD))
                    {
                        return ERROR_MORE_DATA;
                    }
                    *(DWORD*)lpData = (*node)[lpValueName].get<DWORD>();
                }
                break;
            case nlohmann::json::value_t::string:
            {
                std::string value = (*node)[lpValueName].get<std::string>();
                if (value.starts_with("s"))
                {
                    *lpType = REG_SZ;
                }
                else if (value.starts_with("b"))
                {
                    *lpType = REG_BINARY;
                }
                else
                {
                    return ERROR_INVALID_DATA;
                }
                value.erase(0, 1);

                if (lpcbData != nullptr)
                {
                    *lpcbData = (DWORD)value.size();
                }
                if (lpData != nullptr)
                {
                    if (value.size() > *lpcbData)
                    {
                        return ERROR_MORE_DATA;
                    }
                    memcpy(lpData, value.data(), value.size());
                }
                break;
            }
            default:
                return ERROR_INVALID_DATA;
        }
    }
    return status;
}
