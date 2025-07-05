#pragma once

#include <gtest/gtest.h>

#include <cstddef>
#include <type_traits>

// The orders for typed tests. 4 splits most often, 5 exposes rounding mistakes
// that even orders hide, and 64 is a size for real use.
template <std::size_t N>
using OrderConstant = std::integral_constant<std::size_t, N>;

using TestedOrders =
    testing::Types<OrderConstant<4>, OrderConstant<5>, OrderConstant<64>>;
