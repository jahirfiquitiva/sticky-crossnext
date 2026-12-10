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

