#define WINVER       0x0601
#define _WIN32_WINNT 0x0601
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOCOMM
#define NOSOUND
#define NORPC
#include <cpp_utils/const_string.hpp>
#include <cpp_utils/meta.hpp>
#include <cpp_utils/windows_console.hpp>
#include <initguid.h>
#include <setupapi.h>
#include <wincrypt.h>
//
#include <cfgmgr32.h>
#include <winsock2.h>
#include <atomic>
#include <cstring>
#include <fstream>
#include <inplace_vector>
#include <random>
#include <ranges>
#include "../meta/info.h"
using namespace std::chrono_literals;
using namespace std::string_view_literals;
using namespace cpp_utils::const_string_literals;
DEFINE_GUID( GUID_DEVCLASS_NET, 0x4d36e972, 0xe325, 0x11ce, 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 );
namespace scltk
{
    using ui_func_args_type = cpp_utils::console_ui::func_args;
    constexpr SHORT console_width{ 50 };
    constexpr SHORT console_height{ 25 };
    constexpr UINT charset_id{ 936 };
    constexpr auto func_back{ cpp_utils::console_ui::func_back };
    constexpr auto func_exit{ cpp_utils::console_ui::func_exit };
    template < cpp_utils::const_string Title, std::size_t NewLineCount >
    constexpr auto make_title_text{ cpp_utils::concat_const_string(
      cpp_utils::make_repeated_const_string< ' ', ( static_cast< std::size_t >( console_width ) - Title.size() + 1 ) / 2 >(),
      Title, cpp_utils::make_repeated_const_string< '\n', NewLineCount >() ) };
    template < cpp_utils::const_string Text >
    constexpr auto make_item_text{ cpp_utils::concat_const_string( " > "_cs, Text, " "_cs ) };
    const cpp_utils::console con;
    cpp_utils::process_snapshot proc_snapshot;
    cpp_utils::service_manager serv_manager;
    cpp_utils::registry_manager hklm_registry{ HKEY_LOCAL_MACHINE, cpp_utils::registry_flag::without_redirect };
    cpp_utils::registry_manager hkcu_registry{ HKEY_CURRENT_USER, cpp_utils::registry_flag::without_redirect };
    constexpr auto quit() noexcept
    {
        return func_exit;
    }
    auto enable_privileges() noexcept
    {
        for ( const auto current_process{ GetCurrentProcess() };
              const auto privilege : { L"" SE_DEBUG_NAME, L"" SE_SHUTDOWN_NAME } )
        {
            ( void ) cpp_utils::set_privilege( current_process, privilege, true );
        }
    }
    auto generate_window_title()
    {
        static constexpr auto chars_dict{ cpp_utils::invoke_to_array< [] static constexpr
        {
            std::vector< wchar_t > dict;
            for ( auto ch{ L'A' }; ch <= L'Z'; ++ch ) {
                dict.emplace_back( ch );
            }
            for ( auto ch{ L'a' }; ch <= L'z'; ++ch ) {
                dict.emplace_back( ch );
            }
            for ( auto ch{ L'0' }; ch <= L'9'; ++ch ) {
                dict.emplace_back( ch );
            }
            dict.append_range( LR"(`~!@#$%^&*+-_=()[]{}/\|;:'",.<>?)"sv );
            return dict;
        } >() };
        constexpr auto title_length{ 32uz };
        std::array< wchar_t, title_length + 1 > title [[indeterminate]];
        std::mt19937_64 gen{ std::random_device{}() };
        std::uniform_int_distribution< std::size_t > dist{ 0uz, chars_dict.size() - 1uz };
        for ( auto i{ 0uz }; i < title_length; ++i ) {
            title.data()[ i ] = chars_dict.data()[ dist( gen ) ];
        }
        title.back() = L'\0';
        return title;
    }
    namespace details_
    {
        constexpr auto is_capital_case( const wchar_t ch ) noexcept
        {
            return ch >= L'A' && ch <= L'Z';
        };
        constexpr auto is_lower_case( const wchar_t ch ) noexcept
        {
            return ch >= L'a' && ch <= L'z';
        };
        constexpr auto is_letter( const wchar_t ch ) noexcept
        {
            return is_capital_case( ch ) || is_lower_case( ch );
        };
        constexpr auto is_number( const wchar_t ch ) noexcept
        {
            return ch >= L'0' && ch <= L'9';
        };
        template < cpp_utils::character CharT, typename... Args >
            requires(
              ( std::same_as< std::decay_t< Args >, std::basic_string< CharT > >
                || std::same_as< std::decay_t< Args >, std::basic_string_view< CharT > > )
              && ... )
        auto concat_string( Args&&... strings )
        {
            std::basic_string< CharT > result;
            result.reserve( ( std::forward< Args >( strings ).size() + ... ) );
            ( result.append( std::forward< Args >( strings ) ), ... );
            return result;
        }
        template < cpp_utils::const_wstring... Items >
        using make_const_wstring_list_t = cpp_utils::type_list< std::constant_wrapper< Items >... >;
        using win32_file_path_buffer_t  = std::array< wchar_t, MAX_PATH >;
        using scoped_cert_store = std::unique_ptr< std::remove_pointer_t< HCERTSTORE >, decltype( []( const HCERTSTORE h ) static noexcept
        {
            CertCloseStore( h, 0 );
        } ) >;
        using scoped_cert_context
          = std::unique_ptr< std::remove_pointer_t< PCCERT_CONTEXT >, decltype( []( const PCCERT_CONTEXT h ) static noexcept
        {
            CertFreeCertificateContext( h );
        } ) >;
        using scoped_cert_msg = std::unique_ptr< std::remove_pointer_t< HCRYPTMSG >, decltype( []( const HCRYPTMSG h ) static noexcept
        {
            CryptMsgClose( h );
        } ) >;
        auto remove_directory( const std::wstring_view path ) -> bool
        {
            WIN32_FIND_DATAW find_data [[indeterminate]];
            const cpp_utils::scoped_legacy_handle find{
              FindFirstFileW( concat_string< wchar_t >( path, L"\\*"sv ).c_str(), &find_data ) };
            if ( find.get() == INVALID_HANDLE_VALUE ) {
                return RemoveDirectoryW( path.data() ) != FALSE;
            }
            do {
                if ( wcscmp( find_data.cFileName, L"." ) == 0 || wcscmp( find_data.cFileName, L".." ) == 0 ) {
                    continue;
                }
                const auto full_path{ concat_string< wchar_t >( path, L"\\"sv, std::wstring_view{ find_data.cFileName } ) };
                if ( find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) {
                    if ( !remove_directory( full_path ) ) {
                        return false;
                    }
                } else {
                    SetFileAttributesW( full_path.c_str(), FILE_ATTRIBUTE_NORMAL );
                    if ( !DeleteFileW( full_path.c_str() ) ) {
                        return false;
                    }
                }
            } while ( FindNextFileW( find.get(), &find_data ) );
            return RemoveDirectoryW( path.data() ) != 0;
        }
        auto get_proc_path( const cpp_utils::scoped_handle& proc_handle ) noexcept
          -> std::optional< std::pair< win32_file_path_buffer_t, DWORD > >
        {
            std::pair< win32_file_path_buffer_t, DWORD > result [[indeterminate]];
            auto& [ buffer, size ]{ result };
            size = MAX_PATH;
            if ( !QueryFullProcessImageNameW( proc_handle.get(), 0, buffer.data(), &size ) ) [[unlikely]] {
                return std::nullopt;
            }
            return result;
        }
        auto get_sign_name( const win32_file_path_buffer_t& path ) -> std::optional< std::wstring >
        {
            scoped_cert_store cert_store{};
            scoped_cert_msg cert_msg{};
            DWORD encoding{ 0 };
            DWORD content_type{ 0 };
            DWORD format_type{ 0 };
            if ( !CryptQueryObject(
                   CERT_QUERY_OBJECT_FILE, path.data(), CERT_QUERY_CONTENT_FLAG_PKCS7_SIGNED_EMBED, CERT_QUERY_FORMAT_FLAG_BINARY,
                   0, &encoding, &content_type, &format_type, std::out_ptr( cert_store ), std::out_ptr( cert_msg ), nullptr )
                 || cert_store == nullptr || cert_msg == nullptr ) [[unlikely]]
            {
                return std::nullopt;
            }
            DWORD signer_info_size{ 0 };
            if ( !CryptMsgGetParam( cert_msg.get(), CMSG_SIGNER_INFO_PARAM, 0, nullptr, &signer_info_size )
                 || signer_info_size < sizeof( CMSG_SIGNER_INFO ) ) [[unlikely]]
            {
                return std::nullopt;
            }
            const auto signer_info_buffer{
              std::make_unique_for_overwrite< BYTE[] >( static_cast< std::size_t >( signer_info_size ) ) };
            if ( !CryptMsgGetParam( cert_msg.get(), CMSG_SIGNER_INFO_PARAM, 0, signer_info_buffer.get(), &signer_info_size ) )
              [[unlikely]]
            {
                return std::nullopt;
            }
            const auto& signer_info{ *reinterpret_cast< const CMSG_SIGNER_INFO* >( signer_info_buffer.get() ) };
            CERT_ID cert_id{};
            cert_id.dwIdChoice                      = CERT_ID_ISSUER_SERIAL_NUMBER;
            cert_id.IssuerSerialNumber.Issuer       = signer_info.Issuer;
            cert_id.IssuerSerialNumber.SerialNumber = signer_info.SerialNumber;
            const scoped_cert_context cert_context{
              CertFindCertificateInStore( cert_store.get(), encoding, 0, CERT_FIND_CERT_ID, &cert_id, nullptr ) };
            if ( cert_context == nullptr ) [[unlikely]] {
                return std::nullopt;
            }
            const auto name_len{ CertGetNameStringW( cert_context.get(), CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr, nullptr, 0 ) };
            if ( name_len < 2 ) [[unlikely]] {
                return std::nullopt;
            }
            std::wstring name_buf( static_cast< std::size_t >( name_len - 1 ), L'\0' );
            CertGetNameStringW( cert_context.get(), CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr, name_buf.data(), name_len );
            return name_buf;
        }
        auto is_cbms_daemon( const PROCESSENTRY32W& proc_entry ) noexcept
        {
            constexpr auto extension_name_size{ L".exe"sv.size() };
            constexpr auto is_number_or_letter{ []( const wchar_t ch ) static noexcept
            {
                return is_letter( ch ) || is_number( ch );
            } };
            const auto file_main_name_size{
              static_cast< std::size_t >( std::wcslen( proc_entry.szExeFile ) - extension_name_size ) };
            if ( ( file_main_name_size != 6uz && file_main_name_size != 7uz )
                 || !std::ranges::all_of( std::wstring_view{ proc_entry.szExeFile, file_main_name_size }, is_number_or_letter ) )
            {
                return false;
            }
            const auto proc_handle{ proc_snapshot.open_process( proc_entry.th32ProcessID, PROCESS_QUERY_LIMITED_INFORMATION ) };
            if ( proc_handle == nullptr ) [[unlikely]] {
                return false;
            }
            const auto _{ get_proc_path( proc_handle ) };
            if ( !_.has_value() ) [[unlikely]] {
                return false;
            }
            const auto& [ proc_path_buffer, proc_path_size ]{ _.value() };
            std::wstring_view proc_path_view{ proc_path_buffer.data(), proc_path_size };
            if ( file_main_name_size == 7uz && proc_path_size > LR"(C:\_\a123456\a1b2c3d.exe)"sv.size() ) {
                proc_path_view.remove_suffix( 1uz + 7uz + extension_name_size );
                if ( const auto parent_directory{ proc_path_view.subview( proc_path_view.size() - ( 1uz + 1uz + 6uz ) ) };
                     parent_directory.data()[ 0 ] == L'\\' && is_letter( parent_directory.data()[ 1 ] )
                     && std::ranges::all_of( parent_directory.subview( 2 ), is_number ) )
                {
                    return true;
                }
            }
            if ( file_main_name_size == 6uz && proc_path_size > LR"(C:\_\tool\CBCS\yesok_CBCS\a1b2c3.exe)"sv.size() ) {
                proc_path_view.remove_suffix( 1uz + 6uz + extension_name_size );
                if ( proc_path_view.ends_with( LR"(\tool\CBCS\yesok_CBCS)"sv ) ) {
                    return true;
                }
            }
            return false;
        }
        auto is_jfglzs_daemon( const PROCESSENTRY32W& proc_entry ) noexcept
        {
            constexpr auto extension_name_size{ L".exe"sv.size() };
            const std::wstring_view proc_name{ proc_entry.szExeFile };
            if ( proc_name == L"zmserv.exe"sv || proc_name == L"syszm.exe"sv ) {
                return false;
            }
            if ( const auto main_name_size{ proc_name.size() - extension_name_size };
                 main_name_size != 3uz && main_name_size != 5uz && main_name_size != 7uz && main_name_size != 10uz )
            {
                return false;
            }
            if ( !std::ranges::all_of( proc_name.subview( 0uz, proc_name.size() - extension_name_size ), is_lower_case ) ) {
                return false;
            }
            const auto proc_handle{ proc_snapshot.open_process( proc_entry.th32ProcessID, PROCESS_QUERY_LIMITED_INFORMATION ) };
            if ( proc_handle == nullptr ) [[unlikely]] {
                return false;
            }
            const auto _{ get_proc_path( proc_handle ) };
            if ( !_.has_value() ) [[unlikely]] {
                return false;
            }
            const auto& [ proc_path_buffer, proc_path_size ]{ _.value() };
            std::wstring_view proc_path_view{ proc_path_buffer.data(), proc_path_size };
            if ( proc_path_view.starts_with( LR"(C:\Program Files\)"sv ) ) {
                proc_path_view.remove_prefix( LR"(C:\Program Files\)"sv.size() );
                if ( proc_path_view.size() < proc_name.size() + 1uz ) {
                    return false;
                }
                proc_path_view.remove_suffix( proc_name.size() + 1uz );
                if ( proc_path_view.size() != 3uz && proc_path_view.size() != 4uz ) {
                    return false;
                }
                if ( !proc_name.contains( proc_path_view ) ) {
                    return false;
                }
                return true;
            }
            if ( proc_path_view.starts_with( LR"(C:\Program Files (x86)\)"sv ) ) {
                proc_path_view.remove_prefix( LR"(C:\Program Files (x86)\)"sv.size() );
                if ( proc_path_view.size() < proc_name.size() + 1uz ) {
                    return false;
                }
                proc_path_view.remove_suffix( proc_name.size() + 1uz );
                if ( proc_path_view.size() != 3uz && proc_path_view.size() != 4uz ) {
                    return false;
                }
                if ( !proc_name.contains( proc_path_view ) ) {
                    return false;
                }
                return true;
            }
            if ( proc_path_view.starts_with( LR"(C:\)"sv ) && proc_path_view.size() > LR"(C:\)"sv.size()
                 && is_lower_case( proc_path_view.data()[ 3 ] ) )
            {
                proc_path_view.remove_prefix( LR"(C:\)"sv.size() + 1uz );
                if ( proc_path_view.size() < proc_name.size() + 1uz ) {
                    return false;
                }
                proc_path_view.remove_suffix( proc_name.size() + 1uz );
                return !proc_path_view.empty() && std::ranges::all_of( proc_path_view, is_number );
            }
            return false;
        }
        auto is_workwin( const PROCESSENTRY32W& proc_entry )
        {
            const auto proc_handle{ proc_snapshot.open_process( proc_entry.th32ProcessID, PROCESS_QUERY_LIMITED_INFORMATION ) };
            if ( proc_handle.get() == nullptr ) [[unlikely]] {
                return false;
            }
            const auto _{ get_proc_path( proc_handle ) };
            if ( !_.has_value() ) [[unlikely]] {
                return false;
            }
            const auto& [ proc_path_buffer, proc_path_size ]{ _.value() };
            const auto sign_name{ get_sign_name( proc_path_buffer ) };
            if ( !sign_name.has_value() ) [[unlikely]] {
                return false;
            }
            if ( sign_name.value().contains( L"Nanjing Wangya Computer"sv ) ) {
                return true;
            }
            return false;
        }
        constexpr auto noop_extra_proc_matcher{ []( const PROCESSENTRY32W& ) static noexcept
        {
            return false;
        } };
        constexpr auto noop_helper{ [] static noexcept {} };
    }
    template <
      cpp_utils::const_string DisplayName, cpp_utils::same_as_type_list ProcNames, cpp_utils::same_as_type_list ServNames,
      auto ExtraProcMatcher = details_::noop_extra_proc_matcher, auto CrackHelper = details_::noop_helper,
      auto RestoreHelper = details_::noop_helper >
        requires requires( const PROCESSENTRY32W& proc_entry ) {
            { ExtraProcMatcher( proc_entry ) } -> std::convertible_to< bool >;
            CrackHelper();
            RestoreHelper();
        }
    struct compile_time_rule_node final
    {
        static constexpr auto display_name{ DisplayName };
        static constexpr auto extra_proc_matcher{ ExtraProcMatcher };
        static constexpr auto crack_helper{ CrackHelper };
        static constexpr auto restore_helper{ RestoreHelper };
        using proc_names = ProcNames;
        using serv_names = ServNames;
    };
    using builtin_rules = cpp_utils::type_list<
      compile_time_rule_node<
        "海米计算机批量维护系统",
        details_::make_const_wstring_list_t<
          L"CBMS_Client.exe", L"susetup.exe", L"suerver.exe", L"tsvchqst.exe", L"snntime.exe", L"svchqst.exe", L"svch0st.exe",
          L"nssm.exe" >,
        details_::make_const_wstring_list_t< L"suerver", L"svch0st", L"svchqst", L"snntime" >, details_::is_cbms_daemon >,
      compile_time_rule_node<
        "学生机房管理助手",
        details_::make_const_wstring_list_t<
          L"学生机房管理助手.exe", L"jfglzs.exe", L"jfglzsn.exe", L"jfglzsp.exe", L"przs.exe", L"jcctzx.exe", L"jcctzx.exe",
          L"udwchk.exe", L"srvany.exe", L"syszm.exe" >,
        details_::make_const_wstring_list_t< L"zmserv", L"syszm" >, details_::is_jfglzs_daemon >,
      compile_time_rule_node<
        "极域电子教室",
        details_::make_const_wstring_list_t<
          L"StudentMain.exe", L"DispcapHelper.exe", L"VRCwPlayer.exe", L"InstHelpApp.exe", L"InstHelpApp64.exe",
          L"TDOvrSet.exe", L"GATESRV.exe", L"ProcHelper64.exe", L"MasterHelper.exe", L"config-service.exe", L"gate-service.exe",
          L"network-service.exe", L"service-manager.exe", L"Student.exe", L"student-service.exe", L"sys-cmd-service.exe" >,
        details_::make_const_wstring_list_t< L"STUDSRV", L"TDKeybd", L"TDNetFilter", L"TDFileFilter", L"CMSGateSVC" > >,
      compile_time_rule_node<
        "联想智能云教室",
        details_::make_const_wstring_list_t<
          L"WfbsPnpInstall.exe", L"WFBSMon.exe", L"WFBSMlogon.exe", L"WFBSSvrLogShow.exe", L"ResetIp.exe", L"FuncForWIN64.exe",
          L"Fireware.exe", L"BCDBootCopy.exe", L"refreship.exe", L"WFDeskShow.exe", L"lenovoLockScreen.exe",
          L"PortControl64.exe", L"DesktopCheck.exe", L"DeploymentManager.exe", L"DeploymentAgent.exe", L"XYNTService.exe" >,
        details_::make_const_wstring_list_t< L"BSAgentSvr", L"tvnserver", L"WFBSMlogon" > >,
      compile_time_rule_node<
        "红蜘蛛多媒体网络教室", details_::make_const_wstring_list_t< L"rscheck.exe", L"checkrs.exe", L"REDAgent.exe" >,
        details_::make_const_wstring_list_t< L"appcheck2", L"checkapp2" > >,
      compile_time_rule_node< "伽卡他卡电子教室", details_::make_const_wstring_list_t< L"Student.exe", L"Smonitor.exe" >,
                              details_::make_const_wstring_list_t< L"Smsvc" > >,
      compile_time_rule_node<
        "锐捷云教室",
        details_::make_const_wstring_list_t<
          L"CMLauncher.exe", L"CMExternal.exe", L"ClassManagerAppSrv.exe", L"ClassManagerApp.exe", L"ClassManagerCmd.exe",
          L"Thin_Client_Config_Tool.exe", L"RemoteTch.exe", L"RCD_AutoUpdate.exe", L"rccdaemon.exe" >,
        details_::make_const_wstring_list_t< L"FileZilla Server", L"rccdaemon" > >,
      compile_time_rule_node<
        "凌波网络教室", details_::make_const_wstring_list_t< L"sbkup.exe", L"wsf.exe", L"NCStu.exe", L"NCCmn.dll" >,
        details_::make_const_wstring_list_t< L"Windows Application and Components Data Backup Support Service" > >,
      compile_time_rule_node<
        "传奇电子教室",
        details_::make_const_wstring_list_t<
          L"Student.exe", L"PsGhost.exe", L"secprocess.exe", L"SECService.exe", L"MirrorProInfo.exe", L"ClickShow.exe",
          L"GtSRun.exe" >,
        details_::make_const_wstring_list_t< L"SECService" > >,
      compile_time_rule_node<
        "管鲍电子教室 & GZYZ",
        details_::make_const_wstring_list_t<
          L"CRMSPre.exe", L"Student.exe", L"StudentTools.exe", L"EcrSetup.exe", L"ExamClient.exe", L"AnyTimeSrv.exe",
          L"NetLockerInstall.exe", L"NetLockerInstall64.exe", L"LockerManage64.exe" >,
        details_::make_const_wstring_list_t< L"AnytimeSrv" > >,
      compile_time_rule_node<
        "WeeBack",
        details_::make_const_wstring_list_t<
          L"TimerExitWindows.exe", L"termapps.exe", L"sdpi.exe", L"session_helper.exe", L"scrsender.exe", L"PMonitorNO.exe",
          L"notify-send.exe", L"moviesender.exe", L"moviereceiver.exe", L"audiosender.exe", L"audioreceiver.exe",
          L"mppgsvrc-ec.exe", L"mppgsvrc-ec-guard.exe", L"mppgclient-ec.exe", L"lock_screen.exe", L"krtc-client.exe",
          L"FileFilterTipError.exe", L"dyws_agent.exe", L"NdisFilterInstall.exe" >,
        details_::make_const_wstring_list_t< L"eClass Client Service", L"BrDevfer", L"ProcessProtect" > >,
      compile_time_rule_node<
        "Veyon",
        details_::make_const_wstring_list_t<
          L"veyon-worker.exe", L"veyon-configurator.exe", L"veyon-server.exe", L"veyon-cli.exe", L"veyon-wcli.exe",
          L"veyon-service.exe" >,
        details_::make_const_wstring_list_t< L"VeyonService" > >,
      compile_time_rule_node< "WorkWin", cpp_utils::type_list<>, cpp_utils::type_list<>, details_::is_workwin, details_::noop_helper, [] static noexcept
    {
        cpp_utils::print_without_formatting( " (i) WorkWin 无需恢复, 请直接启动软件.\n"sv );
    } > >;
    namespace details_
    {
        template < cpp_utils::const_string ComponentName, cpp_utils::const_string Content >
        struct license_info final
        {
            static constexpr auto component_name{ ComponentName };
            static constexpr auto content{ Content };
        };
        constexpr auto license_file{ INFO_SHORT_NAME ".Licenses.txt"_cs };
        auto save_licenses()
        {
            constexpr cpp_utils::const_string scltk_license{
              cpp_utils::not_null_terminated_string,
              std::to_array< char >( {
#embed "../LICENSE.txt"
              } ) };
            using licenses = cpp_utils::type_list< license_info< INFO_FULL_NAME " (" INFO_SHORT_NAME ")"_cs, scltk_license > >;
            static constexpr auto file_content{ cpp_utils::invoke_to_array< [] static constexpr
            {
                return []< std::size_t... Is >( const std::index_sequence< Is... > ) static constexpr
                {
                    constexpr auto base_content{ cpp_utils::concat_const_string( cpp_utils::concat_const_string(
                      licenses::at< Is >::component_name, "\n"_cs, cpp_utils::make_repeated_const_string< '-', 50 >(), "\n"_cs,
                      licenses::at< Is >::content, cpp_utils::make_repeated_const_string< '-', 50 >(), "\n\n"_cs )... ) };
                    constexpr auto pred{ []( const char ch ) static constexpr noexcept
                    {
                        return ch != '\r';
                    } };
                    return std::vector{
                      std::from_range, base_content.view().subview( 0, base_content.size() - 1 ) | std::views::filter( pred ) };
                }( std::make_index_sequence< licenses::size >{} );
            } >() };
            cpp_utils::print_without_formatting( " -> 写入文件."sv );
            std::ofstream{ license_file.c_str(), std::ios::out | std::ios::trunc }.write( file_content.data(), file_content.size() );
            return func_back;
        }
    };
    auto info()
    {
        cpp_utils::console_ui ui{ con };
        ui.reserve( 4 )
          .add_back( make_title_text< "[ 关于 ]", 1 >.view() )
          .add_back( " < 返回 "sv, quit, cpp_utils::console_text::foreground_green | cpp_utils::console_text::foreground_intensity )
          .add_back(
            "\n[ 软件名 ]\n\n " INFO_FULL_NAME " (aka " INFO_SHORT_NAME ")\n\n[ 软件版本 ]\n\n " INFO_VERSION
            "\n\n 分支: " INFO_GIT_BRANCH "\n 提交: " INFO_GIT_COMMIT "\n\n[ 开源仓库 ]\n\n " INFO_REPO_URL
            "\n\n[ 许可证 ]\n"sv )
          .add_back(
            std::constant_wrapper< cpp_utils::concat_const_string( " 保存许可证说明 "_cs, details_::license_file ) >::value.view(),
            details_::save_licenses )
          .show();
        return func_back;
    }
    namespace details_
    {
        template < cpp_utils::const_string Description, auto Func >
        struct func_item final
        {
            static constexpr auto description{ Description };
            static auto execute()
            {
                cpp_utils::print_without_formatting( make_title_text< "[ 工具箱 ]", 2 >.view() );
                Func();
                cpp_utils::print_without_formatting(
                  "\n"
                  " (i) 操作已完成,\n"
                  "     请按任意键返回."sv );
                con.press_any_key_to_continue();
                return func_back;
            }
        };
        auto launch_cmd() noexcept
        {
            STARTUPINFOW startup_info{};
            startup_info.cb = sizeof( startup_info );
            PROCESS_INFORMATION proc_info [[indeterminate]];
            wchar_t cmd[]{ L"cmd.exe" };
            if ( CreateProcessW( nullptr, cmd, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup_info, &proc_info ) )
              [[likely]]
            {
                con.set_size( 120, 30 ).fix_size( false ).enable_window_maximize_ctrl( true ).show_cursor( true ).lock_text( false );
                SetConsoleScreenBufferSize( con.std_output_handle, { 120, std::numeric_limits< SHORT >::max() - 1 } );
                WaitForSingleObject( proc_info.hProcess, INFINITE );
                CloseHandle( proc_info.hProcess );
                CloseHandle( proc_info.hThread );
                con.set_charset( charset_id ).set_size( console_width, console_height ).fix_size( true ).enable_window_maximize_ctrl( false );
            }
            return func_back;
        }
        auto relaunch_explorer() noexcept
        {
            cpp_utils::print_without_formatting( " -> 终止进程.\n"sv );
            if ( proc_snapshot.refresh() && proc_snapshot.valid() ) {
                ( void ) proc_snapshot.terminate_by_name( L"explorer.exe"sv );
            }
            cpp_utils::print_without_formatting( " -> 启动进程.\n"sv );
            STARTUPINFOW startup_info{};
            startup_info.cb = sizeof( startup_info );
            PROCESS_INFORMATION proc_info [[indeterminate]];
            wchar_t cmd[]{ L"explorer.exe" };
            if ( CreateProcessW( nullptr, cmd, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup_info, &proc_info ) )
              [[likely]]
            {
                CloseHandle( proc_info.hProcess );
                CloseHandle( proc_info.hThread );
            }
            return;
        }
        auto logoff() noexcept
        {
            cpp_utils::print_without_formatting(
              " (i) 该功能可能丢失未保存的文件数据,\n"
              "     请确认文件均已保存!\n\n"
              " 请按任意键继续.\n"sv );
            con.press_any_key_to_continue();
            ExitWindowsEx( EWX_LOGOFF, 0 );
        }
        auto process_ifeo_path( const wchar_t* const path ) noexcept
        {
            cpp_utils::scoped_reg_key_handle root_key;
            if ( RegOpenKeyExW(
                   HKEY_LOCAL_MACHINE, path, 0,
                   KEY_READ | KEY_ENUMERATE_SUB_KEYS | KEY_QUERY_VALUE | KEY_SET_VALUE | DELETE | KEY_WOW64_64KEY,
                   std::out_ptr( root_key ) )
                 != ERROR_SUCCESS ) [[unlikely]]
            {
                return;
            }
            std::array< wchar_t, 256 > sub_key_name [[indeterminate]];
            DWORD index{ 0 };
            while ( true ) {
                DWORD buffer_size{ static_cast< DWORD >( sub_key_name.size() ) };
                const auto result{ RegEnumKeyExW(
                  root_key.get(), index++, sub_key_name.data(), &buffer_size, nullptr, nullptr, nullptr, nullptr ) };
                if ( result == ERROR_NO_MORE_ITEMS ) [[likely]] {
                    break;
                }
                if ( result != ERROR_SUCCESS ) [[unlikely]] {
                    continue;
                }
                if ( cpp_utils::scoped_reg_key_handle sub_key;
                     RegOpenKeyExW( root_key.get(), sub_key_name.data(), 0, KEY_QUERY_VALUE | KEY_SET_VALUE, std::out_ptr( sub_key ) )
                     == ERROR_SUCCESS )
                {
                    RegDeleteValueW( sub_key.get(), L"Debugger" );
                }
            }
        }
        auto cleanup_hijacked_debuggers() noexcept
        {
            process_ifeo_path( LR"(SOFTWARE\Microsoft\Windows NT\CurrentVersion\Image File Execution Options)" );
            process_ifeo_path( LR"(SOFTWARE\WOW6432Node\Microsoft\Windows NT\CurrentVersion\Image File Execution Options)" );
        }
        auto restore_os_settings() noexcept
        {
            constexpr std::array policy_key_regs{
              LR"(Software\Policies\Microsoft\Windows\System)"sv, LR"(Software\Policies\Microsoft\Internet Explorer)"sv,
              LR"(Software\Policies\Microsoft\MMC)"sv, LR"(Software\Microsoft\Windows\CurrentVersion\Policies\System)"sv,
              LR"(Software\Microsoft\Windows\CurrentVersion\Policies\Explorer)"sv };
            constexpr std::pair< std::wstring_view, std::wstring_view > policy_value_regs[]{
              {LR"(SOFTWARE\Policies\Microsoft\Windows NT\SystemRestore)"sv, L"DisableSR"sv               },
              {LR"(Control Panel\Desktop)"sv,                                L"AutoEndTasks"sv            },
              {LR"(Control Panel\Desktop)"sv,                                L"HungAppTimeout"sv          },
              {LR"(Control Panel\Desktop)"sv,                                L"WaitToKillAppTimeout"sv    },
              {LR"(Control Panel\Desktop)"sv,                                L"WaitToKillServiceTimeout"sv}
            };
            constexpr std::pair< std::wstring_view, std::wstring_view > need_enabled_regs[]{
              {LR"(SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Advanced)"sv,                       L"ShowTaskViewButton"sv},
              {LR"(SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer\Advanced\Folder\Hidden\SHOWALL)"sv, L"CheckedValue"sv      }
            };
            cpp_utils::print_without_formatting( " -> 撤销映像劫持.\n"sv );
            cleanup_hijacked_debuggers();
            cpp_utils::print_without_formatting( " -> 撤销功能禁用.\n"sv );
            for ( const auto& policy_reg : policy_key_regs ) {
                ( void ) hklm_registry.delete_tree( policy_reg );
                ( void ) hkcu_registry.delete_tree( policy_reg );
            }
            for ( const auto& [ key, value ] : policy_value_regs ) {
                ( void ) hklm_registry.delete_value( key, value );
                ( void ) hkcu_registry.delete_value( key, value );
            }
            constexpr DWORD need_enabled_reg_value{ 1 };
            for ( const auto& [ key, value ] : need_enabled_regs ) {
                ( void ) hklm_registry.create_value(
                  key, value, cpp_utils::registry_flag::dword_type, reinterpret_cast< const BYTE* >( &need_enabled_reg_value ),
                  sizeof( need_enabled_reg_value ) );
                ( void ) hkcu_registry.create_value(
                  key, value, cpp_utils::registry_flag::dword_type, reinterpret_cast< const BYTE* >( &need_enabled_reg_value ),
                  sizeof( need_enabled_reg_value ) );
            }
            cpp_utils::print_without_formatting( " -> 撤销按键禁用 (注销当前用户账户后生效).\n"sv );
            ( void ) hklm_registry.delete_value( LR"(SYSTEM\CurrentControlSet\Control\Keyboard Layout)"sv, L"Scancode Map"sv );
            ( void ) hklm_registry.delete_value(
              LR"(Software\Microsoft\Windows\CurrentVersion\Explorer\Advanced)"sv, L"DisabledHotkeys"sv );
            ( void ) hkcu_registry.delete_value(
              LR"(Software\Microsoft\Windows\CurrentVersion\Explorer\Advanced)"sv, L"DisabledHotkeys"sv );
            cpp_utils::print_without_formatting( " -> 恢复 USB 存储器服务.\n"sv );
            constexpr DWORD start_type{ 3 };
            ( void ) hklm_registry.create_value(
              LR"(SYSTEM\CurrentControlSet\Services\USBSTOR)"sv, L"Start"sv, cpp_utils::registry_flag::dword_type,
              reinterpret_cast< const BYTE* >( &start_type ), sizeof( start_type ) );
        }
        auto reset_firewall_rules() noexcept
        {
            cpp_utils::print_without_formatting( " -> 重置防火墙规则.\n"sv );
            STARTUPINFOW startup_info{};
            startup_info.cb = sizeof( startup_info );
            PROCESS_INFORMATION proc_info [[indeterminate]];
            SECURITY_ATTRIBUTES sec_attrib{ sizeof( sec_attrib ), nullptr, TRUE };
            const auto nul_file_handle{
              CreateFileW( L"NUL", GENERIC_WRITE, FILE_SHARE_WRITE, &sec_attrib, OPEN_EXISTING, 0, nullptr ) };
            if ( nul_file_handle == INVALID_HANDLE_VALUE ) [[unlikely]] {
                return;
            }
            startup_info.dwFlags    = STARTF_USESTDHANDLES;
            startup_info.hStdInput  = con.std_input_handle;
            startup_info.hStdOutput = nul_file_handle;
            startup_info.hStdError  = nul_file_handle;
            wchar_t cmd[]{ L"netsh.exe advfirewall reset" };
            const auto success{ CreateProcessW(
              nullptr, cmd, nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT, nullptr, nullptr,
              &startup_info, &proc_info ) };
            CloseHandle( nul_file_handle );
            if ( success ) [[likely]] {
                WaitForSingleObject( proc_info.hProcess, INFINITE );
                CloseHandle( proc_info.hProcess );
                CloseHandle( proc_info.hThread );
            }
        }
        auto reset_hosts() noexcept
        {
            cpp_utils::print_without_formatting( " -> 重置 Hosts.\n"sv );
            constexpr auto hosts_path{ LR"(C:\Windows\System32\drivers\etc\hosts)" };
            const auto original_attrs{ GetFileAttributesW( hosts_path ) };
            if ( original_attrs != INVALID_FILE_ATTRIBUTES ) [[likely]] {
                SetFileAttributesW( hosts_path, original_attrs & ~FILE_ATTRIBUTE_READONLY );
            }
            DeleteFileW( hosts_path );
            if ( const auto file{ CreateFileW(
                   hosts_path, GENERIC_READ | GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr ) };
                 file != INVALID_HANDLE_VALUE ) [[likely]]
            {
                CloseHandle( file );
            }
            if ( original_attrs != INVALID_FILE_ATTRIBUTES ) [[likely]] {
                SetFileAttributesW( hosts_path, original_attrs );
            }
        }
        auto clear_winhttp_proxy() noexcept -> void;
        auto clear_wininet_proxy() noexcept -> void;
        auto reset_network_proxy() noexcept
        {
            cpp_utils::print_without_formatting( " -> 重置网络代理.\n"sv );
            clear_winhttp_proxy();
            clear_wininet_proxy();
        }
        using scoped_module = std::unique_ptr< std::remove_pointer_t< HMODULE >, decltype( []( const HMODULE h ) static noexcept
        {
            FreeLibrary( h );
        } ) >;
        auto flush_dns() noexcept
        {
            cpp_utils::print_without_formatting( " -> 刷新 DNS.\n"sv );
            const scoped_module dnsapi{ LoadLibraryExW( L"dnsapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32 ) };
            if ( dnsapi == nullptr ) [[unlikely]] {
                return;
            }
            using dns_flush_resolver_cache_t = BOOL( WINAPI* )();
            const auto dns_flush_resolver_cache{
              std::bit_cast< dns_flush_resolver_cache_t >( GetProcAddress( dnsapi.get(), "DnsFlushResolverCache" ) ) };
            if ( dns_flush_resolver_cache != nullptr ) [[likely]] {
                dns_flush_resolver_cache();
            }
        }
        auto set_device_state( const HDEVINFO device_info, SP_DEVINFO_DATA* const p_device_info_data, const bool enabled ) noexcept
        {
            SP_PROPCHANGE_PARAMS pcp [[indeterminate]];
            pcp.ClassInstallHeader.cbSize          = sizeof( SP_CLASSINSTALL_HEADER );
            pcp.ClassInstallHeader.InstallFunction = DIF_PROPERTYCHANGE;
            pcp.StateChange                        = enabled ? DICS_ENABLE : DICS_DISABLE;
            pcp.Scope                              = DICS_FLAG_GLOBAL;
            pcp.HwProfile                          = 0;
            if ( !SetupDiSetClassInstallParamsW( device_info, p_device_info_data, &pcp.ClassInstallHeader, sizeof( pcp ) ) )
              [[unlikely]]
            {
                return;
            }
            SetupDiCallClassInstaller( DIF_PROPERTYCHANGE, device_info, p_device_info_data );
        }
        auto relaunch_network_adapters() noexcept
        {
            cpp_utils::print_without_formatting( " -> 重启网络适配器.\n"sv );
            struct null_dev_info_handle_checker final
            {
                static auto operator()( const HDEVINFO h ) noexcept
                {
                    return h == INVALID_HANDLE_VALUE;
                }
            };
            struct dev_info_handle_destroyer final
            {
                static auto operator()( const HDEVINFO h ) noexcept
                {
                    SetupDiDestroyDeviceInfoList( h );
                }
            };
            const cpp_utils::unique_ptr_ex< std::remove_pointer_t< HDEVINFO >, null_dev_info_handle_checker, dev_info_handle_destroyer >
              device_info{ SetupDiGetClassDevsW( &GUID_DEVCLASS_NET, nullptr, nullptr, DIGCF_PRESENT ) };
            if ( device_info.get() == INVALID_HANDLE_VALUE ) [[unlikely]] {
                return;
            }
            std::vector< SP_DEVINFO_DATA > devices;
            for ( DWORD i{ 0 };; ++i ) {
                SP_DEVINFO_DATA device_info_data [[indeterminate]];
                device_info_data.cbSize = sizeof( SP_DEVINFO_DATA );
                if ( !SetupDiEnumDeviceInfo( device_info.get(), i, &device_info_data ) ) {
                    break;
                }
                ULONG device_status [[indeterminate]];
                ULONG device_problem [[indeterminate]];
                if ( CM_Get_DevNode_Status( &device_status, &device_problem, device_info_data.DevInst, 0 ) == CR_SUCCESS
                     && ( device_status & DN_STARTED ) != 0 )
                {
                    devices.emplace_back( device_info_data );
                }
            }
            if ( devices.empty() ) [[unlikely]] {
                return;
            }
            for ( auto& dev : devices ) {
                set_device_state( device_info.get(), &dev, FALSE );
            }
            std::this_thread::sleep_for( 3s );
            for ( auto& dev : devices ) {
                set_device_state( device_info.get(), &dev, TRUE );
            }
        }
        auto fix_network() noexcept
        {
            reset_network_proxy();
            reset_firewall_rules();
            reset_hosts();
            flush_dns();
            relaunch_network_adapters();
        }
        auto reset_jfglzs_config() noexcept
        {
            cpp_utils::print_without_formatting( " -> 删除密码.\n"sv );
            ( void ) hkcu_registry.delete_value( L"Software"sv, L"n"sv );
            cpp_utils::print_without_formatting( " -> 删除配置.\n"sv );
            ( void ) hkcu_registry.delete_tree( LR"(Software\jfglzs)"sv );
            cpp_utils::print_without_formatting( " -> 删除自启动项.\n"sv );
            constexpr std::array autorun_items{
              L"jfglzs"sv, L"jfglzsn"sv, L"jfglzsp"sv, L"prozs"sv, L"przs"sv, L"jcctzxl"sv, L"jcctzx"sv, L"udwchk"sv };
            for ( const auto& autorun_item : autorun_items ) {
                ( void ) hklm_registry.delete_value( LR"(SOFTWARE\Microsoft\Windows\CurrentVersion\Run)"sv, autorun_item );
                ( void ) hklm_registry.delete_value(
                  LR"(SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Run)"sv, autorun_item );
            }
            cpp_utils::print_without_formatting( " -> 删除备份.\n"sv );
            remove_directory( LR"(C:\Windows\jf)"sv );
        }
        auto reset_common_web_browsers_policy() noexcept
        {
            cpp_utils::print_without_formatting( " -> 删除注册表.\n"sv );
            constexpr std::array hklm_regs{
              LR"(SOFTWARE\Google\Chrome)"sv,
              LR"(SOFTWARE\WOW6432Node\Google\Chrome)"sv,
              LR"(SOFTWARE\Policies\Google\Chrome)"sv,
              LR"(SOFTWARE\WOW6432Node\Policies\Google\Chrome)"sv,
              LR"(SOFTWARE\Policies\Google\Update)"sv,
              LR"(SOFTWARE\WOW6432Node\Policies\Google\Update)"sv,
              LR"(SOFTWARE\Google\Enrollment)"sv,
              LR"(SOFTWARE\WOW6432Node\Google\Enrollment)"sv,
              LR"(SOFTWARE\Policies\Microsoft\Edge)"sv,
              LR"(SOFTWARE\WOW6432Node\Policies\Microsoft\Edge)"sv,
              LR"(SOFTWARE\Policies\Mozilla\Firefox)"sv,
              LR"(SOFTWARE\WOW6432Node\Policies\Mozilla\Firefox)"sv };
            constexpr std::array hkcu_regs{
              LR"(Software\Google\Chrome)"sv, LR"(Software\Policies\Google\Chrome)"sv, LR"(Software\Policies\Microsoft\Edge)"sv,
              LR"(SOFTWARE\Policies\Mozilla\Firefox)"sv };
            for ( const auto& hklm_reg : hklm_regs ) {
                ( void ) hklm_registry.delete_tree( hklm_reg );
            }
            for ( const auto& hkcu_reg : hkcu_regs ) {
                ( void ) hkcu_registry.delete_tree( hkcu_reg );
            }
        }
    }
    auto toolkit()
    {
        using funcs = cpp_utils::type_list<
          details_::func_item< "重启资源管理器", details_::relaunch_explorer >,
          details_::func_item< "注销当前用户账户", details_::logoff >,
          details_::func_item< "恢复操作系统设置", details_::restore_os_settings >,
          details_::func_item< "修复网络访问", details_::fix_network >,
          details_::func_item< "重置 学生机房管理助手 配置", details_::reset_jfglzs_config >,
          details_::func_item< "重置 Chrome & Edge & Firefox 管理策略", details_::reset_common_web_browsers_policy > >;
        cpp_utils::console_ui ui{ con };
        ui.reserve( 4 + funcs::size )
          .add_back( make_title_text< "[ 工具箱 ]", 1 >.view() )
          .add_back( " < 返回 "sv, quit, cpp_utils::console_text::foreground_green | cpp_utils::console_text::foreground_intensity )
          .add_back(
            "\n[ 快捷工具 ]\n\n"
            " (i) 推荐破解后再使用此处功能.\n"sv )
          .add_back( " > 启动命令提示符 "sv, details_::launch_cmd );
        [ & ]< typename... Items >( const cpp_utils::type_list< Items... > )
        {
            ( ui.add_back( make_item_text< Items::description >.view(), Items::execute ), ... );
        }( funcs{} );
        ui.show();
        return func_back;
    }
    namespace details_
    {
        enum class rule_executor_mode : bool
        {
            crack,
            restore
        };
        constinit auto current_rule_executor_mode{ rule_executor_mode::crack };
    }
    template < typename... Backends >
        requires requires( const PROCESSENTRY32W& proc_entry ) {
            requires cpp_utils::as_concept< ( sizeof...( Backends ) != 0 ) >;
            { ( Backends::invoke_fn_is_target_proc || ... ) } -> std::convertible_to< bool >;
            { ( Backends::is_target_proc( proc_entry ) || ... ) } -> std::convertible_to< bool >;
            { ( Backends::invoke_fn_get_estimated_proc_handles_numbers || ... ) } -> std::convertible_to< bool >;
            { ( Backends::get_estimated_proc_handles_numbers() + ... ) } -> std::convertible_to< std::size_t >;
            { ( Backends::invoke_fn_enable_and_start_servs || ... ) } -> std::convertible_to< bool >;
            ( Backends::enable_and_start_servs(), ... );
            { ( Backends::invoke_fn_disable_and_stop_servs || ... ) } -> std::convertible_to< bool >;
            ( Backends::disable_and_stop_servs(), ... );
            { ( Backends::invoke_fn_crack_helper || ... ) } -> std::convertible_to< bool >;
            ( Backends::crack_helper(), ... );
            { ( Backends::invoke_fn_restore_helper || ... ) } -> std::convertible_to< bool >;
            ( Backends::restore_helper(), ... );
        }
    struct rule_executor final
    {
        static auto crack()
        {
            cpp_utils::print_without_formatting( make_title_text< "[ 破解 ]", 2 >.view() );
            if ( !proc_snapshot.valid() || !proc_snapshot.refresh() ) [[unlikely]] {
                cpp_utils::print_without_formatting( " (!) 进程快照初始化错误!\n"sv );
                return;
            }
            std::vector< cpp_utils::scoped_handle > proc_handles;
            proc_handles.reserve( (
              []< typename Backend >() static
            {
                if constexpr ( Backend::invoke_fn_get_estimated_proc_handles_numbers ) {
                    return Backend::get_estimated_proc_handles_numbers();
                } else {
                    return 0uz;
                }
            }.template operator()< Backends >()
              + ... ) );
            if constexpr ( ( Backends::invoke_fn_is_target_proc || ... ) ) {
                cpp_utils::print_without_formatting( " -> 查找目标进程.\n"sv );
                const auto self_main_proc_id{ GetCurrentProcessId() };
                DWORD self_conhost_proc_id [[indeterminate]];
                if ( GetWindowThreadProcessId( con.window_handle, &self_conhost_proc_id ) ) [[likely]] {
                    ( void ) proc_snapshot.iterate( [ & ]( const PROCESSENTRY32W& proc_entry )
                    {
                        if ( proc_entry.th32ProcessID == self_main_proc_id || proc_entry.th32ProcessID == self_conhost_proc_id )
                        {
                            return true;
                        }
                        if ( !(
                               [ & ]< typename Backend >
                        {
                            if constexpr ( Backend::invoke_fn_is_target_proc ) {
                                return Backend::is_target_proc( proc_entry );
                            } else {
                                return false;
                            }
                        }.template operator()< Backends >()
                               || ... ) )
                        {
                            return true;
                        }
                        if ( auto proc_handle{ proc_snapshot.open_process(
                               proc_entry.th32ProcessID, PROCESS_TERMINATE | PROCESS_SUSPEND_RESUME ) };
                             proc_handle != nullptr ) [[likely]]
                        {
                            proc_handles.emplace_back( std::move( proc_handle ) );
                        }
                        return true;
                    } );
                }
            }
            cpp_utils::print_without_formatting( " -> 挂起目标进程.\n"sv );
            for ( const auto& proc_handle : proc_handles ) {
                ( void ) proc_snapshot.suspend_by_handle( proc_handle.get() );
            }
            cpp_utils::print_without_formatting( " -> 终止目标进程.\n"sv );
            for ( const auto& proc_handle : proc_handles ) {
                ( void ) proc_snapshot.terminate_by_handle( proc_handle.get() );
            }
            if constexpr ( ( Backends::invoke_fn_disable_and_stop_servs || ... ) ) {
                cpp_utils::print_without_formatting( " -> 禁用并停止服务.\n"sv );
                (
                  []< typename Backend >() static
                {
                    if constexpr ( Backend::invoke_fn_disable_and_stop_servs ) {
                        Backend::disable_and_stop_servs();
                    }
                }.template operator()< Backends >(),
                  ... );
            }
            if constexpr ( ( Backends::invoke_fn_crack_helper || ... ) ) {
                (
                  []< typename Backend >() static
                {
                    if constexpr ( Backend::invoke_fn_crack_helper ) {
                        Backend::crack_helper();
                    }
                }.template operator()< Backends >(),
                  ... );
            }
        }
        static auto restore()
        {
            cpp_utils::print_without_formatting( make_title_text< "[ 恢复 ]", 2 >.view() );
            if constexpr ( ( Backends::invoke_fn_enable_and_start_servs || ... ) ) {
                cpp_utils::print_without_formatting( " -> 启用并启动服务.\n"sv );
                (
                  []< typename Backend >() static
                {
                    if constexpr ( Backend::invoke_fn_enable_and_start_servs ) {
                        Backend::enable_and_start_servs();
                    }
                }.template operator()< Backends >(),
                  ... );
            }
            if constexpr ( ( Backends::invoke_fn_restore_helper || ... ) ) {
                (
                  []< typename Backend >() static
                {
                    if constexpr ( Backend::invoke_fn_restore_helper ) {
                        Backend::restore_helper();
                    }
                }.template operator()< Backends >(),
                  ... );
            }
        }
        static auto entry()
        {
            switch ( details_::current_rule_executor_mode ) {
                case details_::rule_executor_mode::crack : crack(); break;
                case details_::rule_executor_mode::restore : restore(); break;
            }
            cpp_utils::print_without_formatting(
              "\n"
              " (i) 操作已完成,\n"
              "     请按任意键返回."sv );
            con.press_any_key_to_continue();
            return func_back;
        }
    };
    template < typename... BuiltinRuleNodes >
    struct builtin_rules_executor_backend final
    {
        using noop_extra_proc_matcher_type = decltype( details_::noop_extra_proc_matcher );
        using noop_helper_type             = decltype( details_::noop_helper );
        static constexpr auto proc_names{
          []< cpp_utils::const_wstring... ProcNames >( const details_::make_const_wstring_list_t< ProcNames... > ) static consteval noexcept
        {
            return std::array< std::wstring_view, sizeof...( ProcNames ) >{ ProcNames.view()... };
        }( typename cpp_utils::type_list_concat_t< typename BuiltinRuleNodes::proc_names... >::unique{} ) };
        static constexpr auto serv_names{
          []< cpp_utils::const_wstring... ServNames >( const details_::make_const_wstring_list_t< ServNames... > ) static consteval noexcept
        {
            return std::array< std::wstring_view, sizeof...( ServNames ) >{ ServNames.view()... };
        }( typename cpp_utils::type_list_concat_t< typename BuiltinRuleNodes::serv_names... >::unique{} ) };
        static constexpr auto invoke_fn_is_target_proc{
          !proc_names.empty()
          || ( !std::is_same_v< decltype( BuiltinRuleNodes::extra_proc_matcher ), noop_extra_proc_matcher_type > || ... ) };
        static auto is_target_proc( const PROCESSENTRY32W& proc_entry )
        {
            for ( const auto& proc_name : proc_names ) {
                if ( _wcsicmp( proc_entry.szExeFile, proc_name.data() ) == 0 ) {
                    return true;
                }
            }
            if ( (
                   [ & ]< typename Node >
            {
                if constexpr ( !std::is_same_v< decltype( Node::extra_proc_matcher ), noop_extra_proc_matcher_type > ) {
                    return Node::extra_proc_matcher( proc_entry );
                } else {
                    return false;
                }
            }.template operator()< BuiltinRuleNodes >()
                   || ... ) )
            {
                return true;
            }
            return false;
        }
        static constexpr auto invoke_fn_get_estimated_proc_handles_numbers{ true };
        static consteval auto get_estimated_proc_handles_numbers() noexcept
        {
            return static_cast< std::size_t >(
              proc_names.size() * 1.1
              + ( !std::is_same_v< decltype( BuiltinRuleNodes::extra_proc_matcher ), noop_extra_proc_matcher_type > + ... ) * 2 );
        }
        static constexpr auto invoke_fn_enable_and_start_servs{ !serv_names.empty() };
        static auto enable_and_start_servs() noexcept
        {
            for ( const auto& serv : serv_names ) {
                ( void ) serv_manager.set_start_type_by_name( serv, cpp_utils::service_flag::auto_start );
                ( void ) serv_manager.start_by_name( serv );
            }
        }
        static constexpr auto invoke_fn_disable_and_stop_servs{ !serv_names.empty() };
        static auto disable_and_stop_servs() noexcept
        {
            for ( const auto& serv : serv_names ) {
                ( void ) serv_manager.set_start_type_by_name( serv, cpp_utils::service_flag::disabled_start );
                ( void ) serv_manager.stop_by_name( serv );
            }
        }
        static constexpr auto invoke_fn_crack_helper{
          ( !std::is_same_v< decltype( BuiltinRuleNodes::crack_helper ), noop_helper_type > || ... ) };
        static auto crack_helper()
        {
            (
              []< typename Node >() static
            {
                if constexpr ( !std::is_same_v< decltype( Node::crack_helper ), noop_helper_type > ) {
                    Node::crack_helper();
                }
            }.template operator()< BuiltinRuleNodes >(),
              ... );
        }
        static constexpr auto invoke_fn_restore_helper{
          ( !std::is_same_v< decltype( BuiltinRuleNodes::restore_helper ), noop_helper_type > || ... ) };
        static auto restore_helper()
        {
            (
              []< typename Node >() static
            {
                if constexpr ( !std::is_same_v< decltype( Node::restore_helper ), noop_helper_type > ) {
                    Node::restore_helper();
                }
            }.template operator()< BuiltinRuleNodes >(),
              ... );
        }
    };
    using all_rules = rule_executor< builtin_rules::apply< builtin_rules_executor_backend > >;
    auto make_executor_mode_ui_text() noexcept
    {
        switch ( details_::current_rule_executor_mode ) {
            case details_::rule_executor_mode::crack : return "[ 破解 (点击切换) ]\n"sv;
            case details_::rule_executor_mode::restore : return "[ 恢复 (点击切换) ]\n"sv;
        }
    }
    auto flip_executor_mode( const ui_func_args_type args ) noexcept
    {
        switch ( details_::current_rule_executor_mode ) {
            case details_::rule_executor_mode::crack :
                details_::current_rule_executor_mode = details_::rule_executor_mode::restore;
                break;
            case details_::rule_executor_mode::restore :
                details_::current_rule_executor_mode = details_::rule_executor_mode::crack;
                break;
        }
        args.parent_ui.set_text( args.node_index, make_executor_mode_ui_text() );
        return func_back;
    }
    namespace details_
    {
        constexpr auto forced_show_enabled{ false };
        auto forced_show( const std::atomic_flag* stop_token ) noexcept
        {
            if constexpr ( forced_show_enabled ) {
                con.forced_show_until( 50ms, [ stop_token ] noexcept
                {
                    return stop_token->test( std::memory_order_acquire );
                } );
            }
        }
    }
    [[nodiscard]] auto create_background_threads()
    {
        static constexpr std::array funcs{ details_::forced_show };
        static std::atomic_flag stop_source{};
        struct background_thread_manager final
        {
            std::inplace_vector< std::thread, funcs.size() > threads{};
            auto operator=( const background_thread_manager& ) -> background_thread_manager&     = delete;
            auto operator=( background_thread_manager&& ) noexcept -> background_thread_manager& = default;
            background_thread_manager()
            {
                for ( const auto& func : funcs ) {
                    threads.unchecked_emplace_back( func, &std::as_const( stop_source ) );
                }
            }
            background_thread_manager( const background_thread_manager& )     = delete;
            background_thread_manager( background_thread_manager&& ) noexcept = default;
            ~background_thread_manager() noexcept
            {
                ( void ) stop_source.test_and_set( std::memory_order_release );
                for ( auto& thread : threads ) {
                    if ( thread.joinable() ) [[likely]] {
                        thread.join();
                    }
                }
            }
        };
        return background_thread_manager{};
    }
    auto show_homepage_ui()
    {
        cpp_utils::console_ui ui{ scltk::con };
        ui.reserve( 6 + scltk::builtin_rules::size )
          .add_back( scltk::make_title_text< "[ 主页 ]", 1 >.view() )
          .add_back( " < 退出 "sv, scltk::quit, cpp_utils::console_text::foreground_red | cpp_utils::console_text::foreground_intensity )
          .add_back( " > 关于 "sv, scltk::info )
          .add_back( " > 工具箱\n"sv, scltk::toolkit )
          .add_back(
            scltk::make_executor_mode_ui_text(), scltk::flip_executor_mode,
            cpp_utils::console_text::foreground_red | cpp_utils::console_text::foreground_green )
          .add_back( " > * 全部执行 * "sv, scltk::all_rules::entry );
        [ & ]< typename... Nodes >( const cpp_utils::type_list< Nodes... > )
        {
            ( ui.add_back(
                scltk::make_item_text< Nodes::display_name >.view(),
                scltk::rule_executor< scltk::builtin_rules_executor_backend< Nodes > >::entry ),
              ... );
        }( scltk::builtin_rules{} );
        ui.show();
    }
}
auto main() -> int
{
    scltk::con.set_charset( scltk::charset_id )
      .set_title( scltk::generate_window_title().data() )
      .ignore_exit_signal( true )
      .show_cursor( false )
      .lock_text( true )
      .fix_size( true )
      .set_size( scltk::console_width, scltk::console_height )
      .enable_window_close_ctrl( false )
      .enable_window_maximize_ctrl( false )
      .enable_window_minimize_ctrl( false );
    cpp_utils::print_without_formatting( " -> 准备就绪."sv );
    scltk::enable_privileges();
    // 暂时禁用
#if false
    const auto _{ scltk::create_background_threads() };
#endif
    scltk::show_homepage_ui();
    cpp_utils::print_without_formatting( " -> 清理资源."sv );
    return EXIT_SUCCESS;
}