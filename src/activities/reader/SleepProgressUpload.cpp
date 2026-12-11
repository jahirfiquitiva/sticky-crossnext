#include "SleepProgressUpload.h"

#include <Logging.h>

#include "network/WifiPowerSaveGuard.h"

namespace progresssync {

void uploadBeforeSleep(const bookorbit::SyncCallbacks& callbacks, const Epub& book, const KOReaderProgress& progress) {
  bookorbit::SyncConnection wifi;
  if (!wifi.connect(callbacks, book)) return;
  WifiPowerSaveGuard powerSave;
  KOReaderProgress remote{};
  const auto fetched = KOReaderSyncClient::getProgress(progress.document, remote);
  if (callbacks.cancelled()) return;
  const bool serverEmpty =
      fetched == KOReaderSyncClient::NOT_FOUND || fetched == KOReaderSyncClient::NO_STORED_PROGRESS;
  if (!serverEmpty && !(fetched == KOReaderSyncClient::OK && progress.percentage > remote.percentage)) {
    LOG_INF("KOSync", "Sleep upload skipped (result %d)", static_cast<int>(fetched));
    return;
  }
  const auto uploaded = KOReaderSyncClient::updateProgress(progress);
  LOG_INF("KOSync", "Sleep upload result %d", static_cast<int>(uploaded));
}

}  // namespace progresssync
