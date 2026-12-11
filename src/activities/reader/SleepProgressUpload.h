#pragma once

#include "KOReaderSyncClient.h"
#include "apps_local/bookorbit/BookOrbit.h"

namespace progresssync {

/**
 * Uploads the reading position to the KOReader sync server before the device sleeps, only
 * when the server has no position for the book or this device is further ahead.
 * @param callbacks Cancellation and the sleep popup, shared with the BookOrbit sync on sleep.
 * @param book The open book, shown in the popup.
 * @param progress The complete upload, built before Wi-Fi starts.
 */
void uploadBeforeSleep(const bookorbit::SyncCallbacks& callbacks, const Epub& book, const KOReaderProgress& progress);

}  // namespace progresssync
