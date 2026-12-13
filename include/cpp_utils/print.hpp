#pragma once
#include <cstdio>
#include <string_view>
namespace cpp_utils
{
    inline auto print_without_formatting( const std::string_view out ) noexcept
    {
        fwrite( out.data(), sizeof( std::string_view::value_type ), out.size(), stdout );
    }
}
