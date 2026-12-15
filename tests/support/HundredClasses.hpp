// CST-00001-3's workspace (DDEV-1655, DS-1184): what ds's commands are held to their budgets of instructions on. The
// qualification test draws it at a hundred classes; the generated checks' budget counts it at a hundred and two hundred.
#pragma once

#include <filesystem>
#include <fstream>
#include <string>

namespace drift {
namespace ds {
namespace test {

/// The workspace of `classes` classes in one file: each inherits from a third of its index, owns the next and has an
/// operation returning the seventh after it, every tenth a behaviour (DS-631); a class diagram of all and a sequence
/// diagram of the first behaviour.
class HundredClasses {
 public:
  static void write(const std::filesystem::path& file, int classes = 100) {
    std::ofstream ws(file);
    ws << "package big {\n  module m {\n";
    for (int i = 0; i < classes; ++i) {
      ws << "    class C" << i << (i > 0 ? " : C" + std::to_string((i - 1) / 3) : "") << " {\n      - owns next: C" << (i + 1) % classes
         << "\n      + run(a: int) -> C" << (i + 7) % classes << "\n    }\n";
      if (i % 10 == 0) ws << "    sequence C" << i << "::run {\n      self -> next.run(a)\n    }\n";
    }
    ws << "  }\n}\ndiagram CL_Big {\n  kind: class\n  include: big@*\n}\n";
    ws << "diagram SEQ_Run {\n  kind: sequence\n  include: big@m::C0::run\n  depth: *\n}\n";
  }
};

}  // namespace test
}  // namespace ds
}  // namespace drift
