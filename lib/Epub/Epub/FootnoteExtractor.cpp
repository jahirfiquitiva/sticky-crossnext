#include "FootnoteExtractor.h"

#include <FsHelpers.h>
#include <Logging.h>
#include <Print.h>

#include "../Epub.h"
#include "FootnoteHtmlExtractor.h"

namespace {

constexpr size_t MAX_ANCHORLESS_NOTE_BYTES = 8 * 1024;
constexpr size_t STREAM_CHUNK_SIZE = 4096;

class FootnoteExtractorSink final : public Print {
 public:
  explicit FootnoteExtractorSink(FootnoteHtmlExtractor& extractor) : extractor_(extractor) {}

  size_t write(uint8_t value) override { return write(&value, 1); }

  size_t write(const uint8_t* bytes, const size_t count) override {
    if (extractor_.isDone()) return 0;
    if (!extractor_.feed(reinterpret_cast<const char*>(bytes), count, false)) {
      failed_ = true;
      return 0;
    }
    return extractor_.isDone() ? 0 : count;
  }

  bool failed() const { return failed_; }

 private:
  FootnoteHtmlExtractor& extractor_;
  bool failed_ = false;
};

}  // namespace

bool resolveEpubLink(const Epub& epub, const int currentSpineIndex, const std::string& href, int& targetSpineIndex,
                     std::string& targetItemPath, std::string& anchor) {
  targetSpineIndex = -1;
  targetItemPath.clear();
  anchor.clear();
  if (href.empty()) return false;

  const size_t hashPos = href.find('#');
  const std::string rawFile = hashPos != std::string::npos ? href.substr(0, hashPos) : href;
  if (hashPos != std::string::npos && hashPos + 1 < href.size()) {
    anchor = FsHelpers::decodeUriEscapes(href.substr(hashPos + 1));
  }

  const int spineCount = epub.getSpineItemsCount();
  if (rawFile.empty()) {
    if (currentSpineIndex < 0 || currentSpineIndex >= spineCount) return false;
    targetSpineIndex = currentSpineIndex;
    targetItemPath = epub.getSpineItem(currentSpineIndex).href;
    return !targetItemPath.empty();
  }

  std::string baseDir;
  if (currentSpineIndex >= 0 && currentSpineIndex < spineCount) {
    const std::string& currentHref = epub.getSpineItem(currentSpineIndex).href;
    const size_t slash = currentHref.find_last_of('/');
    if (slash != std::string::npos) {
      baseDir = currentHref.substr(0, slash + 1);
    }
  }

  const std::string relativeCandidate = FsHelpers::normalisePath(baseDir + FsHelpers::decodeUriEscapes(rawFile));
  for (int i = 0; i < spineCount; ++i) {
    const auto spineHref = epub.getSpineItem(i).href;
    if (spineHref == relativeCandidate) {
      targetSpineIndex = i;
      targetItemPath = spineHref;
      return true;
    }
  }

  targetSpineIndex = epub.resolveHrefToSpineIndex(href);
  if (targetSpineIndex >= 0 && targetSpineIndex < spineCount) {
    targetItemPath = epub.getSpineItem(targetSpineIndex).href;
    return !targetItemPath.empty();
  }

  // Allow non-spine EPUB resources (popup-only footnote files) to be read directly.
  targetItemPath = relativeCandidate;
  return !targetItemPath.empty();
}

ExtractedFootnote extractEpubFootnote(const Epub& epub, const int currentSpineIndex, const std::string& href) {
  ExtractedFootnote result;
  if (!resolveEpubLink(epub, currentSpineIndex, href, result.targetSpineIndex, result.targetItemPath, result.anchor)) {
    return result;
  }

  // Anchorless links to large chapters (e.g. inline HTML TOC links) should jump
  // directly rather than previewing a whole chapter in a footnote popup.
  if (result.anchor.empty()) {
    size_t itemSize = 0;
    if (!epub.getItemSize(result.targetItemPath, &itemSize) || itemSize == 0 || itemSize > MAX_ANCHORLESS_NOTE_BYTES) {
      return result;
    }
  }

  FootnoteHtmlExtractor extractor(result.anchor);
  FootnoteExtractorSink sink(extractor);
  const bool streamed = epub.readItemContentsToStream(result.targetItemPath, sink, STREAM_CHUNK_SIZE,
                                                      /*allowEarlyStop=*/true);
  if (!streamed && !extractor.isDone()) {
    LOG_DBG("FNT", "Stream failed for %s", result.targetItemPath.c_str());
    return result;
  }

  if (!extractor.isDone() && !sink.failed()) {
    extractor.feed("", 0, true);
  }

  if (extractor.hasResult()) {
    result.found = true;
    result.html = extractor.takeHtml();
  }
  return result;
}
