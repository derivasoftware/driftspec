#ifndef DRIFTSPEC_TESTS_SUPPORT_ENV_HPP
#define DRIFTSPEC_TESTS_SUPPORT_ENV_HPP

#include <cstdlib>
#include <optional>
#include <string>

namespace drift {
namespace ds {
namespace test {

/// An environment variable set for one test and put back after it, set or unset as it was (DS-898; shared since
/// DS-1166, when the history test needed one too).
class Env {
 public:
  Env(const char* name, const char* value) : name_(name) {
    if (const char* was = std::getenv(name)) was_ = was;
    put(name, value);
  }
  ~Env() { put(name_, was_ ? was_->c_str() : nullptr); }
  Env(const Env&) = delete;
  Env& operator=(const Env&) = delete;

 private:
  /// `name` set to `value`, or unset when it is none: POSIX's setenv, or Windows' _putenv_s, where "" unsets (DS-915).
  static void put(const char* name, const char* value) {
#ifdef _WIN32
    _putenv_s(name, value ? value : "");
#else
    if (value)
      setenv(name, value, 1);
    else
      unsetenv(name);
#endif
  }
  const char* name_;
  std::optional<std::string> was_;
};

}  // namespace test
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_TESTS_SUPPORT_ENV_HPP
