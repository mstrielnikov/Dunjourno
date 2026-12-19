#pragma once

#include <concepts>
#include <expected>
#include <string>

#include "dunjourno/core/grid.hpp"

namespace dunjourno::core {

/// Compile-time dispatch concept for chaining terrain generator layers.
template <typename T>
concept GeneratorLayer = requires(T t, Grid& grid) {
    { t.apply(grid) } -> std::same_as<std::expected<void, GenError>>;
    { t.get_name() } -> std::convertible_to<std::string>;
};

} // namespace dunjourno::core
