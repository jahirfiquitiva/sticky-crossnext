#include <cassert>
#include <cstdio>

#include "../../src/sticky_apps/StickyAppDetailsText.h"

using namespace stickyapps;

int main() {
  const std::vector<SavedDetails> apps = {
      {"weather.elf", 20984, 1547890123u, {"app", "1.2.0", "Clima\tde hoy", "00ff"}},
      {"loose file.elf", 10, 7, {}},
      {"nonogram.elf", 42632, 4000000000u, {"game", "1.0.0", "", ""}},
  };
  const std::string text = formatDetails(apps);

  const auto read = parseDetails(text);
  assert(read.size() == 3);
  assert(read[0].name == "weather.elf" && read[0].size == 20984 && read[0].modified == 1547890123u);
  assert(read[0].details.type == "app" && read[0].details.version == "1.2.0" && read[0].details.icon == "00ff");
  assert(read[0].details.title == "Clima de hoy");
  // An app without a version is remembered too, or it would be read again on every wake.
  assert(read[1].name == "loose file.elf" && read[1].details.version.empty());
  assert(read[2].modified == 4000000000u && read[2].details.icon.empty());

  // Wherever the file was cut, the apps before the cut are intact and the rest are left out.
  for (size_t length = 0; length < text.size(); ++length) {
    const auto partial = parseDetails(text.substr(0, length));
    assert(partial.size() < 3);
    for (size_t n = 0; n < partial.size(); ++n) assert(partial[n].details.version == apps[n].details.version);
  }
  assert(parseDetails("sticky-app-details 0\nweather.elf\t1\t1\tapp\t1\t\t\n").empty());
  std::puts("sticky app details: ok");
}
