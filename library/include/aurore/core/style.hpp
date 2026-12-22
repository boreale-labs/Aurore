// SPDX-FileCopyrightText: 2019-2020 natinusala
// SPDX-FileCopyrightText: 2019 WerWolv
// SPDX-FileCopyrightText: 2019 p-sam
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <aurore/core/string_map.hpp>

namespace aurore
{

/// What a metric is: a length (a size, a margin, a radius, in layout units)
/// follows the density (setDensity), anything else (a duration, a font size,
/// an opacity, a ratio) does not.
enum class MetricKind
{
    OTHER,
    LENGTH,
};

/// A metric of the base, with its kind.
struct StyleMetric
{
    StyleMetric(std::string name, float value, MetricKind kind)
        : name(std::move(name))
        , value(value)
        , kind(kind)
    {
    }

    std::string name;
    float value;
    MetricKind kind;
};

/// The density: lengths drawn that many times their size (aurore::dp()).
inline constexpr float DENSITY_COMFORTABLE = 1.0f; ///< the default
inline constexpr float DENSITY_COMPACT     = 0.85f;
inline constexpr float DENSITY_DENSE       = 0.7f; ///< small screens
inline constexpr float DENSITY_MIN         = 0.5f;
inline constexpr float DENSITY_MAX         = 1.5f;

/**
 * Sets the density, between DENSITY_MIN and DENSITY_MAX (a value outside is
 * brought back in, NaN ignored). It scales the metrics of kind LENGTH, the XML
 * numbers in `dp` and aurore::dp(), never the text (Application::setTextScale).
 * The views read their sizes when they are made: set it before the screens
 * are built, or build them again.
 */
void setDensity(float density);
/// The density in use (DENSITY_COMFORTABLE by default).
float getDensity();
/// `length` at the density in use: what `16dp` is in XML.
float dp(float length);
/**
 * A density by name: "comfortable", "compact", "dense", or a number
 * ("0.8"); false for anything else (and NaN).
 */
[[nodiscard]] bool parseDensity(const std::string& text, float* density);

/// The metrics (sizes, margins, durations) by name, "aurore/sidebar/width"…: the ones
/// the code adds, and over them a theme file's `[metrics]`.
class StyleValues
{
  public:
    /// The base metrics, of kind OTHER.
    StyleValues(std::initializer_list<std::pair<std::string, float>> list);
    /// The base metrics, each with its kind.
    StyleValues(std::initializer_list<StyleMetric> list);

    /// A metric of the base: what it is without a theme file. A name already
    /// known keeps its kind; a new one is of kind OTHER.
    void addMetric(const std::string&, float value);
    /// A length of the base (kind LENGTH): it follows the density.
    void addLength(const std::string& name, float value);
    /// A metric, a length at the density in use; an unknown name is logged as
    /// an error and gives 0.
    float getMetric(std::string_view name);
    /// The metric as written, before the density.
    float getRawMetric(std::string_view name);
    /// The kind of a metric (OTHER when unknown).
    MetricKind getKind(std::string_view name) const;
    /// Whether the metric exists.
    bool hasMetric(std::string_view name) const;

    /// The theme file's metrics, over the base (empty: the base alone).
    void setOverlay(const std::unordered_map<std::string, float>& overlay);
    /// The platform profile's metrics: over the base's table, under what the code adds (addMetric) and the theme file's.
    void setProfileLayer(const std::unordered_map<std::string, float>& layer);
    /// The metrics of the kit that dresses the screens (Cadran's): over the profile's, under what the code adds. Empty: none.
    void setLookLayer(const std::unordered_map<std::string, float>& layer);

    /// These metrics with `overrides` over them (a name unknown here is added, of kind OTHER).
    StyleValues derive(const std::unordered_map<std::string, float>& overrides) const;
    /// Changes each time a metric is added or the theme's overlay is set: a copy
    /// made from these values is out of date when it differs.
    std::uint32_t getRevision() const { return this->revision; }

  private:
    void rebuild();
    StringMap<float> base;
    StringMap<float> profile;
    StringMap<float> look;
    StringMap<float> added; ///< addMetric/addLength after construction
    StringMap<float> overlay;
    StringMap<float> values; ///< base, profile, look, added, then overlay
    StringMap<MetricKind> kinds; ///< the lengths only
    std::uint32_t revision = 0;
};

/**
 * Metrics for a subtree: what View::setStyleOverride keeps. The view and
 * everything under it draw with the app's metrics and these over them (read
 * from the `style` a view draws with, as the core's views do). A metric of
 * kind LENGTH keeps following the density. Nested overrides add up, the inner
 * one winning.
 */
class StyleOverride
{
  public:
    explicit StyleOverride(std::unordered_map<std::string, float> metrics);

    const std::unordered_map<std::string, float>& getMetrics() const { return this->metrics; }
    /// The values to draw with under `parent` (the metrics of the enclosing override, or the
    /// app's): built again only when `parent` or its content changed.
    StyleValues* resolve(StyleValues* parent);

  private:
    std::unordered_map<std::string, float> metrics;
    std::optional<StyleValues> derived;
    const StyleValues* from    = nullptr;
    std::uint32_t fromRevision = 0;
};

/// Simple wrapper around StyleValues for the array operator
class Style
{
  public:
    /// A handle on `values` (not owned).
    Style(StyleValues* values);
    /// The metric `name` (getMetric()).
    float operator[](std::string_view name);

    /// Adds or changes a metric of the base (StyleValues::addMetric).
    void addMetric(const std::string& name, float value);
    /// Adds or changes a length of the base (StyleValues::addLength).
    void addLength(const std::string& name, float value);
    /// A metric; an unknown name is logged as an error and gives 0.
    float getMetric(std::string_view name);
    /// Whether the metric exists.
    bool hasMetric(std::string_view name);
    /// The metrics behind the handle.
    StyleValues* getValues() { return this->values; }

  private:
    StyleValues* values;
};

/// The app's metrics: what XML reads with `@style/…`.
Style getStyle();

} // namespace aurore
