#ifndef DRIFTSPEC_TESTS_SUPPORT_IRJSON_HPP
#define DRIFTSPEC_TESTS_SUPPORT_IRJSON_HPP

#include <optional>
#include <string>

#include "drift/core/emit/JsonSink.hpp"
#include "drift/ds/format/DescriptionFactory.hpp"
#include "drift/ds/render/IrExport.hpp"

namespace drift {
namespace ds {
namespace test {

/// The render-IR of `diagramId`, as a door writes it (DS-418): the document IrExport makes, described into a compact
/// JSON sink whose key-order check is on; empty when the model declares no such diagram.
inline std::string irJson(const drift::ds::render::IrExport& exporter, const std::string& diagramId) {
  const std::optional<drift::core::render::IrDocument> document = exporter.document(diagramId);
  if (!document) return "";
  drift::core::emit::JsonSink sink(false, true);
  drift::ds::format::DescriptionFactory::ir(*document)->describe(sink);
  return sink.result();
}

}  // namespace test
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_TESTS_SUPPORT_IRJSON_HPP
