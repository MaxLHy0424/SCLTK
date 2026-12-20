#pragma once
#include <utility>
#include "windows_impl.hpp"
namespace cpp_utils
{
#if defined( _WIN32 ) || defined( _WIN64 )
    class console final
    {
      public:
        HWND window_handle{ GetConsoleWindow() };
        HANDLE std_input_handle{ GetStdHandle( STD_INPUT_HANDLE ) };
        auto&& set_charset( this auto&& self, const UINT charset_id ) noexcept
        {
            SetConsoleOutputCP( charset_id );
            SetConsoleCP( charset_id );
            return std::forward< decltype( self ) >( self );
        }
    };
#else
# error "must be compiled on the windows os"
#endif
}