#include "sgp4x_algorithm.h"

namespace enenra::sensors::sgp4x {

void GasIndexAlgorithm::reset(const Model model) noexcept {
  model_ = model;
  GasIndexAlgorithm_init(&voc_, GasIndexAlgorithm_ALGORITHM_TYPE_VOC);
  GasIndexAlgorithm_init(&nox_, GasIndexAlgorithm_ALGORITHM_TYPE_NOX);
  initialized_ = true;
}

bool GasIndexAlgorithm::process(const RawSignals raw, Indices& output) noexcept {
  if (!initialized_ || raw.voc == 0U || raw.voc >= 65'000U ||
      (model_ == Model::sgp41 && (raw.nox == 0U || raw.nox >= 65'000U))) {
    return false;
  }
  std::int32_t voc{};
  std::int32_t nox{};
  GasIndexAlgorithm_process(&voc_, raw.voc, &voc);
  if (model_ == Model::sgp41) {
    GasIndexAlgorithm_process(&nox_, raw.nox, &nox);
  }
  if (voc < 0 || voc > 500 || nox < 0 || nox > 500) {
    return false;
  }
  output = {.voc = static_cast<std::uint32_t>(voc), .nox = static_cast<std::uint32_t>(nox)};
  return true;
}

}  // namespace enenra::sensors::sgp4x
