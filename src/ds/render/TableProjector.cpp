#include "drift/ds/render/TableProjector.hpp"

#include "drift/core/text/Text.hpp"
#include "drift/ds/machine/Table.hpp"
#include "drift/ds/query/Filter.hpp"

namespace drift {
namespace ds {
namespace render {

using drift::core::text::splitTrimmed;

drift::core::render::IrDocument TableProjector::project(const model::Entity& diagram) const {
  drift::core::render::IrDocument out;
  const auto listed = [](const std::vector<std::string>& names) {
    std::string all;
    for (const std::string& name : names) all += (all.empty() ? "" : ", ") + name;
    return all;
  };
  const auto written = model_.tables().find(diagram.id);
  if (written != model_.tables().end() && !written->second.columns.empty()) {
    // written with its rows and columns (DS-268): the first column heads each row
    const drift::core::rules::Tabulated& t = written->second;
    drift::core::render::IrTable table{t.columns[0], std::vector<std::string>(t.columns.begin() + 1, t.columns.end()), {}};
    for (std::size_t r = 0; r < t.rows.size(); ++r) {
      drift::core::render::IrRow row{t.rows[r][0], "", {}, r < t.ids.size() ? t.ids[r] : std::string()};
      for (std::size_t c = 1; c < t.rows[r].size(); ++c)
        row.cells.push_back({t.rows[r][c], t.kinds[r][c].empty() ? "jump" : t.kinds[r][c], ""});
      table.rows.push_back(row);
    }
    out.table = table;
    return out;
  }
  for (const auto& id : query::StateFilter(splitTrimmed(diagram.field("include"), ',')).machines(model_)) {
    const machine::Table table(model_, *model_.find(id));
    drift::core::render::IrTable drawn{table.subject(), table.states(), {}};
    for (const machine::Row& row : table.rows()) {
      std::vector<drift::core::render::IrCell> cells;
      for (std::size_t i = 0; i < row.cells.size(); ++i) {
        const machine::Cell& cell = row.cells[i];
        const std::string& state = table.states()[i];
        if (!cell.against.empty())
          cells.push_back({listed(cell.against), "against",
                           listed(cell.against) + " calls " + row.event + " when it can be " + state + ": the machine has no jump here"});
        else if (cell.to.empty())
          cells.push_back({"", "none", ""});
        else
          cells.push_back({cell.to, "jump", row.event + " takes " + state + " to " + cell.to});
      }
      drawn.rows.push_back(
          {row.event, row.callers.empty() ? "" : row.event + " is called in " + listed(row.callers), cells, row.operation});
    }
    out.table = drawn;
    break;  // one machine is one table
  }
  if (!out.table) out.notice = "No state machine selected: include names what it is of (shop@order::Order)";
  return out;
}

}  // namespace render
}  // namespace ds
}  // namespace drift
