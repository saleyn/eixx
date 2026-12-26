//----------------------------------------------------------------------------
/// \file  error.hpp
//----------------------------------------------------------------------------
/// \brief Error codes used across eixx's public API.
///
/// The public API reports errors as `std::error_code`. Standalone Asio reports
/// `std::error_code` too, so the Asio boundary maps the codes it needs with
/// `to_std_error`. The mapping covers the codes eixx uses:
///
///   - Asio operation_aborted  -> std::errc::operation_canceled
///   - Asio not_connected      -> std::errc::not_connected
///   - Asio connection_aborted -> std::errc::connection_aborted
///   - Asio eof                -> eixx::util::eixx_error::eof
///   - generic and system codes keep their value and category
///
/// Other Asio misc codes have no std equivalent and are reported in the system
/// category with their numeric value. Callers should not rely on those values.
//----------------------------------------------------------------------------

#pragma once

#include <string>
#include <system_error>
#if !defined(EIXX_TRANSPORT_COROSIO)
#include <asio/error.hpp>
#endif

namespace eixx {
namespace util {

//----------------------------------------------------------------------------
// eixx-specific error values.
//----------------------------------------------------------------------------
enum class eixx_error { ok = 0, eof = 1 };

class eixx_error_category : public std::error_category {
public:
  const char* name() const noexcept override { return "eixx"; }

  std::string message(int a_ev) const override {
    switch (static_cast<eixx_error>(a_ev)) {
      case eixx_error::ok:  return "ok";
      case eixx_error::eof: return "end of file";
    }
    return "unknown eixx error";
  }
};

inline const std::error_category& eixx_category()
{
  static const eixx_error_category s_category;
  return s_category;
}

inline std::error_code make_error_code(eixx_error a_e)
{
  return std::error_code(static_cast<int>(a_e), eixx_category());
}

} // namespace util
} // namespace eixx

namespace std {
template <>
struct is_error_code_enum<eixx::util::eixx_error> : true_type {};
} // namespace std

namespace eixx {
namespace util {

//----------------------------------------------------------------------------
// Converts an Asio error code to the std::error_code used by eixx's API.
//----------------------------------------------------------------------------
/// Standalone Asio reports std::error_code, so only the mapping is needed.
#if defined(EIXX_TRANSPORT_COROSIO)
// Corosio reports std::error_code values, so no mapping is needed.
inline std::error_code to_std_error(const std::error_code& a_ec)
{
  return a_ec;
}
#else
inline std::error_code to_std_error(const std::error_code& a_ec)
{
  if (!a_ec)
    return std::error_code();
  if (a_ec == ::asio::error::operation_aborted)
    return std::make_error_code(std::errc::operation_canceled);
  if (a_ec == ::asio::error::not_connected)
    return std::make_error_code(std::errc::not_connected);
  if (a_ec == ::asio::error::connection_aborted)
    return std::make_error_code(std::errc::connection_aborted);
  if (a_ec == ::asio::error::eof)
    return make_error_code(eixx_error::eof);
  if (a_ec.category() == std::generic_category())
    return std::error_code(a_ec.value(), std::generic_category());
  return std::error_code(a_ec.value(), std::system_category());
}
#endif

} // namespace util
} // namespace eixx
