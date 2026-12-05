#include "drift/ds/app/Jobs.hpp"

#include <cctype>

namespace drift {
namespace ds {
namespace app {

std::string Jobs::why(const std::string& written) {
  bool digits = !written.empty() && written.size() < 10;  // up to 999,999,999: more is no machine's threads
  for (const char c : written) digits = digits && std::isdigit(static_cast<unsigned char>(c)) != 0;
  if (digits && written.find_first_not_of('0') != std::string::npos) return "";
  return "takes a whole number, 1 or more, not " + written;
}

// named as CLI11 names a positive number, so the help reads as before
CLI::Validator Jobs::validator() { return CLI::Validator(&Jobs::why, "POSITIVE"); }

}  // namespace app
}  // namespace ds
}  // namespace drift
