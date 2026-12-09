#include "config.h"
#include "util.h"
#include <fstream>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

const config_t& config_t::get_instance()
{
    static config_t instance = []()
    {
        try
        {
            auto this_dir = util_t::get_exe_dir();
            auto config_path = this_dir / L"willplus_utf8_launcher_config.json";
            std::ifstream config_file(config_path);
            if (!config_file.is_open())
            {
                util_t::fatal_error("Failed to open config file: " + config_path.string());
            }
            nlohmann::json config_json = nlohmann::json::parse(config_file, nullptr, true, true, true);
            return config_json.get<config_t>();
        }
        catch (const std::exception& e)
        {
            util_t::fatal_error(std::string("Failed to parse config file: ") + e.what());
        }
    }();
    return instance;
}
