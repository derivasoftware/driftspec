#ifndef DRIFTSPEC_API_LEFTOUT_HPP
#define DRIFTSPEC_API_LEFTOUT_HPP

namespace drift {
namespace ds {
namespace api {

/// Why a version a history is handed adds no step (DS-1082): No when it adds one.
enum class LeftOut { No, NoFiles, Unread, Same };

}  // namespace api
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_API_LEFTOUT_HPP
