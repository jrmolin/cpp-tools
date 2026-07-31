#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace cpptools {

enum class AddEdgeResult {
  kAdded,
  kAlreadyExists,
  kWouldCreateCycle,
};

// Directed acyclic graph for node types that can be ordered with std::less.
template <typename Node>
class Dag {
 public:
  bool empty() const { return adjacency_.empty(); }
  std::size_t node_count() const { return adjacency_.size(); }
  std::size_t edge_count() const { return edge_count_; }

  bool add_node(const Node& node) {
    return adjacency_.emplace(node, NodeSet{}).second;
  }

  AddEdgeResult add_edge(const Node& from, const Node& to) {
    if (equivalent(from, to) || has_path(to, from)) {
      return AddEdgeResult::kWouldCreateCycle;
    }

    auto from_insertion = adjacency_.emplace(from, NodeSet{});
    auto from_it = from_insertion.first;
    adjacency_.emplace(to, NodeSet{});

    const auto edge_insertion = from_it->second.insert(to);
    if (!edge_insertion.second) {
      return AddEdgeResult::kAlreadyExists;
    }

    ++edge_count_;
    return AddEdgeResult::kAdded;
  }

  bool contains(const Node& node) const {
    return adjacency_.find(node) != adjacency_.end();
  }

  bool contains_edge(const Node& from, const Node& to) const {
    const auto found = adjacency_.find(from);
    return found != adjacency_.end() &&
           found->second.find(to) != found->second.end();
  }

  std::vector<Node> nodes() const {
    std::vector<Node> result;
    result.reserve(adjacency_.size());
    for (const auto& entry : adjacency_) {
      result.push_back(entry.first);
    }
    return result;
  }

  std::vector<Node> successors(const Node& node) const {
    const auto found = adjacency_.find(node);
    if (found == adjacency_.end()) {
      return {};
    }
    return std::vector<Node>(found->second.begin(), found->second.end());
  }

  std::vector<Node> predecessors(const Node& node) const {
    std::vector<Node> result;
    if (!contains(node)) {
      return result;
    }

    for (const auto& entry : adjacency_) {
      if (entry.second.find(node) != entry.second.end()) {
        result.push_back(entry.first);
      }
    }
    return result;
  }

  bool has_path(const Node& from, const Node& to) const {
    if (!contains(from) || !contains(to)) {
      return false;
    }
    if (equivalent(from, to)) {
      return true;
    }

    std::set<Node> visited;
    std::vector<Node> stack = {from};
    while (!stack.empty()) {
      const Node current = stack.back();
      stack.pop_back();

      const auto visit_insertion = visited.insert(current);
      if (!visit_insertion.second) {
        continue;
      }

      const auto found = adjacency_.find(current);
      if (found == adjacency_.end()) {
        continue;
      }

      for (const Node& successor : found->second) {
        if (equivalent(successor, to)) {
          return true;
        }
        if (visited.find(successor) == visited.end()) {
          stack.push_back(successor);
        }
      }
    }

    return false;
  }

  std::vector<Node> topological_sort() const {
    std::map<Node, std::size_t> incoming_edges;
    for (const auto& entry : adjacency_) {
      incoming_edges.emplace(entry.first, 0);
    }
    for (const auto& entry : adjacency_) {
      for (const Node& successor : entry.second) {
        ++incoming_edges[successor];
      }
    }

    std::set<Node> ready;
    for (const auto& entry : incoming_edges) {
      if (entry.second == 0) {
        ready.insert(entry.first);
      }
    }

    std::vector<Node> result;
    result.reserve(adjacency_.size());
    while (!ready.empty()) {
      const Node current = *ready.begin();
      ready.erase(ready.begin());
      result.push_back(current);

      const auto found = adjacency_.find(current);
      if (found == adjacency_.end()) {
        continue;
      }
      for (const Node& successor : found->second) {
        --incoming_edges[successor];
        if (incoming_edges[successor] == 0) {
          ready.insert(successor);
        }
      }
    }

    return result;
  }

  void clear() {
    adjacency_.clear();
    edge_count_ = 0;
  }

 private:
  using NodeSet = std::set<Node>;

  bool equivalent(const Node& left, const Node& right) const {
    return !less_(left, right) && !less_(right, left);
  }

  std::less<Node> less_;
  std::map<Node, NodeSet> adjacency_;
  std::size_t edge_count_ = 0;
};

struct ExecutionResult {
  int exit_code = -1;
  std::string stdout_data;
  std::string stderr_data;
};

struct ExecutableNode {
  std::string name;
  std::string execution_path;
  std::vector<std::string> arguments;

  // Returns the child exit code, 128 + signal for signaled children, or -1 on
  // fork/wait/setup failure. stdout and stderr are captured separately.
  ExecutionResult execute() const;
  ExecutionResult execute(std::string_view stdin_data) const;

  bool operator<(const ExecutableNode& other) const;
  bool operator==(const ExecutableNode& other) const;
};

}  // namespace cpptools
