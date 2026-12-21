#include <cstdlib>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>

#include <lmflow/flow.hpp>

#include "threshold_kernel.hpp"

namespace lmflow_template {
LMFLOW_REGISTER_KERNEL(ThresholdKernel);
}  // namespace lmflow_template

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::cerr << "CHECK FAILED at " << __FILE__ << ":" << __LINE__ << ": "   \
                << #cond << "\n";                                              \
      std::exit(1);                                                            \
    }                                                                          \
  } while (0)

namespace {

void TestBasicAndMetadata() {
  lmflow::KernelRunner runner("ThresholdKernel", 1, 1);
  CHECK(runner.set_options_json(R"({"threshold": 15, "scale": 3})").ok());
  CHECK(runner.initialize().ok());

  // Run 1: verify values, timestamps, and metadata.
  CHECK(runner.begin_run().ok());
  for (int64_t i = 0; i < 8; ++i) {
    CHECK(runner.add_input(0, lmflow::Packet::FromI64(i)).ok());
    CHECK(runner.process(i * 10).ok());

    std::optional<lmflow::Packet> out = runner.try_next(0);
    CHECK(out.has_value());
    int64_t scaled = 0;
    CHECK(out->AsI64(&scaled));
    CHECK(scaled == i * 3);
    CHECK(out->Timestamp() == i * 10);

    bool above = false;
    int64_t delta = 0;
    CHECK(out->Metadata("above_threshold", &above));
    CHECK(out->Metadata("delta", &delta));
    CHECK(above == (scaled >= 15));
    CHECK(delta == scaled - 15);
  }
  CHECK(runner.end_run().ok());

  // Run 2: confirm multi-run state resets cleanly via BeginRun/EndRun.
  CHECK(runner.begin_run().ok());
  CHECK(runner.add_input(0, lmflow::Packet::FromI64(10)).ok());
  CHECK(runner.process(100).ok());
  std::optional<lmflow::Packet> out = runner.try_next(0);
  CHECK(out.has_value());
  int64_t scaled = 0;
  CHECK(out->AsI64(&scaled) && scaled == 30);
  CHECK(runner.end_run().ok());
  CHECK(runner.shutdown().ok());
}

void TestOptionValidation() {
  lmflow::KernelRunner runner("ThresholdKernel", 1, 1);
  CHECK(runner.set_options_json(R"({"scale": 0})").ok());
  CHECK(!runner.initialize().ok());
  CHECK(runner.shutdown().ok());
}

void TestContractRejectsWrongType() {
  lmflow::KernelRunner runner("ThresholdKernel", 1, 1);
  CHECK(runner.initialize().ok());
  CHECK(runner.begin_run().ok());
  CHECK(runner.add_input(0, lmflow::Packet::FromStr("not-an-int")).ok());
  CHECK(!runner.process(0).ok());
  CHECK(runner.end_run(LMFLOW_TERMINATION_ERROR, "type mismatch").ok());
  CHECK(runner.shutdown().ok());
}

}  // namespace

int main() {
  TestBasicAndMetadata();
  TestOptionValidation();
  TestContractRejectsWrongType();
  std::cout << "threshold_kernel_test: all assertions passed\n";
  return 0;
}
