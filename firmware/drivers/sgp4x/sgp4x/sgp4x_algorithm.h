#pragma once

/// @file
/// @brief Fixed-storage adapter for the pinned Sensirion VOC/NOx Index estimators.

#include <cstdint>

#include "sgp4x_protocol.h"

extern "C" {
#include "sensirion_gas_index_algorithm.h"
}

namespace enenra::sensors::sgp4x {

struct Indices {
  std::uint32_t voc{};
  std::uint32_t nox{};
};

/// Called only by the owning driver, once per accepted one-second raw sample.
/// Missing samples are skipped, not replayed. Reset only on a full measurement restart.
class GasIndexAlgorithm final {
 public:
  void reset(Model model) noexcept;
  /// Returns zero during vendor blackout. Rejects invalid input without advancing either estimator.
  [[nodiscard]] bool process(RawSignals raw, Indices& output) noexcept;

 private:
  GasIndexAlgorithmParams voc_{};
  GasIndexAlgorithmParams nox_{};
  Model model_{Model::sgp40};
  bool initialized_{};
};

static_assert(sizeof(GasIndexAlgorithmParams) == 164U);

}  // namespace enenra::sensors::sgp4x
