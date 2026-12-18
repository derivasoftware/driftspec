#ifndef DRIFTSPEC_MODEL_NAMES_HPP
#define DRIFTSPEC_MODEL_NAMES_HPP

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <thread>
#include <vector>

namespace drift {
namespace ds {
namespace model {

/// Every name the models of one run keep, each once, at an address that never moves (DS-1322): the ids a relation's
/// ends and kind are indexed by, and the text a bound fragment may hold across versions. Append-only: a name is never
/// removed and its text never moves, so a view of it is good for as long as the store lives. Shared by every model
/// that one workspace or one history builds, and by a model's copy, through a std::shared_ptr.
///
/// Single-threaded by contract (CST-00732-1): one thread at a time asks a model, and the store is the models'. A debug
/// build refuses any use from a thread other than the one that made it, so a server or a language service that asks
/// models from another thread fails a test instead of racing. -jN puts two things on executor threads, and neither
/// reaches a model: Parser::parseAll parses file texts with tree-sitter (Workspace::parse, History::add), and the delta
/// Ladder (match, side) works on FactBases that FactsExport filled on the calling thread, with MatchHints that copied
/// what it reads from the models into maps of its own when added. The models, and so the store, stay on the thread
/// that binds and checks them.
class Names {
 public:
  using Id = std::uint32_t;
  static constexpr Id kNone = 0xFFFFFFFFu;  ///< no name: a text the store does not hold

  Names();
  Names(const Names& other) = delete;  ///< shared, never copied: a copy would leave every view pointing into the other
  Names& operator=(const Names& other) = delete;

  /// Its id, adding it when new; `text` may be a view of a name it holds.
  Id intern(std::string_view text);
  /// The text it holds for `text`, added when new: a view good for the store's whole life.
  std::string_view held(std::string_view text) { return this->text(intern(text)); }
  /// Its id, or kNone; adds nothing.
  Id find(std::string_view text) const;
  /// The text of an id; never moves.
  std::string_view text(Id id) const;
  std::size_t size() const { return texts_.size(); }  ///< how many names
  std::size_t bytes() const { return bytes_; }        ///< the text it keeps, in its blocks

 private:
  static constexpr std::size_t kBlock = 64 * 1024;  ///< a block of text; a longer name gets one of its own
  void owned() const;                               ///< refused in a debug build from another thread
  static std::uint32_t hash(std::string_view text);
  std::size_t slotOf(std::string_view text, std::uint32_t h) const;  ///< its slot, or the empty one it would take
  void grow();                                                       ///< twice the slots, every id placed again
  // Text to id in an open-addressing table of ids over the texts the blocks keep: each text is kept once, with no
  // allocation per name (DS-1322).
  std::vector<std::uint32_t> slots_;             ///< an id plus one, 0 for empty; a power of two, kept under three quarters full
  std::vector<std::uint32_t> hashes_;            ///< each id's hash
  std::vector<std::string_view> texts_;          ///< id to its text, in the blocks
  std::vector<std::unique_ptr<char[]>> blocks_;  ///< the text, in blocks that never move
  std::vector<std::unique_ptr<char[]>> large_;   ///< a long name, each in a block of its own
  std::size_t used_ = 0;                         ///< what the last block holds
  std::size_t room_ = 0;                         ///< and what it can
  std::size_t bytes_ = 0;
  std::thread::id owner_;  ///< the thread that made it
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_NAMES_HPP
