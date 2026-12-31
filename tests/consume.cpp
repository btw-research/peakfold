#include <array>
#include <cmath>
#include <cstdlib>
#include <peakfold.h>

int main() {
  std::array<float, 512> xy{};
  for (std::size_t i = 0; i < xy.size() / 2; i++)
    xy[2 * i] = static_cast<float>(std::sin(i * .27));
  pf_plan h;
  pf_init(&h, 48000);
  pf_channel left{};
  pf_scan right{};
  return pf_push(&h, &left, xy.data(), xy.size() / 2, 2) > .99 &&
                 pf_accumulate(&h, &right, xy.data() + 1, xy.size() / 2, 2) == 0
             ? EXIT_SUCCESS
             : EXIT_FAILURE;
}
