#pragma once

#include <string>

#include "CrossPointPosition.h"
#include "KOReaderSyncClient.h"

class Epub;

namespace progresssync {

/**
 * Adds the rich position and the book metadata that the KOReader sync settings ask for.
 * @param progress Upload with its document, xpath and percentage already set.
 * @param position Reader position the xpath was calculated from.
 * @param epubPath Path of the book on the card.
 * @param epub The open book, or nullptr to send the filename as the only metadata.
 */
void addUploadDetails(KOReaderProgress& progress, const CrossPointPosition& position, const std::string& epubPath,
                      Epub* epub);

}  // namespace progresssync
