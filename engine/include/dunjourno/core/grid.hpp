#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <ranges>
#include <span>
#include <tuple>
#include <vector>

namespace dunjourno::core {

enum class GenError {
    InvalidParameters,
    StepFailed,
    OutOfGridWidthBounds,
    OutOfGridLengthBounds,
    SurfaceNullptr
};

enum class TerrainType : uint8_t {
    Grass = 0,
    Mountain,
    Tree,
    Water
};

struct Cell {
    float height = 0.0f;        // 0.0 (sea level) to peak_height
    float forest_mask = 0.0f;   // 0.0 (no trees) to 1.0 (dense)
    float roughness = 0.0f;     // Erosion-derived micro-roughness (0.0 .. 1.0)
    TerrainType terrain = TerrainType::Grass;
    uint8_t r = 0, g = 0, b = 0; // Surface colour computed by texturing pass
};

/**
 * @brief Read-only view of a Grid for geometry and rendering systems without
 *        transferring ownership or allowing modification.
 */
class GridView {
public:
    GridView() = default;
    GridView(size_t w, size_t h, std::span<const Cell> c)
        : width_(w), height_(h), cells_(c) {}

    size_t width()  const noexcept { return width_; }
    size_t height() const noexcept { return height_; }
    bool   empty()  const noexcept { return cells_.empty(); }

    const Cell& operator()(size_t x, size_t y) const noexcept {
        return cells_[y * width_ + x];
    }

    auto iter() const {
        return std::views::iota(size_t{0}, cells_.size()) |
               std::views::transform([this](size_t idx) -> std::tuple<size_t, size_t, const Cell&> {
                   return { idx % width_, idx / width_, cells_[idx] };
               });
    }

private:
    size_t width_ = 0;
    size_t height_ = 0;
    std::span<const Cell> cells_;
};

/**
 * @brief 2D Grid structure for cellular automata and procedural terrain generation.
 * Optimized for cache locality with flat contiguous storage.
 */
class Grid {
public:
    /**
     * @brief Safe factory method for creating Grids without throwing.
     */
    static std::expected<Grid, GenError> create(size_t width, size_t height) noexcept {
        if (width == 0 || height == 0) return std::unexpected(GenError::InvalidParameters);
        try {
            return Grid(width, height);
        } catch (...) {
            return std::unexpected(GenError::SurfaceNullptr);
        }
    }

    // --- Capacity ---
    size_t width()  const noexcept { return width_; }
    size_t height() const noexcept { return height_; }
    size_t size()   const noexcept { return cells_.size(); }
    bool   empty()  const noexcept { return cells_.empty(); }

    // --- Views ---
    GridView view() const noexcept {
        return GridView(width_, height_, std::span<const Cell>(cells_));
    }

    // --- Unchecked Access ---
    Cell& operator()(size_t x, size_t y) noexcept {
        return cells_[y * width_ + x];
    }
    const Cell& operator()(size_t x, size_t y) const noexcept {
        return cells_[y * width_ + x];
    }

    /**
     * @brief Returns a C++23 view yielding [x, y, Cell&] tuples.
     */
    auto iter() {
        return std::views::iota(size_t{0}, cells_.size()) |
               std::views::transform([this](size_t idx) -> std::tuple<size_t, size_t, Cell&> {
                   return { idx % width_, idx / width_, cells_[idx] };
               });
    }

    /**
     * @brief Returns a C++23 view yielding [x, y, const Cell&] tuples.
     */
    auto iter_const() const {
        return std::views::iota(size_t{0}, cells_.size()) |
               std::views::transform([this](size_t idx) -> std::tuple<size_t, size_t, const Cell&> {
                   return { idx % width_, idx / width_, cells_[idx] };
               });
    }

    // --- Raw Data Access ---
    std::vector<Cell>& cells() noexcept { return cells_; }
    const std::vector<Cell>& cells() const noexcept { return cells_; }

    // --- Lifecycle ---
    Grid(const Grid&) = delete;
    Grid& operator=(const Grid&) = delete;

    Grid(Grid&&) noexcept = default;
    Grid& operator=(Grid&&) noexcept = default;

    // --- Utility ---
    size_t memory_usage() const noexcept {
        return cells_.size() * sizeof(Cell);
    }

private:
    size_t width_;
    size_t height_;
    std::vector<Cell> cells_;

    explicit Grid(size_t width, size_t height)
        : width_(width), height_(height), cells_(width * height) {}
};

} // namespace dunjourno::core
