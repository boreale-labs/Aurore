// A C++23 program for the PS5 image to compile: it never ran on a console. It
// uses what Aurore needs of the toolchain, so that a toolchain that cannot
// give it fails here and not in the platform's lot.
#include <algorithm>
#include <expected>
#include <format>
#include <memory>
#include <print>
#include <ranges>
#include <stdexcept>
#include <string>
#include <thread>
#include <typeinfo>
#include <vector>

namespace
{

struct Shape
{
    virtual ~Shape()            = default;
    virtual double area() const = 0;
};

struct Square final : Shape
{
    explicit Square(double side)
        : side_(side)
    {
    }
    double area() const override { return side_ * side_; }
    double side_;
};

std::expected<int, std::string> parse(std::string_view text)
{
    int value = 0;
    for (char c : text)
    {
        if (c < '0' || c > '9')
            return std::unexpected(std::format("not a number: {}", text));
        value = value * 10 + (c - '0');
    }
    return value;
}

} // namespace

int main()
{
    // <ranges>, <format>, <print>: C++23's library
    std::vector<int> numbers { 4, 2, 3, 1, 5 };
    std::ranges::sort(numbers);
    std::println("sorted: {}", numbers);

    // std::expected
    if (auto bad = parse("4x2"); !bad)
        std::println("{}", bad.error());

    // exceptions and RTTI, which the target turns off unless asked
    try
    {
        std::unique_ptr<Shape> shape = std::make_unique<Square>(3.0);
        const Shape& ref             = *shape;
        std::println("{} area {}", typeid(ref).name(), ref.area());
        if (dynamic_cast<const Square*>(&ref) == nullptr)
            throw std::logic_error("RTTI");
        throw std::runtime_error("caught");
    }
    catch (const std::exception& e)
    {
        std::println("{}", e.what());
    }

    // threads
    int sum = 0;
    std::jthread worker([&]
        { sum = std::ranges::fold_left(numbers, 0, std::plus<> {}); });
    worker.join();
    std::println("sum {}", sum);
    return 0;
}
