#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <vector>

#include "Epub/BookMetadataCache.h"
#include "ZipFile.h"

namespace {

std::string chapterHref(const int i) { return "OEBPS/Text/chapter" + std::to_string(i) + ".xhtml"; }

// Writes book.bin through the cache's own writer and returns each chapter's cumulative size.
std::vector<uint32_t> buildBook(const std::string& dir, const int spineCount) {
  zipEntrySizes.clear();
  std::vector<uint32_t> cumulative;
  for (int i = 0; i < spineCount; i++) {
    const uint32_t bytes = i % 37 == 5 ? 0 : 1500 + static_cast<uint32_t>(i) * 7919 % 30000;
    zipEntrySizes[chapterHref(i)] = bytes;
    cumulative.push_back((i > 0 ? cumulative.back() : 0) + bytes);
  }
  BookMetadataCache cache(dir);
  EXPECT_TRUE(cache.beginWrite() && cache.beginContentOpfPass());
  for (int i = 0; i < spineCount; i++) cache.createSpineEntry(chapterHref(i));
  EXPECT_TRUE(cache.endContentOpfPass() && cache.beginTocPass());
  for (int i = 0; i < spineCount; i++) cache.createTocEntry("Chapter " + std::to_string(i), chapterHref(i), "", 1);
  EXPECT_TRUE(cache.endTocPass() && cache.endWrite());
  EXPECT_TRUE(cache.buildBookBin("book.epub", {}));
  return cumulative;
}

}  // namespace

TEST(BookMetadataCacheSizes, ProgressSizesMatchTheLoadedBook) {
  const auto dir = std::filesystem::temp_directory_path() / "crosspoint-progress-sizes";
  for (const int count : {1, 30, 5000}) {
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    const auto cumulative = buildBook(dir.string(), count);
    uint32_t before = 0, through = 0, total = 0, first = 0;
    for (const int spine : {0, count / 2, count - 1, count}) {
      ASSERT_TRUE(BookMetadataCache::readProgressSizes(dir.string(), spine, before, through, total, first));
      EXPECT_EQ(first, cumulative.front());
      EXPECT_EQ(total, cumulative.back());
      EXPECT_EQ(before, spine ? cumulative[spine - 1] : 0);
      EXPECT_EQ(through, cumulative[std::min(spine, count - 1)]);
    }
    EXPECT_FALSE(BookMetadataCache::readProgressSizes(dir.string(), count + 1, before, through, total, first));
    std::filesystem::resize_file(dir / "book.bin", 8);
    EXPECT_FALSE(BookMetadataCache::readProgressSizes(dir.string(), 0, before, through, total, first));
  }
  std::filesystem::remove_all(dir);
}
