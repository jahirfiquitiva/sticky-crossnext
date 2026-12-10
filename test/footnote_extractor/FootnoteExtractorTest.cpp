#include <FootnoteHtmlExtractor.h>
#include <gtest/gtest.h>

#include <string>

namespace {

std::string extractHtml(const std::string& xhtml, const std::string& anchor) {
  FootnoteHtmlExtractor extractor(anchor);
  constexpr size_t kChunk = 37;
  for (size_t offset = 0; offset < xhtml.size(); offset += kChunk) {
    if (extractor.isDone()) break;
    const size_t len = std::min(kChunk, xhtml.size() - offset);
    EXPECT_TRUE(extractor.feed(xhtml.data() + offset, len, false));
  }
  if (!extractor.isDone()) {
    EXPECT_TRUE(extractor.feed("", 0, true));
  }
  if (!extractor.hasResult()) return {};
  return extractor.takeHtml();
}

}  // namespace

TEST(FootnoteExtractorTest, ExtractsEpub3AsideFootnote) {
  const std::string xhtml = R"(<?xml version="1.0" encoding="utf-8"?>
<html xmlns="http://www.w3.org/1999/xhtml" xmlns:epub="http://www.idpf.org/2007/ops">
<body>
  <p>Main text<sup><a href="#fn1">1</a></sup>.</p>
  <aside id="fn1" epub:type="footnote"><p>First paragraph of note.</p><p>Second paragraph.</p></aside>
  <aside id="fn2" epub:type="footnote"><p>Another note.</p></aside>
</body>
</html>)";

  const std::string out = extractHtml(xhtml, "fn1");
  EXPECT_EQ(out, "<div><p>First paragraph of note.</p><p>Second paragraph.</p></div>");
}

TEST(FootnoteExtractorTest, ExtractsOrderedListItemFootnoteWithoutSpuriousListBullet) {
  const std::string xhtml = R"(<html><body>
<ol class="footnotes">
  <li id="fn1"><p>Note <em>one</em>. <a href="#fnref1">↩</a></p></li>
  <li id="fn2"><p>Note two.</p></li>
</ol>
</body></html>)";

  const std::string out = extractHtml(xhtml, "fn1");
  EXPECT_EQ(out, "<div><p>Note <em>one</em>. <span>↩</span></p></div>");
}

TEST(FootnoteExtractorTest, ExtractsInlineAnchorInsideParagraph) {
  const std::string xhtml = R"(<html><body>
<p class="MsoFootnoteText"><a name="_ftn1" id="_ftn1"></a><a href="#_ftnref1">[1]</a> Nội dung chú thích tiếng Việt.</p>
<p class="MsoFootnoteText"><a name="_ftn2" id="_ftn2"></a>[2] Next note.</p>
</body></html>)";

  const std::string out = extractHtml(xhtml, "_ftn1");
  EXPECT_EQ(out, "<p><span></span><span>[1]</span> Nội dung chú thích tiếng Việt.</p>");
}

TEST(FootnoteExtractorTest, ExtractsFollowingBlockAfterStandaloneAnchor) {
  const std::string xhtml = R"(<html><body>
<div class="footnotes">
  <a id="fn1"></a>
  <p>Standalone anchor note body.</p>
  <a id="fn2"></a>
  <p>Second note body.</p>
</div>
</body></html>)";

  const std::string out = extractHtml(xhtml, "fn1");
  EXPECT_EQ(out, "<span></span>\n  <p>Standalone anchor note body.</p>");
}

TEST(FootnoteExtractorTest, ExtractsInlineTextUntilNextAnchor) {
  const std::string xhtml = R"(<html><body>
<div class="footnotes">
  <a id="fn1"></a> 1. First inline footnote.<br/>
  <a id="fn2"></a> 2. Second inline footnote.
</div>
</body></html>)";

  const std::string out = extractHtml(xhtml, "fn1");
  EXPECT_EQ(out, "<span></span> 1. First inline footnote.<br/>\n  ");
}

TEST(FootnoteExtractorTest, ExtractsDefinitionTermAndDescription) {
  const std::string xhtml = R"(<html><body>
<dl>
  <dt id="n1">Note 1</dt>
  <dd>Definition list footnote explanation.</dd>
  <dt id="n2">Note 2</dt>
  <dd>Another explanation.</dd>
</dl>
</body></html>)";

  const std::string out = extractHtml(xhtml, "n1");
  EXPECT_EQ(out, "<p>Note 1</p><p>Definition list footnote explanation.</p>");
}

TEST(FootnoteExtractorTest, ExpandsHtmlEntitiesAndEscapesText) {
  const std::string xhtml = R"(<!DOCTYPE html PUBLIC "-//W3C//DTD XHTML 1.1//EN" "http://www.w3.org/TR/xhtml11/DTD/xhtml11.dtd">
<html><body>
<p id="fn1">Tom &amp; Jerry &mdash; 1 &lt; 2&nbsp;ok.</p>
</body></html>)";

  const std::string out = extractHtml(xhtml, "fn1");
  EXPECT_EQ(out, "<p>Tom &amp; Jerry \xE2\x80\x94 1 &lt; 2\xC2\xA0ok.</p>");
}

TEST(FootnoteExtractorTest, ReturnsEmptyWhenAnchorMissingOrEmptyText) {
  const std::string xhtml = R"(<html><body><p id="empty">   </p></body></html>)";
  EXPECT_TRUE(extractHtml(xhtml, "missing").empty());
  EXPECT_TRUE(extractHtml(xhtml, "empty").empty());
}
