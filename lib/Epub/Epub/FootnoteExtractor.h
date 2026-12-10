#pragma once

#include <string>

class Epub;

struct ExtractedFootnote {
  bool found = false;
  int targetSpineIndex = -1;
  std::string targetItemPath;
  std::string anchor;
  std::string html;
};

// Resolves an internal EPUB link relative to currentSpineIndex into its target
// spine index (or -1 if not in spine), normalized ZIP item path, and decoded
// fragment anchor (if any).
bool resolveEpubLink(const Epub& epub, int currentSpineIndex, const std::string& href, int& targetSpineIndex,
                     std::string& targetItemPath, std::string& anchor);

// Extracts the footnote/note HTML fragment targeted by href from the EPUB.
// Returns found=false when the target cannot be extracted (e.g. a full chapter
// link without an anchor, or an unresolved/empty target), allowing the caller
// to fall back to in-book navigation.
ExtractedFootnote extractEpubFootnote(const Epub& epub, int currentSpineIndex, const std::string& href);
