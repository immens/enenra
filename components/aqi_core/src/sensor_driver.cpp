#include "aqi/core/sensor_driver.h"

namespace aqi::core {

OperationStatus map_io_status(const IoStatus status) noexcept {
  switch (status) {
    case IoStatus::ok:
      return OperationStatus::ok;
    case IoStatus::nack:
      return OperationStatus::nack;
    case IoStatus::timeout:
      return OperationStatus::timeout;
    case IoStatus::bus_error:
      return OperationStatus::bus_error;
  }
  return OperationStatus::bus_error;
}

}  // namespace aqi::core
