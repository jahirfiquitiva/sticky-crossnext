#include "FootnoteHtmlExtractor.h"

#include <ChapterXmlParser.h>

#include <algorithm>
#include <cctype>
#include <cstring>

#include "htmlEntities.h"

namespace {

std::string toLowerAscii(const char* s) {
  std::string out;
  if (!s) return out;
  // Strip XML namespace prefix (e.g. "xhtml:p" -> "p") if present.
  const char* colon = strchr(s, ':');
  const char* start = colon ? colon + 1 : s;
  out.reserve(strlen(start));
  for (const char* p = start; *p; ++p) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(*p))));
  }
  return out;
}

bool isSkippedSubtreeTag(const std::string& tag) {
  return tag == "head" || tag == "script" || tag == "style" || tag == "title" || tag == "svg";
}

bool isVoidHtmlTag(const std::string& tag) {
  return tag == "br" || tag == "hr" || tag == "img" || tag == "meta" || tag == "link" || tag == "input" ||
         tag == "wbr" || tag == "col";
}

bool isLeafBlockTag(const std::string& tag) {
  return tag == "p" || tag == "li" || tag == "dd" || tag == "dt" || tag == "aside" || tag == "blockquote" ||
         tag == "tr" || tag == "td" || tag == "th" || tag == "figcaption";
}

bool isHeadingTag(const std::string& tag) {
  return tag.size() == 2 && tag[0] == 'h' && tag[1] >= '1' && tag[1] <= '6';
}

bool isContainerTag(const std::string& tag) {
  return tag == "div" || tag == "section" || tag == "article" || tag == "main" || tag == "body" || tag == "ol" ||
         tag == "ul" || tag == "dl" || tag == "table";
}

// Map EPUB tags that ChapterHtmlSlimParser doesn't treat as blocks (or <li>
// without an enclosing <ol>/<ul>) into safe semantic equivalents.
const char* mapEmittedTag(const std::string& tag, const bool atCaptureRoot, const bool insideList) {
  if (tag == "a") return "span";
  if (tag == "aside" || tag == "section" || tag == "article" || tag == "main") return "div";
  if (tag == "dd" || tag == "dt") return "p";
  if (tag == "li" && atCaptureRoot && !insideList) return "div";
  if (tag == "img" || tag == "meta" || tag == "link" || tag == "input") return "";
  return tag.c_str();
}

bool hasVisibleChar(const char* s, const size_t len) {
  for (size_t i = 0; i < len; ++i) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    if (c > ' ') return true;
  }
  return false;
}

}  // namespace

FootnoteHtmlExtractor::FootnoteHtmlExtractor(std::string targetAnchor) : targetAnchor_(std::move(targetAnchor)) {
  parser_ = createChapterXmlParser();
  if (parser_) {
    XML_SetUserData(parser_, this);
    XML_SetParamEntityParsing(parser_, XML_PARAM_ENTITY_PARSING_NEVER);
    XML_UseForeignDTD(parser_, XML_TRUE);
    XML_SetElementHandler(parser_, &FootnoteHtmlExtractor::onStartElement, &FootnoteHtmlExtractor::onEndElement);
    XML_SetCharacterDataHandler(parser_, &FootnoteHtmlExtractor::onCharacterData);
    XML_SetDefaultHandlerExpand(parser_, &FootnoteHtmlExtractor::onDefault);
    XML_SetSkippedEntityHandler(parser_, &FootnoteHtmlExtractor::onSkippedEntity);
  }
}

FootnoteHtmlExtractor::~FootnoteHtmlExtractor() {
  if (parser_) {
    XML_ParserFree(parser_);
    parser_ = nullptr;
  }
}

bool FootnoteHtmlExtractor::feed(const char* data, const size_t len, const bool isFinal) {
  if (done_) return true;
  if (!parser_ || parseError_) return false;
  if (XML_Parse(parser_, data, static_cast<int>(len), isFinal ? XML_TRUE : XML_FALSE) == XML_STATUS_ERROR) {
    // Capture may have completed mid-stream via callbacks before returning.
    if (done_) return true;
    parseError_ = true;
    return false;
  }
  return true;
}

std::string FootnoteHtmlExtractor::takeHtml() {
  if (capturing_ && !done_) {
    finishCapture();
  }
  return std::move(capturedHtml_);
}

void FootnoteHtmlExtractor::finishCapture() {
  if (done_) return;
  done_ = true;
  capturing_ = false;
  pendingDdAfterDt_ = false;
  while (!capturedOpenTags_.empty()) {
    const auto& tag = capturedOpenTags_.back();
    if (!tag.emittedTag.empty()) {
      capturedHtml_.append("</");
      capturedHtml_.append(tag.emittedTag);
      capturedHtml_.push_back('>');
    }
    capturedOpenTags_.pop_back();
  }
}

