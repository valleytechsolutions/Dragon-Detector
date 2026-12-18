#pragma once
#ifdef BOARD_ESP_MOSAICO
inline void badusbView(void*) {}
inline void badusbViewLoop() {}
inline void badusbLeave() {}
#else
void badusbView(void* parent);
void badusbViewLoop();
void badusbLeave();
#endif
