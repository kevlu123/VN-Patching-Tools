#pragma once

#include <stdint.h>
#include <stddef.h>
#include <string>
#include <string_view>
#include <span>
#include <array>
#include <vector>
#include <unordered_map>
#include <functional>
#include <memory>
#include <optional>
#include <mutex>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <iomanip>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <intrin.h>
#include <io.h>
#include <mbstring.h>
#include <commctrl.h>

#include "detours.h"
#include "json.hpp"

#include "log.h"
#include "encoding.h"
#include "util.h"
