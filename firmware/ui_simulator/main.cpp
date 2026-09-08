#include <algorithm>
#include <cstdint>
#include <string_view>

#include "SDL2/SDL.h"
#include "enenra/presentation/display_ui.h"
#include "lvgl.h"
#include "src/drivers/sdl/lv_sdl_mouse.h"
#include "src/drivers/sdl/lv_sdl_window.h"

namespace {

constexpr std::int32_t kWidth = 480;
constexpr std::int32_t kHeight = 320;
constexpr std::uint32_t kMinimumDelayMs = 1;
constexpr std::uint32_t kMaximumDelayMs = 16;

}  // namespace

int main(const int argument_count, char** const arguments) {
  const bool capture = argument_count == 3 && std::string_view{arguments[1]} == "--screenshot";
  if (argument_count != 1 && !capture) {
    return 2;
  }

  lv_init();
  lv_display_t* const display = lv_sdl_window_create(kWidth, kHeight);
  if (display == nullptr) {
    return 1;
  }
  lv_sdl_window_set_title(display, "Enenra display workbench | 480 x 320");
  lv_indev_t* const mouse = lv_sdl_mouse_create();
  if (mouse == nullptr) {
    return 1;
  }
  lv_indev_set_display(mouse, display);

  enenra::presentation::DisplayUi ui{};
  if (!ui.create(display)) {
    return 1;
  }

  if (capture) {
    for (std::uint8_t frame = 0; frame < 8U; ++frame) {
      static_cast<void>(lv_timer_handler());
      SDL_Delay(kMaximumDelayMs);
    }
    auto* const renderer = static_cast<SDL_Renderer*>(lv_sdl_window_get_renderer(display));
    SDL_Surface* const surface =
        SDL_CreateRGBSurfaceWithFormat(0, kWidth, kHeight, 32, SDL_PIXELFORMAT_ARGB8888);
    if (renderer == nullptr || surface == nullptr ||
        SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, surface->pixels,
                             surface->pitch) != 0 ||
        SDL_SaveBMP(surface, arguments[2]) != 0) {
      SDL_FreeSurface(surface);
      return 1;
    }
    SDL_FreeSurface(surface);
    return 0;
  }

  while (true) {
    const std::uint32_t delay_ms = std::clamp(lv_timer_handler(), kMinimumDelayMs, kMaximumDelayMs);
    lv_delay_ms(delay_ms);
  }
}
