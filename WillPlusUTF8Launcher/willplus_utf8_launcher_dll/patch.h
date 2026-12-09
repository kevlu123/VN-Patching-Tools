#pragma once
#include "pch.h"
#include "registry.h"

#define HOOK(name) (patch_t::hook(#name, &original_##name, override_##name))
#define HOOK_BY_DEFINITION(name) (patch_t::hook_by_definition(#name, &original_##name, override_##name, definition_##name))
#define HOOK_MID(name, size) (patch_t::hook_mid(#name, &continue_##name, size, override_##name, nullptr))
#define HOOK_MID_RETURN_TO(name, size, ret) (patch_t::hook_mid(#name, &continue_##name, size, override_##name, ret))

struct byte_patch_t
{
    uint32_t addr;
    uint8_t original;
    uint8_t replacement;
};

struct patch_t
{
    virtual ~patch_t() = default;
    virtual void apply(); // Must be called before derived implementation
    virtual void* get_app_name_addr() const;
    virtual void* get_config_menu_sample_text_addr() const;
    virtual void* get_config_menu_sample_text_name_addr() const;
    virtual const char* get_registry_key_name() const;
    virtual const char* get_disp_registry_key_name() const;

    static patch_t* get_instance();
    static void set_dll_hmodule(HMODULE hInstance);
    static HMODULE get_dll_hmodule();
    static bool get_section_info(const char* section_name, std::span<uint8_t>& section_data);
    static uint32_t set_virtual_protect(const char* section_name, uint32_t new_protect);
    static void register_patch(const std::string& patch_name, patch_t* patch);
    static patch_t* get_patch(const std::string& patch_name);
    static void hook(const char* name, void* original, void* detour);
    static void hook_by_definition(const char* name, void* original, void* detour, std::span<const uint8_t> definition);
    static void hook_mid(const char* name, void** continue_addr, size_t original_size, void* detour, void* ret_to);
    static void patch_string_references(const void* original, const char* new_string);
    static void patch_bytes(std::span<const byte_patch_t> patches);
};
