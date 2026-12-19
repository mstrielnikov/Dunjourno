#pragma once

#include <expected>
#include <format>
#include <iostream>
#include <memory>
#include <tuple>
#include <utility>

#include "dunjourno/core/generation.hpp"

namespace dunjourno::core {

template <GeneratorLayer... Layers>
struct Pipeline {
    std::tuple<Layers...> layers;
    bool verbose = false;

    explicit Pipeline(Layers... s) : layers(std::move(s)...) {}

    /**
     * @brief Executes the static pipeline on a Grid reference, short-circuiting on error.
     */
    std::expected<void, GenError> execute(Grid& grid) {
        if (verbose) std::cout << "--- Executing Static Pipeline ---\n";

        std::expected<void, GenError> status = {};

        std::apply([&](auto&... layer) {
            (..., ([&]() {
                if (!status.has_value()) return;
                status = layer.apply(grid);
                if (verbose) {
                    if (status.has_value()) {
                        std::cout << std::format("Layer {} executed successfully\n", layer.get_name());
                    } else {
                        std::cout << std::format("Layer {} failed\n", layer.get_name());
                    }
                }
            }()));
        }, layers);

        return status;
    }

    /**
     * @brief Convenience overload for shared_ptr-managed grids.
     */
    std::expected<void, GenError> execute(std::shared_ptr<Grid> grid) {
        if (!grid) return std::unexpected(GenError::InvalidParameters);
        return execute(*grid);
    }
};

} // namespace dunjourno::core
