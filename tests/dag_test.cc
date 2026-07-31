#include "cpptools/dag.h"

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

namespace {

int failures = 0;

template <typename Actual, typename Expected>
void expect_eq(const Actual& actual, const Expected& expected, const char* name) {
  if (!(actual == expected)) {
    std::cerr << "FAIL " << name << ": expected " << expected << ", got "
              << actual << '\n';
    ++failures;
  }
}

void expect_true(bool actual, const char* name) {
  if (!actual) {
    std::cerr << "FAIL " << name << ": expected true\n";
    ++failures;
  }
}

void expect_false(bool actual, const char* name) {
  if (actual) {
    std::cerr << "FAIL " << name << ": expected false\n";
    ++failures;
  }
}

const char* edge_result_name(cpptools::AddEdgeResult result) {
  switch (result) {
    case cpptools::AddEdgeResult::kAdded:
      return "kAdded";
    case cpptools::AddEdgeResult::kAlreadyExists:
      return "kAlreadyExists";
    case cpptools::AddEdgeResult::kWouldCreateCycle:
      return "kWouldCreateCycle";
  }
  return "unknown";
}

void expect_edge_result(cpptools::AddEdgeResult actual,
                        cpptools::AddEdgeResult expected,
                        const char* name) {
  if (actual == expected) {
    return;
  }

  std::cerr << "FAIL " << name << ": expected " << edge_result_name(expected)
            << ", got " << edge_result_name(actual) << '\n';
  ++failures;
}

template <typename Value>
void expect_vector_eq(const std::vector<Value>& actual,
                      const std::vector<Value>& expected,
                      const char* name) {
  if (actual == expected) {
    return;
  }

  std::cerr << "FAIL " << name << ": expected " << expected.size()
            << " items, got " << actual.size() << '\n';
  ++failures;
}

std::size_t index_of(const std::vector<std::string>& values,
                     const std::string& target) {
  return static_cast<std::size_t>(
      std::find(values.begin(), values.end(), target) - values.begin());
}

void expect_before(const std::vector<std::string>& order,
                   const std::string& before,
                   const std::string& after,
                   const char* name) {
  if (index_of(order, before) < index_of(order, after)) {
    return;
  }

  std::cerr << "FAIL " << name << ": expected " << before << " before "
            << after << '\n';
  ++failures;
}

}  // namespace

