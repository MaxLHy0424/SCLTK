#pragma once
#include <windows.h>
#include <ntdef.h>
#ifdef CPP_UTILS_WINDOWS_IMPL_NT0600_FIX
# include <shlwapi.h>
#endif
#include <tlhelp32.h>
#include <winternl.h>
#include <bit>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cwchar>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include "pointer.hpp"
namespace cpp_utils
{
#if defined( _WIN32 ) || defined( _WIN64 )
    namespace mouse
    {
        inline constexpr DWORD click{ 0x0000 };
        inline constexpr DWORD move{ MOUSE_MOVED };
    }
    namespace console_text
    {
        inline constexpr WORD foreground_red{ FOREGROUND_RED };
        inline constexpr WORD foreground_green{ FOREGROUND_GREEN };
        inline constexpr WORD foreground_blue{ FOREGROUND_BLUE };
        inline constexpr WORD foreground_white{ FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE };
        inline constexpr WORD foreground_intensity{ FOREGROUND_INTENSITY };
    }
    namespace service_flag
    {
        inline constexpr DWORD auto_start{ SERVICE_AUTO_START };
        inline constexpr DWORD disabled_start{ SERVICE_DISABLED };
    }
    namespace registry_flag
    {
        inline constexpr DWORD dword_type{ REG_DWORD };
        inline constexpr DWORD with_redirect{ 0 };
        inline constexpr DWORD without_redirect{ KEY_WOW64_64KEY };
    }
    [[nodiscard]] inline auto to_string( const std::wstring_view str, const UINT charset ) -> std::optional< std::string >
    {
        if ( str.empty() || str.size() > static_cast< std::size_t >( std::numeric_limits< int >::max() ) ) [[unlikely]] {
            return std::nullopt;
        }
        const auto str_len{ static_cast< int >( str.size() ) };
        const auto flags{ static_cast< DWORD >( charset == CP_UTF8 ? WC_ERR_INVALID_CHARS : 0 ) };
        const auto size_needed{ WideCharToMultiByte( charset, flags, str.data(), str_len, nullptr, 0, nullptr, nullptr ) };
        if ( size_needed <= 0 ) [[unlikely]] {
            return std::nullopt;
        }
        std::string result( static_cast< std::size_t >( size_needed ), '\0' );
        if ( WideCharToMultiByte( charset, flags, str.data(), str_len, result.data(), size_needed, nullptr, nullptr ) != size_needed )
          [[unlikely]]
        {
            return std::nullopt;
        }
        return result;
    }
    [[nodiscard]] inline auto to_wstring( const std::string_view str, const UINT charset ) -> std::optional< std::wstring >
    {
        if ( str.empty() || str.size() > static_cast< std::size_t >( std::numeric_limits< int >::max() ) ) [[unlikely]] {
            return std::nullopt;
        }
        const auto str_len{ static_cast< int >( str.size() ) };
        const auto flags{ static_cast< DWORD >( charset == CP_UTF8 ? MB_ERR_INVALID_CHARS : 0 ) };
        const auto size_needed{ MultiByteToWideChar( charset, flags, str.data(), str_len, nullptr, 0 ) };
        if ( size_needed <= 0 ) [[unlikely]] {
            return std::nullopt;
        }
        std::wstring result( static_cast< std::size_t >( size_needed ), L'\0' );
        if ( !MultiByteToWideChar( charset, flags, str.data(), str_len, result.data(), size_needed ) ) [[unlikely]] {
            return std::nullopt;
        }
        return result;
    }
    namespace details_
    {
        struct handle_closer final
        {
            static auto operator()( const HANDLE h ) noexcept
            {
                CloseHandle( h );
            }
        };
        struct null_legacy_handle_checker final
        {
            static auto operator()( const HANDLE h ) noexcept
            {
                return h == INVALID_HANDLE_VALUE;
            }
        };
        struct sc_handle_closer final
        {
            static auto operator()( const SC_HANDLE h ) noexcept
            {
                CloseServiceHandle( h );
            }
        };
        struct reg_key_handle_closer final
        {
            static auto operator()( const HKEY h ) noexcept
            {
                RegCloseKey( h );
            }
        };
    }
    using scoped_handle = std::unique_ptr< std::remove_pointer_t< HANDLE >, details_::handle_closer >;
    using scoped_legacy_handle
      = unique_ptr_ex< std::remove_pointer_t< HANDLE >, details_::null_legacy_handle_checker, details_::handle_closer >;
    using scoped_sc_handle      = std::unique_ptr< std::remove_pointer_t< SC_HANDLE >, details_::sc_handle_closer >;
    using scoped_reg_key_handle = std::unique_ptr< std::remove_pointer_t< HKEY >, details_::reg_key_handle_closer >;
    [[nodiscard]] inline auto set_privilege( const HANDLE proc, const wchar_t* const privilege, const bool is_enabled ) noexcept
    {
        scoped_handle token;
        if ( !OpenProcessToken( proc, TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, std::out_ptr( token ) ) ) [[unlikely]] {
            return GetLastError();
        }
        LUID local_uid [[indeterminate]];
        if ( !LookupPrivilegeValueW( nullptr, privilege, &local_uid ) ) [[unlikely]] {
            return GetLastError();
        }
        TOKEN_PRIVILEGES tp [[indeterminate]];
        tp.PrivilegeCount             = 1;
        tp.Privileges[ 0 ].Luid       = local_uid;
        tp.Privileges[ 0 ].Attributes = is_enabled ? SE_PRIVILEGE_ENABLED : 0;
        if ( !AdjustTokenPrivileges( token.get(), FALSE, &tp, sizeof( TOKEN_PRIVILEGES ), nullptr, nullptr ) ) [[unlikely]] {
            return GetLastError();
        }
        return static_cast< DWORD >( ERROR_SUCCESS );
    }
    class process_snapshot final
    {
      private:
        using nt_open_process_t_      = NTSTATUS( NTAPI* )( PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, PCLIENT_ID );
        using nt_terminate_process_t_ = NTSTATUS( NTAPI* )( HANDLE, NTSTATUS );
        using nt_suspend_process_t_   = NTSTATUS( NTAPI* )( HANDLE );
        nt_open_process_t_ nt_open_process_{ nullptr };
        nt_terminate_process_t_ nt_terminate_process_{ nullptr };
        nt_suspend_process_t_ nt_suspend_process_{ nullptr };
        scoped_legacy_handle snapshot_{};
      public:
        [[nodiscard]] auto valid() const noexcept
        {
            return nt_terminate_process_ != nullptr && nt_suspend_process_ != nullptr && nt_open_process_ != nullptr;
        }
        [[nodiscard]] auto refresh() noexcept
        {
            const auto new_snapshot{ CreateToolhelp32Snapshot( TH32CS_SNAPPROCESS, 0 ) };
            if ( new_snapshot == INVALID_HANDLE_VALUE ) [[unlikely]] {
                return false;
            }
            snapshot_.reset( new_snapshot );
            return true;
        }
        [[nodiscard]] auto open_process( const DWORD pid, const ACCESS_MASK desired_access ) const noexcept
        {
            CLIENT_ID client_id{ .UniqueProcess{ reinterpret_cast< HANDLE >( pid ) }, .UniqueThread{ nullptr } };
            OBJECT_ATTRIBUTES obj_attrs{
              .Length{ sizeof( OBJECT_ATTRIBUTES ) },
              .RootDirectory{ nullptr },
              .ObjectName{ nullptr },
              .Attributes{ OBJ_CASE_INSENSITIVE },
              .SecurityDescriptor{ nullptr },
              .SecurityQualityOfService{ nullptr } };
            scoped_handle proc_handle{};
            nt_open_process_( std::out_ptr( proc_handle ), desired_access, &obj_attrs, &client_id );
            return proc_handle;
        }
        template < typename F >
            requires requires( F&& f, const PROCESSENTRY32W& proc_entry ) {
                { f( proc_entry ) } -> std::convertible_to< bool >;
            }
        [[nodiscard]] auto iterate( F&& func ) const noexcept
        {
            const auto snapshot_value{ snapshot_.get() };
            if ( snapshot_value == INVALID_HANDLE_VALUE ) [[unlikely]] {
                return false;
            }
            PROCESSENTRY32W proc_entry [[indeterminate]];
            proc_entry.dwSize = sizeof( PROCESSENTRY32W );
            if ( !Process32FirstW( snapshot_value, &proc_entry ) ) [[unlikely]] {
                return false;
            }
            auto result{ true };
            do {
                result &= !!func( std::as_const( proc_entry ) );
            } while ( Process32NextW( snapshot_value, &proc_entry ) );
            return result;
        }
        [[nodiscard]] auto terminate_by_handle( const HANDLE h ) const noexcept
        {
            return NT_SUCCESS( nt_terminate_process_( h, 0 ) );
        }
        [[nodiscard]] auto terminate_by_pid( const DWORD pid ) const noexcept
        {
            const auto proc_handle{ open_process( pid, PROCESS_TERMINATE ) };
            if ( proc_handle == nullptr ) [[unlikely]] {
                return false;
            }
            return terminate_by_handle( proc_handle.get() );
        }
        [[nodiscard]] auto terminate_by_name( const std::wstring_view name ) const noexcept
        {
            return iterate( [ & ]( const PROCESSENTRY32W& proc_entry ) noexcept
            {
                if ( _wcsicmp( proc_entry.szExeFile, name.data() ) == 0 ) {
                    return terminate_by_pid( proc_entry.th32ProcessID );
                }
                return true;
            } );
        }
        [[nodiscard]] auto suspend_by_handle( const HANDLE h ) const noexcept
        {
            return NT_SUCCESS( nt_suspend_process_( h ) );
        }
        auto operator=( const process_snapshot& ) -> process_snapshot& = delete;
        auto operator=( process_snapshot&& ) -> process_snapshot&      = delete;
        process_snapshot() noexcept
        {
            const auto ntdll_handle{ GetModuleHandleW( L"ntdll.dll" ) };
            nt_open_process_ = std::bit_cast< nt_open_process_t_ >( GetProcAddress( ntdll_handle, "NtOpenProcess" ) );
            nt_terminate_process_
              = std::bit_cast< nt_terminate_process_t_ >( GetProcAddress( ntdll_handle, "NtTerminateProcess" ) );
            nt_suspend_process_ = std::bit_cast< nt_suspend_process_t_ >( GetProcAddress( ntdll_handle, "NtSuspendProcess" ) );
        }
        process_snapshot( const process_snapshot& ) = delete;
        process_snapshot( process_snapshot&& )      = delete;
        ~process_snapshot()                         = default;
    };
    class registry_manager final
    {
      private:
        HKEY hive_{ nullptr };
        DWORD view_flags_{ 0 };
        scoped_reg_key_handle main_key_{};
      public:
        [[nodiscard]] auto valid() const noexcept
        {
            return main_key_ != nullptr;
        }
        [[nodiscard]] auto refresh() noexcept
        {
            scoped_reg_key_handle new_key;
            if ( const auto result{ RegOpenKeyExW(
                   hive_, nullptr, 0, KEY_WRITE | KEY_ENUMERATE_SUB_KEYS | KEY_QUERY_VALUE | view_flags_, std::out_ptr( new_key ) ) };
                 result != ERROR_SUCCESS ) [[unlikely]]
            {
                return false;
            }
            main_key_ = std::move( new_key );
            return true;
        }
        [[nodiscard]] auto create_value(
          const std::wstring_view sub_key, const std::wstring_view value_name, const DWORD type, const BYTE* const data,
          const DWORD data_size ) const noexcept -> DWORD
        {
            if ( !valid() ) [[unlikely]] {
                return ERROR_INVALID_HANDLE;
            }
            scoped_reg_key_handle key_handle;
            if ( const auto result{ RegCreateKeyExW(
                   main_key_.get(), sub_key.data(), 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr,
                   std::out_ptr( key_handle ), nullptr ) };
                 result != ERROR_SUCCESS ) [[unlikely]]
            {
                return result;
            }
            return RegSetValueExW( key_handle.get(), value_name.data(), 0, type, data, data_size );
        }
        [[nodiscard]] auto delete_value( const std::wstring_view sub_key, const std::wstring_view value_name ) const noexcept -> DWORD
        {
            if ( !valid() ) [[unlikely]] {
                return ERROR_INVALID_HANDLE;
            }
            scoped_reg_key_handle key_handle;
            if ( const auto result{ RegOpenKeyExW( main_key_.get(), sub_key.data(), 0, KEY_SET_VALUE, std::out_ptr( key_handle ) ) };
                 result != ERROR_SUCCESS ) [[unlikely]]
            {
                return result;
            }
            return RegDeleteValueW( key_handle.get(), value_name.data() );
        }
        [[nodiscard]] auto delete_tree( const std::wstring_view sub_key ) const noexcept -> DWORD
        {
            if ( !valid() ) [[unlikely]] {
                return ERROR_INVALID_HANDLE;
            }
# ifdef CPP_UTILS_WINDOWS_IMPL_NT0600_FIX
            return static_cast< LONG >( SHDeleteKeyW( main_key_.get(), sub_key.data() ) );
# else
            return RegDeleteTreeW( main_key_.get(), sub_key.data() );
# endif
        }
        auto operator=( const registry_manager& ) -> registry_manager& = delete;
        auto operator=( registry_manager&& ) -> registry_manager&      = delete;
        registry_manager( const HKEY hive, const DWORD view_flags = registry_flag::with_redirect ) noexcept
          : hive_{ hive }
          , view_flags_{ view_flags }
        {
            ( void ) refresh();
        }
        registry_manager( const registry_manager& ) = delete;
        registry_manager( registry_manager&& )      = delete;
        ~registry_manager()                         = default;
    };
    class service_manager final
    {
      private:
        scoped_sc_handle scm_{};
        template < typename F >
        [[nodiscard]] static auto for_each_dependency( const wchar_t* deps, F&& func ) noexcept
        {
            DWORD result{ ERROR_SUCCESS };
            auto current{ deps };
            while ( *current != L'\0' ) [[likely]] {
                if ( const auto r{ func( current ) }; r != ERROR_SUCCESS && result == ERROR_SUCCESS ) [[unlikely]] {
                    result = r;
                }
                current += std::wcslen( current ) + 1;
            }
            return result;
        }
        template < typename F >
        [[nodiscard]] static auto with_service_dependencies( const SC_HANDLE service, F&& func ) noexcept
        {
            DWORD bytes_needed{ 0 };
            if ( QueryServiceConfigW( service, nullptr, 0, &bytes_needed ) || GetLastError() != ERROR_INSUFFICIENT_BUFFER )
              [[unlikely]]
            {
                return GetLastError();
            }
            const auto buffer{ std::make_unique_for_overwrite< BYTE[] >( bytes_needed ) };
            const auto config{ reinterpret_cast< LPQUERY_SERVICE_CONFIGW >( buffer.get() ) };
            if ( !QueryServiceConfigW( service, config, bytes_needed, &bytes_needed ) ) [[unlikely]] {
                return GetLastError();
            }
            if ( config->lpDependencies && *config->lpDependencies != L'\0' ) {
                return func( config->lpDependencies );
            }
            return static_cast< DWORD >( ERROR_SUCCESS );
        }
      public:
        [[nodiscard]] auto valid() const noexcept
        {
            return scm_ != nullptr;
        }
        [[nodiscard]] auto refresh() noexcept
        {
            const auto new_scm{ OpenSCManagerW( nullptr, nullptr, SC_MANAGER_CONNECT | SC_MANAGER_ENUMERATE_SERVICE ) };
            if ( new_scm == nullptr ) [[unlikely]] {
                return false;
            }
            scm_.reset( new_scm );
            return true;
        }
        [[nodiscard]] auto open_service( const std::wstring_view name, const DWORD desired_access ) const noexcept
        {
            if ( scm_ == nullptr ) [[unlikely]] {
                SetLastError( ERROR_INVALID_HANDLE );
                return scoped_sc_handle{};
            }
            return scoped_sc_handle{ OpenServiceW( scm_.get(), name.data(), desired_access ) };
        }
        [[nodiscard]] auto start_by_handle( const SC_HANDLE service ) const noexcept -> DWORD
        {
            if ( !valid() ) [[unlikely]] {
                return ERROR_INVALID_HANDLE;
            }
            const auto result{ with_service_dependencies( service, [ & ]( const wchar_t* deps ) noexcept -> DWORD
            {
                return for_each_dependency( deps, [ & ]( const wchar_t* dep_name ) noexcept -> DWORD
                {
                    if ( *dep_name == L'@' ) [[unlikely]] {
                        return ERROR_SUCCESS;
                    }
                    const auto dep_service{ open_service( dep_name, SERVICE_START | SERVICE_QUERY_STATUS | SERVICE_QUERY_CONFIG ) };
                    if ( dep_service == nullptr ) [[unlikely]] {
                        return ERROR_SUCCESS;
                    }
                    SERVICE_STATUS status [[indeterminate]];
                    if ( QueryServiceStatus( dep_service.get(), &status )
                         && ( status.dwCurrentState == SERVICE_RUNNING || status.dwCurrentState == SERVICE_START_PENDING ) )
                    {
                        return ERROR_SUCCESS;
                    }
                    return start_by_handle( dep_service.get() );
                } );
            } ) };
            if ( result != ERROR_SUCCESS ) [[unlikely]] {
                return result;
            }
            if ( !StartServiceW( service, 0, nullptr ) ) [[unlikely]] {
                if ( const auto err{ GetLastError() }; err != ERROR_SERVICE_ALREADY_RUNNING ) [[unlikely]] {
                    return err;
                }
            }
            return ERROR_SUCCESS;
        }
        [[nodiscard]] auto start_by_name( const std::wstring_view name ) const noexcept -> DWORD
        {
            const auto service{ open_service( name, SERVICE_START | SERVICE_QUERY_STATUS | SERVICE_QUERY_CONFIG ) };
            if ( service == nullptr ) [[unlikely]] {
                return GetLastError();
            }
            return start_by_handle( service.get() );
        }
        [[nodiscard]] auto stop_by_handle( const SC_HANDLE service ) const noexcept -> DWORD
        {
            if ( !valid() ) [[unlikely]] {
                return ERROR_INVALID_HANDLE;
            }
            auto result{ with_service_dependencies( service, [ & ]( const wchar_t* deps ) noexcept
            {
                return for_each_dependency( deps, [ & ]( const wchar_t* dep_name ) noexcept
                {
                    const auto dep_service{ open_service( dep_name, SERVICE_STOP | SERVICE_QUERY_STATUS | SERVICE_QUERY_CONFIG ) };
                    if ( dep_service == nullptr ) [[unlikely]] {
                        return static_cast< DWORD >( ERROR_SUCCESS );
                    }
                    return stop_by_handle( dep_service.get() );
                } );
            } ) };
            SERVICE_STATUS status [[indeterminate]];
            if ( ControlService( service, SERVICE_CONTROL_STOP, &status ) ) [[likely]] {
                using namespace std::chrono_literals;
                bool query_ok{ true };
                while ( query_ok && status.dwCurrentState == SERVICE_STOP_PENDING ) {
                    query_ok = QueryServiceStatus( service, &status );
                    std::this_thread::sleep_for( 50ms );
                }
                if ( !query_ok || status.dwCurrentState != SERVICE_STOPPED ) [[unlikely]] {
                    result = ERROR_SERVICE_REQUEST_TIMEOUT;
                }
            } else if ( const auto err{ GetLastError() }; err != ERROR_SERVICE_NOT_ACTIVE ) [[unlikely]] {
                result = err;
            }
            return result;
        }
        [[nodiscard]] auto stop_by_name( const std::wstring_view name ) const noexcept -> DWORD
        {
            const auto service{ open_service( name, SERVICE_STOP | SERVICE_QUERY_STATUS | SERVICE_QUERY_CONFIG ) };
            if ( service == nullptr ) [[unlikely]] {
                return GetLastError();
            }
            return stop_by_handle( service.get() );
        }
        [[nodiscard]] auto set_start_type_by_handle( const SC_HANDLE service, const DWORD start_type ) const noexcept -> DWORD
        {
            if ( !ChangeServiceConfigW(
                   service, SERVICE_NO_CHANGE, start_type, SERVICE_NO_CHANGE, nullptr, nullptr, nullptr, nullptr, nullptr,
                   nullptr, nullptr ) ) [[unlikely]]
            {
                return GetLastError();
            }
            return static_cast< DWORD >( ERROR_SUCCESS );
        }
        [[nodiscard]] auto set_start_type_by_name( const std::wstring_view name, const DWORD start_type ) const noexcept -> DWORD
        {
            const auto service{ open_service( name, SERVICE_CHANGE_CONFIG ) };
            if ( service == nullptr ) [[unlikely]] {
                return GetLastError();
            }
            return set_start_type_by_handle( service.get(), start_type );
        }
        auto operator=( const service_manager& ) -> service_manager& = delete;
        auto operator=( service_manager&& ) -> service_manager&      = delete;
        service_manager() noexcept
        {
            ( void ) refresh();
        }
        service_manager( const service_manager& ) = delete;
        service_manager( service_manager&& )      = delete;
        ~service_manager()                        = default;
    };
#else
# error "must be compiled on the windows os"
#endif
}