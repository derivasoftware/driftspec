#include "drift/ds/model/SequenceTree.hpp"

#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace model {

bool SequenceTree::isBranch(const Entity& e) { return e.kind == Kind::Frame && e.field("kind") == "branch"; }

SequenceTree::SequenceTree(const Model& model, const std::string& sequence) : model_(model) { walk(sequence, ""); }

// What the sequence or a frame holds, in the order written: a message takes the next place; a frame
// opens before what it holds; a branch is a side of the frame around it, never a frame of its own.
void SequenceTree::walk(const std::string& holder, const std::string& frame) {
  for (const auto& id : model_.index().children(holder)) {
    const Entity* step = model_.find(id);
    if (!step) continue;
    frameOf_[id] = frame;
    // which side of a frame it lies on is told here, once, instead of by a walk up for each question (DS-345)
    for (const auto& [f, side] : around_)
      if (side > 0) sideOf_[{f, id}] = side;
    if (step->kind == Kind::Message) {
      order_[id] = static_cast<int>(messages_.size());
      messages_.push_back(id);
      for (std::string f = frame; !f.empty() && first_[f].empty(); f = frameOf_[f]) first_[f] = id;
      for (const auto& at : around_) firstOf_.emplace(at, id);
    } else if (step->kind == Kind::Frame && isBranch(*step)) {
      std::vector<std::string>& sides = written_[frame];
      around_.push_back({frame, static_cast<int>(sides.size())});
      sides.push_back(id);
      walk(id, frame);  // its steps are the alt's, on one side
      around_.pop_back();
    } else if (step->kind == Kind::Frame) {
      frames_.push_back(id);
      at_[id] = static_cast<int>(messages_.size());
      first_[id] = "";
      walk(id, id);
    }
  }
}

int SequenceTree::orderOf(const std::string& message) const {
  const auto found = order_.find(message);
  return found == order_.end() ? -1 : found->second;
}

std::string SequenceTree::frameOf(const std::string& id) const {
  const auto found = frameOf_.find(id);
  return found == frameOf_.end() ? "" : found->second;
}

int SequenceTree::at(const std::string& frame) const {
  const auto found = at_.find(frame);
  return found == at_.end() ? -1 : found->second;
}

std::string SequenceTree::first(const std::string& frame) const {
  const auto found = first_.find(frame);
  return found == first_.end() ? "" : found->second;
}

std::vector<std::string> SequenceTree::sides(const std::string& frame) const {
  const auto found = written_.find(frame);
  return found == written_.end() ? std::vector<std::string>{} : found->second;
}

bool SequenceTree::twoSides(const std::string& frame) const {
  const int count = static_cast<int>(sides(frame).size());
  for (int side = 1; side < count; ++side)
    if (!firstOf(frame, side).empty() || !scenario(frame, side).empty()) return true;
  return false;
}

bool SequenceTree::hasElse(const std::string& frame) const {
  const auto found = written_.find(frame);
  if (found == written_.end() || found->second.size() < 2) return false;
  return model_.find(found->second.back())->name == "else";  // told by what it is: an else if may say no condition
}

std::string SequenceTree::firstOf(const std::string& frame, int side) const {
  const auto found = firstOf_.find({frame, side});
  return found == firstOf_.end() ? "" : found->second;
}

int SequenceTree::sideOf(const std::string& frame, const std::string& id) const {
  const auto found = sideOf_.find({frame, id});
  return found == sideOf_.end() ? 0 : found->second;
}

std::string SequenceTree::scenario(const std::string& frame, int side) const {
  const Entity* f = model_.find(frame);
  if (!f) return "";
  if (f->field("kind") != "alt") return side > 0 ? "" : f->field("scenario");
  const Entity* written = model_.find(Identity(frame).branch(side).text());
  return written ? written->field("scenario") : "";
}

std::vector<std::string> SequenceTree::inside(const std::string& frame, int side) const {
  std::vector<std::string> out;
  for (const auto& f : frames_)
    if (frameOf(f) == frame && sideOf(frame, f) == side) out.push_back(f);
  return out;
}

}  // namespace model
}  // namespace ds
}  // namespace drift