int main() {
  cpptools::Dag<std::string> graph;

  expect_true(graph.empty(), "new graph is empty");
  expect_true(graph.add_node("compile"), "add_node inserts new node");
  expect_false(graph.add_node("compile"), "add_node rejects duplicate node");

  expect_edge_result(graph.add_edge("fetch", "parse"),
                     cpptools::AddEdgeResult::kAdded,
                     "add_edge creates missing endpoint nodes");
  expect_edge_result(graph.add_edge("parse", "compile"),
                     cpptools::AddEdgeResult::kAdded,
                     "add_edge inserts dependency");
  expect_edge_result(graph.add_edge("compile", "link"),
                     cpptools::AddEdgeResult::kAdded,
                     "add_edge inserts terminal dependency");
  expect_edge_result(graph.add_edge("parse", "test"),
                     cpptools::AddEdgeResult::kAdded,
                     "add_edge supports branching");

  expect_edge_result(graph.add_edge("parse", "compile"),
                     cpptools::AddEdgeResult::kAlreadyExists,
                     "add_edge reports duplicate edge");
  expect_edge_result(graph.add_edge("link", "fetch"),
                     cpptools::AddEdgeResult::kWouldCreateCycle,
                     "add_edge rejects transitive cycle");
  expect_edge_result(graph.add_edge("test", "test"),
                     cpptools::AddEdgeResult::kWouldCreateCycle,
                     "add_edge rejects self edge");

  expect_eq(graph.node_count(), static_cast<std::size_t>(5),
            "node_count includes auto-created nodes");
  expect_eq(graph.edge_count(), static_cast<std::size_t>(4),
            "edge_count ignores duplicate and rejected edges");
  expect_true(graph.contains("fetch"), "contains finds node");
  expect_false(graph.contains("package"), "contains misses absent node");
  expect_true(graph.contains_edge("parse", "compile"),
              "contains_edge finds edge");
  expect_false(graph.contains_edge("link", "fetch"),
               "contains_edge misses rejected cycle edge");

  expect_vector_eq(graph.nodes(),
                   std::vector<std::string>{"compile", "fetch", "link",
                                            "parse", "test"},
                   "nodes returns sorted node list");
  expect_vector_eq(graph.successors("parse"),
                   std::vector<std::string>{"compile", "test"},
                   "successors returns sorted outgoing neighbors");
  expect_vector_eq(graph.predecessors("compile"),
                   std::vector<std::string>{"parse"},
                   "predecessors returns incoming neighbors");

  expect_true(graph.has_path("fetch", "link"),
              "has_path follows transitive edges");
  expect_true(graph.has_path("fetch", "fetch"),
              "has_path treats existing node as zero-length path");
  expect_false(graph.has_path("link", "fetch"),
               "has_path does not invent reverse edge");
  expect_false(graph.has_path("missing", "fetch"),
               "has_path misses absent endpoint");

  const std::vector<std::string> order = graph.topological_sort();
  expect_eq(order.size(), graph.node_count(),
            "topological_sort returns every node");
  expect_before(order, "fetch", "parse",
                "topological_sort orders fetch before parse");
  expect_before(order, "parse", "compile",
                "topological_sort orders parse before compile");
  expect_before(order, "compile", "link",
                "topological_sort orders compile before link");
  expect_before(order, "parse", "test",
                "topological_sort orders parse before test");

  graph.clear();
  expect_true(graph.empty(), "clear removes nodes");
  expect_eq(graph.edge_count(), static_cast<std::size_t>(0),
            "clear resets edge_count");

  const cpptools::ExecutableNode prepare{
      "prepare", "/bin/sh", {"-c", "printf ready; printf warn >&2"}};
  const cpptools::ExecutableNode compile{"compile",
                                         "/bin/sh",
                                         {"-c", "cat; printf err >&2; exit 7"}};

  const cpptools::ExecutionResult prepare_result = prepare.execute();
  expect_eq(prepare_result.exit_code, 0,
            "ExecutableNode execute returns success");
  expect_eq(prepare_result.stdout_data, "ready",
            "ExecutableNode execute captures stdout");
  expect_eq(prepare_result.stderr_data, "warn",
            "ExecutableNode execute captures stderr");

  const cpptools::ExecutionResult compile_result =
      compile.execute("source input\n");
  expect_eq(compile_result.exit_code, 7,
            "ExecutableNode execute returns child exit code");
  expect_eq(compile_result.stdout_data, "source input\n",
            "ExecutableNode execute writes stdin and captures stdout");
  expect_eq(compile_result.stderr_data, "err",
            "ExecutableNode execute captures stderr with stdin");

  cpptools::Dag<cpptools::ExecutableNode> task_graph;
  expect_true(task_graph.add_node(prepare),
              "Dag accepts ExecutableNode as node");
  expect_false(task_graph.add_node(prepare),
               "Dag rejects duplicate ExecutableNode");
  expect_edge_result(task_graph.add_edge(prepare, compile),
                     cpptools::AddEdgeResult::kAdded,
                     "Dag accepts ExecutableNode edge");
  expect_true(task_graph.contains_edge(prepare, compile),
              "Dag tracks ExecutableNode edge");
  expect_vector_eq(task_graph.topological_sort(),
                   std::vector<cpptools::ExecutableNode>{prepare, compile},
                   "Dag topologically sorts ExecutableNode values");

  return failures == 0 ? 0 : 1;
}