void FootnoteHtmlExtractor::appendEscapedText(std::string& out, const char* s, const size_t len, size_t& textCounter,
                                              const bool markFollowing, const size_t maxBytes) {
  for (size_t i = 0; i < len; ++i) {
    if (out.size() >= maxBytes) break;
    const char c = s[i];
    if (c == '<') {
      out.append("&lt;");
    } else if (c == '>') {
      out.append("&gt;");
    } else if (c == '&') {
      out.append("&amp;");
    } else {
      out.push_back(c);
    }
    if (static_cast<unsigned char>(c) > ' ') {
      ++textCounter;
      if (markFollowing) sawFollowingContent_ = true;
    }
  }
}

void FootnoteHtmlExtractor::appendOpeningTag(std::string& out, const char* emittedTag, const bool isVoid,
                                             const char* dirAttr) {
  if (!emittedTag || emittedTag[0] == '\0') return;
  out.push_back('<');
  out.append(emittedTag);
  if (dirAttr && (strcmp(dirAttr, "rtl") == 0 || strcmp(dirAttr, "ltr") == 0)) {
    out.append(" dir=\"");
    out.append(dirAttr);
    out.push_back('"');
  }
  if (isVoid) out.push_back('/');
  out.push_back('>');
}

void FootnoteHtmlExtractor::handleEntity(const char* entityWithBraces, const size_t len) {
  if (len < 3) return;
  const char* utf8 = lookupHtmlEntity(entityWithBraces, len);
  if (utf8) {
    onCharacterData(this, utf8, static_cast<int>(strlen(utf8)));
  }
}

void XMLCALL FootnoteHtmlExtractor::onStartElement(void* userData, const XML_Char* name, const XML_Char** atts) {
  auto* self = static_cast<FootnoteHtmlExtractor*>(userData);
  if (self->done_) return;

  const int curDepth = self->depth_++;
  if (self->inSkipped_) return;

  const std::string tag = toLowerAscii(name);
  if (isSkippedSubtreeTag(tag)) {
    self->inSkipped_ = true;
    self->skipDepth_ = curDepth;
    return;
  }

  const char* idAttr = nullptr;
  const char* nameAttr = nullptr;
  const char* dirAttr = nullptr;
  if (atts) {
    for (int i = 0; atts[i]; i += 2) {
      if (strcmp(atts[i], "id") == 0) {
        idAttr = atts[i + 1];
      } else if (strcmp(atts[i], "name") == 0) {
        nameAttr = atts[i + 1];
      } else if (strcmp(atts[i], "dir") == 0) {
        dirAttr = atts[i + 1];
      }
    }
  }

  const bool isVoid = isVoidHtmlTag(tag);
  const bool leafBlock = isLeafBlockTag(tag);
  const bool heading = isHeadingTag(tag);
  const bool container = isContainerTag(tag);

  if (self->pendingDdAfterDt_) {
    if (tag == "dd" && curDepth == self->captureParentDepth_ + 1) {
      self->pendingDdAfterDt_ = false;
      self->mode_ = CaptureMode::UntilDepthClose;
      self->captureDepth_ = curDepth;
      const char* emitted = mapEmittedTag(tag, true, false);
      self->appendOpeningTag(self->capturedHtml_, emitted, isVoid, dirAttr);
      if (!isVoid) self->capturedOpenTags_.push_back({tag, emitted, curDepth});
      return;
    }
    self->finishCapture();
    return;
  }

  if (self->capturing_) {
    // Check stop conditions before appending the new tag.
    if (self->mode_ == CaptureMode::FollowingSibling) {
      const bool hasOtherAnchor =
          (idAttr && idAttr[0] != '\0' && idAttr != self->targetAnchor_) ||
          (tag == "a" && nameAttr && nameAttr[0] != '\0' && nameAttr != self->targetAnchor_);
      if (hasOtherAnchor && self->sawFollowingContent_) {
        self->finishCapture();
        return;
      }
      if (self->followingBlockDepth_ < 0 && (heading || tag == "hr") && self->sawFollowingContent_) {
        self->finishCapture();
        return;
      }
      if (self->followingBlockDepth_ < 0 && curDepth == self->captureParentDepth_ + 1 && (leafBlock || container)) {
        self->followingBlockDepth_ = curDepth;
      }
    } else if (self->mode_ == CaptureMode::HeadingThenBlock && self->headingClosed_ &&
               curDepth == self->captureParentDepth_ + 1) {
      if (heading || tag == "hr" || (idAttr && idAttr[0] != '\0')) {
        self->finishCapture();
        return;
      }
      if (!self->sawFollowingBlock_ && (leafBlock || container)) {
        self->sawFollowingBlock_ = true;
        self->followingBlockDepth_ = curDepth;
      }
    }

    if (self->capturedHtml_.size() >= MAX_CAPTURE_BYTES) {
      if (self->capturedTextChars_ > 0) {
        self->finishCapture();
        return;
      }
    }
