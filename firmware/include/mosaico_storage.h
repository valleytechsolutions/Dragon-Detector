#pragma once
#include <FS.h>
class MosaicoFS : public fs::FS {
 public:
  MosaicoFS();
  bool begin();
  uint64_t totalBytes();
  uint64_t usedBytes();
  uint64_t cardSize(){return totalBytes();}
};
extern MosaicoFS mosaicoFiles;
