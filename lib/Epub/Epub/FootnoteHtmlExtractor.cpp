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

    bool insideList = false;
    for (const auto& open : self->capturedOpenTags_) {
      if (open.rawTag == "ul" || open.rawTag == "ol") {
        insideList = true;
        break;
      }
    }
    const bool atRoot = self->capturedOpenTags_.empty();
    const char* emitted = mapEmittedTag(tag, atRoot, insideList);
    self->appendOpeningTag(self->capturedHtml_, emitted, isVoid, dirAttr);
    if (!isVoid) {
      self->capturedOpenTags_.push_back({tag, emitted, curDepth});
    }
    return;
  }

  // Not yet capturing: check if this element matches the target anchor.
  bool matched = false;
  if (self->targetAnchor_.empty()) {
    matched = (tag == "body");
  } else {
    matched = (idAttr && self->targetAnchor_ == idAttr) ||
              (tag == "a" && nameAttr && self->targetAnchor_ == nameAttr);
  }

  if (matched) {
    self->capturing_ = true;
    self->capturedHtml_.clear();
    self->capturedOpenTags_.clear();
    self->capturedTextChars_ = 0;
    self->sawFollowingContent_ = false;
    self->followingBlockDepth_ = -1;
    self->headingClosed_ = false;
    self->sawFollowingBlock_ = false;
    self->captureDt_ = false;
    self->pendingDdAfterDt_ = false;

    if (self->targetAnchor_.empty()) {
      // Capture inner contents of <body>.
      self->mode_ = CaptureMode::UntilDepthClose;
      self->captureDepth_ = curDepth;
      self->leafBuffer_.clear();
      self->leafOpenTags_.clear();
      self->leafBlockDepth_ = -1;
      return;
    }

    if (leafBlock) {
      self->mode_ = CaptureMode::UntilDepthClose;
      self->captureDepth_ = curDepth;
      self->captureDt_ = (tag == "dt");
      const char* emitted = mapEmittedTag(tag, true, false);
      self->appendOpeningTag(self->capturedHtml_, emitted, isVoid, dirAttr);
      if (!isVoid) self->capturedOpenTags_.push_back({tag, emitted, curDepth});
    } else if (heading) {
      self->mode_ = CaptureMode::HeadingThenBlock;
      self->captureDepth_ = curDepth;
      self->captureParentDepth_ = curDepth - 1;
      const char* emitted = mapEmittedTag(tag, true, false);
      self->appendOpeningTag(self->capturedHtml_, emitted, isVoid, dirAttr);
      if (!isVoid) self->capturedOpenTags_.push_back({tag, emitted, curDepth});
    } else if (container) {
      self->mode_ = CaptureMode::UntilDepthClose;
      self->captureDepth_ = curDepth;
      const char* emitted = mapEmittedTag(tag, true, false);
      self->appendOpeningTag(self->capturedHtml_, emitted, isVoid, dirAttr);
      if (!isVoid) self->capturedOpenTags_.push_back({tag, emitted, curDepth});
    } else if (self->leafBlockDepth_ >= 0 && !self->leafBufferOverflowed_) {
      // Inline anchor inside a buffered leaf block (e.g. <p><a id="fn1"/>Text</p>):
      // promote capture to the enclosing leaf block.
      self->mode_ = CaptureMode::UntilDepthClose;
      self->captureDepth_ = self->leafBlockDepth_;
      self->capturedHtml_ = std::move(self->leafBuffer_);
      self->capturedOpenTags_ = std::move(self->leafOpenTags_);
      self->capturedTextChars_ = self->leafTextChars_;
      const bool insideList = std::any_of(self->capturedOpenTags_.begin(), self->capturedOpenTags_.end(),
                                          [](const OpenTag& t) { return t.rawTag == "ul" || t.rawTag == "ol"; });
      const char* emitted = mapEmittedTag(tag, self->capturedOpenTags_.empty(), insideList);
      self->appendOpeningTag(self->capturedHtml_, emitted, isVoid, dirAttr);
      if (!isVoid) self->capturedOpenTags_.push_back({tag, emitted, curDepth});
    } else {
      // Inline anchor directly inside a container or body.
      self->mode_ = CaptureMode::FollowingSibling;
      self->captureParentDepth_ = curDepth - 1;
      const char* emitted = mapEmittedTag(tag, true, false);
      self->appendOpeningTag(self->capturedHtml_, emitted, isVoid, dirAttr);
      if (!isVoid) self->capturedOpenTags_.push_back({tag, emitted, curDepth});
    }

    self->leafBuffer_.clear();
    self->leafTextChars_ = 0;
    self->leafOpenTags_.clear();
    self->leafBlockDepth_ = -1;
    self->leafBufferOverflowed_ = false;
    return;
  }

  // Update leaf-block rollback buffer while searching for targetAnchor_.
  if (leafBlock) {
    self->leafBlockDepth_ = curDepth;
    self->leafBufferOverflowed_ = false;
    self->leafBuffer_.clear();
    self->leafTextChars_ = 0;
    self->leafOpenTags_.clear();
    const char* emitted = mapEmittedTag(tag, true, false);
    self->appendOpeningTag(self->leafBuffer_, emitted, isVoid, dirAttr);
    if (!isVoid) self->leafOpenTags_.push_back({tag, emitted, curDepth});
  } else if (self->leafBlockDepth_ >= 0 && !self->leafBufferOverflowed_) {
    if (self->leafBuffer_.size() >= MAX_LEAF_BUFFER_BYTES) {
      self->leafBufferOverflowed_ = true;
      self->leafBuffer_.clear();
      self->leafOpenTags_.clear();
    } else {
      const char* emitted = mapEmittedTag(tag, self->leafOpenTags_.empty(), false);
      self->appendOpeningTag(self->leafBuffer_, emitted, isVoid, dirAttr);
      if (!isVoid) self->leafOpenTags_.push_back({tag, emitted, curDepth});
    }
  }
}

