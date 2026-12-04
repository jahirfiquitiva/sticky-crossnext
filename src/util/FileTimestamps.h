#pragma once

namespace filetimestamps {

/**
 * Gives files written to the card the current local date and time. Without it, SdFat dates
 * every file January 1 of the build year at 00:00. Call once the clock is restored at boot.
 */
void begin();

}  // namespace filetimestamps
