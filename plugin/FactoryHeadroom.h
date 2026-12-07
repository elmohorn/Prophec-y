#pragma once
#include <cstdint>
#include <string_view>

namespace p6plugin {
// Static attenuation in tenths of a dB, applied after all nonlinear stages.
// Only the bundled library opts in. Never infer a trim from a user patch name.
inline constexpr std::uint8_t factoryAttenuation(std::string_view collection, int bank,
                                                 int program, std::string_view name) noexcept
{
    if (collection == "sequential-factory" && bank == 4 && program == 81 && name == "Brainscanners")
        return 15;
    if (collection == "sequential-omom" && bank == 2 && program == 69 && name == "Bat Cavern SH")
        return 35;
    return 0;
}
} // namespace p6plugin
