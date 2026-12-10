#pragma once

#include <expat.h>

#include <cstddef>
#include <string>
#include <vector>

// Streaming Expat-based extractor that pulls a single anchored footnote
// (or small anchorless document body) out of an EPUB XHTML file as a clean,
// bounded HTML fragment suitable for popup layout.
class FootnoteHtmlExtractor {
 public:
  static constexpr size_t MAX_CAPTURE_BYTES = 12 * 1024;
  static constexpr size_t MAX_LEAF_BUFFER_BYTES = 4 * 1024;

  explicit FootnoteHtmlExtractor(std::string targetAnchor);
  ~FootnoteHtmlExtractor();

  FootnoteHtmlExtractor(const FootnoteHtmlExtractor&) = delete;
  FootnoteHtmlExtractor& operator=(const FootnoteHtmlExtractor&) = delete;

  // Feeds the next chunk of XHTML bytes. Returns false on fatal XML error
  // before capture completed.
  bool feed(const char* data, size_t len, bool isFinal = false);

  bool isDone() const { return done_; }
  bool hasResult() const { return capturedTextChars_ > 0 && !capturedHtml_.empty(); }
  std::string takeHtml();

 private:
  enum class CaptureMode : uint8_t {
    None,
    UntilDepthClose,
    HeadingThenBlock,
    FollowingSibling,
  };

  struct OpenTag {
    std::string rawTag;
    std::string emittedTag;
    int depth = 0;
  };

  XML_Parser parser_ = nullptr;
  std::string targetAnchor_;

  int depth_ = 0;
  bool inSkipped_ = false;
  int skipDepth_ = 0;

  // Rolling buffer of the innermost open leaf block before targetAnchor_ is hit,
  // so inline anchors like <p><a id="fn1"/>Text</p> capture the whole <p>.
  int leafBlockDepth_ = -1;
  bool leafBufferOverflowed_ = false;
  std::string leafBuffer_;
  size_t leafTextChars_ = 0;
  std::vector<OpenTag> leafOpenTags_;

  // Active capture state.
  bool capturing_ = false;
  bool done_ = false;
  bool parseError_ = false;
  CaptureMode mode_ = CaptureMode::None;
  int captureDepth_ = 0;
  int captureParentDepth_ = 0;
  int followingBlockDepth_ = -1;
  bool headingClosed_ = false;
  bool sawFollowingBlock_ = false;
  bool sawFollowingContent_ = false;
  bool captureDt_ = false;
  bool pendingDdAfterDt_ = false;

  std::vector<OpenTag> capturedOpenTags_;
  std::string capturedHtml_;
  size_t capturedTextChars_ = 0;

  void finishCapture();
  void appendEscapedText(std::string& out, const char* s, size_t len, size_t& textCounter, bool markFollowing,
                         size_t maxBytes);
  void appendOpeningTag(std::string& out, const char* emittedTag, bool isVoid, const char* dirAttr);
  void handleEntity(const char* entityWithBraces, size_t len);

  static void XMLCALL onStartElement(void* userData, const XML_Char* name, const XML_Char** atts);
  static void XMLCALL onEndElement(void* userData, const XML_Char* name);
  static void XMLCALL onCharacterData(void* userData, const XML_Char* s, int len);
  static void XMLCALL onDefault(void* userData, const XML_Char* s, int len);
  static void XMLCALL onSkippedEntity(void* userData, const XML_Char* entityName, int isParameterEntity);
};
