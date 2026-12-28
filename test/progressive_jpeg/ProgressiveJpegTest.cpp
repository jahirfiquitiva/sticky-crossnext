#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>

#include "GrayScaler.h"
#include "ProgressiveJpeg.h"

namespace {

constexpr int WIDTH = 90, HEIGHT = 70;

// checkers.jpg holds this picture, in color at half resolution and with restart markers.
int pixel(int x, int y) { return (x / 5 + y / 7) % 2 ? 40 : 215; }

struct Input {
  std::vector<uint8_t> bytes;
  size_t at = 0;
  static int read(void* context, uint8_t* out, int count) {
    auto& self = *static_cast<Input*>(context);
    const int size = std::min<int>(count, self.bytes.size() - self.at);
    std::copy_n(self.bytes.begin() + self.at, size, out);
    self.at += size;
    return size;
  }
};

std::vector<uint8_t> fixture() {
  std::ifstream file(CHECKERS_JPG, std::ios::binary);
  return {std::istreambuf_iterator<char>(file), {}};
}

struct Picture {
  int width = 0;
  std::vector<uint8_t> gray;
  static bool rows(void* context, const uint8_t* gray, int stride, int, int count) {
    auto& self = *static_cast<Picture*>(context);
    for (int n = 0; n < count; ++n)
      self.gray.insert(self.gray.end(), gray + n * stride, gray + n * stride + self.width);
    return true;
  }
};

bool decode(std::vector<uint8_t> bytes, int k, Picture& picture) {
  Input input{std::move(bytes)};
  auto jpeg = std::make_unique<ProgressiveJpeg>();
  if (!jpeg->open(Input::read, &input)) return false;
  std::vector<uint64_t> memory(jpeg->memoryFor(k) / sizeof(uint64_t) + 1);
  picture.width = jpeg->scaledWidth(k);
  return jpeg->decode(k, memory.data(), Picture::rows, &picture, nullptr, nullptr);
}

}  // namespace

TEST(ProgressiveJpeg, ReadsEveryPass) {
  Picture picture;
  ASSERT_TRUE(decode(fixture(), 8, picture));
  ASSERT_EQ(picture.gray.size(), size_t(WIDTH * HEIGHT));
  int error = 0;
  for (int y = 0; y < HEIGHT; ++y)
    for (int x = 0; x < WIDTH; ++x) error += std::abs(picture.gray[y * WIDTH + x] - pixel(x, y));
  // The first pass on its own is off by more than 60.
  EXPECT_LT(error / (WIDTH * HEIGHT), 4);
}

TEST(ProgressiveJpeg, ReadsAtHalfSize) {
  Picture picture;
  ASSERT_TRUE(decode(fixture(), 4, picture));
  ASSERT_EQ(picture.gray.size(), size_t(WIDTH / 2 * HEIGHT / 2));
  int error = 0;
  for (int y = 0; y < HEIGHT; y += 2)
    for (int x = 0; x < WIDTH; x += 2) {
      const int mean = (pixel(x, y) + pixel(x + 1, y) + pixel(x, y + 1) + pixel(x + 1, y + 1)) / 4;
      error += std::abs(picture.gray[y / 2 * (WIDTH / 2) + x / 2] - mean);
    }
  EXPECT_LT(error / (WIDTH / 2 * HEIGHT / 2), 16);
}

TEST(ProgressiveJpeg, DamagedFilesNeverReadOutOfBounds) {
  const auto source = fixture();
  for (size_t size = 0; size < source.size(); size += 13) {
    Picture picture;
    decode({source.begin(), source.begin() + size}, 5, picture);
  }
  std::srand(1);
  for (int n = 0; n < 2000; ++n) {
    auto bytes = source;
    for (int change = 0; change < 4; ++change) bytes[2 + std::rand() % (bytes.size() - 2)] = uint8_t(std::rand());
    Picture picture;
    decode(std::move(bytes), 1 + n % 8, picture);
  }
}

TEST(GrayScaler, AveragesTheSourcePixels) {
  std::vector<uint8_t> output;
  GrayScaler scaler;
  ASSERT_TRUE(scaler.begin(
      5, 3, 2, 2,
      [](void* context, const uint8_t* gray, int) {
        static_cast<std::vector<uint8_t>*>(context)->insert(static_cast<std::vector<uint8_t>*>(context)->end(), gray,
                                                            gray + 2);
        return true;
      },
      &output));
  const uint8_t black[5] = {}, line[5] = {0, 0, 0, 0, 250};
  EXPECT_TRUE(scaler.row(black) && scaler.row(line) && scaler.row(line));
  // The bright column fills 1 of the 2.5 on the right, and a third and all of each row.
  EXPECT_EQ(output, (std::vector<uint8_t>{0, 33, 0, 100}));
  EXPECT_FALSE(GrayScaler().begin(5, 3, 6, 2, nullptr, nullptr));
}