void XMLCALL FootnoteHtmlExtractor::onEndElement(void* userData, const XML_Char* name) {
  auto* self = static_cast<FootnoteHtmlExtractor*>(userData);
  if (self->done_) return;

  const int curDepth = --self->depth_;
  if (self->inSkipped_) {
    if (curDepth == self->skipDepth_) {
      self->inSkipped_ = false;
    }
    return;
  }

  const std::string tag = toLowerAscii(name);
  const bool isVoid = isVoidHtmlTag(tag);

  if (self->pendingDdAfterDt_) {
    if (curDepth <= self->captureParentDepth_) {
      self->finishCapture();
    }
    return;
  }

  if (self->capturing_) {
    if (!isVoid && !self->capturedOpenTags_.empty() && self->capturedOpenTags_.back().depth == curDepth) {
      const auto open = std::move(self->capturedOpenTags_.back());
      self->capturedOpenTags_.pop_back();
      if (!open.emittedTag.empty() && self->capturedHtml_.size() < MAX_CAPTURE_BYTES + 128) {
        self->capturedHtml_.append("</");
        self->capturedHtml_.append(open.emittedTag);
        self->capturedHtml_.push_back('>');
      }
    }

    if (self->mode_ == CaptureMode::UntilDepthClose) {
      if (curDepth == self->captureDepth_) {
        if (self->captureDt_) {
          self->pendingDdAfterDt_ = true;
          self->captureParentDepth_ = curDepth - 1;
          self->captureDt_ = false;
        } else {
          self->finishCapture();
        }
      }
    } else if (self->mode_ == CaptureMode::HeadingThenBlock) {
      if (curDepth == self->captureDepth_) {
        self->headingClosed_ = true;
      } else if (self->sawFollowingBlock_ && curDepth == self->followingBlockDepth_) {
        self->finishCapture();
      } else if (curDepth <= self->captureParentDepth_) {
        self->finishCapture();
      }
    } else if (self->mode_ == CaptureMode::FollowingSibling) {
      if (self->followingBlockDepth_ >= 0 && curDepth == self->followingBlockDepth_) {
        if (self->capturedTextChars_ > 0) {
          self->finishCapture();
        } else {
          self->followingBlockDepth_ = -1;
        }
      } else if (curDepth <= self->captureParentDepth_) {
        self->finishCapture();
      }
    }
    return;
  }

  if (self->leafBlockDepth_ >= 0) {
    if (curDepth == self->leafBlockDepth_) {
      self->leafBuffer_.clear();
      self->leafOpenTags_.clear();
      self->leafBlockDepth_ = -1;
      self->leafBufferOverflowed_ = false;
    } else if (!self->leafBufferOverflowed_ && !isVoid && !self->leafOpenTags_.empty() &&
               self->leafOpenTags_.back().depth == curDepth) {
      const auto open = std::move(self->leafOpenTags_.back());
      self->leafOpenTags_.pop_back();
      if (!open.emittedTag.empty()) {
        self->leafBuffer_.append("</");
        self->leafBuffer_.append(open.emittedTag);
        self->leafBuffer_.push_back('>');
      }
    }
  }
}

void XMLCALL FootnoteHtmlExtractor::onCharacterData(void* userData, const XML_Char* s, const int len) {
  auto* self = static_cast<FootnoteHtmlExtractor*>(userData);
  if (self->done_ || self->inSkipped_ || len <= 0) return;

  const size_t n = static_cast<size_t>(len);
  if (self->pendingDdAfterDt_) {
    if (hasVisibleChar(s, n)) {
      self->finishCapture();
    }
    return;
  }

  if (self->capturing_) {
    self->appendEscapedText(self->capturedHtml_, s, n, self->capturedTextChars_, true, MAX_CAPTURE_BYTES);
    if (self->capturedHtml_.size() >= MAX_CAPTURE_BYTES && self->capturedTextChars_ > 0) {
      self->finishCapture();
    }
    return;
  }

  if (self->leafBlockDepth_ >= 0 && !self->leafBufferOverflowed_) {
    if (self->leafBuffer_.size() + n >= MAX_LEAF_BUFFER_BYTES) {
      self->leafBufferOverflowed_ = true;
      self->leafBuffer_.clear();
      self->leafTextChars_ = 0;
      self->leafOpenTags_.clear();
    } else {
      self->appendEscapedText(self->leafBuffer_, s, n, self->leafTextChars_, false, MAX_LEAF_BUFFER_BYTES);
    }
  }
}

void XMLCALL FootnoteHtmlExtractor::onDefault(void* userData, const XML_Char* s, const int len) {
  auto* self = static_cast<FootnoteHtmlExtractor*>(userData);
  if (len >= 3 && s[0] == '&' && s[len - 1] == ';') {
    self->handleEntity(s, static_cast<size_t>(len));
  }
}

void XMLCALL FootnoteHtmlExtractor::onSkippedEntity(void* userData, const XML_Char* entityName, int) {
  auto* self = static_cast<FootnoteHtmlExtractor*>(userData);
  if (!entityName || entityName[0] == '\0') return;
  const size_t nameLen = strlen(entityName);
  if (nameLen > 30) return;
  char buf[34];
  buf[0] = '&';
  memcpy(buf + 1, entityName, nameLen);
  buf[1 + nameLen] = ';';
  buf[2 + nameLen] = '\0';
  self->handleEntity(buf, nameLen + 2);
}
