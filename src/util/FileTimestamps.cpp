#include "FileTimestamps.h"

#include <SdFat.h>

#include <ctime>

namespace filetimestamps {
namespace {

// Called for every file SdFat creates or changes, so it reads the system clock rather than
// the RTC over I2C. An unset clock keeps SdFat's default date instead of dating files 1970.
void now(uint16_t* date, uint16_t* time, uint8_t* ms10) {
  *date = FS_DEFAULT_DATE;
  *time = FS_DEFAULT_TIME;
  *ms10 = 0;
  const time_t epoch = std::time(nullptr);
  struct tm local;
  if (epoch <= 0 || !localtime_r(&epoch, &local) || local.tm_year < 120) return;
  *date = FS_DATE(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
  *time = FS_TIME(local.tm_hour, local.tm_min, local.tm_sec);
}

}  // namespace

void begin() { FsDateTime::setCallback(now); }

}  // namespace filetimestamps
