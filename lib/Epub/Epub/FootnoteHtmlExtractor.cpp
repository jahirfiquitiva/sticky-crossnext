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
