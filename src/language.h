#pragma once

namespace language {
enum class Mode { System, Russian, English };
constexpr Mode mode(int value) { return value == 1 ? Mode::Russian : value == 2 ? Mode::English : Mode::System; }
constexpr bool russian(Mode value, bool systemRussian) {
    return value == Mode::Russian || (value == Mode::System && systemRussian);
}
}
