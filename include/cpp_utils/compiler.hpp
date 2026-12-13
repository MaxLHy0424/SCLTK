#pragma once
namespace cpp_utils
{
#ifndef NDEBUG
    inline constexpr auto is_debugging_build{ true };
#else
    inline constexpr auto is_debugging_build{ false };
#endif
}