#include "enenra/presentation/metric_presentation.h"

namespace enenra::presentation {
namespace {

constexpr MetricPresentationDescriptor kUnknown{core::CapabilityId::count, MetricGroup::auxiliary,
                                                false};

}  // namespace

const MetricPresentationDescriptor& metric_presentation_descriptor(
    const core::CapabilityId capability) noexcept {
  const auto index = static_cast<std::size_t>(capability);
  return index < kMetricPresentationCatalog.size() ? kMetricPresentationCatalog[index] : kUnknown;
}

std::string_view to_string(const MetricGroup group) noexcept {
  switch (group) {
    case MetricGroup::gases:
      return "gases";
    case MetricGroup::particles:
      return "particles";
    case MetricGroup::microclimate:
      return "microclimate";
    case MetricGroup::count:
    case MetricGroup::auxiliary:
      return "auxiliary";
  }
  return "auxiliary";
}

}  // namespace enenra::presentation
