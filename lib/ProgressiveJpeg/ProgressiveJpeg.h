#pragma once

#include <cstddef>
#include <cstdint>

// Reads the brightness of a progressive JPEG at K/8 of its size, for any K from 1 to 8. JPEGDEC
// reads the first pass only, which is 1/8 of the size and makes the text of maps unreadable.
//
// A progressive file refines the whole picture in several passes, so its coefficients must stay in
// memory until the last one. Keeping K x K of the 64 in each block is what makes that affordable.
class ProgressiveJpeg {
 public:
  // Returns the number of bytes read, or 0 at the end of the file.
  using ReadFn = int (*)(void* context, uint8_t* bytes, int count);
  using ContinueFn = bool (*)(void* context);
  // Receives the picture from top to bottom, `count` rows at a time.
  using RowsFn = bool (*)(void* context, const uint8_t* gray, int stride, int y, int count);

  // Reads up to the frame header. False when the file is not a progressive JPEG we support.
  bool open(ReadFn read, void* context);
  int width() const { return width_; }
  int height() const { return height_; }
  int scaledWidth(int k) const { return (width_ * k + 7) / 8; }
  int scaledHeight(int k) const { return (height_ * k + 7) / 8; }
  // Bytes `decode` needs in `memory`, aligned to 8.
  size_t memoryFor(int k) const;
  // A file that ends early still produces the passes it has, as long as the first one is there.
  bool decode(int k, void* memory, RowsFn rows, void* rowsContext, ContinueFn keepGoing, void* continueContext);

 private:
  struct Huffman {
    uint16_t fast[256];  // Code length in the high byte, symbol in the low one. 0 for long codes.
    int32_t maxCode[18];
    int32_t offset[17];
    uint8_t symbols[256];
    bool ready;
  };
  struct Component {
    uint8_t id, h, v, quant;
    int16_t blocksWide, blocksHigh;
  };
  struct Scan {
    uint8_t count, component[3], dc[3], ac;
    uint8_t first, last, high, low;
  };

  int byte();
  int word();
  int nextMarker();
  bool skip(int length);
  bool readQuant(int length);
  bool readHuffman(int length);
  bool readFrame(int length);
  bool readScan(Scan& scan);
  bool readHeaders(int& marker);

  void fillBits();
  int bits(int count);
  int extended(int count);
  int symbol(const Huffman& table);
  bool restart();
  bool decodeScan(const Scan& scan);
  void dcBlock(const Scan& scan, int slot, int block);
  void acFirst(const Scan& scan, int block);
  void acRefine(const Scan& scan, int block);
  void refine(int block, int k, int low);
  void store(int block, int k, int value);
  bool emit(RowsFn rows, void* context);

  static constexpr int kInput = 2048;
  uint8_t input_[kInput];
  int inputAt_ = 0, inputEnd_ = 0;
  ReadFn read_ = nullptr;
  void* readContext_ = nullptr;
  ContinueFn keepGoing_ = nullptr;
  void* continueContext_ = nullptr;

  uint32_t bitBuffer_ = 0;
  int bitCount_ = 0, marker_ = 0;
  bool ended_ = false, failed_ = false;

  int width_ = 0, height_ = 0, componentCount_ = 0, restartInterval_ = 0;
  int maxH_ = 1, maxV_ = 1, mcusWide_ = 0, mcusHigh_ = 0;
  int stride_ = 0;  // Brightness blocks in each stored row
  int k_ = 0, eobRun_ = 0;
  int predictor_[3] = {};
  Component components_[3] = {};
  uint16_t quant_[4][64] = {};
  Huffman dc_[4] = {}, ac_[4] = {};
  int8_t slot_[64] = {};         // Where each zigzag position is stored, or -1
  uint64_t* nonZero_ = nullptr;  // One bit per coefficient, including the ones we don't store
  int16_t* coefficients_ = nullptr;
};
