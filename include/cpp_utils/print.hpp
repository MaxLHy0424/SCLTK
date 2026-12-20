#pragma once
import std;
namespace cpp_utils
{
    inline auto print_without_formatting( const std::string_view out ) noexcept
    {
        std::cout.write( out.data(), static_cast< std::streamsize >( out.size() ) );
    }
}
