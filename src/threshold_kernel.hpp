#ifndef LMFLOW_TEMPLATE_THRESHOLD_KERNEL_HPP_
#define LMFLOW_TEMPLATE_THRESHOLD_KERNEL_HPP_

#include <cstdint>
#include <string>

#include <lmflow/flow.hpp>

namespace lmflow_template {

// Minimal, idiomatic Core ABI v6 / Plugin ABI v3 kernel:
//   - Declares static port contracts in GetContract() (visible to
//     `lmflow kernels --json --contracts`).
//   - Validates node options once in Initialize().
//   - Resets per-run counters in BeginRun() and logs a summary in EndRun().
//   - Emits scaled I64 packets tagged with metadata for `type: route`.
class ThresholdKernel : public lmflow::Kernel {
 public:
  static void GetContract(lmflow::Contract& c) {
    c.InputSetBuiltin(0, LMFLOW_TYPE_I64);
    c.OutputSetBuiltin(0, LMFLOW_TYPE_I64);
  }

  lmflow::Status Initialize(lmflow::Context& cc) override {
    threshold_ = cc.OptionI64("threshold", 10);
    scale_ = cc.OptionI64("scale", 1);
    if (scale_ == 0) {
      return cc.Fail("ThresholdKernel: options.scale must be non-zero");
    }
    return lmflow::Status::Ok();
  }

  lmflow::Status BeginRun(lmflow::Context& /*cc*/) override {
    items_processed_ = 0;
    items_above_ = 0;
    return lmflow::Status::Ok();
  }

  lmflow::Status Process(lmflow::Context& cc) override {
    int64_t value = 0;
    if (!cc.Input(0).AsI64(&value)) {
      return cc.Fail("ThresholdKernel: input 0 must be I64");
    }

    const int64_t scaled = value * scale_;
    const bool above = scaled >= threshold_;
    const int64_t delta = scaled - threshold_;

    lmflow::Packet out = lmflow::Packet::FromI64(scaled).At(cc.InputTimestamp());
    if (out.SetMetadata("above_threshold", above) != LMFLOW_OK ||
        out.SetMetadata("delta", delta) != LMFLOW_OK) {
      return cc.Fail("ThresholdKernel: failed to attach packet metadata");
    }

    ++items_processed_;
    cc.CounterAdd("items_processed", 1);
    if (above) {
      ++items_above_;
      cc.CounterAdd("items_above_threshold", 1);
    }

    cc.Emit(0, std::move(out));
    return lmflow::Status::Ok();
  }

  lmflow::Status EndRun(lmflow::Context& cc) override {
    const std::string summary =
        "ThresholdKernel run complete: processed=" + std::to_string(items_processed_) +
        ", above_threshold=" + std::to_string(items_above_);
    cc.LogInfo(summary.c_str());
    return lmflow::Status::Ok();
  }

 private:
  int64_t threshold_ = 10;
  int64_t scale_ = 1;
  int64_t items_processed_ = 0;
  int64_t items_above_ = 0;
};

}  // namespace lmflow_template

#endif  // LMFLOW_TEMPLATE_THRESHOLD_KERNEL_HPP_
