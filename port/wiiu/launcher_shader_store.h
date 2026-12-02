#pragma once

#ifdef RECOMP_MODULES
#include <array>
#include <cstdint>
#include <string>

namespace wiiu {
void import_launcher_shaders();
std::array<std::string, 3> launcher_shader_files(std::uint64_t title);
}
#endif
