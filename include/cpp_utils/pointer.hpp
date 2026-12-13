#pragma once
#include <concepts>
#include <memory>
#include <utility>
namespace cpp_utils
{
    template < typename NullChecker, typename PointerBaseType >
    concept null_pointer_checker_for = requires( PointerBaseType* const ptr ) {
        { NullChecker{}( ptr ) } noexcept -> std::convertible_to< bool >;
    };
    template < typename T, null_pointer_checker_for< T > NullChecker >
    class raw_pointer_wrapper final
    {
      private:
        T* ptr_{};
      public:
        using value_type = T*;
        [[nodiscard]] constexpr auto get() const noexcept
        {
            return ptr_;
        }
        [[nodiscard]] constexpr operator value_type() const noexcept
        {
            return ptr_;
        }
        constexpr auto operator=( const raw_pointer_wrapper< T, NullChecker >& ) noexcept
          -> raw_pointer_wrapper< T, NullChecker >& = default;
        constexpr auto operator=( raw_pointer_wrapper< T, NullChecker >&& ) noexcept
          -> raw_pointer_wrapper< T, NullChecker >& = default;
        constexpr raw_pointer_wrapper() noexcept = default;
        constexpr raw_pointer_wrapper( const value_type ptr ) noexcept
          : ptr_{ ptr }
        { }
        constexpr raw_pointer_wrapper( const raw_pointer_wrapper< T, NullChecker >& ) noexcept = default;
        constexpr raw_pointer_wrapper( raw_pointer_wrapper< T, NullChecker >&& ) noexcept      = default;
        ~raw_pointer_wrapper() noexcept                                                        = default;
    };
    namespace details_
    {
        template < typename T, null_pointer_checker_for< T > NullChecker, typename Deleter >
        struct unique_ptr_ex_deleter final
        {
            using pointer = raw_pointer_wrapper< T, NullChecker >;
            [[no_unique_address]] Deleter deleter;
            constexpr auto operator()( pointer p ) noexcept( noexcept( deleter( p.get() ) ) )
            {
                deleter( p.get() );
            }
            constexpr auto operator=( const unique_ptr_ex_deleter< T, NullChecker, Deleter >& )
              -> unique_ptr_ex_deleter< T, NullChecker, Deleter >& = default;
            constexpr auto operator=( unique_ptr_ex_deleter< T, NullChecker, Deleter >&& ) noexcept
              -> unique_ptr_ex_deleter< T, NullChecker, Deleter >& = default;
            constexpr unique_ptr_ex_deleter()                                                  = default;
            constexpr unique_ptr_ex_deleter( const Deleter& d )
              : deleter{ d }
            { }
            constexpr unique_ptr_ex_deleter( Deleter&& d ) noexcept
              : deleter{ std::move( d ) }
            { }
            constexpr unique_ptr_ex_deleter( const unique_ptr_ex_deleter< T, NullChecker, Deleter >& ) = default;
            constexpr unique_ptr_ex_deleter( unique_ptr_ex_deleter< T, NullChecker, Deleter >&& )      = default;
            ~unique_ptr_ex_deleter()                                                                   = default;
        };
    }
    template < typename T, null_pointer_checker_for< T > NullChecker, typename Deleter >
        requires requires( Deleter d, T* p ) { d( p ); }
    using unique_ptr_ex = std::unique_ptr< T, details_::unique_ptr_ex_deleter< T, NullChecker, Deleter > >;
}
