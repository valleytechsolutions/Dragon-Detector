#ifdef BOARD_ESP_MOSAICO
#include "mosaico_storage.h"
#include <vfs_api.h>
#include <mosaico_nand_storage.h>
#include <Arduino.h>
MosaicoFS mosaicoFiles;
MosaicoFS::MosaicoFS():FS(fs::FSImplPtr(new VFSImpl())){}
bool MosaicoFS::begin(){
  const esp_err_t result=mosaico_nand_storage_mount(nullptr);
  if(result!=ESP_OK){Serial.printf("NAND_MOUNT_FAILED %s; data preserved\n",esp_err_to_name(result));return false;}
  _impl->mountpoint("/nand");return true;
}
uint64_t MosaicoFS::totalBytes(){uint64_t total=0,used=0;return mosaico_nand_storage_info(&total,&used,nullptr,nullptr)==ESP_OK?total:0;}
uint64_t MosaicoFS::usedBytes(){uint64_t total=0,used=0;return mosaico_nand_storage_info(&total,&used,nullptr,nullptr)==ESP_OK?used:0;}
#endif
